#include "QuickPanel.h"

#include "BuiltinPlugins.h"
#include "DesktopPet.h"
#include "FileUtil.h"
#include "HttpUtil.h"
#include "InputBox.h"
#include "PetWords.h"
#include "UiScale.h"
#include "Win32LayeredWindow.h"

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

// ---- v3.6 任务行解析 ----
// 任务行格式：[x] 任务内容 |action |daily |at=HH:MM（标签可任意顺序、可省略）
struct ParsedTask {
    std::wstring text;
    bool done = false;
    int action = kTaskActionNone;
    bool daily = false;
    int atMinute = -1;
};

// "18:30" / "8:05"（也接受全角冒号）→ 当天第几分钟；失败返回 -1
int parseClock(const std::wstring& raw) {
    std::wstring s = raw;
    for (wchar_t& c : s) {
        if (c == L'：') c = L':';
    }
    const size_t colon = s.find(L':');
    if (colon == std::wstring::npos || colon == 0 || colon + 1 >= s.size()) return -1;
    for (size_t i = 0; i < s.size(); ++i) {
        if (i == colon) continue;
        if (s[i] < L'0' || s[i] > L'9') return -1;
    }
    if (colon > 2 || s.size() - colon - 1 > 2) return -1;
    const int h = std::stoi(s.substr(0, colon));
    const int m = std::stoi(s.substr(colon + 1));
    if (h < 0 || h > 23 || m < 0 || m > 59) return -1;
    return h * 60 + m;
}

bool parseTaskLine(const std::wstring& raw, ParsedTask& out) {
    std::wstring line = trim(raw);
    if (line.empty()) return false;
    bool done = false;
    if (line.size() >= 4 && line[0] == L'[' &&
        (line[1] == L'x' || line[1] == L'X') && line[2] == L']') {
        done = true;
        line = trim(line.substr(3));
    }
    if (line.empty()) return false;
    bool daily = false;
    int at = -1;
    int action = kTaskActionNone;
    for (;;) {
        const size_t bar = line.find_last_of(L'|');
        if (bar == std::wstring::npos) break;
        const std::wstring tag = trim(line.substr(bar + 1));
        std::wstring lower = tag;
        for (wchar_t& c : lower) {
            if (c >= L'A' && c <= L'Z') c += L'a' - L'A';
        }
        bool consumed = true;
        if (const int a = actionFromTag(lower); a != kTaskActionNone) {
            action = a;
        } else if (lower == L"daily" || tag == L"每日" || tag == L"每天") {
            daily = true;
        } else if (lower.rfind(L"at=", 0) == 0) {
            const int m = parseClock(tag.substr(3));
            if (m < 0) {
                consumed = false;
            } else {
                at = m;
            }
        } else {
            consumed = false;
        }
        if (!consumed) break;
        line = trim(line.substr(0, bar));
    }
    if (line.empty()) return false;
    if (action == kTaskActionNone) action = inferAction(line);
    out.text = line;
    out.done = done;
    out.action = action;
    out.daily = daily;
    out.atMinute = at;
    return true;
}

int todayYmdLocal() {
    SYSTEMTIME st{};
    GetLocalTime(&st);
    return st.wYear * 10000 + st.wMonth * 100 + st.wDay;
}

// 把任务还原成可编辑文本（不含完成标记，带全部标签）
std::wstring taskToEditableText(const std::wstring& text, int action, bool daily, int at) {
    std::wstring out = text;
    if (const wchar_t* tag = actionToTag(action)) {
        out += L" |";
        out += tag;
    }
    if (daily) out += L" |daily";
    if (at >= 0) {
        wchar_t buf[24]{};
        std::swprintf(buf, 24, L" |at=%02d:%02d", at / 60, at % 60);
        out += buf;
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
    loadPanelSize();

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
    loadShortcuts();
    pickWord();
    SetTimer(hwnd_, kPanelTimerId, kPanelPaintIntervalMs, nullptr);
    return true;
}

void QuickPanel::loadAssets() {
    // 侧栏品牌标：直接用资源里的应用图标（灯塔光锥，id=101），
    // 与 exe / 托盘 / 桌面快捷方式的品牌形象统一
    if (HICON ico = static_cast<HICON>(
            LoadImageW(hInst_, MAKEINTRESOURCEW(101), IMAGE_ICON, 64, 64,
                       LR_DEFAULTCOLOR))) {
        std::unique_ptr<Gdiplus::Bitmap> brand(Gdiplus::Bitmap::FromHICON(ico));
        DestroyIcon(ico);
        if (brand && brand->GetLastStatus() == Gdiplus::Ok) {
            avatar_.reset(brand.release());
            return;
        }
    }
    // 兜底：资源图标取不到时退回宠物头像裁剪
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
    taskDaily_.clear();
    taskAt_.clear();
    const std::wstring path = dataDir_ + L"\\tasks.txt";
    if (!fileExists(path)) {
        writeTextFile(path,
                      L"喝够 8 杯水 |water |daily\r\n"
                      L"专注工作 2 小时 |focus |daily\r\n"
                      L"背 10 个英文单词 |word\r\n"
                      L"回复微信消息 |wechat\r\n"
                      L"23:00 前上床休息 |sleep\r\n");
    }
    for (const std::wstring& raw : splitLines(readTextFile(path))) {
        ParsedTask p;
        if (!parseTaskLine(raw, p)) continue;
        tasks_.push_back(p.text);
        taskDone_.push_back(p.done);
        taskAction_.push_back(p.action);
        taskDaily_.push_back(p.daily);
        taskAt_.push_back(p.atMinute);
    }
    resetDailyIfNewDay();
}

void QuickPanel::resetDailyIfNewDay() {
    const int today = todayYmdLocal();
    const std::wstring path = dataDir_ + L"\\daily_day.txt";
    const std::wstring saved = trim(readTextFile(path));
    int last = 0;
    try {
        if (!saved.empty()) last = std::stoi(saved);
    } catch (...) {
        last = 0;
    }
    if (last == today) return;
    // 跨天：每日任务的完成状态清零（普通任务保持原样）
    bool changed = false;
    const size_t n = tasks_.size();
    if (taskDaily_.size() < n) taskDaily_.resize(n, false);
    if (taskDone_.size() < n) taskDone_.resize(n, false);
    for (size_t i = 0; i < n; ++i) {
        if (taskDaily_[i] && taskDone_[i]) {
            taskDone_[i] = false;
            changed = true;
        }
    }
    if (changed) saveTasks();
    writeTextFile(path, std::to_wstring(today));
}

void QuickPanel::saveTasks() {
    std::wstring out;
    for (size_t i = 0; i < tasks_.size(); ++i) {
        const bool done = i < taskDone_.size() && taskDone_[i];
        const int action = i < taskAction_.size() ? taskAction_[i] : kTaskActionNone;
        const bool daily = i < taskDaily_.size() && taskDaily_[i];
        const int at = i < taskAt_.size() ? taskAt_[i] : -1;
        out += done ? L"[x] " : L"";
        out += taskToEditableText(tasks_[i], action, daily, at);
        out += L"\r\n";
    }
    writeTextFile(dataDir_ + L"\\tasks.txt", out);
}

// ---- 自定义快捷入口 ----
void QuickPanel::loadShortcuts() {
    shortcuts_.clear();
    const std::wstring path = dataDir_ + L"\\shortcuts.txt";
    if (!fileExists(path)) return;
    for (const std::wstring& raw : splitLines(readTextFile(path))) {
        const std::wstring line = trim(raw);
        if (line.empty()) continue;
        const size_t tab = line.find(L'\t');
        PanelShortcut sc;
        if (tab == std::wstring::npos) {
            sc.target = line;
            sc.name = line;
        } else {
            sc.name = trim(line.substr(0, tab));
            sc.target = trim(line.substr(tab + 1));
        }
        if (sc.target.empty()) continue;
        if (sc.name.empty()) sc.name = sc.target;
        shortcuts_.push_back(sc);
    }
}

void QuickPanel::saveShortcuts() {
    std::wstring out;
    for (const PanelShortcut& sc : shortcuts_) {
        out += sc.name;
        out += L'\t';
        out += sc.target;
        out += L"\r\n";
    }
    writeTextFile(dataDir_ + L"\\shortcuts.txt", out);
}

// ---- v3.6：面板内新建 / 编辑任务 ----
void QuickPanel::addTaskInteractive() {
    std::wstring input;
    const std::wstring label =
        L"写下任务内容，行尾可加标签：\n"
        L"动作：|focus |word |wechat |browse\n"
        L"      |break |sleep |water |note\n"
        L"|daily 每天重置 · |at=18:30 到点提醒";
    if (!showInputBoxEx(nullptr, L"新建任务", label, L"", 100, input)) return;
    ParsedTask p;
    if (!parseTaskLine(input, p)) {
        petSay(L"内容是空的，没有添加哦", 2000);
        return;
    }
    tasks_.push_back(p.text);
    taskDone_.push_back(false);
    taskAction_.push_back(p.action);
    taskDaily_.push_back(p.daily);
    taskAt_.push_back(p.atMinute);
    saveTasks();
    // 滚到末尾，让新任务立刻看得见（paint 里会再钳制到合法范围）
    taskScroll_ = static_cast<int>(tasks_.size());
    petSay(L"已添加任务", 1800);
}

void QuickPanel::editTask(size_t index) {
    if (index >= tasks_.size()) return;
    const std::wstring initial = taskToEditableText(
        tasks_[index], index < taskAction_.size() ? taskAction_[index] : kTaskActionNone,
        index < taskDaily_.size() && taskDaily_[index],
        index < taskAt_.size() ? taskAt_[index] : -1);
    std::wstring input;
    const std::wstring label =
        L"修改任务内容；清空后点确定 = 删除\n"
        L"标签：|daily 每天重复 · |at=18:30 提醒\n"
        L"动作：|focus |word |wechat 等";
    if (!showInputBoxEx(nullptr, L"编辑任务", label, initial, 100, input)) return;
    if (trim(input).empty()) {
        tasks_.erase(tasks_.begin() + static_cast<std::ptrdiff_t>(index));
        if (index < taskDone_.size()) taskDone_.erase(taskDone_.begin() + index);
        if (index < taskAction_.size()) taskAction_.erase(taskAction_.begin() + index);
        if (index < taskDaily_.size()) taskDaily_.erase(taskDaily_.begin() + index);
        if (index < taskAt_.size()) taskAt_.erase(taskAt_.begin() + index);
        saveTasks();
        petSay(L"已删除这条任务", 2000);
        return;
    }
    ParsedTask p;
    if (!parseTaskLine(input, p)) return;
    const bool wasDone = index < taskDone_.size() && taskDone_[index];
    tasks_[index] = p.text;
    if (taskDone_.size() <= index) taskDone_.resize(index + 1, false);
    taskDone_[index] = wasDone;  // 编辑内容不改变完成状态
    if (taskAction_.size() <= index) taskAction_.resize(index + 1, kTaskActionNone);
    taskAction_[index] = p.action;
    if (taskDaily_.size() <= index) taskDaily_.resize(index + 1, false);
    taskDaily_[index] = p.daily;
    if (taskAt_.size() <= index) taskAt_.resize(index + 1, -1);
    taskAt_[index] = p.atMinute;
    saveTasks();
    petSay(L"已保存修改", 1800);
}

// ---- v3.6：自定义快捷入口 ----
void QuickPanel::addShortcut() {
    if (shortcuts_.size() >= 12) {
        petSay(L"自定义入口最多 12 个，先移除一个再加吧", 2600);
        return;
    }
    std::wstring name;
    if (!showInputBoxEx(nullptr, L"添加快捷入口", L"给这个入口起个名字（显示在按钮下方）",
                        L"", 12, name)) {
        return;
    }
    name = trim(name);
    std::wstring target;
    const std::wstring label =
        L"输入要打开的程序、文件夹或网址\n"
        L"例：C:\\Windows\\notepad.exe · D:\\资料 · https://github.com";
    if (!showInputBoxEx(nullptr, L"添加快捷入口", label, L"", 260, target)) return;
    target = trim(target);
    if (target.size() >= 2 && target.front() == L'"' && target.back() == L'"') {
        target = trim(target.substr(1, target.size() - 2));
    }
    if (target.empty()) return;
    wchar_t expanded[1024]{};
    const DWORD n = ExpandEnvironmentStringsW(target.c_str(), expanded, 1024);
    if (n > 0 && n <= 1024) target = expanded;
    if (name.empty()) {
        std::wstring base = target;
        while (base.size() > 1 && (base.back() == L'\\' || base.back() == L'/')) {
            base.pop_back();
        }
        const size_t slash = base.find_last_of(L"\\/");
        if (slash != std::wstring::npos && slash + 1 < base.size()) base = base.substr(slash + 1);
        name = base.empty() ? L"入口" : base;
    }
    shortcuts_.push_back({name, target});
    saveShortcuts();
    petSay(L"已添加快捷入口「" + name + L"」", 2200);
}

void QuickPanel::deleteShortcut(size_t index) {
    if (index >= shortcuts_.size()) return;
    const std::wstring name = shortcuts_[index].name;
    shortcuts_.erase(shortcuts_.begin() + static_cast<std::ptrdiff_t>(index));
    saveShortcuts();
    petSay(L"已移除快捷入口「" + name + L"」", 2000);
}

void QuickPanel::launchShortcut(size_t index) {
    if (index >= shortcuts_.size()) return;
    const PanelShortcut& sc = shortcuts_[index];
    if (shellOpen(sc.target)) {
        petSay(L"已打开「" + sc.name + L"」", 2200);
    } else {
        petSay(L"没能打开「" + sc.name + L"」，检查一下路径还在不在", 3000);
    }
}

// ---- v3.6：任务到点提醒 & 今日小结数据 ----
void QuickPanel::checkTaskReminders() {
    if (!host_ || tasks_.empty()) return;
    SYSTEMTIME st{};
    GetLocalTime(&st);
    const int ymd = st.wYear * 10000 + st.wMonth * 100 + st.wDay;
    if (ymd != firedTaskYmd_) {
        firedTaskYmd_ = ymd;
        firedTaskKeys_.clear();
    }
    const int minuteNow = st.wHour * 60 + st.wMinute;
    std::wstring due;
    for (size_t i = 0; i < tasks_.size(); ++i) {
        const int at = i < taskAt_.size() ? taskAt_[i] : -1;
        if (at < 0 || at != minuteNow) continue;
        if (i < taskDone_.size() && taskDone_[i]) continue;
        const std::wstring key = std::to_wstring(ymd) + L"|" + tasks_[i];
        if (std::find(firedTaskKeys_.begin(), firedTaskKeys_.end(), key) !=
            firedTaskKeys_.end()) {
            continue;
        }
        if (firedTaskKeys_.size() >= 64) firedTaskKeys_.erase(firedTaskKeys_.begin());
        firedTaskKeys_.push_back(key);
        if (!due.empty()) due += L"、";
        due += tasks_[i];
    }
    if (due.empty()) return;
    host_->playChime();
    host_->pet_.say(L"任务提醒：" + due, 4200);
    host_->render();
}

void QuickPanel::taskCounts(int& done, int& total) const {
    total = static_cast<int>(tasks_.size());
    done = 0;
    for (bool d : taskDone_) {
        if (d) ++done;
    }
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
    m.userCardW = userCardW();   // 用户拖拽出的尺寸：布局随尺寸自由变换
    m.userCardH = userCardH();
    m.hoverEdge = hoverEdge_;    // 悬停边缘高亮提示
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
        t.daily = i < taskDaily_.size() && taskDaily_[i];
        t.atMinute = i < taskAt_.size() ? taskAt_[i] : -1;
        m.tasks.push_back(t);
    }
    m.taskScroll = taskScroll_;
    m.shortcuts = shortcuts_;
    m.waterOn = host_->waterReminderOn_;
    m.sitOn = host_->sitReminderOn_;
    m.focusOn = host_->focusEndMs_ != 0;
    const uint64_t now = GetTickCount64();
    m.focusRemainSec = m.focusOn && host_->focusEndMs_ > now
                           ? static_cast<int>((host_->focusEndMs_ - now) / 1000)
                           : 0;
    m.focusMinutes = host_->settings_.focusMinutes;
    m.waterMinutes = host_->settings_.waterMinutes;
    m.sitMinutes = host_->settings_.sitMinutes;
    m.chimeOn = host_->settings_.chimeOn;
    m.focusTotalSec =
        m.focusOn && host_->focusTotalMs_ > 0
            ? static_cast<int>(host_->focusTotalMs_ / 1000)
            : host_->settings_.focusMinutes * 60;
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

    // 插件注入：倒计时 / 打卡 / 监控数据 + 可开关插件列表（只列 toggleable 的）
    if (host_->plugins() != nullptr) {
        host_->plugins()->fillPanelModel(m);
        PluginHost& ph = *host_->plugins();
        IPetPlugin* sm = ph.find(L"sysmon");
        m.sysmonOn = sm != nullptr && sm->enabled();
        for (size_t i = 0; i < ph.count(); ++i) {
            IPetPlugin* p = ph.at(i);
            if (p == nullptr || !p->toggleable()) continue;
            PanelModel::PluginRow row;
            row.icon = p->icon();
            row.name = p->name();
            row.desc = p->desc();
            row.enabled = p->enabled();
            row.pluginIndex = i;
            m.plugins.push_back(row);
        }
    }
    m.drawerOpen = drawerOpen_;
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

void QuickPanel::clampPanelPos(const RECT& wa) {
    // 半隐藏：面板可以拖出屏幕，但至少留一条「把手」露在外面，随时能拖回来
    const int strip = uiPx(56.0f);
    const int minX = static_cast<int>(wa.left) - width_ + strip;
    const int maxX = std::max(minX, static_cast<int>(wa.right) - strip);
    const int minY = static_cast<int>(wa.top) - height_ + strip;
    const int maxY = std::max(minY, static_cast<int>(wa.bottom) - strip);
    posX_ = std::clamp(posX_, minX, maxX);
    targetPosY_ = std::clamp(targetPosY_, minY, maxY);
}

void QuickPanel::paint() {
    if (!hwnd_ || !hdcScreen_) return;

    // 跨天（程序开着过了零点）：重载任务，让「每日」任务自动刷新
    {
        const int ymd = todayYmdLocal();
        if (ymd != lastPaintYmd_) {
            lastPaintYmd_ = ymd;
            loadTasks();
        }
    }

    PanelModel model;
    buildModel(model);
    // 任务列表滚动位置钳制在当前可视行数范围内（概览与任务页共用）
    if (model.view == PanelView::Tasks || model.view == PanelView::Overview) {
        const int rows = panelTaskVisibleRows(model);
        const int maxScroll = std::max(0, static_cast<int>(tasks_.size()) - rows);
        taskScroll_ = std::clamp(taskScroll_, 0, maxScroll);
        model.taskScroll = taskScroll_;
    }
    const uint64_t now = GetTickCount64();
    if (rippleActive_) {
        const float t = static_cast<float>(now - rippleStartMs_) /
                        static_cast<float>(kPanelRippleMs);
        model.rippleT = std::min(t, 0.98f);
    }

    // 量出页面尺寸：probe 也要跑一遍完整渲染（很贵），所以按签名缓存——
    // 只有页面 / 任务数 / 用户尺寸 / 倒计时横幅变化时才需要重新量
    int w = 0, h = 0;
    const int sigView = static_cast<int>(model.view);
    const size_t sigTasks = model.tasks.size();
    const size_t sigShortcuts = model.shortcuts.size();
    const float sigW = userCardW();
    const float sigH = userCardH();
    const bool sigBanner = !model.countdownLine.empty();
    if (sigView != sizeSigView_ || sigTasks != sizeSigTasks_ ||
        sigShortcuts != sizeSigShortcuts_ || sigW != sizeSigW_ || sigH != sizeSigH_ ||
        sigBanner != sizeSigBanner_) {
        Gdiplus::Bitmap probe(4, 4, PixelFormat32bppARGB);
        Gdiplus::Graphics pg(&probe);
        std::vector<PanelHit> dummy;
        renderQuickPanel(pg, w, h, model, dummy);
        if (w <= 0 || h <= 0) return;
        sizeSigView_ = sigView;
        sizeSigTasks_ = sigTasks;
        sizeSigShortcuts_ = sigShortcuts;
        sizeSigW_ = sigW;
        sizeSigH_ = sigH;
        sizeSigBanner_ = sigBanner;
    } else {
        w = width_;
        h = height_;
    }

    RECT wa{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);

    // 同一位置切换页面高度时保持底边不动（用旧 height_ 比较，width_/height_ 在补偿后更新）
    if (visible_ && height_ > 0 && height_ != h && !resizing_) {
        targetPosY_ += height_ - h;
    }
    width_ = w;
    height_ = h;
    clampPanelPos(wa);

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
        drawY = targetPosY_ + static_cast<int>(std::lround((1.0f - e) * 9.0f * uiScale()));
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

void QuickPanel::loadPanelSize() {
    // panel_size.txt: "宽,高"（卡片 design 单位）。旧的 panel_scale.txt（等比缩放/档位）不再读取
    const std::wstring text = trim(readTextFile(dataDir_ + L"\\panel_size.txt"));
    if (text.empty()) return;
    const size_t comma = text.find(L',');
    if (comma == std::wstring::npos) return;
    try {
        const float w = std::stof(text.substr(0, comma));
        const float h = std::stof(text.substr(comma + 1));
        setUserCardSize(w, h);  // 内部 clamp 到 400~900 × 340~1000
    } catch (...) {
    }
}

void QuickPanel::savePanelSize() {
    if (dataDir_.empty()) return;
    wchar_t buf[48]{};
    std::swprintf(buf, 48, L"%.0f,%.0f", userCardW(), userCardH());
    writeTextFile(dataDir_ + L"\\panel_size.txt", buf);
}

// 卡片边缘判定：返回位组合（1左 2右 4上 8下）。边缘带为卡片边框内外共 ~5 物理像素
int QuickPanel::edgeAt(int x, int y) const {
    if (width_ <= 0 || height_ <= 0) return 0;
    const float pad = 14.0f * uiScale();
    constexpr float kTol = 5.0f;  // 边缘判定容差（物理像素）
    const float L = pad, R = static_cast<float>(width_) - pad;
    const float T = pad, B = static_cast<float>(height_) - pad;
    if (x < L - kTol || x > R + kTol || y < T - kTol || y > B + kTol) return 0;
    int e = 0;
    if (x <= L + kTol) e |= 1;
    if (x >= R - kTol) e |= 2;
    if (y <= T + kTol) e |= 4;
    if (y >= B - kTol) e |= 8;
    return e;
}

// 拖拽中：按光标位移更新尺寸；左/上边缘同步移动窗口保持对边不动；角落保持高宽比
void QuickPanel::applyResize(POINT cur) {
    const float sc = uiScale();
    const float dx = (static_cast<float>(cur.x) - static_cast<float>(resizeCursorStart_.x)) / sc;
    const float dy = (static_cast<float>(cur.y) - static_cast<float>(resizeCursorStart_.y)) / sc;
    float newW = resizeStartW_;
    float newH = resizeStartH_;
    const bool horizontal = (resizeEdges_ & 3) != 0;
    const bool vertical = (resizeEdges_ & 12) != 0;
    if (resizeEdges_ & 2) newW = resizeStartW_ + dx;
    if (resizeEdges_ & 1) newW = resizeStartW_ - dx;
    if (horizontal && vertical) {
        // 角落：整体等比缩放
        newH = newW * resizeRatio_;
    } else {
        if (resizeEdges_ & 8) newH = resizeStartH_ + dy;
        if (resizeEdges_ & 4) newH = resizeStartH_ - dy;
    }
    // 不能拖出屏幕工作区
    RECT wa{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
    const float maxW = (static_cast<float>(wa.right - wa.left) - 2.0f * 14.0f * sc) / sc;
    const float maxH = (static_cast<float>(wa.bottom - wa.top) - 2.0f * 14.0f * sc) / sc;
    setUserCardSize(std::min(newW, maxW), std::min(newH, maxH));

    int wx = resizeStartWinX_;
    int wy = resizeStartWinY_;
    if (resizeEdges_ & 1) {
        wx = resizeStartWinX_ +
             static_cast<int>(std::lround((resizeStartW_ - userCardW()) * sc));
    }
    if (resizeEdges_ & 4) {
        wy = resizeStartWinY_ +
             static_cast<int>(std::lround((resizeStartH_ - userCardH()) * sc));
    }
    posX_ = wx;
    targetPosY_ = wy;
    paint();  // paint 内部会把位置夹回工作区
}

void QuickPanel::showNear(int petX, int petY) {
    if (!hwnd_) return;

    loadTasks();
    loadKnown();
    loadShortcuts();
    view_ = PanelView::Overview;
    hoverId_ = kPanelNone;
    pressId_ = kPanelNone;
    rippleActive_ = false;
    draggingPanel_ = false;
    dragMoved_ = false;
    taskScroll_ = 0;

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
    // 手动位置（含贴边半隐藏）用「留把手」范围；自动摆放仍要求完整落在工作区
    const int strip = uiPx(56.0f);
    const int minX = static_cast<int>(wa.left) - w + strip;
    const int maxX = std::max(minX, static_cast<int>(wa.right) - strip);
    const int minY = static_cast<int>(wa.top) - h + strip;
    const int maxY = std::max(minY, static_cast<int>(wa.bottom) - strip);
    const int petW = uiPx(DesktopPet::kBodyRight - DesktopPet::kBodyLeft);
    const int petH = uiPx(DesktopPet::kBodyBottom - DesktopPet::kBodyTop);
    const int bodyX = petX + uiPx(DesktopPet::kBodyLeft);
    const int bodyY = petY + uiPx(DesktopPet::kBodyTop);

    int x = 0, y = 0;
    bool placedAtManual = false;
    // 1) 用户手动拖过位置：还在允许范围内、并且没压到桌宠，就留在原地
    if (manualPos_) {
        const int mx = std::clamp(manualX_, minX, maxX);
        const int my = std::clamp(manualY_, minY, maxY);
        // 半隐藏状态（探出屏幕）不做压宠检查：露出来的只有一条把手，随取随用
        const bool tucked = mx < static_cast<int>(wa.left) ||
                            mx + w > static_cast<int>(wa.right) ||
                            my < static_cast<int>(wa.top) ||
                            my + h > static_cast<int>(wa.bottom);
        if (tucked || overlapArea(mx, my, w, h, bodyX, bodyY, petW, petH) == 0) {
            x = mx;
            y = my;
            placedAtManual = true;
        }
    }
    // 2) 否则自动找一个不挡住桌宠的位置（左右并排优先，其次上下）
    if (!placedAtManual) {
        placePanelNearPet(bodyX, bodyY, petW, petH, w, h, wa, margin, x, y);
    }

    posX_ = x;
    targetPosY_ = y;
    posY_ = y + static_cast<int>(std::lround(9.0f * uiScale()));  // 入场从略低处滑上来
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
    loadShortcuts();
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
    openUrl(L"https://www.bing.com/search?q=" + urlEncodeW(query));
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

void QuickPanel::showPluginDrawer() {
    if (!hwnd_ || !host_) return;
    if (!visible_) {
        showNear(host_->petWindowX(), host_->petWindowY());
    }
    drawerOpen_ = true;
    hoverId_ = kPanelNone;
    paint();
}

void QuickPanel::showNearRestore() {
    if (!hwnd_) return;
    visible_ = true;
    ShowWindow(hwnd_, SW_SHOWNOACTIVATE);
    paint();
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

    // 侧栏小齿轮：展开 / 收起插件开关弹层
    if (id == kPanelGear) {
        drawerOpen_ = !drawerOpen_;
        hoverId_ = kPanelNone;
        paint();
        return;
    }
    // 弹层展开时：点到弹层以外的任何地方 → 先收起弹层，吞掉这次点击
    if (drawerOpen_ && !(id >= kPanelPluginBase && id < kPanelPluginBase + 32)) {
        drawerOpen_ = false;
        hoverId_ = kPanelNone;
        paint();
        return;
    }

    // 侧栏导航
    if (id >= kPanelNavOverview && id <= kPanelNavTools) {
        const PanelView views[5] = {PanelView::Overview, PanelView::Tasks,
                                    PanelView::Focus, PanelView::Word,
                                    PanelView::Tools};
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

    // 任务：打勾 / 取消（slot 为当前可见行槽位 0..15，绝对下标 = 滚动起点 + slot）
    if (id >= kPanelTaskCheckBase && id < kPanelTaskCheckBase + 16) {
        const size_t idx = static_cast<size_t>(taskScroll_) +
                           static_cast<size_t>(id - kPanelTaskCheckBase);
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
    if (id >= kPanelTaskGoBase && id < kPanelTaskGoBase + 16) {
        const size_t idx = static_cast<size_t>(taskScroll_) +
                           static_cast<size_t>(id - kPanelTaskGoBase);
        if (idx >= tasks_.size()) return;
        if (idx >= taskAction_.size()) taskAction_.resize(tasks_.size(), kTaskActionNone);
        executeTaskAction(taskAction_[idx], tasks_[idx]);
        if (visible_) paint();
        return;
    }

    // 任务：点文字 = 编辑（清空后确定即删除）
    if (id >= kPanelTaskEditBase && id < kPanelTaskEditBase + 16) {
        const size_t idx = static_cast<size_t>(taskScroll_) +
                           static_cast<size_t>(id - kPanelTaskEditBase);
        if (idx >= tasks_.size()) return;
        editTask(idx);
        paint();
        return;
    }

    switch (id) {
        case kPanelClose:
            hide();  // 只有这里或退出程序才能收起常驻面板
            return;
        case kPanelEditTasks:
            openTasksInNotepad();
            return;
        case kPanelTaskAdd:
            addTaskInteractive();
            paint();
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
                    urlEncodeW(words[wordIndex_].word) + L"&lang=en");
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
        case kPanelShot:
            host_->takeScreenshot();
            return;
        default:
            break;
    }

    // v3.6：专注时长选择（15 / 25 / 45 / 60 / 自定义）
    if (id >= kPanelFocusDurBase && id <= kPanelFocusDurBase + 3) {
        static const int kPresets[4] = {15, 25, 45, 60};
        const int minutes = kPresets[id - kPanelFocusDurBase];
        host_->settings_.focusMinutes = minutes;
        host_->settings_.clamp();
        host_->settings_.save();
        petSay(host_->focusEndMs_ != 0
                   ? L"好的，下一轮专注用 " + std::to_wstring(minutes) + L" 分钟"
                   : L"专注时长设为 " + std::to_wstring(minutes) + L" 分钟",
               2200);
        paint();
        return;
    }
    if (id == kPanelFocusCustom) {
        std::wstring input;
        if (!showInputBoxEx(nullptr, L"自定义专注时长",
                            L"输入每轮专注多少分钟（1–180）",
                            std::to_wstring(host_->settings_.focusMinutes), 4, input)) {
            return;
        }
        try {
            const int m = std::clamp(std::stoi(trim(input)), 1, 180);
            host_->settings_.focusMinutes = m;
            host_->settings_.save();
            petSay(L"专注时长设为 " + std::to_wstring(m) + L" 分钟", 2200);
        } catch (...) {
            petSay(L"请输入 1–180 的数字", 2200);
        }
        paint();
        return;
    }
    if (id == kPanelWaterEvery) {
        std::wstring input;
        if (!showInputBoxEx(nullptr, L"喝水提醒间隔",
                            L"每隔多少分钟提醒喝水？（5–240）",
                            std::to_wstring(host_->settings_.waterMinutes), 4, input)) {
            return;
        }
        try {
            const int m = std::clamp(std::stoi(trim(input)), 5, 240);
            host_->settings_.waterMinutes = m;
            host_->saveSettings();
            petSay(L"喝水提醒改为每 " + std::to_wstring(m) + L" 分钟", 2400);
        } catch (...) {
            petSay(L"请输入 5–240 的数字", 2200);
        }
        paint();
        return;
    }
    if (id == kPanelSitEvery) {
        std::wstring input;
        if (!showInputBoxEx(nullptr, L"久坐提醒间隔",
                            L"每隔多少分钟提醒起身活动？（5–240）",
                            std::to_wstring(host_->settings_.sitMinutes), 4, input)) {
            return;
        }
        try {
            const int m = std::clamp(std::stoi(trim(input)), 5, 240);
            host_->settings_.sitMinutes = m;
            host_->saveSettings();
            petSay(L"久坐提醒改为每 " + std::to_wstring(m) + L" 分钟", 2400);
        } catch (...) {
            petSay(L"请输入 5–240 的数字", 2200);
        }
        paint();
        return;
    }
    if (id == kPanelChime) {
        host_->settings_.chimeOn = !host_->settings_.chimeOn;
        host_->settings_.save();
        petSay(host_->settings_.chimeOn ? L"提醒提示音已开启，到点会响一声"
                                        : L"提醒提示音已关闭",
               2200);
        if (host_->settings_.chimeOn) host_->playChime();
        paint();
        return;
    }

    // 插件开关弹层：按行号找到真实插件索引再启停
    if (id >= kPanelPluginBase && id < kPanelPluginBase + 32) {
        PanelModel tmp;
        buildModel(tmp);
        const size_t rowIdx = static_cast<size_t>(id - kPanelPluginBase);
        PluginHost* ph = host_->plugins();
        if (ph != nullptr && rowIdx < tmp.plugins.size()) {
            const size_t idx = tmp.plugins[rowIdx].pluginIndex;
            const bool on = !tmp.plugins[rowIdx].enabled;
            ph->setEnabled(idx, on);
            host_->pluginSay(on ? L"「" + tmp.plugins[rowIdx].name + L"」已开启"
                                : L"「" + tmp.plugins[rowIdx].name + L"」已关闭",
                             2400);
            paint();
        }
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

    // 快捷工具页（内置 13 个入口 / 自定义入口 / 添加与删除）
    if (id >= kPanelToolBase && id < kPanelToolBase + 32) {
        bool stayOpen = false;
        launchTool(id - kPanelToolBase, stayOpen);
        paint();  // 面板常驻，启动工具后不收起
        return;
    }
    if (id >= kPanelShortcutBase && id < kPanelShortcutBase + 16) {
        launchShortcut(static_cast<size_t>(id - kPanelShortcutBase));
        paint();
        return;
    }
    if (id == kPanelShortcutAdd) {
        addShortcut();
        paint();
        return;
    }
    if (id >= kPanelShortcutDelBase && id < kPanelShortcutDelBase + 16) {
        deleteShortcut(static_cast<size_t>(id - kPanelShortcutDelBase));
        paint();
        return;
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

                // 边缘拖拽缩放：光标移动 → 实时更新尺寸与位置；松开 → 保存新尺寸
                if (resizing_) {
                    if (GetAsyncKeyState(VK_LBUTTON) & 0x8000) {
                        POINT cur{};
                        GetCursorPos(&cur);
                        applyResize(cur);
                        return 0;
                    }
                    resizing_ = false;
                    hoverEdge_ = 0;
                    savePanelSize();
                    paint();
                    return 0;
                }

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
                            if (openAnimating_ || rippleActive_) {
                                // 拖动打断动画：先补画一帧完成态，之后只挪窗口
                                openAnimating_ = false;
                                rippleActive_ = false;
                                paint();
                            }
                            RECT wa{};
                            SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
                            clampPanelPos(wa);
                            // 拖动只挪窗口不重画：内容没变，整帧重画是拖动卡顿的大头
                            SetWindowPos(hwnd_, nullptr, posX_, targetPosY_, 0, 0,
                                         SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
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

        case WM_MOUSEWHEEL: {
            if (!visible_ || !host_) break;
            const int delta = GET_WHEEL_DELTA_WPARAM(wp);
            if (delta == 0) return 0;
            if (view_ != PanelView::Tasks && view_ != PanelView::Overview) return 0;
            PanelModel m;
            buildModel(m);
            const int rows = panelTaskVisibleRows(m);
            const int maxScroll = std::max(0, static_cast<int>(tasks_.size()) - rows);
            if (maxScroll <= 0) return 0;
            const int notches = std::max(1, (delta > 0 ? delta : -delta) / WHEEL_DELTA);
            const int next =
                std::clamp(taskScroll_ + (delta > 0 ? -notches : notches), 0, maxScroll);
            if (next != taskScroll_) {
                taskScroll_ = next;
                hoverId_ = kPanelNone;
                paint();
            }
            return 0;
        }

        case WM_MOUSEMOVE: {
            const int x = static_cast<short>(LOWORD(lp));
            const int y = static_cast<short>(HIWORD(lp));

            // 边缘悬停：更新高亮提示与调整光标（拖拽中保持拖拽边高亮）
            const int e = resizing_ ? resizeEdges_ : edgeAt(x, y);
            if (e != hoverEdge_) {
                hoverEdge_ = e;
                paint();
            }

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
            if (!resizing_ && hoverEdge_ != 0) hoverEdge_ = 0;
            if (hoverId_ != kPanelNone || (!resizing_ && hoverEdge_ == 0)) {
                hoverId_ = kPanelNone;
                paint();
            }
            return 0;

        case WM_SETCURSOR:
            if (LOWORD(lp) == HTCLIENT) {
                // 优先级：边缘调整光标 > 可点元素手型 > 空白处"可拖动"光标
                HCURSOR cur = nullptr;
                const int e = resizing_ ? resizeEdges_ : hoverEdge_;
                if (e != 0) {
                    const bool lr = (e & 3) != 0;
                    const bool tb = (e & 12) != 0;
                    if (lr && tb) {
                        // 角落：左上/右下用 ↖↘，右上/左下用 ↗↙
                        const bool nwse = e == (1 | 4) || e == (2 | 8);
                        cur = LoadCursor(nullptr, nwse ? IDC_SIZENWSE : IDC_SIZENESW);
                    } else if (lr) {
                        cur = LoadCursor(nullptr, IDC_SIZEWE);
                    } else if (tb) {
                        cur = LoadCursor(nullptr, IDC_SIZENS);
                    }
                }
                if (cur == nullptr) {
                    cur = LoadCursor(nullptr,
                                     hoverId_ != kPanelNone ? IDC_HAND : IDC_SIZEALL);
                }
                SetCursor(cur);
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
                // 贴边缘按下：开始拖拽缩放（四边改宽窄高矮，角落整体等比缩放）
                const int e = edgeAt(x, y);
                if (e != 0) {
                    resizing_ = true;
                    resizeEdges_ = e;
                    hoverEdge_ = e;
                    GetCursorPos(&resizeCursorStart_);
                    resizeStartW_ = userCardW();
                    resizeStartH_ = userCardH();
                    resizeStartWinX_ = posX_;
                    resizeStartWinY_ = targetPosY_;
                    resizeRatio_ =
                        resizeStartH_ / std::max(1.0f, resizeStartW_);
                    openAnimating_ = false;
                    rippleActive_ = false;
                    pressId_ = kPanelNone;
                    paint();
                    return 0;
                }
                if (drawerOpen_) {  // 弹层开着时点空白 = 收起弹层
                    drawerOpen_ = false;
                    pressId_ = kPanelNone;
                    paint();
                    return 0;
                }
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
            if (resizing_) {
                // 拖拽缩放收尾：记住新尺寸
                resizing_ = false;
                hoverEdge_ = 0;
                savePanelSize();
                paint();
                return 0;
            }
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
