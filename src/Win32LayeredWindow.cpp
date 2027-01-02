#include "Win32LayeredWindow.h"

#include "FileUtil.h"
#include "HttpUtil.h"
#include "InputBox.h"
#include "PetPhrases.h"
#include "PetProfile.h"
#include "PluginHost.h"
#include "UiScale.h"
#include "QuickPanel.h"

#include <shlobj.h>

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>

namespace pet {
namespace {

const wchar_t* kClassName = L"DesktopPetLayeredWindowClass";
constexpr wchar_t kTrayTip[] = L"小女仆桌宠";
constexpr UINT kTrayIconId = 1;
uint64_t minutesToMs(int minutes) {
    return static_cast<uint64_t>(std::max(1, minutes)) * 60ull * 1000ull;
}

// 今日小结最早播报时刻（当天第几分钟）：21:30
constexpr int kSummaryMinuteOfDay = 21 * 60 + 30;

std::wstring logPath() {
    return exeDir() + L"DesktopPet_error.log";
}

void writeDiag(const std::string& line) {
    OutputDebugStringA(("[DesktopPet] " + line + "\n").c_str());
    const std::wstring path = logPath();
    HANDLE f = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr,
                           CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f != INVALID_HANDLE_VALUE) {
        DWORD written = 0;
        WriteFile(f, line.c_str(), static_cast<DWORD>(line.size()), &written, nullptr);
        CloseHandle(f);
    }
}

std::string diagWin32(const char* stage) {
    return std::string(stage) + " | GetLastError=" + std::to_string(GetLastError());
}

std::string diagGdiPlus(const char* stage, Gdiplus::Status st) {
    return std::string(stage) + " | GdiplusStatus=" + std::to_string(static_cast<int>(st));
}

inline int xOf(LPARAM lp) { return static_cast<short>(LOWORD(lp)); }
inline int yOf(LPARAM lp) { return static_cast<short>(HIWORD(lp)); }

int clampInt(int v, int lo, int hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

int todayYmd() {
    SYSTEMTIME st{};
    GetLocalTime(&st);
    return st.wYear * 10000 + st.wMonth * 100 + st.wDay;
}

std::wstring toLower(std::wstring s) {
    for (wchar_t& c : s) {
        if (c >= L'A' && c <= L'Z') c += L'a' - L'A';
    }
    return s;
}

// 节日/季节装扮判定（D1）：0 无 / 1 圣诞帽 / 2 冬日围巾 / 3 兔耳 / 4 生日帽
int outfitForDate(int month, int day, bool birthday) {
    if (birthday) return 4;                       // 生日帽优先
    if (month == 12 && day >= 22 && day <= 26) return 1;  // 圣诞节前后戴圣诞帽
    if (month == 4 && day == 1) return 3;         // 愚人节兔耳彩蛋
    if (month == 12 || month == 1 || month == 2) return 2;  // 冬天戴围巾
    return 0;
}

}  // namespace

Win32LayeredWindow::Win32LayeredWindow(HINSTANCE hInst, DesktopPet& pet)
    : hInst_(hInst), pet_(pet) {
    settings_.load();  // v3.6：专注时长 / 提醒间隔 / 提示音
}

Win32LayeredWindow::~Win32LayeredWindow() {
    cleanup();
}

void Win32LayeredWindow::cleanup() {
    if (panel_) panel_->hide();
    removeTrayIcon();
    graphics_.reset();
    bitmap_.reset();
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
    if (hdcScreen_) {
        ReleaseDC(nullptr, hdcScreen_);
        hdcScreen_ = nullptr;
    }
    bits_ = nullptr;
}

GdiplusLifetime::GdiplusLifetime() {
    Gdiplus::GdiplusStartupInput startupInput;
    const Gdiplus::Status status =
        Gdiplus::GdiplusStartup(&token_, &startupInput, nullptr);
    if (status != Gdiplus::Ok) {
        token_ = 0;
        OutputDebugStringA(("[DesktopPet] GdiplusStartup failed\n"));
    }
}

GdiplusLifetime::~GdiplusLifetime() {
    clearUiFontCache();  // 字体缓存里的 Gdiplus::Font 必须在 GDI+ 关闭前释放
    if (token_ != 0) {
        Gdiplus::GdiplusShutdown(token_);
        token_ = 0;
    }
}

bool Win32LayeredWindow::create(int x, int y) {
    // 应用图标（resources/DesktopPet.rc 中 id=101）；没编资源时返回空，不影响运行
    HICON appIcon = static_cast<HICON>(LoadImageW(
        hInst_, MAKEINTRESOURCEW(101), IMAGE_ICON, 0, 0,
        LR_DEFAULTSIZE | LR_SHARED));

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = &Win32LayeredWindow::wndProc;
    wc.hInstance = hInst_;
    wc.lpszClassName = kClassName;
    wc.style = CS_DBLCLKS;
    wc.hIcon = appIcon;
    wc.hIconSm = appIcon;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);

    if (!RegisterClassExW(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
        const std::string d = diagWin32("RegisterClassExW");
        writeDiag(d);
        lastError_ = L"注册窗口类失败";
        cleanup();
        return false;
    }

    // WS_EX_LAYERED 提供逐像素透明；WS_EX_TOOLWINDOW 隐藏任务栏按钮；
    // WS_EX_NOACTIVATE 让点击宠物不抢走当前程序的键盘焦点。
    // 少数远程桌面/受限会话会拒绝其中某个附加样式，因此按优先级逐档降级重试。
    struct StyleAttempt {
        DWORD exStyle;
        const char* name;
    };
    const StyleAttempt attempts[] = {
        {WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, "full"},
        {WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TOOLWINDOW, "no-noactivate"},
        {WS_EX_LAYERED | WS_EX_TOPMOST, "no-toolwindow"},
        {WS_EX_LAYERED, "layered-only"}
    };

    std::string errors;
    for (const StyleAttempt& attempt : attempts) {
        hwnd_ = CreateWindowExW(
            attempt.exStyle,
            kClassName,
            L"DesktopPet",
            WS_POPUP,
            x, y,
            uiPx(static_cast<float>(DesktopPet::kWidth)),
            uiPx(static_cast<float>(DesktopPet::kHeight)),
            nullptr, nullptr,
            hInst_,
            this);
        if (hwnd_) break;
        const DWORD err = GetLastError();
        errors += std::string(attempt.name) + "=" + std::to_string(err) + "; ";
        writeDiag(std::string("CreateWindowExW[") + attempt.name +
                  "] | GetLastError=" + std::to_string(err));
    }

    if (!hwnd_) {
        lastError_ = L"CreateWindowExW 失败（" +
                     std::wstring(errors.begin(), errors.end()) + L"）";
        cleanup();
        return false;
    }
    DeleteFileW(logPath().c_str());  // 成功则清掉旧诊断日志
    pos_ = {x, y};

    if (!createSurface()) {
        cleanup();
        return false;
    }

    render();  // 先画好第一帧再显示，避免一闪而过的白色方块
    SetTimer(hwnd_, kTimerId, DesktopPet::kTickMs, nullptr);
    ShowWindow(hwnd_, SW_SHOWNOACTIVATE);
    addTrayIcon();

    // 快捷助手面板（点击桌宠弹出；初始隐藏）
    panel_ = std::make_unique<QuickPanel>();
    panel_->create(hInst_, this);

    // 插件宿主：注册内置插件 + 扫描 plugins/*.dll，加载启停状态
    plugins_ = std::make_unique<PluginHost>();
    plugins_->init(this, &pet_, localDataDir());

    // 监听系统剪贴板变化（剪贴板插件用；插件停用时消息会被忽略）
    AddClipboardFormatListener(hwnd_);

    // 生活小助手：设置首次提醒时间，并按当前时段打个招呼
    const uint64_t now = GetTickCount64();
    nextWaterMs_ = now + minutesToMs(settings_.waterMinutes);
    nextSitMs_ = now + minutesToMs(settings_.sitMinutes);
    statsYmd_ = todayYmd();
    greetOnStart();
    render();
    return true;
}

void Win32LayeredWindow::addTrayIcon() {
    if (trayAdded_ || !hwnd_) return;

    // 优先用 exe 里嵌的应用图标（resources/DesktopPet.rc, id=101）
    const int cx = GetSystemMetrics(SM_CXSMICON);
    const int cy = GetSystemMetrics(SM_CYSMICON);
    HICON icon = static_cast<HICON>(
        LoadImageW(hInst_, MAKEINTRESOURCEW(101), IMAGE_ICON, cx, cy, LR_SHARED));
    if (!icon) icon = LoadIconW(nullptr, MAKEINTRESOURCEW(32512));  // IDI_APPLICATION

    nid_ = {};
    nid_.cbSize = sizeof(nid_);
    nid_.hWnd = hwnd_;
    nid_.uID = kTrayIconId;
    nid_.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    nid_.uCallbackMessage = kTrayMsg;
    nid_.hIcon = icon;
    lstrcpynW(nid_.szTip, kTrayTip, static_cast<int>(sizeof(nid_.szTip) / sizeof(wchar_t)));
    trayAdded_ = Shell_NotifyIconW(NIM_ADD, &nid_) != FALSE;
}

void Win32LayeredWindow::removeTrayIcon() {
    if (!trayAdded_) return;
    Shell_NotifyIconW(NIM_DELETE, &nid_);
    trayAdded_ = false;
}

POINT defaultPetHome() {
    RECT work{};
    if (!SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0)) {
        work = {0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN)};
    }
    POINT p{};
    // 角色本体贴到工作区右下角（透明留白允许探出屏幕）
    p.x = static_cast<LONG>(work.right) - uiPx(DesktopPet::kBodyRight) - uiPx(18.0f);
    p.y = static_cast<LONG>(work.bottom) - uiPx(DesktopPet::kBodyBottom) - uiPx(2.0f);
    return p;
}

void Win32LayeredWindow::clampWindowToBody(int& x, int& y) const {
    const int virtX = GetSystemMetrics(SM_XVIRTUALSCREEN);
    const int virtY = GetSystemMetrics(SM_YVIRTUALSCREEN);
    const int virtW = GetSystemMetrics(SM_CXVIRTUALSCREEN);
    const int virtH = GetSystemMetrics(SM_CYVIRTUALSCREEN);
    const int bodyL = uiPx(DesktopPet::kBodyLeft);
    const int bodyT = uiPx(DesktopPet::kBodyTop);
    const int bodyR = uiPx(DesktopPet::kBodyRight);
    const int bodyB = uiPx(DesktopPet::kBodyBottom);
    // 只要求角色本体留在虚拟桌面内：窗口四周透明留白允许探出屏幕
    if (virtW >= bodyR - bodyL) {
        x = clampInt(x, virtX - bodyL, virtX + virtW - bodyR);
    }
    if (virtH >= bodyB - bodyT) {
        y = clampInt(y, virtY - bodyT, virtY + virtH - bodyB);
    }
}

void Win32LayeredWindow::moveToHome() {
    pos_ = defaultPetHome();
}

void Win32LayeredWindow::updateLookAtCursor() {
    POINT cur{};
    if (!GetCursorPos(&cur)) return;
    const float s = uiScale();
    const float cx = static_cast<float>(pos_.x) + static_cast<float>(uiPx(DesktopPet::kWidth * 0.5f));
    const float cy = static_cast<float>(pos_.y) + static_cast<float>(uiPx(DesktopPet::kHeight * 0.55f));
    const float kRange = 420.0f * s;
    pet_.setLook({std::clamp((static_cast<float>(cur.x) - cx) / kRange, -1.0f, 1.0f),
                  std::clamp((static_cast<float>(cur.y) - cy) / kRange, -1.0f, 1.0f)});
}

void Win32LayeredWindow::sayLine(const std::wstring& text, uint32_t durationMs) {
    if (pet_.state() == PetState::Exiting) return;
    // C4 记得你：台词里的「主人」自动替换成用户设置的称呼
    pet_.say(PetProfile::instance().applyAddress(text), durationMs);
}

void Win32LayeredWindow::greetOnStart() {
    SYSTEMTIME st{};
    GetLocalTime(&st);
    const int hour = static_cast<int>(st.wHour);
    PetProfile& profile = PetProfile::instance();

    // 生日彩蛋（C4）：生日帽已由装扮系统戴好，这里负责台词和小庆祝
    if (profile.isBirthdayToday()) {
        pet_.playCheer();
        sayLine(L"今天是你的生日！我偷偷准备了一个小蛋糕，一起庆祝吧！", 4600);
        return;
    }

    // 时段问候（B2 作息）：清晨伸个懒腰问早，深夜犯困劝睡
    const PetProfile::DayPeriod period = PetProfile::currentPeriod(hour);
    if (period == PetProfile::DayPeriod::EarlyMorning) {
        pet_.playCheer();
        sayLine(L"早安～新的一天也一起加油哦！", 3600);
    } else if (period == PetProfile::DayPeriod::LateNight) {
        sayLine(L"夜深了，别熬太久啦…我先打个盹，呼……", 3800);
    } else {
        sayLine(greetingForHour(hour), 3200);
    }

    // C1 相伴天数：整日子（7/30/100/365/365 的倍数）小小庆祝一下
    const int days = profile.daysTogether();
    if (days == 1) {
        sayLine(L"初次见面！从今天起我就住在这里啦，多多关照哦～", 4200);
    } else if (days == 7 || days == 30 || days == 100 || days % 365 == 0) {
        pet_.playCheer();
        sayLine(L"今天是我们相遇第 " + std::to_wstring(days) + L" 天！一直都好开心哦～", 4200);
    }
}

void Win32LayeredWindow::updateEmotion() {
    if (!hwnd_ || pet_.state() == PetState::Exiting) return;
    PetProfile& profile = PetProfile::instance();

    SYSTEMTIME st{};
    GetLocalTime(&st);
    const int hour = static_cast<int>(st.wHour);

    // ---- B2 作息：深夜犯困（眼皮耷拉 + 冒 Zzz + 动作放缓） ----
    const PetProfile::DayPeriod period = PetProfile::currentPeriod(hour);
    float sleepy = 0.0f;
    if (period == PetProfile::DayPeriod::LateNight) {
        // 23 点刚过慢慢困起来，凌晨 2 点后彻底睡着
        sleepy = hour >= 2 ? 1.0f : 0.75f;
    } else if (period == PetProfile::DayPeriod::Evening) {
        sleepy = 0.2f;  // 晚上有点微困
    }
    pet_.setSleepiness(sleepy);

    // ---- D1 节日装扮 ----
    const int outfit =
        outfitForDate(st.wMonth, st.wDay, profile.isBirthdayToday());
    if (outfit != currentOutfit_) {
        currentOutfit_ = outfit;
        pet_.setOutfit(outfit);
        render();
    }
    pet_.setMood(sleepy > 0.55f ? 1 : 0);  // 犯困表情（有表情包时切换 sleepy.png）

    // ---- 当日首次问候（跨天挂着时也会触发） ----
    const int ymd = todayYmd();
    if (ymd != lastGreetYmd_) {
        lastGreetYmd_ = ymd;
        applyDailyGreeting(ymd);
    }

    // ---- B5 天气：启动 20 秒后首查，之后每 2 小时刷新 ----
    const uint64_t nowMs = GetTickCount64();
    if (nextWeatherCheckMs_ == 0) nextWeatherCheckMs_ = nowMs + 20000ull;
    if (nowMs >= nextWeatherCheckMs_) {
        nextWeatherCheckMs_ = nowMs + 2ull * 60ull * 60ull * 1000ull;
        startWeatherCheck();
    }
}

void Win32LayeredWindow::applyDailyGreeting(int ymd) {
    PetProfile& profile = PetProfile::instance();
    SYSTEMTIME st{};
    GetLocalTime(&st);
    const PetProfile::DayPeriod period = PetProfile::currentPeriod(st.wHour);

    // 生日当天（跨天挂着时准点送出祝福）
    if (profile.isBirthdayToday()) {
        pet_.playCheer();
        sayLine(L"生日快乐！小蛋糕已经在桌上啦，吹蜡烛许个愿吧！", 4600);
        return;
    }

    if (period == PetProfile::DayPeriod::EarlyMorning) {
        pet_.playCheer();
        sayLine(L"早安！今天也元气满满地开始吧～", 3400);
    } else if (period == PetProfile::DayPeriod::LateNight) {
        sayLine(L"都这么晚了呀…早点休息，我会在这里等你的。", 3600);
    }

    // C4 记得你：偶尔提起你最常做的事（清单里出现最多的那条任务）
    const std::wstring fav = profile.favoriteTaskText();
    if (!fav.empty() && (ymd % 3) == 0 && st.wHour >= 10 && st.wHour < 22) {
        sayLine(L"最近总看到你安排「" + fav + L"」，辛苦啦，我会帮你看着的～", 4000);
    }
}

void Win32LayeredWindow::startWeatherCheck() {
    HWND h = hwnd_;
    // 后台线程拉免费天气（wttr.in，免 Key、IP 自动定位），结果 PostMessage 回主线程
    std::thread([h]() {
        bool ok = false;
        const std::string body = httpGetSync(L"https://wttr.in/?format=%C|%t", ok);
        std::wstring line;
        if (ok) {
            line = fromUtf8(body);
            line = trim(line);
        }
        PostMessageW(h, kAppMsgWeatherDone, ok ? 1 : 0,
                     reinterpret_cast<LPARAM>(new std::wstring(line)));
    }).detach();
}

void Win32LayeredWindow::handleWeatherResult(const std::wstring& line) {
    if (line.empty()) return;
    weatherLine_ = line;

    // "Rain Showers|+12°C" -> 条件 / 温度两段
    const size_t bar = line.find(L'|');
    std::wstring cond = bar == std::wstring::npos ? line : line.substr(0, bar);
    std::wstring temp = bar == std::wstring::npos ? L"" : line.substr(bar + 1);
    cond = trim(cond);
    temp = trim(temp);

    // 解析温度数字（可带负号）
    int tempC = 0;
    if (!temp.empty()) {
        try {
            tempC = std::stoi(temp);
        } catch (...) {
            tempC = 0;
        }
    }

    // 状态分类：雨/雪/晴/其他，同一状态只提醒一次（免得反复打扰）。
    // wttr.in 的条件词大小写不定（"Patchy rain nearby"），统一转小写再匹配
    const std::wstring condL = toLower(cond);
    std::wstring key;
    const wchar_t* msg = nullptr;
    if (condL.find(L"rain") != std::wstring::npos ||
        condL.find(L"drizzle") != std::wstring::npos ||
        condL.find(L"thunder") != std::wstring::npos ||
        condL.find(L"storm") != std::wstring::npos ||
        condL.find(L"shower") != std::wstring::npos) {
        key = L"rain";
        msg = L"今天外面在下雨，出门记得带伞哦～";
    } else if (condL.find(L"snow") != std::wstring::npos) {
        key = L"snow";
        msg = L"下雪啦！！好开心，我们一起出去堆雪人吧～";
    } else if (tempC >= 33) {
        key = L"hot";
        msg = L"今天好热呀，记得多喝水，别中暑了哦！";
    } else if (tempC <= 0) {
        key = L"cold";
        msg = L"外面很冷呢，出门多穿一件，别冻着啦～";
    } else if (condL.find(L"sunny") != std::wstring::npos ||
               condL.find(L"clear") != std::wstring::npos) {
        key = L"sunny";
        msg = L"今天天气真好，心情也跟着亮堂起来啦～";
    }

    if (msg != nullptr && key != weatherSaidKey_) {
        weatherSaidKey_ = key;
        if (key == L"snow") pet_.playCheer();  // 下雪：开心转圈庆祝
        sayLine(msg, 4200);
        render();
    }
}

void Win32LayeredWindow::promptUserName() {
    PetProfile& profile = PetProfile::instance();
    const std::wstring name =
        showInputBox(hwnd_, L"告诉我怎么称呼你", L"我该怎么称呼你呢？（最长 12 个字）",
                     profile.userName());
    if (name.empty()) {
        sayLine(L"没关系，想好了随时告诉我～", 2400);
        return;
    }
    profile.setUserName(name);
    pet_.playCheer();
    sayLine(L"好嘞！以后就叫你「" + name + L"」啦，请多指教～", 3600);
}

void Win32LayeredWindow::promptBirthday() {
    PetProfile& profile = PetProfile::instance();
    wchar_t init[8]{};
    if (profile.birthdayMonth() > 0) {
        std::swprintf(init, 8, L"%02d%02d", profile.birthdayMonth(),
                      profile.birthdayDay());
    }
    const std::wstring input =
        showInputBox(hwnd_, L"我的生日", L"你的生日是？格式如 0214（月月日日）", init);
    if (input.size() != 4) {
        sayLine(L"格式好像不太对呢，像 0214 这样就好～", 2800);
        return;
    }
    const int m = std::wcstol(input.substr(0, 2).c_str(), nullptr, 10);
    const int d = std::wcstol(input.substr(2, 2).c_str(), nullptr, 10);
    if (m < 1 || m > 12 || d < 1 || d > 31) {
        sayLine(L"这个日期我记不下来呢，再检查一下？", 2800);
        return;
    }
    profile.setBirthday(m, d);
    pet_.playCheer();
    sayLine(L"记下啦！" + std::to_wstring(m) + L" 月 " + std::to_wstring(d) +
                L" 日，我会偷偷准备小蛋糕的～",
            4000);
}

void Win32LayeredWindow::forgetMe() {
    PetProfile& profile = PetProfile::instance();
    const std::wstring name =
        showInputBox(hwnd_, L"忘记我", L"输入「确定」清除称呼/生日/好感（不可恢复）",
                     L"");
    if (name != L"确定") {
        sayLine(L"呼——吓我一跳，就当你没说过～", 2600);
        return;
    }
    profile.setUserName(L"");
    profile.setBirthday(0, 0);
    DeleteFileW((localDataDir() + L"\\profile.txt").c_str());
    sayLine(L"都忘掉了…下次见面，请再自我介绍一次吧。", 3400);
}

void Win32LayeredWindow::pluginSay(const std::wstring& text, uint32_t durationMs) {
    if (pet_.state() == PetState::Exiting) return;
    pet_.say(text, durationMs);
    render();
}

void Win32LayeredWindow::pluginCheer() {
    if (pet_.state() == PetState::Exiting || paused_) return;
    pet_.playCheer();
    render();
}

bool Win32LayeredWindow::pluginMovePetBy(int dx, int dy) {
    if (!hwnd_ || dragging_) return false;
    int newX = pos_.x + dx;
    int newY = pos_.y + dy;
    clampWindowToBody(newX, newY);
    if (newX == pos_.x && newY == pos_.y) return false;  // 已顶到边界
    pos_ = {newX, newY};
    SetWindowPos(hwnd_, nullptr, newX, newY, 0, 0,
                 SWP_NOACTIVATE | SWP_NOSIZE | SWP_NOZORDER);
    return true;
}

void Win32LayeredWindow::takeScreenshot() {
    if (!hwnd_) return;
    const bool panelWasVisible = panel_ && panel_->visible();
    // 截图瞬间把桌宠与面板临时藏起来，避免挡住要截的内容
    if (panelWasVisible) panel_->hide();
    ShowWindow(hwnd_, SW_HIDE);
    Sleep(180);

    const int x = GetSystemMetrics(SM_XVIRTUALSCREEN);
    const int y = GetSystemMetrics(SM_YVIRTUALSCREEN);
    const int w = GetSystemMetrics(SM_CXVIRTUALSCREEN);
    const int h = GetSystemMetrics(SM_CYVIRTUALSCREEN);

    HDC screenDc = GetDC(nullptr);
    HDC memDc = CreateCompatibleDC(screenDc);
    HBITMAP bmp = CreateCompatibleBitmap(screenDc, w, h);
    HGDIOBJ old = SelectObject(memDc, bmp);
    BitBlt(memDc, 0, 0, w, h, screenDc, x, y, SRCCOPY);
    SelectObject(memDc, old);
    DeleteDC(memDc);
    ReleaseDC(nullptr, screenDc);

    std::wstring savedPath;
    bool ok = false;
    if (bmp != nullptr) {
        std::unique_ptr<Gdiplus::Bitmap> shot(Gdiplus::Bitmap::FromHBITMAP(bmp, nullptr));
        DeleteObject(bmp);
        if (shot && shot->GetLastStatus() == Gdiplus::Ok) {
            // 找 PNG 编码器
            CLSID pngClsid{};
            UINT nEncoders = 0, encBytes = 0;
            if (Gdiplus::GetImageEncodersSize(&nEncoders, &encBytes) == Gdiplus::Ok &&
                encBytes > 0) {
                std::vector<char> buf(static_cast<size_t>(encBytes), 0);
                auto* encoders = reinterpret_cast<Gdiplus::ImageCodecInfo*>(buf.data());
                if (Gdiplus::GetImageEncoders(nEncoders, encBytes, encoders) ==
                    Gdiplus::Ok) {
                    for (UINT i = 0; i < nEncoders; ++i) {
                        if (wcscmp(encoders[i].MimeType, L"image/png") == 0) {
                            pngClsid = encoders[i].Clsid;
                            break;
                        }
                    }
                }
            }
            // 保存到桌面，按时间戳命名
            wchar_t desktop[MAX_PATH]{};
            if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_DESKTOPDIRECTORY, nullptr, 0,
                                           desktop))) {
                SYSTEMTIME st{};
                GetLocalTime(&st);
                wchar_t name[64]{};
                std::swprintf(name, 64,
                              L"\\DesktopPet_%04d%02d%02d_%02d%02d%02d.png",
                              st.wYear, st.wMonth, st.wDay,
                              st.wHour, st.wMinute, st.wSecond);
                savedPath = std::wstring(desktop) + name;
                ok = shot->Save(savedPath.c_str(), &pngClsid, nullptr) == Gdiplus::Ok;
            }
        }
    }

    ShowWindow(hwnd_, SW_SHOWNOACTIVATE);
    render();
    if (panelWasVisible) {
        panel_->showNear(pos_.x, pos_.y);
        panel_->showNearRestore();
    }

    if (ok) {
        pet_.say(L"截图已保存到桌面啦～", 3000);
    } else {
        pet_.say(L"截图好像没成功，再试一次吧", 2800);
    }
    render();
}

void Win32LayeredWindow::playChime() {
    if (settings_.chimeOn) MessageBeep(MB_ICONASTERISK);
}

void Win32LayeredWindow::startFocus() {
    if (focusEndMs_ != 0) return;
    focusMinutesCurrent_ = settings_.focusMinutes;
    focusTotalMs_ = minutesToMs(focusMinutesCurrent_);
    focusEndMs_ = GetTickCount64() + focusTotalMs_;
    pet_.playCheer();
    pet_.say(L"开始专注 " + std::to_wstring(focusMinutesCurrent_) + L" 分钟，我陪着你～",
             2600);
    render();
}

void Win32LayeredWindow::saveSettings() {
    settings_.clamp();
    settings_.save();
    // 新的间隔立即生效：下一轮提醒从现在开始计时
    const uint64_t now = GetTickCount64();
    if (waterReminderOn_) nextWaterMs_ = now + minutesToMs(settings_.waterMinutes);
    if (sitReminderOn_) nextSitMs_ = now + minutesToMs(settings_.sitMinutes);
}

void Win32LayeredWindow::updateAssistant(uint64_t nowMs) {
    const int ymd = todayYmd();
    if (ymd != statsYmd_) {  // 跨天清零今日统计
        statsYmd_ = ymd;
        focusRoundsToday_ = 0;
        focusMinutesToday_ = 0;
        waterCountToday_ = 0;
    }

    // 暂停动画时只冒气泡，不切动作，避免把宠物卡在半个动作上
    if (waterReminderOn_ && nextWaterMs_ != 0 && nowMs >= nextWaterMs_) {
        nextWaterMs_ = nowMs + minutesToMs(settings_.waterMinutes);
        ++waterCountToday_;
        if (!paused_) pet_.playCheer();
        playChime();
        sayLine(pickWaterPhrase(assistantSeed_++), 3400);
        render();
    }
    if (sitReminderOn_ && nextSitMs_ != 0 && nowMs >= nextSitMs_) {
        nextSitMs_ = nowMs + minutesToMs(settings_.sitMinutes);
        if (!paused_) pet_.playCheer();
        playChime();
        sayLine(pickSitPhrase(assistantSeed_++), 3600);
        render();
    }
    if (focusEndMs_ != 0 && nowMs >= focusEndMs_) {
        focusEndMs_ = 0;
        ++focusRoundsToday_;
        focusMinutesToday_ +=
            focusMinutesCurrent_ > 0 ? focusMinutesCurrent_ : settings_.focusMinutes;
        focusMinutesCurrent_ = 0;
        if (!paused_) pet_.playCheer();
        playChime();
        pet_.say(L"专注结束啦，休息一下吧～", 3800);
        render();
    }
    if (quickReminderMs_ != 0 && nowMs >= quickReminderMs_) {
        quickReminderMs_ = 0;
        if (!paused_) pet_.playCheer();
        playChime();
        pet_.say(L"叮咚～你让我提醒的事情，时间到啦！", 3800);
        render();
    }

    // v3.6：带 |at=HH:MM 的待办到点提醒（由面板模块检查）
    if (panel_) panel_->checkTaskReminders();

    // v3.6：今日小结（每天 21:30 后第一次 tick 冒泡播报一次）
    if (summarySaidYmd_ != ymd) {
        SYSTEMTIME st{};
        GetLocalTime(&st);
        if (st.wHour * 60 + st.wMinute >= kSummaryMinuteOfDay) {
            summarySaidYmd_ = ymd;
            int done = 0, total = 0;
            if (panel_) panel_->taskCounts(done, total);
            std::wstring msg = L"今天小结：待办完成 " + std::to_wstring(done) + L"/" +
                               std::to_wstring(total) + L"，专注 " +
                               std::to_wstring(focusRoundsToday_) + L" 轮共 " +
                               std::to_wstring(focusMinutesToday_) + L" 分钟，喝水提醒 " +
                               std::to_wstring(waterCountToday_) + L" 次。";
            if (done == 0 && focusRoundsToday_ == 0 && waterCountToday_ == 0) {
                msg = L"今天好像还没怎么打卡，明天我们继续一起加油吧～";
            } else {
                msg += L"辛苦啦，早点休息～";
            }
            sayLine(msg, 5600);
            render();
        }
    }
}

void Win32LayeredWindow::setQuickReminder(int minutes) {
    if (minutes <= 0) return;
    quickReminderMs_ =
        GetTickCount64() + static_cast<uint64_t>(minutes) * 60ull * 1000ull;
    pet_.say(L"好哒，" + std::to_wstring(minutes) + L" 分钟后提醒你～", 2400);
    render();
}

void Win32LayeredWindow::showTrayMenu() {
    if (!hwnd_) return;
    HMENU menu = CreatePopupMenu();
    if (!menu) return;

    AppendMenuW(menu, MF_STRING, kMenuPause,
                paused_ ? L"继续动画" : L"暂停动画");
    AppendMenuW(menu, MF_STRING, kMenuSay, L"说句话");

    HMENU assistant = CreatePopupMenu();
    if (assistant) {
        const std::wstring waterLabel =
            L"喝水提醒（每 " + std::to_wstring(settings_.waterMinutes) + L" 分钟）";
        const std::wstring sitLabel =
            L"久坐提醒（每 " + std::to_wstring(settings_.sitMinutes) + L" 分钟）";
        const std::wstring focusLabel =
            focusEndMs_ != 0 ? std::wstring(L"停止专注计时")
                             : (L"开始专注 " + std::to_wstring(settings_.focusMinutes) +
                                L" 分钟");
        AppendMenuW(assistant,
                    MF_STRING | (waterReminderOn_ ? MF_CHECKED : 0u),
                    kMenuWater, waterLabel.c_str());
        AppendMenuW(assistant,
                    MF_STRING | (sitReminderOn_ ? MF_CHECKED : 0u),
                    kMenuSit, sitLabel.c_str());
        AppendMenuW(assistant, MF_SEPARATOR, 0, nullptr);
        AppendMenuW(assistant,
                    MF_STRING | (focusEndMs_ != 0 ? MF_CHECKED : 0u),
                    kMenuFocus, focusLabel.c_str());
        AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(assistant),
                    L"生活小助手");
    }

    // v3.5 情感版：「关于我」——记得你的称呼与生日
    {
        PetProfile& profile = PetProfile::instance();
        std::wstring aboutTitle = L"关于我";
        if (!profile.userName().empty()) {
            aboutTitle += L"（" + profile.userName() + L" · 相伴 " +
                          std::to_wstring(profile.daysTogether()) + L" 天 · 好感 " +
                          std::to_wstring(profile.affection()) + L"）";
        }
        HMENU about = CreatePopupMenu();
        if (about) {
            AppendMenuW(about, MF_STRING, kMenuSetName,
                        profile.userName().empty() ? L"告诉我怎么称呼你…"
                                                   : L"改一下对我的称呼…");
            AppendMenuW(about, MF_STRING, kMenuSetBirthday,
                        profile.birthdayMonth() > 0 ? L"修改我的生日…"
                                                    : L"告诉我你的生日…");
            AppendMenuW(about, MF_STRING, kMenuForget, L"忘记我（清空档案）");
            AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(about),
                        aboutTitle.c_str());
        }
    }

    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, kMenuShot, L"快捷截图");
    AppendMenuW(menu, MF_STRING, kMenuSettings, L"插件开关");
    AppendMenuW(menu, MF_STRING, kMenuHome, L"回到右下角");
    AppendMenuW(menu, MF_STRING, kMenuExit, L"挥手告别并退出");

    POINT pt{};
    GetCursorPos(&pt);
    // NOACTIVATE 窗口要先设为前台，点击菜单外部才会正常关闭
    SetForegroundWindow(hwnd_);
    TrackPopupMenuEx(menu, TPM_RIGHTBUTTON | TPM_BOTTOMALIGN, pt.x, pt.y,
                     hwnd_, nullptr);
    PostMessageW(hwnd_, WM_NULL, 0, 0);
    DestroyMenu(menu);
}

void Win32LayeredWindow::handleTrayCommand(UINT id) {
    switch (id) {
        case kMenuPause:
            paused_ = !paused_;
            if (paused_) {
                pet_.say(L"那我先打个盹，戳我就醒～", 2400);
            } else {
                pet_.say(L"休息好啦～", 1600);
            }
            render();
            break;

        case kMenuSay:
            if (pet_.state() != PetState::Exiting) {
                sayLine(pickPetPhrase(phraseSeed_++), 2800);
                render();
            }
            break;

        case kMenuHome:
            moveToHome();  // 面板独立常驻，不随桌宠归位而收起
            render();
            break;

        case kMenuWater: {
            waterReminderOn_ = !waterReminderOn_;
            if (waterReminderOn_) {
                nextWaterMs_ = GetTickCount64() + minutesToMs(settings_.waterMinutes);
                pet_.say(L"喝水提醒已开启，我会按时提醒你的～", 2400);
            } else {
                pet_.say(L"喝水提醒已关闭～", 1800);
            }
            render();
            break;
        }

        case kMenuSit: {
            sitReminderOn_ = !sitReminderOn_;
            if (sitReminderOn_) {
                nextSitMs_ = GetTickCount64() + minutesToMs(settings_.sitMinutes);
                pet_.say(L"久坐提醒已开启，起来动一动哦～", 2400);
            } else {
                pet_.say(L"久坐提醒已关闭～", 1800);
            }
            render();
            break;
        }

        case kMenuFocus: {
            if (focusEndMs_ == 0) {
                startFocus();
            } else {
                focusEndMs_ = 0;
                focusMinutesCurrent_ = 0;
                pet_.say(L"专注计时已停止～", 2000);
                render();
            }
            break;
        }

        case kMenuShot:
            takeScreenshot();
            break;

        case kMenuSettings:
            if (panel_) panel_->showPluginDrawer();
            break;

        case kMenuSetName:
            promptUserName();
            break;

        case kMenuSetBirthday:
            promptBirthday();
            break;

        case kMenuForget:
            forgetMe();
            break;

        case kMenuExit:
            if (panel_) panel_->hide();
            if (plugins_) plugins_->shutdown();
            paused_ = false;
            pet_.say(L"拜拜啦，要记得想我哦～", 1000);
            pet_.requestExit();
            render();
            break;

        default:
            break;
    }
}

bool Win32LayeredWindow::createSurface() {
    hdcScreen_ = GetDC(nullptr);
    if (!hdcScreen_) {
        const std::string d = diagWin32("GetDC");
        writeDiag(d);
        lastError_ = L"获取屏幕 DC 失败";
        return false;
    }

    // 按物理像素创建离屏画布（高 DPI 下更大，绘制时按 uiScale 缩放）
    const int surfW = uiPx(static_cast<float>(DesktopPet::kWidth));
    const int surfH = uiPx(static_cast<float>(DesktopPet::kHeight));

    // 自上而下的 32 位 DIB，像素格式与 GDI+ 的 32bppPARGB 一致
    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = surfW;
    bmi.bmiHeader.biHeight = -surfH;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    hbm_ = CreateDIBSection(hdcScreen_, &bmi, DIB_RGB_COLORS, &bits_, nullptr, 0);
    if (!hbm_) {
        const std::string d = diagWin32("CreateDIBSection");
        writeDiag(d);
        lastError_ = L"创建离屏位图失败";
        return false;
    }

    hdcMem_ = CreateCompatibleDC(hdcScreen_);
    if (!hdcMem_) {
        const std::string d = diagWin32("CreateCompatibleDC");
        writeDiag(d);
        lastError_ = L"创建内存 DC 失败";
        return false;
    }
    oldBmp_ = static_cast<HBITMAP>(SelectObject(hdcMem_, hbm_));

    bitmap_.reset(new Gdiplus::Bitmap(
        surfW,
        surfH,
        surfW * 4,
        PixelFormat32bppPARGB,
        static_cast<BYTE*>(bits_)));
    if (bitmap_->GetLastStatus() != Gdiplus::Ok) {
        const std::string d =
            diagGdiPlus("Gdiplus::Bitmap(PARGB)", bitmap_->GetLastStatus());
        writeDiag(d);
        lastError_ = L"GDI+ 位图包装失败";
        return false;
    }
    graphics_.reset(Gdiplus::Graphics::FromImage(bitmap_.get()));
    if (!graphics_) {
        const std::string d = "Graphics::FromImage returned null";
        writeDiag(d);
        lastError_ = L"GDI+ Graphics 创建失败";
        return false;
    }

    graphics_->SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    graphics_->SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality);
    return true;
}

void Win32LayeredWindow::render() {
    if (!hwnd_ || !graphics_ || !hdcMem_) return;

    graphics_->Clear(Gdiplus::Color(0, 0, 0, 0));
    if (const IPetRenderer* renderer = pet_.renderer()) {
        // 设计坐标(340x320) -> 物理像素：整个桌宠画布（含气泡与特效）按 DPI 缩放
        const float s = uiScale();
        if (s != 1.0f) graphics_->ScaleTransform(s, s);
        // 气泡可见安全区：把屏幕边界换算到画布坐标。窗口贴边时透明留白会探出屏幕，
        // 渲染层据此把气泡推进可见区域里（不会跟着跑出屏幕看不见）
        PetFrame f = pet_.frame();
        const int vx = GetSystemMetrics(SM_XVIRTUALSCREEN);
        const int vy = GetSystemMetrics(SM_YVIRTUALSCREEN);
        const int vw = GetSystemMetrics(SM_CXVIRTUALSCREEN);
        const int vh = GetSystemMetrics(SM_CYVIRTUALSCREEN);
        f.safeLeft = static_cast<float>(vx - pos_.x) / s;
        f.safeTop = static_cast<float>(vy - pos_.y) / s;
        f.safeRight = static_cast<float>(vx + vw - pos_.x) / s;
        f.safeBottom = static_cast<float>(vy + vh - pos_.y) / s;
        renderer->drawFrame(*graphics_, f);
        if (s != 1.0f) graphics_->ResetTransform();
    }

    // AC_SRC_ALPHA 要求源位图是预乘 Alpha（32bppPARGB），才能有平滑的半透明边缘
    BLENDFUNCTION blend{};
    blend.BlendOp = AC_SRC_OVER;
    blend.SourceConstantAlpha = 255;
    blend.AlphaFormat = AC_SRC_ALPHA;

    SIZE size{uiPx(static_cast<float>(DesktopPet::kWidth)),
              uiPx(static_cast<float>(DesktopPet::kHeight))};
    POINT src{0, 0};
    UpdateLayeredWindow(hwnd_, hdcScreen_, &pos_, &size,
                        hdcMem_, &src, 0, &blend, ULW_ALPHA);
}

LRESULT CALLBACK Win32LayeredWindow::wndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    Win32LayeredWindow* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
        self = static_cast<Win32LayeredWindow*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    } else {
        self = reinterpret_cast<Win32LayeredWindow*>(
            GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    if (self) return self->handleMessage(hwnd, msg, wp, lp);
    return DefWindowProcW(hwnd, msg, wp, lp);
}

// 注意：创建期消息（WM_NCCREATE/WM_CREATE 等）到达时成员 hwnd_ 仍为 nullptr，
// 必须一律使用系统传入的 hwnd 参数，否则 DefWindowProcW 会返回 1400 导致建窗失败。
LRESULT Win32LayeredWindow::handleMessage(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_TIMER: {
            if (wp == kTimerId) {
                if (plugins_) plugins_->tick(DesktopPet::kTickMs);
                updateAssistant(GetTickCount64());  // 生活小助手（暂停动画时也会提醒）
                updateEmotion();  // v3.5：作息眼皮/节日装扮/当日问候/天气拉取
                if (paused_) {
                    if (pet_.state() != PetState::Exiting) {
                        // 暂停时定格动作，但仍让气泡计时/淡出，不留下卡死的对话框
                        pet_.tickAmbient();
                        render();
                        return 0;
                    }
                    paused_ = false;  // 告别动画必须完整播完
                }
                updateLookAtCursor();   // 让宠物视线/身体微微朝向鼠标
                pet_.tick();
                render();
                if (pet_.exitFinished()) {
                    // 告别动画播完，安静地关闭窗口（不弹任何确认框）
                    DestroyWindow(hwnd);
                }
            }
            return 0;
        }

        case kTrayMsg: {
            const UINT ev = LOWORD(lp);
            if (ev == WM_RBUTTONUP || ev == WM_CONTEXTMENU) {
                showTrayMenu();
            } else if (ev == WM_LBUTTONUP) {
                // 左键点托盘图标：随机说句话
                if (pet_.state() != PetState::Exiting) {
                    sayLine(pickPetPhrase(phraseSeed_++), 2800);
                    render();
                }
            }
            return 0;
        }

        case WM_COMMAND: {
            handleTrayCommand(LOWORD(wp));
            return 0;
        }

        case WM_CLIPBOARDUPDATE:
        case kAppMsgAiDone:
            if (plugins_) plugins_->routeMessage(hwnd, msg, wp, lp);
            return 0;

        case kAppMsgWeatherDone: {
            auto* line = reinterpret_cast<std::wstring*>(lp);
            if (line != nullptr) {
                if (wp == 1) handleWeatherResult(*line);
                delete line;
            }
            return 0;
        }

        case WM_LBUTTONDOWN: {
            if (pet_.state() == PetState::Exiting) return 0;
            if (paused_) paused_ = false;  // 暂停时戳一下宠物就醒来
            const float sc = uiScale();
            const float lx = static_cast<float>(xOf(lp)) / sc;
            const float ly = static_cast<float>(yOf(lp)) / sc;
            if (!pet_.hitTest(lx, ly)) return 0;

            downScreen_ = {xOf(lp) + pos_.x, yOf(lp) + pos_.y};
            downWindow_ = pos_;
            SetCapture(hwnd);

            // v3.5 摸头杀：按在头顶先不定性——横向轻移=抚摸，纵向大位移=拎起，
            // 没怎么动=单击（打开面板）。判定交给后续 WM_MOUSEMOVE / WM_LBUTTONUP。
            // 头部区域取画布上部 66%（立绘本体在画布下半 150~312，其上半是脸/头；
            // 矢量小猫的头也在这个范围里）
            if (ly < DesktopPet::kHeight * 0.66f) {
                pendingPetting_ = true;
                pettingActive_ = false;
                petLastScreenX_ = downScreen_.x;
                return 0;
            }

            // 面板打开后常驻桌面，拖动 / 点击桌宠都不会影响它（两者互相独立）
            dragging_ = true;
            pet_.beginDrag(
                {lx, ly},
                {static_cast<float>(downScreen_.x), static_cast<float>(downScreen_.y)});
            render();
            return 0;
        }

        case WM_MOUSEMOVE: {
            // 摸头判定中：横向轻移进入抚摸，纵向大位移转拎起
            if (pendingPetting_) {
                const int curX = xOf(lp) + pos_.x;
                const int curY = yOf(lp) + pos_.y;
                const int dx = curX - downScreen_.x;
                const int dy = curY - downScreen_.y;
                if (std::abs(dy) > 30 && std::abs(dy) > std::abs(dx)) {
                    // 纵向拖出 30px 以上 = 想把宠物拎起来
                    pendingPetting_ = false;
                    dragging_ = true;
                    const float sc = uiScale();
                    pet_.beginDrag({static_cast<float>(xOf(lp)) / sc,
                                    static_cast<float>(yOf(lp)) / sc},
                                   {static_cast<float>(curX), static_cast<float>(curY)});
                    render();
                    return 0;
                }
                if (std::abs(dx) > 4) {
                    if (!pettingActive_) {
                        pettingActive_ = true;
                        pet_.beginPetting();
                    }
                    const float step =
                        static_cast<float>(curX - petLastScreenX_) / uiScale();
                    petLastScreenX_ = curX;
                    pet_.updatePetting(step);  // 蹭蹭摆动跟着手走
                }
                return 0;
            }
            if (!dragging_) return 0;
            const int curX = xOf(lp) + pos_.x;
            const int curY = yOf(lp) + pos_.y;
            // 按角色本体限制位置（透明留白可探出屏幕）：角色能贴边贴角，又不会拖丢
            int newX = downWindow_.x + (curX - downScreen_.x);
            int newY = downWindow_.y + (curY - downScreen_.y);
            clampWindowToBody(newX, newY);
            // 倾斜角度按设计像素的速度计算，高 DPI 下手感与 100% 一致
            const float dx = static_cast<float>(newX - pos_.x) / uiScale();
            pos_ = {newX, newY};
            pet_.updateDrag(dx);
            render();
            return 0;
        }

        case WM_LBUTTONUP: {
            // 摸头松手：呼噜收尾 + 好感微涨；没摸成 = 当单击（打开面板）
            if (pendingPetting_) {
                pendingPetting_ = false;
                // 先把摸头收尾做完再 ReleaseCapture——主动释放捕获会同步触发
                // WM_CAPTURECHANGED，若先释放，那个分支会抢先把 pettingActive_
                // 清掉，导致呼噜收尾与好感统计整个被跳过
                if (pettingActive_) {
                    pettingActive_ = false;
                    pet_.endPetting();
                    PetProfile& profile = PetProfile::instance();
                    profile.addAffection(1);
                    // 摸头台词：好感的不同阶段换个说法（A2）
                    static const wchar_t* const kPetLines[] = {
                        L"呼噜呼噜…最喜欢你摸我的头啦～",
                        L"呼噜呼噜……再摸一会儿嘛…",
                        L"呜嘿嘿，好舒服呀～",
                        L"毛毛都被你摸顺啦～",
                    };
                    const uint32_t idx = static_cast<uint32_t>(profile.affection()) % 4u;
                    sayLine(kPetLines[idx], 2400);
                    render();
                }
                ReleaseCapture();
                // 没摸成 = 头顶单击：照常打开面板（捕获释放后再开，事件顺序干净）
                if (panel_ && !panel_->visible()) {
                    panel_->showNear(pos_.x, pos_.y);
                }
                render();
                return 0;
            }
            if (!dragging_) return 0;
            dragging_ = false;
            ReleaseCapture();

            const float sc = uiScale();
            const float lx = static_cast<float>(xOf(lp)) / sc;
            const float ly = static_cast<float>(yOf(lp)) / sc;
            const int curX = xOf(lp) + pos_.x;
            const int curY = yOf(lp) + pos_.y;
            const Vec2 local{lx, ly};
            const Vec2 screen{static_cast<float>(curX), static_cast<float>(curY)};

            pet_.endDrag(local, screen);
            const bool moved = std::abs(curX - downScreen_.x) > kDragThreshold ||
                               std::abs(curY - downScreen_.y) > kDragThreshold;
            if (!moved) {
                // 没拖动就判定为单击：只负责「打开」面板；面板打开后会一直留在桌面，
                // 不因点击桌宠而收起（收起请点面板右上角 × 或退出程序）
                if (panel_ && !panel_->visible()) {
                    panel_->showNear(pos_.x, pos_.y);
                }
            }
            render();
            return 0;
        }

        case WM_LBUTTONDBLCLK: {
            if (pet_.state() == PetState::Exiting) return 0;
            if (paused_) paused_ = false;  // 暂停时双击也会唤醒
            // 双击到来时上一次WM_LBUTTONDOWN的捕获还在，先干净地结束拖动
            if (dragging_) {
                dragging_ = false;
                ReleaseCapture();
            }
            pendingPetting_ = false;  // 双击取消摸头判定
            if (pettingActive_) {
                pettingActive_ = false;
                pet_.endPetting();
            }
            if (panel_ && !panel_->visible()) panel_->showNear(pos_.x, pos_.y);
            return 0;
        }

        case WM_RBUTTONUP: {
            if (pet_.state() == PetState::Exiting) return 0;  // 告别中不重复触发
            if (paused_) paused_ = false;  // 右键告别需要动画正常运行
            if (panel_) panel_->hide();
            const float sc = uiScale();
            const Vec2 local{static_cast<float>(xOf(lp)) / sc,
                             static_cast<float>(yOf(lp)) / sc};
            const Vec2 screen{static_cast<float>(xOf(lp) + pos_.x),
                              static_cast<float>(yOf(lp) + pos_.y)};
            pet_.rightTap(local, screen);
            return 0;
        }

        case WM_CAPTURECHANGED:
            // 例如 Alt+Tab 抢走鼠标捕获时，把拖动/摸头状态复位
            if (dragging_) {
                dragging_ = false;
                pet_.endDrag({0.0f, 0.0f},
                             {static_cast<float>(pos_.x), static_cast<float>(pos_.y)});
                render();
            }
            pendingPetting_ = false;
            if (pettingActive_) {
                pettingActive_ = false;
                pet_.endPetting();
            }
            return 0;

        case WM_ERASEBKGND:
            return TRUE;

        case WM_DESTROY:
            KillTimer(hwnd, kTimerId);
            RemoveClipboardFormatListener(hwnd);
            if (panel_) panel_->hide();
            if (plugins_) plugins_->shutdown();
            removeTrayIcon();
            PostQuitMessage(0);
            return 0;

        default:
            return DefWindowProcW(hwnd, msg, wp, lp);
    }
}

int Win32LayeredWindow::run() {
    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return static_cast<int>(msg.wParam);
}

}  // namespace pet
