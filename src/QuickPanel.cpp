#include "QuickPanel.h"

#include "DesktopPet.h"
#include "PetWords.h"
#include "Win32LayeredWindow.h"

#include <shlobj.h>

#include <algorithm>
#include <cwchar>
#include <cstdio>
#include <string>

namespace pet {
namespace {

const wchar_t* kPanelClass = L"DesktopPetQuickPanel";
constexpr UINT_PTR kPanelTimerId = 1;
constexpr UINT_PTR kPanelPaintIntervalMs = 120;  // 轮询外部点击 / Esc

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
    if (hour >= 5 && hour < 9) return L"早安，主人～";
    if (hour >= 9 && hour < 12) return L"上午好，主人～";
    if (hour >= 12 && hour < 14) return L"中午好，主人～";
    if (hour >= 14 && hour < 18) return L"下午好，主人～";
    if (hour >= 18 && hour < 23) return L"晚上好，主人～";
    return L"夜深了，主人～";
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
void QuickPanel::loadTasks() {
    tasks_.clear();
    taskDone_.clear();
    const std::wstring path = dataDir_ + L"\\tasks.txt";
    if (!fileExists(path)) {
        writeTextFile(path,
                      L"喝够 8 杯水\r\n"
                      L"专注学习或工作 2 小时\r\n"
                      L"背 10 个英文单词\r\n"
                      L"23:00 前上床休息\r\n");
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
        tasks_.push_back(line);
        taskDone_.push_back(done);
    }
}

void QuickPanel::saveTasks() {
    std::wstring out;
    for (size_t i = 0; i < tasks_.size(); ++i) {
        const bool done = i < taskDone_.size() && taskDone_[i];
        out += done ? L"[x] " : L"";
        out += tasks_[i];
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
    m.avatar = avatar_.get();
    SYSTEMTIME st{};
    GetLocalTime(&st);
    m.greeting = greetingForHour(st.wHour);
    m.dateLine = todayLine();
    m.tasks = tasks_;
    m.taskDone = taskDone_;
    m.waterOn = host_->waterReminderOn_;
    m.sitOn = host_->sitReminderOn_;
    m.focusOn = host_->focusEndMs_ != 0;
    const uint64_t now = GetTickCount64();
    m.focusRemainSec = m.focusOn && host_->focusEndMs_ > now
                           ? static_cast<int>((host_->focusEndMs_ - now) / 1000)
                           : 0;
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
    }
    m.wordTotal = static_cast<int>(count);
    m.knownCount = std::min<int>(static_cast<int>(known_.size()), m.wordTotal);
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

    // 同一位置切换页面高度时保持底边不动，看起来更稳
    if (visible_ && height_ > 0 && height_ != h) {
        posY_ += height_ - h;
    }
    width_ = w;
    height_ = h;
    posX_ = std::clamp(posX_, static_cast<int>(wa.left) + 8,
                       std::max(static_cast<int>(wa.left) + 8,
                                static_cast<int>(wa.right) - width_ - 8));
    posY_ = std::clamp(posY_, static_cast<int>(wa.top) + 8,
                       std::max(static_cast<int>(wa.top) + 8,
                                static_cast<int>(wa.bottom) - height_ - 8));

    ensureSurface(w, h);
    if (!graphics_) return;
    graphics_->Clear(Gdiplus::Color(0, 0, 0, 0));
    renderQuickPanel(*graphics_, w, h, model, hits_);

    BLENDFUNCTION blend{};
    blend.BlendOp = AC_SRC_OVER;
    blend.SourceConstantAlpha = 255;
    blend.AlphaFormat = AC_SRC_ALPHA;
    POINT dst{posX_, posY_};
    SIZE size{w, h};
    POINT src{0, 0};
    UpdateLayeredWindow(hwnd_, hdcScreen_, &dst, &size, hdcMem_, &src, 0, &blend,
                        ULW_ALPHA);
}

void QuickPanel::showNear(int petX, int petY) {
    if (!hwnd_) return;

    loadTasks();
    loadKnown();
    view_ = PanelView::Home;
    hoverId_ = kPanelNone;

    // 先量尺寸，好把面板放到宠物左上方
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
    int x = petX + DesktopPet::kWidth / 2 + 70 - w;
    int y = petY + 28 - h;  // 悬在宠物窗口上方，别挡住桌宠自己的气泡
    if (x < static_cast<int>(wa.left) + 8) {
        x = petX + DesktopPet::kWidth / 2 - 70;  // 左边放不下就放右侧
    }
    x = std::clamp(x, static_cast<int>(wa.left) + 8,
                   std::max(static_cast<int>(wa.left) + 8,
                            static_cast<int>(wa.right) - w - 8));
    y = std::clamp(y, static_cast<int>(wa.top) + 8,
                   std::max(static_cast<int>(wa.top) + 8,
                            static_cast<int>(wa.bottom) - h - 8));
    posX_ = x;
    posY_ = y;
    width_ = w;
    height_ = h;

    visible_ = true;
    shownAtMs_ = GetTickCount64();
    lastCountdownPaintMs_ = shownAtMs_;
    paint();
    // NOACTIVATE 窗口：不抢键盘焦点，只是显示在最上层
    ShowWindow(hwnd_, SW_SHOWNOACTIVATE);
}

void QuickPanel::hide() {
    if (!visible_) return;
    visible_ = false;
    hoverId_ = kPanelNone;
    trackingMouse_ = false;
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
        hide();
        petSay(L"微信启动啦，去聊天吧～", 2200);
    } else {
        petSay(L"没找到微信呢，确认一下安装位置吧～", 2800);
    }
}

void QuickPanel::openTasksInNotepad() {
    const std::wstring path = dataDir_ + L"\\tasks.txt";
    if (!fileExists(path)) loadTasks();
    const std::wstring cmd = L"\"" + path + L"\"";
    ShellExecuteW(nullptr, L"open", L"notepad.exe", cmd.c_str(), nullptr,
                  SW_SHOWNORMAL);
    hide();
    petSay(L"改完保存，再点我就同步啦～", 2600);
}

void QuickPanel::handleClick(int id) {
    if (!host_) return;
    if (id == kPanelNone) return;

    if (id == kPanelBack) {
        view_ = PanelView::Home;
        hoverId_ = kPanelNone;
        paint();
        return;
    }

    switch (id) {
        case kPanelWeChat:
            launchWeChat();
            return;
        case kPanelTasks:
            loadTasks();
            view_ = PanelView::Tasks;
            hoverId_ = kPanelNone;
            paint();
            return;
        case kPanelReminders:
            view_ = PanelView::Reminders;
            hoverId_ = kPanelNone;
            paint();
            return;
        case kPanelWord:
            loadKnown();
            pickWord();
            view_ = PanelView::Word;
            hoverId_ = kPanelNone;
            paint();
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
        case kPanelFocus:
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
        case kPanelWordNext:
            pickWord();
            paint();
            return;
        case kPanelWordKnown: {
            std::size_t count = 0;
            const WordEntry* words = wordList(count);
            std::wstring learned;
            if (count > 0 && wordIndex_ < count) {
                learned = words[wordIndex_].word;
                if (std::find(known_.begin(), known_.end(), learned) == known_.end()) {
                    known_.push_back(learned);
                    saveKnown();
                }
            }
            pickWord();
            petCheer();
            petSay(L"记住 " + learned + L" 啦，你真棒！", 2800);
            paint();
            return;
        }
        default:
            break;
    }

    // 今日任务行：打勾 / 取消
    if (id >= kPanelTaskRowBase && id < kPanelTaskRowBase + 6) {
        const size_t idx = static_cast<size_t>(id - kPanelTaskRowBase);
        if (idx < tasks_.size()) {
            if (idx >= taskDone_.size()) taskDone_.resize(tasks_.size(), false);
            const bool nowDone = !taskDone_[idx];
            taskDone_[idx] = nowDone;
            saveTasks();
            int done = 0;
            for (bool d : taskDone_) done += d ? 1 : 0;
            if (nowDone) {
                petCheer();
                if (done == static_cast<int>(tasks_.size())) {
                    petSay(L"今日任务全部完成啦，太厉害啦！", 3400);
                } else {
                    petSay(L"完成一项任务，真棒！还剩 " +
                               std::to_wstring(static_cast<int>(tasks_.size()) - done) +
                               L" 项",
                           2600);
                }
            }
            paint();
        }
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
                // 不抢焦点，所以用全局状态判断「点空白 / 按 Esc」收起
                if (GetAsyncKeyState(VK_ESCAPE) & 0x8000) {
                    hide();
                    return 0;
                }
                if (GetAsyncKeyState(VK_LBUTTON) & 0x8000) {
                    POINT cur{};
                    GetCursorPos(&cur);
                    RECT rc{};
                    GetWindowRect(hwnd, &rc);
                    if (!PtInRect(&rc, cur)) {
                        hide();
                        return 0;
                    }
                }
                const uint64_t now = GetTickCount64();
                const bool hasCountdown =
                    view_ == PanelView::Reminders ||
                    (view_ == PanelView::Home && host_ &&
                     (host_->quickReminderMs_ != 0 || host_->focusEndMs_ != 0));
                if (hasCountdown && now - lastCountdownPaintMs_ >= 450) {
                    lastCountdownPaintMs_ = now;
                    paint();  // 刷新倒计时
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
            if (LOWORD(lp) == HTCLIENT && hoverId_ != kPanelNone) {
                SetCursor(LoadCursor(nullptr, IDC_HAND));
                return TRUE;
            }
            break;

        case WM_LBUTTONUP: {
            const int x = static_cast<short>(LOWORD(lp));
            const int y = static_cast<short>(HIWORD(lp));
            for (const PanelHit& h : hits_) {
                if (h.contains(static_cast<float>(x), static_cast<float>(y))) {
                    handleClick(h.id);
                    break;
                }
            }
            return 0;
        }

        case WM_KEYDOWN:
            if (wp == VK_ESCAPE) {
                hide();
                return 0;
            }
            break;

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
