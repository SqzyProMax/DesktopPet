#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
// 注意：不要用 WIN32_LEAN_AND_MEAN，gdiplus.h 需要完整的 COM/OLE 头文件
#include <windows.h>
#include <gdiplus.h>

#include <string>
#include <vector>

#include "PetTypes.h"

namespace pet {

// 助手面板的页面（左侧导航栏切换）——只留每天会用的 5 页
enum class PanelView {
    Overview,  // 概览：数据卡 + 倒计时 + 今日待办 + 快捷入口
    Tasks,     // 今日任务：每条任务都能「去做」直达对应工具
    Focus,     // 专注与提醒：番茄计时、喝水/久坐开关、习惯打卡
    Word,      // 每日一词
    Tools      // 快捷工具：常用程序一键启动
};

// 任务的「去做」动作类型（写在 tasks.txt 行尾，如：背 10 个单词 |word）
enum PanelTaskAction {
    kTaskActionNone = 0,
    kTaskActionWater,    // 喝水：气泡提醒 + 开心一下
    kTaskActionFocus,    // 专注：启动 25 分钟番茄计时
    kTaskActionWord,     // 单词：跳到每日一词
    kTaskActionWeChat,   // 微信：启动微信
    kTaskActionBrowse,   // 浏览：用默认浏览器搜索任务文本
    kTaskActionBreak,    // 休息：设 5 分钟后提醒起身活动
    kTaskActionSleep,    // 作息：设 30 分钟后提醒休息
    kTaskActionNotepad   // 记录：用记事本打开任务清单
};

struct PanelTask {
    std::wstring text;
    bool done = false;
    int action = kTaskActionNone;
    bool daily = false;   // v3.6：每日重复（跨天自动重置完成状态）
    int atMinute = -1;    // v3.6：每日定点提醒（0..1439 = 当天第几分钟），-1 表示不提醒
};

// 用户自定义的快捷入口（快捷工具页）
struct PanelShortcut {
    std::wstring name;
    std::wstring target;  // exe / 文件夹 / 网址
};

// 面板里可点击元素的 id（QuickPanel 按 id 分发动作）
enum PanelHitId {
    kPanelNone = 0,
    kPanelNavOverview = 1,
    kPanelNavTasks = 2,
    kPanelNavFocus = 3,
    kPanelNavWord = 4,
    kPanelNavTools = 5,

    kPanelStatTasks = 10,   // 概览：待办统计卡 -> 任务页
    kPanelStatFocus = 11,   // 概览：专注统计卡 -> 专注页
    kPanelStatWord = 12,    // 概览：单词统计卡 -> 单词页
    kPanelOverviewAll = 13, // 概览：查看全部待办

    kPanelTaskCheckBase = 300,  // 300 + 可见行槽位：打勾 / 取消
    kPanelTaskGoBase = 320,     // 320 + 可见行槽位：去做（执行对应动作）
    kPanelTaskEditBase = 340,   // 340 + 可见行槽位：点任务文字 = 编辑

    kPanelEditTasks = 38,      // 打开任务清单（记事本批量编辑）
    kPanelTaskAdd = 39,        // 面板内新建任务（输入对话框）

    kPanelWater = 40,      // 喝水提醒开关
    kPanelSit = 41,        // 久坐提醒开关
    kPanelFocusToggle = 42,// 开始 / 停止专注
    kPanelQuick5 = 45,
    kPanelQuick15 = 46,
    kPanelQuick30 = 47,
    kPanelQuick60 = 48,

    kPanelFocusDurBase = 360,  // 360..363：专注时长预设 15 / 25 / 45 / 60
    kPanelFocusCustom = 364,   // 自定义专注时长
    kPanelWaterEvery = 365,    // 喝水提醒间隔（点击修改）
    kPanelSitEvery = 366,      // 久坐提醒间隔（点击修改）
    kPanelChime = 367,         // 提醒提示音开关

    kPanelWordNext = 50,
    kPanelWordKnown = 51,
    kPanelWordCopy = 52,
    kPanelWordLookup = 53,

    kPanelQuickWeChat = 60,   // 概览页快捷入口
    kPanelQuickBrowser = 61,
    kPanelQuickNotepad = 62,
    kPanelQuickCalc = 63,

    kPanelToolBase = 70,      // 70 + 工具序号（快捷工具页内置入口）

    kPanelShortcutBase = 400,    // 400 + 序号：自定义快捷入口
    kPanelShortcutAdd = 420,     // ＋ 添加快捷入口
    kPanelShortcutDelBase = 430, // 430 + 序号：删除自定义快捷入口

    kPanelPluginBase = 100,   // 100 + 行号：插件弹层里的开关行
    kPanelHabitBase = 140,    // 140 + 习惯序号：今日打卡（喝水/专注/早睡）
    kPanelShot = 150,         // 快捷工具页：快捷截图

    kPanelGear = 91,          // 侧栏底部小齿轮：展开/收起插件开关弹层
    kPanelClose = 90          // 右上角「收起面板」按钮（只有它和退出程序能收起面板）
};

// 图标种类（面板自绘线性图标）
enum PanelIcon {
    kIconDashboard = 0,
    kIconTasks,
    kIconTimer,
    kIconBook,
    kIconApps,
    kIconChat,
    kIconGlobe,
    kIconNote,
    kIconCalc,
    kIconFolder,
    kIconTerminal,
    kIconSliders,
    kIconPulse,
    kIconPalette,
    kIconBin,
    kIconDroplet,
    kIconArrowRight,
    kIconCopy,
    kIconExternal,
    kIconRefresh,
    kIconCheck,
    kIconClock,
    kIconSearch,
    kIconPlus,
    kIconCamera,
    kIconGear,
    kIconBell
};

struct PanelToolDef {
    const wchar_t* name;
    int icon;
};

// 快捷工具页的 13 个入口（索引 0..12，含内置页面跳转与截图）
inline const PanelToolDef* panelTools(size_t& count) {
    static const PanelToolDef kTools[] = {
        {L"微信", kIconChat},
        {L"浏览器", kIconGlobe},
        {L"记事本", kIconNote},
        {L"计算器", kIconCalc},
        {L"资源管理器", kIconFolder},
        {L"终端", kIconTerminal},
        {L"系统设置", kIconSliders},
        {L"任务管理器", kIconPulse},
        {L"画图", kIconPalette},
        {L"回收站", kIconBin},
        {L"开始专注", kIconTimer},
        {L"每日一词", kIconBook},
        {L"快捷截图", kIconCamera}
    };
    count = sizeof(kTools) / sizeof(kTools[0]);
    return kTools;
}

// 渲染面板需要的一帧数据（纯数据，不依赖窗口）
struct PanelModel {
    PanelView view = PanelView::Overview;
    float userCardW = 560.0f;  // 用户拖拽出的卡片宽度（design 单位）
    float userCardH = 480.0f;  // 用户拖拽出的卡片高度（design 单位，实际会取 max(内容最小高)）
    int hoverEdge = 0;         // 鼠标悬停的边缘：位组合 1=左 2=右 4=上 8=下（0 = 不在边缘）
    int hoverId = kPanelNone;
    int pressId = kPanelNone;           // 正被按住的元素（按下态更强的高亮）
    float rippleX = 0.0f;               // 点击涟漪中心（设计坐标）
    float rippleY = 0.0f;
    float rippleT = -1.0f;              // 0..1 涟漪进度；<0 表示不显示
    Gdiplus::Bitmap* avatar = nullptr;  // 非拥有，可为空（DrawImage 需要非 const）

    std::wstring greeting;  // 「下午好」
    std::wstring dateLine;  // 「12月30日 周三」
    std::wstring clock;     // 「20:21」

    std::vector<PanelTask> tasks;

    bool waterOn = true;
    bool sitOn = true;
    bool focusOn = false;
    int focusRemainSec = 0;
    int focusTotalSec = 1500;
    int focusMinutes = 25;    // 设置里的专注时长（未开始时显示）
    int waterMinutes = 45;    // 设置里的喝水间隔
    int sitMinutes = 60;      // 设置里的久坐间隔
    bool chimeOn = false;     // 提醒提示音开关
    int quickRemainSec = 0;
    int taskScroll = 0;       // 任务列表滚动起点（任务页/概览共用）
    std::vector<PanelShortcut> shortcuts;  // 自定义快捷入口

    std::wstring word;
    std::wstring phonetic;
    std::wstring meaning;
    std::wstring example;
    bool wordKnownNow = false;
    int knownCount = 0;
    int wordTotal = 0;

    int memPercent = 0;   // 系统内存占用百分比
    int diskFreeGB = 0;   // C 盘可用空间
    int diskTotalGB = 0;  // C 盘总容量

    // ---- 插件注入的数据 ----
    int cpuPercent = 0;           // CPU 占用（系统监控插件）
    bool sysmonOn = true;         // 系统监控是否开启（关掉后侧栏显示「运行中」）
    std::wstring countdownLine;   // 概览页倒计时横幅（固化内容）

    // 习惯打卡（专注页固化内容）
    bool habitDone[3] = {false, false, false};
    int habitStreak = 0;

    // 插件开关弹层（侧栏小齿轮展开）：只列可开关的插件
    bool drawerOpen = false;
    struct PluginRow {
        int icon = 0;
        std::wstring name;
        std::wstring desc;
        bool enabled = false;
        size_t pluginIndex = 0;   // 在 PluginHost 里的真实索引
    };
    std::vector<PluginRow> plugins;
};

struct PanelHit {
    int id = kPanelNone;
    float x = 0.0f;
    float y = 0.0f;
    float w = 0.0f;
    float h = 0.0f;

    bool contains(float px, float py) const {
        return px >= x && px < x + w && py >= y && py < y + h;
    }
};

// 当前页面在当前卡片尺寸下能显示多少行任务（窗口层用来钳制滚动范围）
int panelTaskVisibleRows(const PanelModel& model);

// 绘制整个面板到 g；返回面板窗口尺寸（含四周阴影留白），并填充可点击区域（窗口坐标）
void renderQuickPanel(Gdiplus::Graphics& g, int& outWidth, int& outHeight,
                      const PanelModel& model, std::vector<PanelHit>& outHits);

// 释放面板字体缓存（其中的 Gdiplus::Font 必须在 GdiplusShutdown 之前析构）
void clearUiFontCache();

// 面板自由变换：用户拖拽卡片边缘/角落调整大小，内容布局随尺寸自适应
// （宽卡显示更多信息、窄卡收成图标侧栏，高卡显示更多行，矮卡自动精简）
// 尺寸为卡片 design 单位（不含四周阴影留白），由面板窗口持久化
void setUserCardSize(float w, float h);
float userCardW();
float userCardH();

}  // namespace pet
