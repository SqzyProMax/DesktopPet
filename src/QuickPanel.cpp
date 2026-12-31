#include "QuickPanel.h"

#include "BuiltinPlugins.h"
#include "DesktopPet.h"
#include "PetWords.h"
#include "UiScale.h"
#include "Win32LayeredWindow.h"

#include <shlobj.h>

#include <cmath>

#include <algorithm>
#include <cstring>
#include <cwchar>
#include <cstdio>
#include <initializer_list>
#include <string>

namespace pet {
namespace {

const wchar_t* kPanelClass = L"DesktopPetQuickPanel";
constexpr UINT_PTR kPanelTimerId = 1;
constexpr UINT_PTR kPanelPaintIntervalMs = 40;   // 动画帧 tick（Esc/外部点击每 3 tick 检测）
constexpr uint64_t kPanelRippleMs = 300;        // 点击涟漪时长
constexpr uint64_t kPanelOpenAnimMs = 180;      // 面板入场淡入 + 上滑时长

std::wstring exeDir() {
    wchar_t buf[MAX_PATH]{};
    const DWORD n = GetModuleFileNameW(nullptr, buf, MAX_PATH);
    std::wstring p(buf, n);
    const size_t slash = p.find_last_of(L"\\/");
    if (slash != std::wstring::npos) p.resize(slash + 1);
    return p;
}

std::wstring localDataDir() {
    wchar_t base[MAX_PATH]{};
    if (FAILED(SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, 0, base))) {
        return exeDir();
    }
    std::wstring dir = std::wstring(base) + L"\\DesktopPet";
    SHCreateDirectoryExW(nullptr, dir.c_str(), nullptr);
    return dir;
}


bool fileExists(const std::wstring& path) {
    const DWORD attr = GetFileAttributesW(path.c_str());
    return attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY);
}

std::string readFileBytes(const std::wstring& path) {
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return {};
    std::string out;
    char buf[4096];
    DWORD got = 0;
    while (ReadFile(h, buf, sizeof(buf), &got, nullptr) && got > 0) {
        out.append(buf, got);
    }
    CloseHandle(h);
    return out;
}

std::wstring readTextFile(const std::wstring& path) {
    std::string bytes = readFileBytes(path);
    if (bytes.size() >= 3 && static_cast<unsigned char>(bytes[0]) == 0xEF &&
        static_cast<unsigned char>(bytes[1]) == 0xBB &&
        static_cast<unsigned char>(bytes[2]) == 0xBF) {
        bytes.erase(0, 3);
    }
    if (bytes.empty()) return L"";
    int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, bytes.data(),
                                static_cast<int>(bytes.size()), nullptr, 0);
    UINT cp = CP_UTF8;
    DWORD flags = MB_ERR_INVALID_CHARS;
    if (n <= 0) {  // 不是 UTF-8 就按系统 ANSI 读，兼容记事本旧格式
        cp = CP_ACP;
        flags = 0;
        n = MultiByteToWideChar(cp, flags, bytes.data(),
                                static_cast<int>(bytes.size()), nullptr, 0);
    }
    if (n <= 0) return L"";
    std::wstring out(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(cp, flags, bytes.data(), static_cast<int>(bytes.size()),
                        out.data(), n);
    return out;
}

bool writeTextFile(const std::wstring& path, const std::wstring& text) {
    const int n = WideCharToMultiByte(CP_UTF8, 0, text.data(),
                                      static_cast<int>(text.size()), nullptr, 0,
                                      nullptr, nullptr);
    if (n < 0) return false;
    std::string bytes(static_cast<size_t>(n), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()),
                        bytes.data(), n, nullptr, nullptr);
    HANDLE h = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                           FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    const unsigned char bom[3] = {0xEF, 0xBB, 0xBF};
    DWORD written = 0;
    WriteFile(h, bom, 3, &written, nullptr);
    WriteFile(h, bytes.data(), static_cast<DWORD>(bytes.size()), &written, nullptr);
    CloseHandle(h);
    return true;
}

std::wstring trim(const std::wstring& s) {
    size_t a = 0, b = s.size();
    while (a < b && (s[a] == L' ' || s[a] == L'\t' || s[a] == L'\r' || s[a] == L'\n')) ++a;
    while (b > a && (s[b - 1] == L' ' || s[b - 1] == L'\t' || s[b - 1] == L'\r' || s[b - 1] == L'\n')) --b;
    return s.substr(a, b - a);
}

std::vector<std::wstring> splitLines(const std::wstring& text) {
    std::vector<std::wstring> lines;
    size_t start = 0;
    while (start <= text.size()) {
        size_t pos = text.find(L'\n', start);
        if (pos == std::wstring::npos) {
            if (start < text.size()) lines.push_back(text.substr(start));
            break;
        }
        lines.push_back(text.substr(start, pos - start));
        start = pos + 1;
    }
    return lines;
}

std::wstring greetingForHour(int hour) {
    if (hour >= 5 && hour < 9) return L"早安";
    if (hour >= 9 && hour < 12) return L"上午好";
    if (hour >= 12 && hour < 14) return L"中午好";
    if (hour >= 14 && hour < 18) return L"下午好";
    if (hour >= 18 && hour < 23) return L"晚上好";
    return L"夜深了";
}

bool containsAny(const std::wstring& s, std::initializer_list<const wchar_t*> keys) {
    for (const wchar_t* k : keys) {
        if (s.find(k) != std::wstring::npos) return true;
    }
    return false;
}

// 任务行尾的 |tag 动作标记
int actionFromTag(const std::wstring& tag) {
    if (tag == L"water") return kTaskActionWater;
    if (tag == L"focus") return kTaskActionFocus;
    if (tag == L"word") return kTaskActionWord;
    if (tag == L"wechat") return kTaskActionWeChat;
    if (tag == L"browse") return kTaskActionBrowse;
    if (tag == L"break") return kTaskActionBreak;
    if (tag == L"sleep") return kTaskActionSleep;
    if (tag == L"note" || tag == L"notepad") return kTaskActionNotepad;
    return kTaskActionNone;
}

const wchar_t* actionToTag(int action) {
    switch (action) {
        case kTaskActionWater: return L"water";
        case kTaskActionFocus: return L"focus";
        case kTaskActionWord: return L"word";
        case kTaskActionWeChat: return L"wechat";
        case kTaskActionBrowse: return L"browse";
        case kTaskActionBreak: return L"break";
        case kTaskActionSleep: return L"sleep";
        case kTaskActionNotepad: return L"note";
        default: return nullptr;
    }
}

// 没写 |tag 的旧任务：按关键词猜一个最可能的动作
int inferAction(const std::wstring& text) {
    if (containsAny(text, {L"喝水", L"杯水", L"喝够"})) return kTaskActionWater;
    if (containsAny(text, {L"睡", L"作息", L"上床"})) return kTaskActionSleep;
    if (containsAny(text, {L"专注", L"番茄"})) return kTaskActionFocus;
    if (containsAny(text, {L"单词", L"英语", L"背"})) return kTaskActionWord;
    if (containsAny(text, {L"微信", L"消息", L"回复", L"聊天"})) return kTaskActionWeChat;
    if (containsAny(text, {L"查资料", L"搜索", L"查一下", L"浏览", L"网页"})) {
        return kTaskActionBrowse;
    }
    if (containsAny(text, {L"休息", L"起身", L"活动", L"拉伸"})) return kTaskActionBreak;
    if (containsAny(text, {L"学习", L"工作", L"写代码", L"编程"})) return kTaskActionFocus;
    return kTaskActionNone;
}

std::wstring urlEncode(const std::wstring& s) {
    const int n = WideCharToMultiByte(CP_UTF8, 0, s.data(), static_cast<int>(s.size()),
                                      nullptr, 0, nullptr, nullptr);
    if (n <= 0) return L"";
    std::string bytes(static_cast<size_t>(n), '\0');
    WideCharToMultiByte(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), bytes.data(), n,
                        nullptr, nullptr);
    static const wchar_t* kHex = L"0123456789ABCDEF";
    std::wstring out;
    for (unsigned char c : bytes) {
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
            c == '-' || c == '_' || c == '.' || c == '~') {
            out.push_back(static_cast<wchar_t>(c));
        } else if (c == ' ') {
            out.push_back(L'+');
        } else {
            out.push_back(L'%');
            out.push_back(kHex[(c >> 4) & 0xF]);
            out.push_back(kHex[c & 0xF]);
        }
    }
    return out;
}

bool copyTextToClipboard(const std::wstring& s) {
    if (!OpenClipboard(nullptr)) return false;
    EmptyClipboard();
    const size_t bytes = (s.size() + 1) * sizeof(wchar_t);
    HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE, bytes);
    bool ok = false;
    if (h != nullptr) {
        void* p = GlobalLock(h);
        if (p != nullptr) {
            std::memcpy(p, s.c_str(), bytes);
            GlobalUnlock(h);
            if (SetClipboardData(CF_UNICODETEXT, h) != nullptr) ok = true;
            else GlobalFree(h);
        } else {
            GlobalFree(h);
        }
    }
    CloseClipboard();
    return ok;
}

std::wstring todayLine() {
    SYSTEMTIME st{};
    GetLocalTime(&st);
    static const wchar_t* kWeek[7] = {L"周日", L"周一", L"周二", L"周三",
                                      L"周四", L"周五", L"周六"};
    wchar_t buf[64]{};
    std::swprintf(buf, 64, L"%d月%d日 · %s", st.wMonth, st.wDay,
                  kWeek[st.wDayOfWeek % 7]);
    return buf;
}

// 读取注册表里的微信安装目录（可能为空）
std::wstring weChatInstallPathFromReg(HKEY root, const wchar_t* subKey,
                                      const wchar_t* valueName,
                                      const wchar_t* exeName) {
    HKEY key = nullptr;
    if (RegOpenKeyExW(root, subKey, 0, KEY_READ, &key) != ERROR_SUCCESS) return L"";
    wchar_t buf[MAX_PATH]{};
    DWORD type = 0, bytes = sizeof(buf);
    std::wstring result;
    if (RegQueryValueExW(key, valueName, nullptr, &type,
                         reinterpret_cast<BYTE*>(buf), &bytes) == ERROR_SUCCESS &&
        (type == REG_SZ || type == REG_EXPAND_SZ)) {
        std::wstring dir(buf);
        if (!dir.empty() && dir.back() != L'\\') dir += L'\\';
        const std::wstring exe = dir + exeName;
        if (fileExists(exe)) result = exe;
    }
    RegCloseKey(key);
    return result;
}

// 两个矩形的重叠面积
long long overlapArea(int ax, int ay, int aw, int ah, int bx, int by, int bw, int bh) {
    const int l = std::max(ax, bx);
    const int t = std::max(ay, by);
    const int r = std::min(ax + aw, bx + bw);
    const int b = std::min(ay + ah, by + bh);
    if (r <= l || b <= t) return 0;
    return static_cast<long long>(r - l) * (b - t);
}

// 给面板挑一个不压住桌宠窗口的位置：
// 先左右并排（面板在宠物侧面，竖向对齐宠物身体中心），实在放不下再上下摆；
// 若四个方向都放不下（屏幕比「面板 + 桌宠」还小），退而选重叠面积最小的方向。
void placePanelNearPet(int petX, int petY, int petW, int petH, int w, int h,
                       const RECT& wa, int margin, int& outX, int& outY) {
    const int minX = static_cast<int>(wa.left) + margin;
    const int maxX = std::max(minX, static_cast<int>(wa.right) - w - margin);
    const int minY = static_cast<int>(wa.top) + margin;
    const int maxY = std::max(minY, static_cast<int>(wa.bottom) - h - margin);
    const int gap = uiPx(16.0f);

    // 宠物本体（立绘）在窗口下部，面板竖向对齐它的身体中心
    const int bodyCenterY = petY + static_cast<int>(petH * 0.60f);
    const int alignY = bodyCenterY - h / 2;
    const int alignX = petX + (petW - w) / 2;

    struct Candidate { int x, y; };
    const Candidate cands[4] = {
        {petX - w - gap, alignY},          // 左
        {petX + petW + gap, alignY},       // 右
        {alignX, petY - h - gap},          // 上
        {alignX, petY + petH + gap},       // 下
    };

    int bestX = 0, bestY = 0;
    long long bestOverlap = -1;
    int bestOutside = 0;
    for (const Candidate& c : cands) {
        const int cx = std::clamp(c.x, minX, maxX);
        const int cy = std::clamp(c.y, minY, maxY);
        // 该方向原样完整落在工作区内、且不压到桌宠：直接采用
        if (c.x >= minX && c.x <= maxX && c.y >= minY && c.y <= maxY &&
            overlapArea(c.x, c.y, w, h, petX, petY, petW, petH) == 0) {
            outX = c.x;
            outY = c.y;
            return;
        }
        // 否则记为兜底候选：重叠越小越好；同样不重叠时优先靠前的方向（左 > 右 > 上 > 下）
        const long long ov = overlapArea(cx, cy, w, h, petX, petY, petW, petH);
        int outside = 0;
        if (c.x < minX) outside += minX - c.x;
        if (c.x > maxX) outside += c.x - maxX;
        if (c.y < minY) outside += minY - c.y;
        if (c.y > maxY) outside += c.y - maxY;
        if (bestOverlap < 0 || ov < bestOverlap ||
            (ov == bestOverlap && outside < bestOutside)) {
            bestOverlap = ov;
            bestOutside = outside;
            bestX = cx;
            bestY = cy;
        }
    }
    outX = bestX;
    outY = bestY;
}

}  // namespace

QuickPanel::QuickPanel() = default;

QuickPanel::~QuickPanel() {
    if (hwnd_) {
        DestroyWindow(hwnd_);
        hwnd_ = nullptr;
    }
    destroySurface();
}

bool QuickPanel::create(HINSTANCE hInst, Win32LayeredWindow* host) {
    hInst_ = hInst;
    host_ = host;
    dataDir_ = localDataDir();
    loadPanelPos();

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = &QuickPanel::wndProc;
    wc.hInstance = hInst_;
    wc.lpszClassName = kPanelClass;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    if (!RegisterClassExW(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
        return false;
    }

    // NOACTIVATE：点开面板不抢焦点，不会打断正在用的软件
    hwnd_ = CreateWindowExW(
        WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
        kPanelClass, L"DesktopPetQuickPanel", WS_POPUP, 0, 0,
        100, 100, nullptr, nullptr, hInst_, this);
    if (!hwnd_) return false;

    hdcScreen_ = GetDC(nullptr);
    if (!hdcScreen_) return false;

    loadAssets();
    loadTasks();
    loadKnown();
    pickWord();
    SetTimer(hwnd_, kPanelTimerId, kPanelPaintIntervalMs, nullptr);
    return true;
}

void QuickPanel::loadAssets() {
    const std::wstring path = exeDir() + L"assets\\pet.png";
    std::unique_ptr<Gdiplus::Bitmap> src(new Gdiplus::Bitmap(path.c_str()));
    if (!src || src->GetLastStatus() != Gdiplus::Ok) return;
    const int w = src->GetWidth();
    const int h = src->GetHeight();
    const int side = std::min(w, h * 4 / 5);
    // 取左上偏中的头部区域做头像
    const int cropX = std::max(0, (w - side) / 2);
    const int cropY = 0;
    Gdiplus::Bitmap* cropped =
        src->Clone(Gdiplus::Rect(cropX, cropY, side, side), PixelFormat32bppARGB);
    if (cropped && cropped->GetLastStatus() == Gdiplus::Ok) {
        avatar_.reset(cropped);
    } else {
        delete cropped;
        avatar_.reset(src->Clone(Gdiplus::Rect(0, 0, w, h), PixelFormat32bppARGB));
    }
}

// ---- 数据：今日任务 ----
// 文件格式：每行 [x] 任务内容 |动作标签（标签可省略，省略时按关键词推断）
void QuickPanel::loadTasks() {
    tasks_.clear();
    taskDone_.clear();
    taskAction_.clear();
    const std::wstring path = dataDir_ + L"\\tasks.txt";
    if (!fileExists(path)) {
        writeTextFile(path,
                      L"喝够 8 杯水 |water\r\n"
                      L"专注工作 2 小时 |focus\r\n"
                      L"背 10 个英文单词 |word\r\n"
                      L"回复微信消息 |wechat\r\n"
                      L"23:00 前上床休息 |sleep\r\n");
    }
    for (const std::wstring& raw : splitLines(readTextFile(path))) {
        std::wstring line = trim(raw);
        if (line.empty()) continue;
        bool done = false;
        if (line.size() >= 4 && line[0] == L'[' &&
            (line[1] == L'x' || line[1] == L'X') && line[2] == L']') {
            done = true;
            line = trim(line.substr(3));
        }
        if (line.empty()) continue;

        int action = kTaskActionNone;
        const size_t bar = line.find_last_of(L'|');
        if (bar != std::wstring::npos) {
            const std::wstring tag = trim(line.substr(bar + 1));
            action = actionFromTag(tag);
            if (action != kTaskActionNone) line = trim(line.substr(0, bar));
        }
        if (action == kTaskActionNone) action = inferAction(line);
        if (line.empty()) continue;

        tasks_.push_back(line);
        taskDone_.push_back(done);
        taskAction_.push_back(action);
    }
}

void QuickPanel::saveTasks() {
    std::wstring out;
    for (size_t i = 0; i < tasks_.size(); ++i) {
        const bool done = i < taskDone_.size() && taskDone_[i];
        const int action = i < taskAction_.size() ? taskAction_[i] : kTaskActionNone;
        out += done ? L"[x] " : L"";
        out += tasks_[i];
        if (const wchar_t* tag = actionToTag(action)) {
            out += L" |";
            out += tag;
        }
        out += L"\r\n";
    }
    writeTextFile(dataDir_ + L"\\tasks.txt", out);
}

// ---- 数据：记住的单词 ----
void QuickPanel::loadKnown() {
    known_.clear();
    const std::wstring path = dataDir_ + L"\\words_known.txt";
    if (!fileExists(path)) return;
    for (const std::wstring& raw : splitLines(readTextFile(path))) {
        const std::wstring line = trim(raw);
        if (!line.empty()) known_.push_back(line);
    }
}

void QuickPanel::saveKnown() {
    std::wstring out;
    for (const auto& w : known_) {
        out += w;
        out += L"\r\n";
    }
    writeTextFile(dataDir_ + L"\\words_known.txt", out);
}

void QuickPanel::pickWord() {
    std::size_t count = 0;
    const WordEntry* words = wordList(count);
    if (count == 0) {
        wordIndex_ = 0;
        return;
    }
    std::vector<size_t> candidates;
    for (size_t i = 0; i < count; ++i) {
        const bool known = std::find(known_.begin(), known_.end(),
                                     std::wstring(words[i].word)) != known_.end();
        if (!known) candidates.push_back(i);
    }
    if (candidates.empty()) {  // 全部记住过：随机复习
        candidates.resize(count);
        for (size_t i = 0; i < count; ++i) candidates[i] = i;
    }
    const uint32_t rnd = static_cast<uint32_t>(GetTickCount64()) ^
                         static_cast<uint32_t>(wordIndex_ * 2654435761u);
    wordIndex_ = candidates[rnd % candidates.size()];
}

void QuickPanel::buildModel(PanelModel& m) const {
    m = PanelModel{};
    m.view = view_;
    m.hoverId = hoverId_;
    m.pressId = pressId_;
    m.avatar = avatar_.get();
    SYSTEMTIME st{};
    GetLocalTime(&st);
    m.greeting = greetingForHour(st.wHour);
    m.dateLine = todayLine();
    {
        wchar_t buf[16]{};
        std::swprintf(buf, 16, L"%02d:%02d", st.wHour, st.wMinute);
        m.clock = buf;
    }
    for (size_t i = 0; i < tasks_.size(); ++i) {
        PanelTask t;
        t.text = tasks_[i];
        t.done = i < taskDone_.size() && taskDone_[i];
        t.action = i < taskAction_.size() ? taskAction_[i] : inferAction(tasks_[i]);
        m.tasks.push_back(t);
    }
    m.waterOn = host_->waterReminderOn_;
    m.sitOn = host_->sitReminderOn_;
    m.focusOn = host_->focusEndMs_ != 0;
    const uint64_t now = GetTickCount64();
    m.focusRemainSec = m.focusOn && host_->focusEndMs_ > now
                           ? static_cast<int>((host_->focusEndMs_ - now) / 1000)
                           : 0;
    m.focusTotalSec = 25 * 60;
    m.quickRemainSec = host_->quickReminderMs_ > now
                           ? static_cast<int>((host_->quickReminderMs_ - now) / 1000)
                           : 0;

    std::size_t count = 0;
    const WordEntry* words = wordList(count);
    if (count > 0 && wordIndex_ < count) {
        m.word = words[wordIndex_].word;
        m.phonetic = words[wordIndex_].phonetic;
        m.meaning = words[wordIndex_].meaning;
        m.example = words[wordIndex_].example;
        m.wordKnownNow =
            std::find(known_.begin(), known_.end(), m.word) != known_.end();
    }
    m.wordTotal = static_cast<int>(count);
    m.knownCount = std::min<int>(static_cast<int>(known_.size()), m.wordTotal);

    // 系统状态：内存占用 + C 盘空间
    MEMORYSTATUSEX ms{};
    ms.dwLength = sizeof(ms);
    if (GlobalMemoryStatusEx(&ms)) {
        m.memPercent = static_cast<int>(ms.dwMemoryLoad);
    }
    ULARGE_INTEGER freeBytes{}, totalBytes{}, totalFree{};
    if (GetDiskFreeSpaceExW(L"C:\\", &freeBytes, &totalBytes, &totalFree)) {
        m.diskFreeGB = static_cast<int>(freeBytes.QuadPart >> 30);
        m.diskTotalGB = static_cast<int>(totalBytes.QuadPart >> 30);
    }

    // 插件注入：倒计时 / 打卡 / 监控 / 聊天记录 / 插件列表
    if (host_->plugins() != nullptr) {
        host_->plugins()->fillPanelModel(m);
        // 设置页的插件列表（启用与否都展示，禁用的排后面）
        PluginHost& ph = *host_->plugins();
        for (size_t i = 0; i < ph.count(); ++i) {
            IPetPlugin* p = ph.at(i);
            if (p == nullptr || !p->enabled()) continue;
            PanelModel::PluginRow row;
            row.icon = p->icon();
            row.name = p->name();
            row.desc = p->desc();
            row.enabled = true;
            row.builtin = p->isBuiltin();
            m.plugins.push_back(row);
        }
        for (size_t i = 0; i < ph.count(); ++i) {
            IPetPlugin* p = ph.at(i);
            if (p == nullptr || p->enabled()) continue;
            PanelModel::PluginRow row;
            row.icon = p->icon();
            row.name = p->name();
            row.desc = p->desc();
            row.enabled = false;
            row.builtin = p->isBuiltin();
            m.plugins.push_back(row);
        }
    }
}

void QuickPanel::ensureSurface(int w, int h) {
    if (w <= 0 || h <= 0) return;
    if (w == surfW_ && h == surfH_ && surface_ && graphics_) return;
    destroySurface();

    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = w;
    bmi.bmiHeader.biHeight = -h;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;
    hbm_ = CreateDIBSection(hdcScreen_, &bmi, DIB_RGB_COLORS, &bits_, nullptr, 0);
    if (!hbm_) return;
    hdcMem_ = CreateCompatibleDC(hdcScreen_);
    if (!hdcMem_) return;
    oldBmp_ = static_cast<HBITMAP>(SelectObject(hdcMem_, hbm_));
    surface_.reset(new Gdiplus::Bitmap(w, h, w * 4, PixelFormat32bppPARGB,
                                       static_cast<BYTE*>(bits_)));
    graphics_.reset(Gdiplus::Graphics::FromImage(surface_.get()));
    surfW_ = w;
    surfH_ = h;
}

void QuickPanel::destroySurface() {
    graphics_.reset();
    surface_.reset();
    if (hdcMem_ && oldBmp_) {
        SelectObject(hdcMem_, oldBmp_);
        oldBmp_ = nullptr;
    }
    if (hbm_) {
        DeleteObject(hbm_);
        hbm_ = nullptr;
    }
    if (hdcMem_) {
        DeleteDC(hdcMem_);
        hdcMem_ = nullptr;
    }
    bits_ = nullptr;
    surfW_ = surfH_ = 0;
}

void QuickPanel::paint() {
    if (!hwnd_ || !hdcScreen_) return;

    PanelModel model;
    buildModel(model);
    const uint64_t now = GetTickCount64();
    if (rippleActive_) {
        const float t = static_cast<float>(now - rippleStartMs_) /
                        static_cast<float>(kPanelRippleMs);
        model.rippleT = std::min(t, 0.98f);
    }

    // 第一遍渲染到临时画布，只为量出本次页面尺寸
    int w = 0, h = 0;
    {
        Gdiplus::Bitmap probe(4, 4, PixelFormat32bppARGB);
        Gdiplus::Graphics pg(&probe);
        std::vector<PanelHit> dummy;
        renderQuickPanel(pg, w, h, model, dummy);
    }
    if (w <= 0 || h <= 0) return;

    RECT wa{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
    const int margin = uiPx(8.0f);

    // 同一位置切换页面高度时保持底边不动，看起来更稳
    if (visible_ && height_ > 0 && height_ != h) {
        targetPosY_ += height_ - h;
    }
    width_ = w;
    height_ = h;
    posX_ = std::clamp(posX_, static_cast<int>(wa.left) + margin,
                       std::max(static_cast<int>(wa.left) + margin,
                                static_cast<int>(wa.right) - width_ - margin));
    targetPosY_ = std::clamp(targetPosY_, static_cast<int>(wa.top) + margin,
                             std::max(static_cast<int>(wa.top) + margin,
                                      static_cast<int>(wa.bottom) - height_ - margin));

    // 入场动画：整体淡入 + 自下向上滑入 9px（克制、不浮夸）
    int alpha = 255;
    int drawY = targetPosY_;
    if (openAnimating_) {
        float t = static_cast<float>(now - openAnimStartMs_) /
                  static_cast<float>(kPanelOpenAnimMs);
        if (t < 0.0f) t = 0.0f;
        if (t > 1.0f) t = 1.0f;
        const float e = 1.0f - std::pow(1.0f - t, 3.0f);
        alpha = static_cast<int>(std::lround(70.0f + 185.0f * e));
        drawY = targetPosY_ + static_cast<int>(std::lround((1.0f - e) * uiPx(9.0f)));
    }
    posY_ = drawY;

    ensureSurface(w, h);
    if (!graphics_) return;
    graphics_->Clear(Gdiplus::Color(0, 0, 0, 0));
    renderQuickPanel(*graphics_, w, h, model, hits_);

    BLENDFUNCTION blend{};
    blend.BlendOp = AC_SRC_OVER;
    blend.SourceConstantAlpha = static_cast<BYTE>(std::clamp(alpha, 0, 255));
    blend.AlphaFormat = AC_SRC_ALPHA;
    POINT dst{posX_, posY_};
    SIZE size{w, h};
    POINT src{0, 0};
    UpdateLayeredWindow(hwnd_, hdcScreen_, &dst, &size, hdcMem_, &src, 0, &blend,
                        ULW_ALPHA);
}

void QuickPanel::loadPanelPos() {
    manualPos_ = false;
    const std::wstring text = trim(readTextFile(dataDir_ + L"\\panel_pos.txt"));
    if (text.empty()) return;
    const size_t comma = text.find(L',');
    if (comma == std::wstring::npos) return;
    try {
        const int x = std::stoi(text.substr(0, comma));
        const int y = std::stoi(text.substr(comma + 1));
        manualX_ = x;
        manualY_ = y;
        manualPos_ = true;
    } catch (...) {
        manualPos_ = false;
    }
}

void QuickPanel::savePanelPos() {
    if (dataDir_.empty()) return;
    writeTextFile(dataDir_ + L"\\panel_pos.txt",
                  std::to_wstring(manualX_) + L"," + std::to_wstring(manualY_));
}

void QuickPanel::showNear(int petX, int petY) {
    if (!hwnd_) return;

    loadTasks();
    loadKnown();
    view_ = PanelView::Overview;
    hoverId_ = kPanelNone;
    pressId_ = kPanelNone;
    rippleActive_ = false;
    draggingPanel_ = false;
    dragMoved_ = false;

    // 先量尺寸（物理像素）
    PanelModel model;
    buildModel(model);
    int w = 0, h = 0;
    {
        Gdiplus::Bitmap probe(4, 4, PixelFormat32bppARGB);
        Gdiplus::Graphics pg(&probe);
        std::vector<PanelHit> dummy;
        renderQuickPanel(pg, w, h, model, dummy);
    }

    RECT wa{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
    const int margin = uiPx(10.0f);
    const int minX = static_cast<int>(wa.left) + margin;
    const int maxX = std::max(minX, static_cast<int>(wa.right) - w - margin);
    const int minY = static_cast<int>(wa.top) + margin;
    const int maxY = std::max(minY, static_cast<int>(wa.bottom) - h - margin);
    const int petW = uiPx(static_cast<float>(DesktopPet::kWidth));
    const int petH = uiPx(static_cast<float>(DesktopPet::kHeight));

    int x = 0, y = 0;
    bool placedAtManual = false;
    // 1) 用户手动拖过位置：只要还在工作区内、并且没压到桌宠，就留在原地
    if (manualPos_) {
        const int mx = std::clamp(manualX_, minX, maxX);
        const int my = std::clamp(manualY_, minY, maxY);
        if (overlapArea(mx, my, w, h, petX, petY, petW, petH) == 0) {
            x = mx;
            y = my;
            placedAtManual = true;
        }
    }
    // 2) 否则自动找一个不挡住桌宠的位置（左右并排优先，其次上下）
    if (!placedAtManual) {
        placePanelNearPet(petX, petY, petW, petH, w, h, wa, margin, x, y);
    }

    posX_ = x;
    targetPosY_ = y;
    posY_ = y + uiPx(9.0f);  // 入场从略低 9px 处滑上来
    width_ = w;
    height_ = h;

    visible_ = true;
    shownAtMs_ = GetTickCount64();
    lastCountdownPaintMs_ = shownAtMs_;
    openAnimStartMs_ = shownAtMs_;
    openAnimating_ = true;
    tickCount_ = 0;
    paint();
    // NOACTIVATE 窗口：不抢键盘焦点，只是显示在最上层
    ShowWindow(hwnd_, SW_SHOWNOACTIVATE);
}

void QuickPanel::hide() {
    if (!visible_) return;
    visible_ = false;
    hoverId_ = kPanelNone;
    pressId_ = kPanelNone;
    rippleActive_ = false;
    openAnimating_ = false;
    trackingMouse_ = false;
    draggingPanel_ = false;
    dragMoved_ = false;
    if (hwnd_) ShowWindow(hwnd_, SW_HIDE);
}

void QuickPanel::refresh() {
    loadTasks();
    loadKnown();
    if (visible_) paint();
}

void QuickPanel::petSay(const std::wstring& text, uint32_t durationMs) {
    if (!host_) return;
    host_->pet_.say(text, durationMs);
    host_->render();
}

void QuickPanel::petCheer() {
    if (!host_) return;
    host_->pet_.playCheer();
    host_->render();
}

void QuickPanel::launchWeChat() {
    std::wstring exe;
    const wchar_t* fixed[] = {
        L"C:\\Program Files\\Tencent\\Weixin\\Weixin.exe",
        L"C:\\Program Files (x86)\\Tencent\\Weixin\\Weixin.exe",
        L"C:\\Program Files\\Tencent\\WeChat\\WeChat.exe",
        L"C:\\Program Files (x86)\\Tencent\\WeChat\\WeChat.exe"
    };
    for (const wchar_t* p : fixed) {
        if (fileExists(p)) {
            exe = p;
            break;
        }
    }
    if (exe.empty()) {
        exe = weChatInstallPathFromReg(HKEY_CURRENT_USER, L"Software\\Tencent\\WeChat",
                                       L"InstallPath", L"WeChat.exe");
    }
    if (exe.empty()) {
        exe = weChatInstallPathFromReg(HKEY_LOCAL_MACHINE,
                                       L"SOFTWARE\\WOW6432Node\\Tencent\\WeChat",
                                       L"InstallPath", L"WeChat.exe");
    }
    if (exe.empty()) {
        exe = weChatInstallPathFromReg(HKEY_CURRENT_USER, L"Software\\Tencent\\Weixin",
                                       L"InstallPath", L"Weixin.exe");
    }
    if (exe.empty()) {
        exe = weChatInstallPathFromReg(HKEY_LOCAL_MACHINE,
                                       L"SOFTWARE\\WOW6432Node\\Tencent\\Weixin",
                                       L"InstallPath", L"Weixin.exe");
    }

    bool ok = false;
    if (!exe.empty()) {
        const HINSTANCE r = ShellExecuteW(nullptr, L"open", exe.c_str(), nullptr,
                                          nullptr, SW_SHOWNORMAL);
        ok = reinterpret_cast<INT_PTR>(r) > 32;
    }
    if (ok) {
        petSay(L"微信已启动", 2200);  // 面板常驻，不随启动程序收起
    } else {
        petSay(L"没找到微信，请确认一下安装位置", 2800);
    }
}

void QuickPanel::openTasksInNotepad() {
    const std::wstring path = dataDir_ + L"\\tasks.txt";
    if (!fileExists(path)) loadTasks();
    const std::wstring cmd = L"\"" + path + L"\"";
    ShellExecuteW(nullptr, L"open", L"notepad.exe", cmd.c_str(), nullptr,
                  SW_SHOWNORMAL);
    petSay(L"已打开任务清单，保存后会自动同步", 2800);
}

bool QuickPanel::shellOpen(const std::wstring& target, const std::wstring& args) {
    const HINSTANCE r = ShellExecuteW(nullptr, L"open", target.c_str(),
                                      args.empty() ? nullptr : args.c_str(), nullptr,
                                      SW_SHOWNORMAL);
    return reinterpret_cast<INT_PTR>(r) > 32;
}

void QuickPanel::launchSimple(const std::wstring& target, const std::wstring& args,
                              const wchar_t* okMsg) {
    if (shellOpen(target, args)) {
        petSay(okMsg, 2200);
    } else {
        petSay(L"启动失败，系统里可能没有这个程序", 2600);
    }
}

void QuickPanel::openUrl(const std::wstring& url) {
    if (shellOpen(url)) {
        petSay(L"已在浏览器中打开", 2200);
    } else {
        petSay(L"没能打开浏览器，检查一下默认浏览器设置吧", 2800);
    }
}

void QuickPanel::launchBrowserSearch(const std::wstring& query) {
    openUrl(L"https://www.bing.com/search?q=" + urlEncode(query));
}

void QuickPanel::copyWordToClipboard() {
    std::size_t count = 0;
    const WordEntry* words = wordList(count);
    if (count == 0 || wordIndex_ >= count) return;
    const std::wstring w = words[wordIndex_].word;
    if (copyTextToClipboard(w)) {
        petSay(L"已复制 " + w + L" 到剪贴板", 2400);
    } else {
        petSay(L"复制失败，剪贴板可能被占用了", 2400);
    }
}

void QuickPanel::executeTaskAction(int action, const std::wstring& text) {
    if (!host_) return;
    switch (action) {
        case kTaskActionWater:
            petCheer();
            petSay(L"该喝水啦，起身喝两口温水吧", 3200);
            break;
        case kTaskActionBreak:
            host_->setQuickReminder(5);
            petSay(L"好，5 分钟后提醒你起身活动一下", 2800);
            break;
        case kTaskActionSleep:
            host_->setQuickReminder(30);
            petSay(L"好，30 分钟后提醒你准备休息", 2800);
            break;
        case kTaskActionFocus:
            view_ = PanelView::Focus;
            hoverId_ = kPanelNone;
            if (host_->focusEndMs_ == 0) {
                host_->handleTrayCommand(Win32LayeredWindow::kMenuFocus);
            }
            break;
        case kTaskActionWord:
            loadKnown();
            pickWord();
            view_ = PanelView::Word;
            hoverId_ = kPanelNone;
            break;
        case kTaskActionWeChat:
            launchWeChat();
            break;
        case kTaskActionBrowse:
            launchBrowserSearch(text);
            break;
        case kTaskActionNotepad:
            openTasksInNotepad();
            break;
        default:
            petSay(L"这条任务没有绑定动作，完成后打个勾就行", 2600);
            break;
    }
}

void QuickPanel::showSettings() {
    if (!hwnd_ || !host_) return;
    if (!visible_) {
        showNear(host_->petWindowX(), host_->petWindowY());
    }
    view_ = PanelView::Settings;
    hoverId_ = kPanelNone;
    paint();
}

void QuickPanel::showNearRestore() {
    if (!hwnd_) return;
    visible_ = true;
    ShowWindow(hwnd_, SW_SHOWNOACTIVATE);
    paint();
}

void QuickPanel::sendChatPhrase(int index) {
    PluginHost* ph = host_->plugins();
    if (ph == nullptr) return;
    IPetPlugin* base = ph->find(L"ai_chat");
    if (base == nullptr) return;
    auto* ai = static_cast<AiChatPlugin*>(base);

    std::wstring prompt;
    switch (index) {
        case 0: {
            loadTasks();
            std::wstring list;
            for (size_t i = 0; i < tasks_.size() && i < 8; ++i) {
                list += L"- ";
                list += tasks_[i];
                list += (i < taskDone_.size() && taskDone_[i]) ? L"（已完成）" : L"";
                list += L"\n";
            }
            if (list.empty()) list = L"（今天还没有安排任务）";
            prompt = L"这是我今天的待办清单：\n" + list +
                     L"\n请用两句话帮我安排优先级，提醒我最该先做的一件事。";
            break;
        }
        case 1:
            prompt = L"请用一句不超过 30 字的话鼓励一下正在工作的我";
            break;
        case 2:
            prompt = L"请教我一个今天用得上的实用英语单词，"
                     L"格式：单词 [音标] 中文意思，50 字以内";
            break;
        case 3:
            // 本地动作：立即喝水提醒（不走 AI）
            host_->pluginCheer();
            host_->pluginSay(L"该喝水啦，起身喝两口温水吧", 3200);
            return;
        default:
            return;
    }
    ai->send(prompt, *ph);
    view_ = PanelView::Chat;
    hoverId_ = kPanelNone;
    paint();
}

// ---------------------------------------------------------------------------
// 输入小窗：AI 配置（3 字段）与聊天自由输入（单输入框）
// ---------------------------------------------------------------------------
namespace {

const wchar_t* kInputBoxClass = L"DesktopPetInputBox";
constexpr int kIdcField1 = 101;
constexpr int kIdcField2 = 102;
constexpr int kIdcField3 = 103;
constexpr int kIdcOk = 1101;
constexpr int kIdcCancel = 1102;
bool gInputBoxClassRegistered = false;
HFONT gInputBoxFont = nullptr;

HFONT inputBoxFont() {
    if (gInputBoxFont == nullptr) {
        gInputBoxFont = CreateFontW(-15, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                    DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                                    CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                                    DEFAULT_PITCH | FF_DONTCARE, L"Microsoft YaHei UI");
    }
    return gInputBoxFont;
}

std::wstring inputIniValue(const std::wstring& text, const wchar_t* field) {
    const std::wstring prefix = std::wstring(field) + L"=";
    size_t pos = text.find(prefix);
    while (pos != std::wstring::npos) {
        if (pos == 0 || text[pos - 1] == L'\n' || text[pos - 1] == L'\r') {
            size_t end = text.find(L'\n', pos);
            if (end == std::wstring::npos) end = text.size();
            std::wstring val = text.substr(pos + prefix.size(), end - pos - prefix.size());
            while (!val.empty() &&
                   (val.back() == L'\r' || val.back() == L' ')) val.pop_back();
            size_t a = 0;
            while (a < val.size() && val[a] == L' ') ++a;
            return val.substr(a);
        }
        pos = text.find(prefix, pos + prefix.size());
    }
    return L"";
}

HWND makeEdit(HWND parent, int id, const std::wstring& initial, int x, int y, int w,
              bool multiline = false) {
    const DWORD style = WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_BORDER |
                        ES_AUTOHSCROLL | (multiline ? ES_MULTILINE : 0);
    HWND edit = CreateWindowW(L"EDIT", initial.c_str(), style, x, y, w,
                              multiline ? 84 : 30, parent,
                              reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
                              nullptr, nullptr);
    SendMessageW(edit, WM_SETFONT, reinterpret_cast<WPARAM>(inputBoxFont()), TRUE);
    SendMessageW(edit, EM_SETLIMITTEXT, 4000, 0);
    return edit;
}

HWND makeLabel(HWND parent, const std::wstring& text, int x, int y, int w) {
    HWND label = CreateWindowW(L"STATIC", text.c_str(),
                               WS_CHILD | WS_VISIBLE | SS_LEFT, x, y, w, 22, parent,
                               nullptr, nullptr, nullptr);
    SendMessageW(label, WM_SETFONT, reinterpret_cast<WPARAM>(inputBoxFont()), TRUE);
    return label;
}

HWND makeButton(HWND parent, const std::wstring& text, int id, int x, int y, int w,
                bool def = false) {
    HWND btn = CreateWindowW(
        L"BUTTON", text.c_str(),
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | (def ? BS_DEFPUSHBUTTON : BS_PUSHBUTTON),
        x, y, w, 34, parent, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), nullptr,
        nullptr);
    SendMessageW(btn, WM_SETFONT, reinterpret_cast<WPARAM>(inputBoxFont()), TRUE);
    return btn;
}

}  // namespace

void QuickPanel::openInputDialog(bool aiMode) {
    closeInputDialog();
    if (!host_) return;

    const float sc = uiScale();
    const int w = static_cast<int>(440.0f * sc);
    const int h = static_cast<int>((aiMode ? 286.0f : 232.0f) * sc);
    const int x = (GetSystemMetrics(SM_CXSCREEN) - w) / 2;
    const int y = (GetSystemMetrics(SM_CYSCREEN) - h) / 2;

    if (!gInputBoxClassRegistered) {
        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(wc);
        wc.lpfnWndProc = &QuickPanel::inputBoxProc;
        wc.hInstance = hInst_;
        wc.lpszClassName = kInputBoxClass;
        wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
        wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
        if (!RegisterClassExW(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
            return;
        }
        gInputBoxClassRegistered = true;
    }

    dlgAiMode_ = aiMode;
    const wchar_t* title = aiMode ? L"AI 聊天配置" : L"和桌宠说点什么";
    dlgHwnd_ = CreateWindowExW(
        WS_EX_TOOLWINDOW | WS_EX_TOPMOST, kInputBoxClass, title,
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU, x, y, w, h, nullptr, nullptr, hInst_,
        this);
    if (dlgHwnd_ == nullptr) return;

    const int pad = static_cast<int>(20.0f * sc);
    const int rowH = static_cast<int>(44.0f * sc);
    const int fieldW = w - pad * 2;
    int cy = pad;

    if (aiMode) {
        // 读取当前配置填入
        std::wstring url = L"https://open.bigmodel.cn/api/paas/v4/chat/completions";
        std::wstring key, model = L"glm-4-flash";
        {
            const std::wstring text = readTextFile(dataDir_ + L"\\ai_config.txt");
            const std::wstring u = inputIniValue(text, L"url");
            const std::wstring k = inputIniValue(text, L"key");
            const std::wstring m = inputIniValue(text, L"model");
            if (!u.empty()) url = u;
            if (!k.empty()) key = k;
            if (!m.empty()) model = m;
        }

        makeLabel(dlgHwnd_, L"API 地址（OpenAI 兼容，智谱 GLM / DeepSeek 均可）", pad, cy,
                  fieldW);
        cy += static_cast<int>(24.0f * sc);
        makeEdit(dlgHwnd_, kIdcField1, url, pad, cy, fieldW);
        cy += rowH + static_cast<int>(6.0f * sc);
        makeLabel(dlgHwnd_, L"API Key（保存在本机，不会上传）", pad, cy, fieldW);
        cy += static_cast<int>(24.0f * sc);
        makeEdit(dlgHwnd_, kIdcField2, key, pad, cy, fieldW);
        cy += rowH + static_cast<int>(6.0f * sc);
        makeLabel(dlgHwnd_, L"模型名（如 glm-4-flash / deepseek-chat）", pad, cy, fieldW);
        cy += static_cast<int>(24.0f * sc);
        makeEdit(dlgHwnd_, kIdcField3, model, pad, cy, fieldW);
        cy += rowH + static_cast<int>(10.0f * sc);
    } else {
        makeLabel(dlgHwnd_, L"想聊什么都行，桌宠会用气泡回复你：", pad, cy, fieldW);
        cy += static_cast<int>(24.0f * sc);
        makeEdit(dlgHwnd_, kIdcField1, L"", pad, cy, fieldW, true);
        cy += static_cast<int>(96.0f * sc) + static_cast<int>(10.0f * sc);
    }

    const int btnW = static_cast<int>(104.0f * sc);
    makeButton(dlgHwnd_, aiMode ? L"保存" : L"发送", kIdcOk, w - pad - btnW * 2 -
                                                     static_cast<int>(8.0f * sc),
               cy, btnW, true);
    makeButton(dlgHwnd_, L"取消", kIdcCancel,
               w - pad - btnW, cy, btnW);

    ShowWindow(dlgHwnd_, SW_SHOW);
    SetForegroundWindow(dlgHwnd_);
    SetFocus(GetDlgItem(dlgHwnd_, kIdcField1));
}

void QuickPanel::closeInputDialog() {
    if (dlgHwnd_ != nullptr) {
        DestroyWindow(dlgHwnd_);
        dlgHwnd_ = nullptr;
    }
}

LRESULT CALLBACK QuickPanel::inputBoxProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    QuickPanel* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
        self = static_cast<QuickPanel*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    } else {
        self = reinterpret_cast<QuickPanel*>(
            GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    if (self == nullptr) return DefWindowProcW(hwnd, msg, wp, lp);

    switch (msg) {
        case WM_COMMAND: {
            const int cid = LOWORD(wp);
            if (cid == kIdcOk) {
                const auto getText = [&](int idc) -> std::wstring {
                    const int len = GetWindowTextLengthW(GetDlgItem(hwnd, idc));
                    std::wstring s(static_cast<size_t>(std::max(len, 0)) + 1, L'\0');
                    const int n = GetWindowTextW(GetDlgItem(hwnd, idc), s.data(),
                                                 static_cast<int>(s.size()));
                    s.resize(static_cast<size_t>(std::max(n, 0)));
                    return s;
                };
                if (self->dlgAiMode_) {
                    const std::wstring url = trim(getText(kIdcField1));
                    const std::wstring key = trim(getText(kIdcField2));
                    const std::wstring model = trim(getText(kIdcField3));
                    if (key.empty()) {
                        MessageBoxW(hwnd, L"API Key 不能为空哦", L"AI 聊天配置",
                                    MB_OK | MB_ICONINFORMATION);
                        return 0;
                    }
                    writeTextFile(self->dataDir_ + L"\\ai_config.txt",
                                  L"url=" + url + L"\r\nkey=" + key + L"\r\nmodel=" +
                                      (model.empty() ? L"glm-4-flash" : model) +
                                      L"\r\n");
                    self->closeInputDialog();
                    self->petSay(L"AI 配置好啦，来和我聊天吧～", 3000);
                    self->paint();
                } else {
                    const std::wstring text = trim(getText(kIdcField1));
                    self->closeInputDialog();
                    if (!text.empty()) {
                        PluginHost* ph = self->host_->plugins();
                        IPetPlugin* base = ph != nullptr ? ph->find(L"ai_chat") : nullptr;
                        if (base != nullptr) {
                            auto* ai = static_cast<AiChatPlugin*>(base);
                            ai->send(text, *ph);
                            self->view_ = PanelView::Chat;
                            self->hoverId_ = kPanelNone;
                            self->paint();
                        }
                    }
                }
                return 0;
            }
            if (cid == kIdcCancel || cid == IDCANCEL) {
                self->closeInputDialog();
                return 0;
            }
            break;
        }
        case WM_CLOSE:
            self->closeInputDialog();
            return 0;
        case WM_DESTROY:
            if (self->dlgHwnd_ == hwnd) self->dlgHwnd_ = nullptr;
            return 0;
        default:
            break;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

void QuickPanel::launchTool(int index, bool& stayOpen) {
    stayOpen = false;
    switch (index) {
        case 0: launchWeChat(); return;
        case 1: openUrl(L"https://www.bing.com"); return;
        case 2: launchSimple(L"notepad.exe", L"", L"已打开记事本"); return;
        case 3: launchSimple(L"calc.exe", L"", L"已打开计算器"); return;
        case 4: launchSimple(L"explorer.exe", L"", L"已打开文件资源管理器"); return;
        case 5: launchSimple(L"cmd.exe", L"", L"已打开命令提示符"); return;
        case 6: launchSimple(L"ms-settings:", L"", L"已打开 Windows 设置"); return;
        case 7: launchSimple(L"taskmgr.exe", L"", L"已打开任务管理器"); return;
        case 8: launchSimple(L"mspaint.exe", L"", L"已打开画图"); return;
        case 9:
            launchSimple(L"explorer.exe", L"shell:RecycleBinFolder", L"已打开回收站");
            return;
        case 10:
            view_ = PanelView::Focus;
            hoverId_ = kPanelNone;
            stayOpen = true;
            return;
        case 11:
            loadKnown();
            pickWord();
            view_ = PanelView::Word;
            hoverId_ = kPanelNone;
            stayOpen = true;
            return;
        case 12:  // 快捷截图
            host_->takeScreenshot();
            return;
        default:
            return;
    }
}

void QuickPanel::handleClick(int id) {
    if (!host_ || id == kPanelNone) return;

    // 侧栏导航
    if (id >= kPanelNavOverview && id <= kPanelNavSettings) {
        const PanelView views[7] = {PanelView::Overview, PanelView::Tasks,
                                    PanelView::Focus,    PanelView::Word,
                                    PanelView::Tools,    PanelView::Chat,
                                    PanelView::Settings};
        view_ = views[id - kPanelNavOverview];
        hoverId_ = kPanelNone;
        if (view_ == PanelView::Tasks) loadTasks();
        if (view_ == PanelView::Word) {
            loadKnown();
            pickWord();
        }
        paint();
        return;
    }

    // 概览统计卡 / 查看全部
    if (id == kPanelStatTasks || id == kPanelOverviewAll) {
        loadTasks();
        view_ = PanelView::Tasks;
        hoverId_ = kPanelNone;
        paint();
        return;
    }
    if (id == kPanelStatFocus) {
        view_ = PanelView::Focus;
        hoverId_ = kPanelNone;
        paint();
        return;
    }
    if (id == kPanelStatWord) {
        loadKnown();
        pickWord();
        view_ = PanelView::Word;
        hoverId_ = kPanelNone;
        paint();
        return;
    }

    // 任务：打勾 / 取消
    if (id >= kPanelTaskCheckBase && id < kPanelTaskCheckBase + 8) {
        const size_t idx = static_cast<size_t>(id - kPanelTaskCheckBase);
        if (idx >= tasks_.size()) return;
        if (idx >= taskDone_.size()) taskDone_.resize(tasks_.size(), false);
        const bool nowDone = !taskDone_[idx];
        taskDone_[idx] = nowDone;
        saveTasks();
        if (nowDone) {
            int done = 0;
            for (bool d : taskDone_) done += d ? 1 : 0;
            petCheer();
            if (done == static_cast<int>(tasks_.size())) {
                petSay(L"今日任务全部完成，漂亮！", 3200);
            } else {
                petSay(L"完成一项，还剩 " +
                           std::to_wstring(static_cast<int>(tasks_.size()) - done) + L" 项",
                       2400);
            }
        }
        paint();
        return;
    }

    // 任务：去做（执行对应动作）
    if (id >= kPanelTaskGoBase && id < kPanelTaskGoBase + 8) {
        const size_t idx = static_cast<size_t>(id - kPanelTaskGoBase);
        if (idx >= tasks_.size()) return;
        if (idx >= taskAction_.size()) taskAction_.resize(tasks_.size(), kTaskActionNone);
        executeTaskAction(taskAction_[idx], tasks_[idx]);
        if (visible_) paint();
        return;
    }

    switch (id) {
        case kPanelClose:
            hide();  // 只有这里或退出程序才能收起常驻面板
            return;
        case kPanelEditTasks:
            openTasksInNotepad();
            return;
        case kPanelWater:
            host_->handleTrayCommand(Win32LayeredWindow::kMenuWater);
            paint();
            return;
        case kPanelSit:
            host_->handleTrayCommand(Win32LayeredWindow::kMenuSit);
            paint();
            return;
        case kPanelFocusToggle:
            host_->handleTrayCommand(Win32LayeredWindow::kMenuFocus);
            paint();
            return;
        case kPanelQuick5:
            host_->setQuickReminder(5);
            paint();
            return;
        case kPanelQuick15:
            host_->setQuickReminder(15);
            paint();
            return;
        case kPanelQuick30:
            host_->setQuickReminder(30);
            paint();
            return;
        case kPanelQuick60:
            host_->setQuickReminder(60);
            paint();
            return;
        case kPanelWordNext:
            pickWord();
            paint();
            return;
        case kPanelWordKnown: {
            std::size_t count = 0;
            const WordEntry* words = wordList(count);
            if (count == 0 || wordIndex_ >= count) return;
            const std::wstring w = words[wordIndex_].word;
            auto it = std::find(known_.begin(), known_.end(), w);
            if (it == known_.end()) {
                known_.push_back(w);
                saveKnown();
                petCheer();
                petSay(L"已把 " + w + L" 记入已掌握单词", 2600);
            } else {
                known_.erase(it);
                saveKnown();
                petSay(L"已取消 " + w + L" 的掌握标记", 2200);
            }
            paint();
            return;
        }
        case kPanelWordCopy:
            copyWordToClipboard();
            return;
        case kPanelWordLookup: {
            std::size_t count = 0;
            const WordEntry* words = wordList(count);
            if (count == 0 || wordIndex_ >= count) return;
            openUrl(L"https://dict.youdao.com/result?word=" +
                    urlEncode(words[wordIndex_].word) + L"&lang=en");
            return;
        }
        case kPanelQuickWeChat:
            launchWeChat();
            return;
        case kPanelQuickBrowser:
            openUrl(L"https://www.bing.com");
            return;
        case kPanelQuickNotepad:
            launchSimple(L"notepad.exe", L"", L"已打开记事本");
            return;
        case kPanelQuickCalc:
            launchSimple(L"calc.exe", L"", L"已打开计算器");
            return;
        case kPanelAiConfig:
            openInputDialog(true);
            return;
        case kPanelChatSend:
            openInputDialog(false);
            return;
        case kPanelShot:
            host_->takeScreenshot();
            return;
        default:
            break;
    }

    // 设置页：插件启停开关（行号即 PluginHost 里的索引）
    if (id >= kPanelPluginBase && id < kPanelPluginBase + 64) {
        PluginHost* ph = host_->plugins();
        if (ph != nullptr) {
            const size_t idx = static_cast<size_t>(id - kPanelPluginBase);
            if (idx < ph->count()) {
                IPetPlugin* p = ph->at(idx);
                const bool on = !p->enabled();
                ph->setEnabled(idx, on);
                host_->pluginSay(on ? L"「" + std::wstring(p->name()) + L"」已开启"
                                    : L"「" + std::wstring(p->name()) + L"」已关闭",
                                 2400);
                paint();
            }
        }
        return;
    }

    // 聊天页：快捷短语
    if (id >= kPanelChatPhraseBase && id < kPanelChatPhraseBase + 8) {
        sendChatPhrase(id - kPanelChatPhraseBase);
        return;
    }

    // 专注页：习惯打卡
    if (id >= kPanelHabitBase && id < kPanelHabitBase + 3) {
        PluginHost* ph = host_->plugins();
        if (ph != nullptr) {
            IPetPlugin* p = ph->find(L"habits");
            if (p != nullptr) {
                static_cast<HabitPlugin*>(p)->toggle(id - kPanelHabitBase, *ph);
                paint();
            }
        }
        return;
    }

    // 快捷工具页
    if (id >= kPanelToolBase) {
        bool stayOpen = false;
        launchTool(id - kPanelToolBase, stayOpen);
        paint();  // 面板常驻，启动工具后不收起
    }
}

LRESULT CALLBACK QuickPanel::wndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    QuickPanel* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
        self = static_cast<QuickPanel*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    } else {
        self = reinterpret_cast<QuickPanel*>(
            GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    if (self) return self->handleMessage(hwnd, msg, wp, lp);
    return DefWindowProcW(hwnd, msg, wp, lp);
}

LRESULT QuickPanel::handleMessage(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_TIMER:
            if (wp == kPanelTimerId && visible_) {
                ++tickCount_;
                const uint64_t now = GetTickCount64();

                // 拖动换位：按住面板空白处拖动，面板跟着光标走（不抢焦点，用全局光标位置）
                if (draggingPanel_) {
                    if (GetAsyncKeyState(VK_LBUTTON) & 0x8000) {
                        POINT cur{};
                        GetCursorPos(&cur);
                        const int dx = cur.x - dragCursorStart_.x;
                        const int dy = cur.y - dragCursorStart_.y;
                        const int tol = uiPx(3.0f);
                        if (dx > tol || dx < -tol || dy > tol || dy < -tol) dragMoved_ = true;
                        if (dragMoved_) {
                            posX_ = dragStartX_ + dx;
                            targetPosY_ = dragStartY_ + dy;
                            openAnimating_ = false;
                            rippleActive_ = false;
                            paint();  // paint 内部会把位置夹回工作区
                        }
                        return 0;
                    }
                    // 鼠标已松开但没收到 WM_LBUTTONUP（比如松在面板外）：收尾
                    draggingPanel_ = false;
                    if (dragMoved_) {
                        manualPos_ = true;
                        manualX_ = posX_;
                        manualY_ = targetPosY_;
                        savePanelPos();
                        paint();
                    }
                }

                // 面板常驻桌面：不再因按 Esc / 点击外部 / 鼠标离开而自动收起（只有右上角 × 或退出程序才收起）
                // 动画推进：入场淡入 / 点击涟漪
                const bool wasAnimating = openAnimating_ || rippleActive_;
                if (openAnimating_ && now - openAnimStartMs_ >= kPanelOpenAnimMs) {
                    openAnimating_ = false;
                }
                if (rippleActive_ && now - rippleStartMs_ >= kPanelRippleMs) {
                    rippleActive_ = false;
                }
                const bool animating = openAnimating_ || rippleActive_;
                if (animating || wasAnimating) {
                    paint();
                } else if (now - lastCountdownPaintMs_ >= 900) {
                    lastCountdownPaintMs_ = now;
                    paint();  // 刷新时钟、倒计时与系统状态
                }
            }
            return 0;

        case WM_MOUSEMOVE: {
            const int x = static_cast<short>(LOWORD(lp));
            const int y = static_cast<short>(HIWORD(lp));
            int hover = kPanelNone;
            for (const PanelHit& h : hits_) {
                if (h.contains(static_cast<float>(x), static_cast<float>(y))) {
                    hover = h.id;
                    break;
                }
            }
            if (hover != hoverId_) {
                hoverId_ = hover;
                paint();
            }
            if (!trackingMouse_) {
                TRACKMOUSEEVENT tme{};
                tme.cbSize = sizeof(tme);
                tme.dwFlags = TME_LEAVE;
                tme.hwndTrack = hwnd;
                TrackMouseEvent(&tme);
                trackingMouse_ = true;
            }
            return 0;
        }

        case WM_MOUSELEAVE:
            trackingMouse_ = false;
            if (hoverId_ != kPanelNone) {
                hoverId_ = kPanelNone;
                paint();
            }
            return 0;

        case WM_SETCURSOR:
            if (LOWORD(lp) == HTCLIENT) {
                // 悬停在可点元素上是手型，空白处是"可拖动"光标
                SetCursor(LoadCursor(nullptr,
                                     hoverId_ != kPanelNone ? IDC_HAND : IDC_SIZEALL));
                return TRUE;
            }
            break;

        case WM_LBUTTONDOWN: {
            const int x = static_cast<short>(LOWORD(lp));
            const int y = static_cast<short>(HIWORD(lp));
            int hit = kPanelNone;
            for (const PanelHit& h : hits_) {
                if (h.contains(static_cast<float>(x), static_cast<float>(y))) {
                    hit = h.id;
                    break;
                }
            }
            if (hit != kPanelNone) {
                pressId_ = hit;
                paint();  // 按下态：元素高亮加深
            } else {
                // 按住空白处 / 页头 / 侧栏空白：开始拖动面板换位置
                draggingPanel_ = true;
                dragMoved_ = false;
                pressId_ = kPanelNone;
                GetCursorPos(&dragCursorStart_);
                dragStartX_ = posX_;
                dragStartY_ = targetPosY_;
            }
            return 0;
        }

        case WM_LBUTTONUP: {
            if (draggingPanel_) {
                draggingPanel_ = false;
                if (dragMoved_) {
                    manualPos_ = true;
                    manualX_ = posX_;
                    manualY_ = targetPosY_;
                    savePanelPos();
                }
                dragMoved_ = false;
                paint();
                return 0;
            }
            const int x = static_cast<short>(LOWORD(lp));
            const int y = static_cast<short>(HIWORD(lp));
            int hit = kPanelNone;
            for (const PanelHit& h : hits_) {
                if (h.contains(static_cast<float>(x), static_cast<float>(y))) {
                    hit = h.id;
                    break;
                }
            }
            pressId_ = kPanelNone;
            if (hit != kPanelNone) {
                // 在点击处画一圈淡淡的涟漪，随后执行动作
                const float sc = uiScale();
                rippleX_ = static_cast<float>(x) / sc;
                rippleY_ = static_cast<float>(y) / sc;
                rippleStartMs_ = GetTickCount64();
                rippleActive_ = true;
                handleClick(hit);  // 可能切页、收起或执行动作
                if (!visible_) {
                    rippleActive_ = false;
                    return 0;
                }
            }
            paint();  // 画出涟漪第一帧，同时清掉按下态
            return 0;
        }

        case WM_KEYDOWN:
            // 面板常驻：Esc 不再收起（收起请点右上角 ×）
            return 0;

        case WM_ERASEBKGND:
            return 1;

        case WM_PAINT: {
            PAINTSTRUCT ps{};
            BeginPaint(hwnd, &ps);
            EndPaint(hwnd, &ps);
            return 0;
        }

        case WM_DESTROY:
            KillTimer(hwnd, kPanelTimerId);
            return 0;

        default:
            break;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

}  // namespace pet
