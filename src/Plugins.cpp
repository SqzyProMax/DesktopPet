// ---------------------------------------------------------------------------
// 内置插件实现：键盘反应 / 剪贴板翻译 / 节日倒计时 / 习惯打卡 / 系统监控
// 前三个可开关的插件在小弹层里自由启停；倒计时与打卡是固化内容，始终启用。
// ---------------------------------------------------------------------------

#include "BuiltinPlugins.h"

#include "UiScale.h"
#include "Win32LayeredWindow.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <cwchar>
#include <thread>
#include <winhttp.h>

namespace pet {
namespace {

// ---------------------------------------------------------------------------
// 通用小工具
// ---------------------------------------------------------------------------
uint32_t nextRng(uint32_t& state) {
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return state;
}

std::string toUtf8(const std::wstring& s) {
    if (s.empty()) return {};
    const int n = WideCharToMultiByte(CP_UTF8, 0, s.data(),
                                      static_cast<int>(s.size()), nullptr, 0,
                                      nullptr, nullptr);
    std::string out(static_cast<size_t>(n > 0 ? n : 0), '\0');
    if (n > 0) {
        WideCharToMultiByte(CP_UTF8, 0, s.data(), static_cast<int>(s.size()),
                            out.data(), n, nullptr, nullptr);
    }
    return out;
}

std::wstring fromUtf8(const std::string& b) {
    if (b.empty()) return {};
    const int n = MultiByteToWideChar(CP_UTF8, 0, b.data(),
                                      static_cast<int>(b.size()), nullptr, 0);
    std::wstring out(static_cast<size_t>(n > 0 ? n : 0), L'\0');
    if (n > 0) {
        MultiByteToWideChar(CP_UTF8, 0, b.data(), static_cast<int>(b.size()),
                            out.data(), n);
    }
    return out;
}

// ---------------------------------------------------------------------------
// 免费在线翻译（MyMemory，无需 API Key）：同步 GET，只在后台线程里调用
// ---------------------------------------------------------------------------
std::string httpGetSync(const std::wstring& url, bool& ok) {
    ok = false;
    std::string resp;
    bool https = true;
    const wchar_t* rest = nullptr;
    if (url.rfind(L"https://", 0) == 0) {
        rest = url.c_str() + 8;
    } else if (url.rfind(L"http://", 0) == 0) {
        https = false;
        rest = url.c_str() + 7;
    } else {
        return resp;
    }

    std::wstring host;
    std::wstring path = L"/";
    {
        const wchar_t* slash = wcschr(rest, L'/');
        if (slash == nullptr) {
            host = rest;
        } else {
            host.assign(rest, static_cast<size_t>(slash - rest));
            path = slash;
        }
        const wchar_t* colon = wcschr(host.c_str(), L':');
        if (colon != nullptr) host.resize(static_cast<size_t>(colon - host.c_str()));
    }

    HINTERNET session = WinHttpOpen(L"DesktopPet/3.3", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                                    WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (session == nullptr) return resp;
    HINTERNET connect = WinHttpConnect(session, host.c_str(),
                                       https ? INTERNET_DEFAULT_HTTPS_PORT
                                             : INTERNET_DEFAULT_HTTP_PORT, 0);
    HINTERNET request = nullptr;
    if (connect != nullptr) {
        request = WinHttpOpenRequest(connect, L"GET", path.c_str(), nullptr,
                                     WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                                     https ? WINHTTP_FLAG_SECURE : 0);
    }
    if (request != nullptr) {
        WinHttpSetTimeouts(request, 8000, 8000, 8000, 15000);
        if (WinHttpSendRequest(request, WINHTTP_NO_ADDITIONAL_HEADERS, 0, nullptr, 0, 0, 0) &&
            WinHttpReceiveResponse(request, nullptr)) {
            DWORD status = 0, size = sizeof(status);
            if (WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE |
                                                WINHTTP_QUERY_FLAG_NUMBER,
                                    WINHTTP_HEADER_NAME_BY_INDEX, &status, &size,
                                    WINHTTP_NO_HEADER_INDEX) &&
                status == 200) {
                char buf[4096];
                DWORD got = 0;
                while (WinHttpReadData(request, buf, sizeof(buf), &got) && got > 0) {
                    resp.append(buf, got);
                }
                ok = !resp.empty();
            }
        }
    }
    if (request != nullptr) WinHttpCloseHandle(request);
    if (connect != nullptr) WinHttpCloseHandle(connect);
    WinHttpCloseHandle(session);
    return resp;
}

// URL 查询串百分号编码（UTF-8 字节）
std::string urlEncodeUtf8(const std::wstring& s) {
    const std::string utf8 = toUtf8(s);
    static const char kHex[] = "0123456789ABCDEF";
    std::string out;
    out.reserve(utf8.size() * 3);
    for (const unsigned char c : utf8) {
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
            c == '-' || c == '_' || c == '.' || c == '~') {
            out += static_cast<char>(c);
        } else {
            out += '%';
            out += kHex[c >> 4];
            out += kHex[c & 0x0F];
        }
    }
    return out;
}

// 从 JSON 回复里提取某个字符串字段（兼容 \" \n \uXXXX 转义）
std::wstring jsonExtractField(const std::string& body, const char* key) {
    const std::string quoted = "\"" + std::string(key) + "\"";
    size_t pos = body.find(quoted);
    if (pos == std::string::npos) return L"";
    size_t p = pos + quoted.size();
    while (p < body.size() && (body[p] == ' ' || body[p] == ':')) ++p;
    if (p >= body.size() || body[p] != '"') return L"";
    ++p;
    std::string bytes;
    while (p < body.size()) {
        const char c = body[p];
        if (c == '"') break;
        if (c == '\\' && p + 1 < body.size()) {
            const char e = body[p + 1];
            if (e == 'u' && p + 6 <= body.size()) {
                const char* hex = body.c_str() + p + 2;
                const unsigned cp = static_cast<unsigned>(
                    std::wcstoul(std::wstring(hex, hex + 4).c_str(), nullptr, 16));
                if (cp < 0x80) {
                    bytes += static_cast<char>(cp);
                } else if (cp < 0x800) {
                    bytes += static_cast<char>(0xC0 | (cp >> 6));
                    bytes += static_cast<char>(0x80 | (cp & 0x3F));
                } else {
                    bytes += static_cast<char>(0xE0 | (cp >> 12));
                    bytes += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
                    bytes += static_cast<char>(0x80 | (cp & 0x3F));
                }
                p += 6;
                continue;
            }
            switch (e) {
                case 'n': bytes += '\n'; break;
                case 't': bytes += '\t'; break;
                case 'r': bytes += '\r'; break;
                default: bytes += e; break;
            }
            p += 2;
            continue;
        }
        bytes += c;
        ++p;
    }
    return fromUtf8(bytes);
}

struct TranslateTask {
    HWND hwnd = nullptr;
    std::wstring text;
};

void launchTranslateTask(TranslateTask* t) {
    std::thread([t]() {
        const std::wstring url =
            L"https://api.mymemory.translated.net/get?q=" +
            fromUtf8(urlEncodeUtf8(t->text)) + L"&langpair=en%7Czh-CN";
        bool ok = false;
        const std::string resp = httpGetSync(url, ok);
        std::wstring out;
        if (ok) out = jsonExtractField(resp, "translatedText");
        // MyMemory 超额度/超长时会在译文里返回警告文案，直接当失败
        if (out.find(L"MYMEMORY WARNING") != std::wstring::npos ||
            out.find(L"QUERY LENGTH LIMIT") != std::wstring::npos) {
            out.clear();
        }
        if (out.empty()) out = L"__FAIL__";
        // 结果用堆对象 PostMessage 传回主线程；接收方负责 delete
        PostMessageW(t->hwnd, Win32LayeredWindow::aiDoneMsg(), 1,
                     reinterpret_cast<LPARAM>(new std::wstring(std::move(out))));
        delete t;
    }).detach();
}

std::wstring clampText(const std::wstring& s, size_t maxLen) {
    if (s.size() <= maxLen) return s;
    return s.substr(0, maxLen) + L"…";
}

int daysBetween(int y1, int m1, int d1, int y2, int m2, int d2) {
    std::tm a{};
    a.tm_year = y1 - 1900;
    a.tm_mon = m1 - 1;
    a.tm_mday = d1;
    a.tm_hour = 12;
    std::tm b{};
    b.tm_year = y2 - 1900;
    b.tm_mon = m2 - 1;
    b.tm_mday = d2;
    b.tm_hour = 12;
    const time_t ta = std::mktime(&a);
    const time_t tb = std::mktime(&b);
    if (ta == -1 || tb == -1) return -1;
    return static_cast<int>((tb - ta) / 86400);
}

std::wstring dateKey(int y, int m, int d) {
    wchar_t buf[16]{};
    std::swprintf(buf, 16, L"%04d-%02d-%02d", y, m, d);
    return buf;
}

void shiftDate(int& y, int& m, int& d, int deltaDays) {
    std::tm t{};
    t.tm_year = y - 1900;
    t.tm_mon = m - 1;
    t.tm_mday = d;
    t.tm_hour = 12;
    const time_t tt = std::mktime(&t);
    if (tt == -1) return;
    const time_t shifted = tt + static_cast<time_t>(deltaDays) * 86400;
    std::tm nt{};
    if (localtime_s(&nt, &shifted) != 0) return;
    y = nt.tm_year + 1900;
    m = nt.tm_mon + 1;
    d = nt.tm_mday;
}

}  // namespace

// ===========================================================================
// 1. 键盘反应
// ===========================================================================
namespace {

TypingEchoPlugin* gTypingActive = nullptr;  // 低级钩子回调没有上下文参数

LRESULT CALLBACK typingHookProc(int nCode, WPARAM wp, LPARAM lp) {
    if (nCode >= 0 && gTypingActive != nullptr &&
        (wp == WM_KEYDOWN || wp == WM_SYSKEYDOWN)) {
        gTypingActive->onKeyboardPulse();
    }
    return CallNextHookEx(nullptr, nCode, wp, lp);
}

}  // namespace

void TypingEchoPlugin::onKeyboardPulse() {
    lastKeyTick_ = GetTickCount64();
    ++keyCount_;
    if (host_ != nullptr) {
        if (DesktopPet* p = host_->pet()) p->nudgeTyping();
    }
}

void TypingEchoPlugin::onEnable(PluginHost& host) {
    host_ = &host;
    if (hook_ == nullptr) {
        gTypingActive = this;
        hook_ = SetWindowsHookExW(WH_KEYBOARD_LL, &typingHookProc, nullptr, 0);
        if (hook_ == nullptr) gTypingActive = nullptr;
    }
}

void TypingEchoPlugin::onDisable(PluginHost&) {
    if (hook_ != nullptr) {
        UnhookWindowsHookEx(hook_);
        hook_ = nullptr;
    }
    if (gTypingActive == this) gTypingActive = nullptr;
}

void TypingEchoPlugin::onTick(uint32_t, PluginHost& host) {
    if (hook_ == nullptr || lastKeyTick_ == 0) return;
    const uint64_t now = GetTickCount64();
    if (now - lastKeyTick_ < 1200 && keyCount_ >= nextPhraseAt_ &&
        now - lastPhraseTick_ > 10000) {
        static const wchar_t* kPhrases[] = {
            L"好快的手速，键盘都要冒烟啦！",
            L"敲键盘的声音真好听～",
            L"努力的样子最帅了！",
            L"打字辛苦啦，记得活动下手指哦",
            L"今天的灵感是不是特别多？",
            L"我在这陪你一起敲！"
        };
        lastPhraseTick_ = now;
        keyCount_ = 0;
        nextPhraseAt_ = 18 + nextRng(rng_) % 26u;
        host.window()->pluginSay(kPhrases[nextRng(rng_) % 6u], 2600);
    }
}

// ===========================================================================
// 2. 剪贴板翻译
// ===========================================================================
bool ClipboardPlugin::onMessage(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp,
                                PluginHost& host) {
    (void)hwnd;
    const UINT kDone = Win32LayeredWindow::aiDoneMsg();
    if (msg == kDone && wp == 1) {
        auto* result = reinterpret_cast<std::wstring*>(lp);
        if (result == nullptr) return true;
        if (*result == L"__FAIL__") {
            host.window()->pluginSay(L"翻译失败啦，可能是网络不通，稍后再试试", 2800);
        } else {
            host.window()->pluginSay(clampText(*result, 84), 6000);
        }
        delete result;
        return true;
    }
    if (msg != WM_CLIPBOARDUPDATE) return false;

    const uint64_t now = GetTickCount64();
    if (now - lastRespTick_ < 1500) return true;
    if (now - lastAskTick_ < 9000) return true;  // 上一单还没回来，不堆请求

    std::wstring text;
    if (OpenClipboard(nullptr)) {
        HANDLE h = GetClipboardData(CF_UNICODETEXT);
        if (h != nullptr) {
            const wchar_t* p = static_cast<const wchar_t*>(GlobalLock(h));
            if (p != nullptr) {
                text.assign(p, wcsnlen_s(p, 200));
                GlobalUnlock(h);
            }
        }
        CloseClipboard();
    }
    if (text.size() < 2 || text == lastText_) return true;

    // 只对「像英文词句」的内容响应：至少 3 个连续字母，且英文字母占主体
    int run = 0, best = 0, letters = 0, other = 0;
    for (wchar_t c : text) {
        if ((c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z')) {
            best = std::max(best, ++run);
            ++letters;
        } else {
            run = 0;
            if (c != L' ' && c != L'\n' && c != L'\t' && c != L'\r' && c != L',' &&
                c != L'.' && c != L'?' && c != L'!' && c != L'\'' && c != L'-') {
                ++other;
            }
        }
    }
    if (best < 3 || letters < other) return true;

    lastText_ = text;
    lastRespTick_ = now;
    lastAskTick_ = now;

    auto* task = new TranslateTask();
    task->hwnd = host.window()->windowHandle();
    task->text = text;
    launchTranslateTask(task);
    host.window()->pluginSay(L"复制了英文，帮你翻译一下～", 1500);
    return true;
}

// ===========================================================================
// 3. 节日倒计时
// ===========================================================================
namespace {

struct Festival {
    int month;
    int day;
    const wchar_t* name;
};

const Festival kFestivals[] = {
    {1, 1, L"元旦"},
    {2, 6, L"春节"},
    {2, 14, L"情人节"},
    {3, 8, L"妇女节"},
    {4, 1, L"愚人节"},
    {4, 5, L"清明节"},
    {5, 1, L"劳动节"},
    {5, 4, L"青年节"},
    {6, 1, L"儿童节"},
    {10, 24, L"程序员节"},
    {10, 31, L"万圣夜"},
    {11, 11, L"双十一"},
    {12, 24, L"平安夜"},
    {12, 25, L"圣诞节"},
    {12, 31, L"跨年夜"}
};

// 找最近（含今天）的节日；找不到返回 -1
int nearestFestival(int& outY, int& outM, int& outD, const wchar_t*& outName) {
    SYSTEMTIME st{};
    GetLocalTime(&st);
    int bestDays = -1;
    int bestY = st.wYear, bestM = 0, bestD = 0;
    const wchar_t* bestName = nullptr;
    for (int year = st.wYear; year <= st.wYear + 1; ++year) {
        for (const Festival& f : kFestivals) {
            const int days = daysBetween(st.wYear, st.wMonth, st.wDay,
                                         year, f.month, f.day);
            if (days < 0) continue;
            if (bestDays < 0 || days < bestDays) {
                bestDays = days;
                bestY = year;
                bestM = f.month;
                bestD = f.day;
                bestName = f.name;
            }
        }
    }
    outY = bestY;
    outM = bestM;
    outD = bestD;
    outName = bestName;
    return bestDays;
}

}  // namespace

void CountdownPlugin::onTick(uint32_t, PluginHost& host) {
    SYSTEMTIME st{};
    GetLocalTime(&st);
    if (static_cast<int>(st.wDay) == lastDay_ && lastDay_ >= 0) return;
    lastDay_ = static_cast<int>(st.wDay);

    int y = 0, m = 0, d = 0;
    const wchar_t* name = nullptr;
    const int days = nearestFestival(y, m, d, name);
    if (name == nullptr) return;
    if (days == 0) {
        host.window()->pluginSay(std::wstring(L"今天是") + name + L"，节日快乐呀！",
                                 4200);
    } else {
        host.window()->pluginSay(std::wstring(L"距离") + name + L"还有 " +
                                     std::to_wstring(days) + L" 天啦～",
                                 3600);
    }
}

void CountdownPlugin::onFillModel(PanelModel& m) {
    int y = 0, mo = 0, d = 0;
    const wchar_t* name = nullptr;
    const int days = nearestFestival(y, mo, d, name);
    if (name == nullptr) return;
    if (days == 0) {
        m.countdownLine = std::wstring(L"今天是") + name + L"，节日快乐！";
    } else {
        wchar_t buf[64]{};
        std::swprintf(buf, 64, L"距离 %s（%d月%d日）还有 %d 天", name, mo, d,
                      days);
        m.countdownLine = buf;
    }
}

// ===========================================================================
// 4. 习惯打卡
// ===========================================================================
const wchar_t* HabitPlugin::habitName(int index) const {
    static const wchar_t* kNames[3] = {L"喝水达标", L"专注一轮", L"早睡打卡"};
    return (index >= 0 && index < 3) ? kNames[index] : L"";
}

void HabitPlugin::ensureLoaded() {
    if (loaded_ || dataDir_.empty()) return;
    loaded_ = true;
    loadFromDisk();
}

void HabitPlugin::loadFromDisk() {
    records_.clear();
    const std::wstring path = dataDir_ + L"\\habits.txt";
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return;
    std::string bytes;
    char buf[512];
    DWORD got = 0;
    while (ReadFile(h, buf, sizeof(buf), &got, nullptr) && got > 0) {
        bytes.append(buf, got);
    }
    CloseHandle(h);
    const std::wstring text = fromUtf8(bytes);
    size_t start = 0;
    while (start <= text.size()) {
        size_t pos = text.find(L'\n', start);
        std::wstring line = text.substr(
            start, pos == std::wstring::npos ? std::wstring::npos : pos - start);
        start = pos == std::wstring::npos ? text.size() + 1 : pos + 1;
        while (!line.empty() &&
               (line.back() == L'\r' || line.back() == L' ')) line.pop_back();
        if (line.size() < 10) continue;
        const std::wstring date = line.substr(0, 10);
        std::vector<bool> flags(3, false);
        if (line.find(L"water", 10) != std::wstring::npos) flags[0] = true;
        if (line.find(L"focus", 10) != std::wstring::npos) flags[1] = true;
        if (line.find(L"sleep", 10) != std::wstring::npos) flags[2] = true;
        records_[date] = flags;
    }
}

void HabitPlugin::save() {
    std::wstring out;
    static const wchar_t* kTags[3] = {L"water", L"focus", L"sleep"};
    for (const auto& kv : records_) {
        const std::vector<bool>& v = kv.second;
        bool any = false;
        for (bool b : v) any = any || b;
        if (!any) continue;
        out += kv.first;
        bool first = true;
        for (int i = 0; i < 3 && i < static_cast<int>(v.size()); ++i) {
            if (v[static_cast<size_t>(i)]) {
                out += first ? L" " : L",";
                first = false;
                out += kTags[i];
            }
        }
        out += L"\r\n";
    }
    const std::wstring path = dataDir_ + L"\\habits.txt";
    HANDLE h = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                           FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return;
    const std::string bytes = toUtf8(out);
    DWORD written = 0;
    WriteFile(h, bytes.c_str(), static_cast<DWORD>(bytes.size()), &written, nullptr);
    CloseHandle(h);
}

bool HabitPlugin::toggle(int index, PluginHost& host) {
    if (index < 0 || index >= 3 || dataDir_.empty()) return false;
    ensureLoaded();
    SYSTEMTIME st{};
    GetLocalTime(&st);
    const std::wstring key = dateKey(st.wYear, st.wMonth, st.wDay);

    std::vector<bool>& v = records_[key];
    if (v.size() < 3) v.resize(3, false);
    v[static_cast<size_t>(index)] = !v[static_cast<size_t>(index)];
    save();

    // 连续天数：今天有任一打卡记 1 天，再往前数连续有记录的天数
    int streak = 0;
    {
        auto it = records_.find(key);
        bool todayAny = false;
        if (it != records_.end()) {
            for (bool b : it->second) todayAny = todayAny || b;
        }
        if (todayAny) ++streak;
        int y = st.wYear, m = st.wMonth, d = st.wDay;
        for (int i = 0; i < 400; ++i) {
            shiftDate(y, m, d, -1);
            auto it2 = records_.find(dateKey(y, m, d));
            if (it2 == records_.end()) break;
            bool any = false;
            for (bool b : it2->second) any = any || b;
            if (!any) break;
            ++streak;
        }
    }

    host.window()->pluginCheer();
    if (v[static_cast<size_t>(index)]) {
        wchar_t buf[72]{};
        std::swprintf(buf, 72, L"已打卡「%s」！连续 %d 天啦，继续保持！",
                      habitName(index), streak);
        host.window()->pluginSay(buf, 3000);
    } else {
        host.window()->pluginSay(std::wstring(L"已取消「") + habitName(index) +
                                     L"」的打卡",
                                 2200);
    }
    return v[static_cast<size_t>(index)];
}

void HabitPlugin::onFillModel(PanelModel& m) {
    ensureLoaded();
    SYSTEMTIME st{};
    GetLocalTime(&st);
    const std::wstring key = dateKey(st.wYear, st.wMonth, st.wDay);
    auto it = records_.find(key);
    for (int i = 0; i < 3; ++i) {
        m.habitDone[i] = it != records_.end() &&
                         it->second.size() >= 3 &&
                         it->second[static_cast<size_t>(i)];
    }
    int streak = 0;
    {
        auto it2 = records_.find(key);
        bool todayAny = false;
        if (it2 != records_.end()) {
            for (bool b : it2->second) todayAny = todayAny || b;
        }
        if (todayAny) ++streak;
        int y = st.wYear, mo = st.wMonth, d = st.wDay;
        for (int i = 0; i < 400; ++i) {
            shiftDate(y, mo, d, -1);
            auto it3 = records_.find(dateKey(y, mo, d));
            if (it3 == records_.end()) break;
            bool any = false;
            for (bool b : it3->second) any = any || b;
            if (!any) break;
            ++streak;
        }
    }
    m.habitStreak = streak;
}

// ===========================================================================
// 5. 系统监控
// ===========================================================================
void SysMonPlugin::onTick(uint32_t dtMs, PluginHost&) {
    sampleAcc_ += dtMs;
    if (sampleAcc_ < 900) return;
    sampleAcc_ = 0;

    FILETIME idle{}, kernel{}, user{};
    if (GetSystemTimes(&idle, &kernel, &user)) {
        const auto toUll = [](const FILETIME& ft) {
            ULARGE_INTEGER u{};
            u.LowPart = ft.dwLowDateTime;
            u.HighPart = ft.dwHighDateTime;
            return u.QuadPart;
        };
        const ULONGLONG idleT = toUll(idle);
        const ULONGLONG totalT = toUll(kernel) + toUll(user);
        const ULONGLONG busyT = totalT > idleT ? totalT - idleT : 0;
        if (lastTotal_ != 0) {
            const ULONGLONG dBusy = busyT > lastBusy_ ? busyT - lastBusy_ : 0;
            const ULONGLONG dTotal = totalT > lastTotal_ ? totalT - lastTotal_ : 1;
            const int pct = static_cast<int>((dBusy * 100) / dTotal);
            cpuPercent_ = pct < 0 ? 0 : (pct > 100 ? 100 : pct);
        }
        lastBusy_ = busyT;
        lastTotal_ = totalT;
    }

    MEMORYSTATUSEX ms{};
    ms.dwLength = sizeof(ms);
    if (GlobalMemoryStatusEx(&ms)) memPercent_ = static_cast<int>(ms.dwMemoryLoad);
}

void SysMonPlugin::onFillModel(PanelModel& m) {
    m.cpuPercent = cpuPercent_;
    m.memPercent = memPercent_;
}

// ===========================================================================
// 内置插件注册（PluginHost::init 调用）
// ===========================================================================
void registerBuiltinPlugins(std::vector<std::unique_ptr<IPetPlugin>>& out) {
    out.push_back(std::make_unique<TypingEchoPlugin>());
    out.push_back(std::make_unique<ClipboardPlugin>());
    out.push_back(std::make_unique<CountdownPlugin>());
    out.push_back(std::make_unique<HabitPlugin>());
    out.push_back(std::make_unique<SysMonPlugin>());
}

}  // namespace pet
