#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
// 注意：不要用 WIN32_LEAN_AND_MEAN，gdiplus.h 需要完整的 COM/OLE 头文件
#include <windows.h>
#include <gdiplus.h>

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "QuickPanelUi.h"

namespace pet {

class Win32LayeredWindow;

// 快捷助手面板：独立的无边框圆角分层弹窗，点击桌宠时弹出。
// 负责四件事的实际落地：打开微信、今日任务清单、提醒与专注设置、每日一词。
class QuickPanel {
public:
    QuickPanel();
    ~QuickPanel();

    QuickPanel(const QuickPanel&) = delete;
    QuickPanel& operator=(const QuickPanel&) = delete;

    bool create(HINSTANCE hInst, Win32LayeredWindow* host);
    void showNear(int petX, int petY);
    void hide();
    bool visible() const { return visible_; }
    void refresh();
    // 托盘菜单直达：没打开就先打开面板，并展开插件开关弹层
    void showPluginDrawer();
    // 截图短暂隐藏后原样恢复（不重置位置和页面）
    void showNearRestore();
    // v3.6：主程序定时调用——带 |at=HH:MM 的任务到点冒泡提醒（一天一次）
    void checkTaskReminders();
    // 今日任务完成情况（给「今日小结」用）
    void taskCounts(int& done, int& total) const;

private:
    static LRESULT CALLBACK wndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    LRESULT handleMessage(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);

    void ensureSurface(int w, int h);
    void destroySurface();
    void loadAssets();
    void loadTasks();
    void saveTasks();
    void resetDailyIfNewDay();  // 跨天后把「每日」任务的完成状态清零
    void addTaskInteractive();  // 面板内新建任务（输入框）
    void editTask(size_t index);  // 点任务文字：编辑 / 清空即删除
    void loadShortcuts();
    void saveShortcuts();
    void addShortcut();          // 添加自定义快捷入口（名称 + 路径两步）
    void deleteShortcut(size_t index);
    void launchShortcut(size_t index);
    void loadKnown();
    void saveKnown();
    void pickWord();
    void buildModel(PanelModel& model) const;
    void paint();
    // 把面板位置钳到「至少留一条把手露在屏幕内」的范围（允许贴边半隐藏）
    void clampPanelPos(const RECT& wa);
    void handleClick(int id);
    void petSay(const std::wstring& text, uint32_t durationMs = 2400);
    void petCheer();
    void launchWeChat();
    void openTasksInNotepad();
    bool shellOpen(const std::wstring& target, const std::wstring& args = L"");
    void launchSimple(const std::wstring& target, const std::wstring& args,
                      const wchar_t* okMsg);
    void openUrl(const std::wstring& url);
    void launchBrowserSearch(const std::wstring& query);
    void launchTool(int index, bool& stayOpen);
    void executeTaskAction(int action, const std::wstring& text);
    void copyWordToClipboard();
    void loadPanelPos();
    void savePanelPos();
    void loadPanelSize();
    void savePanelSize();
    int edgeAt(int x, int y) const;   // 物理客户区坐标 → 卡片边缘位组合（1左 2右 4上 8下）
    void applyResize(POINT cur);      // 拖拽中：按光标位置更新面板尺寸与位置

    HINSTANCE hInst_ = nullptr;
    Win32LayeredWindow* host_ = nullptr;
    HWND hwnd_ = nullptr;

    HDC hdcScreen_ = nullptr;
    HDC hdcMem_ = nullptr;
    HBITMAP hbm_ = nullptr;
    HBITMAP oldBmp_ = nullptr;
    void* bits_ = nullptr;
    int surfW_ = 0;
    int surfH_ = 0;
    std::unique_ptr<Gdiplus::Bitmap> surface_;
    std::unique_ptr<Gdiplus::Graphics> graphics_;
    std::unique_ptr<Gdiplus::Bitmap> avatar_;

    PanelView view_ = PanelView::Overview;
    std::vector<PanelHit> hits_;
    int hoverId_ = kPanelNone;
    int width_ = 0;
    int height_ = 0;
    int posX_ = 0;
    int posY_ = 0;
    bool visible_ = false;
    bool trackingMouse_ = false;
    uint64_t shownAtMs_ = 0;
    uint64_t lastCountdownPaintMs_ = 0;

    // 点击反馈与入场动画
    int pressId_ = kPanelNone;      // 正被按住的元素
    float rippleX_ = 0.0f;          // 涟漪中心（设计坐标）
    float rippleY_ = 0.0f;
    uint64_t rippleStartMs_ = 0;
    bool rippleActive_ = false;
    uint64_t openAnimStartMs_ = 0;
    bool openAnimating_ = false;
    int targetPosY_ = 0;            // 面板目标顶部位置（物理像素）
    int tickCount_ = 0;

    // 页面尺寸签名：只有这些变化时才需要重新量尺寸（省掉每帧一次的 probe 渲染）
    int sizeSigView_ = -1;
    size_t sizeSigTasks_ = 0;
    size_t sizeSigShortcuts_ = 0;
    float sizeSigW_ = 0.0f;
    float sizeSigH_ = 0.0f;
    bool sizeSigBanner_ = false;
    int lastPaintYmd_ = 0;  // 跨天检测：日期变了就重载任务（每日任务清零）

    // 拖动换位：按住面板空白处拖动，位置记到 panel_pos.txt，下次打开仍在原地
    bool draggingPanel_ = false;
    bool dragMoved_ = false;
    POINT dragCursorStart_{0, 0};
    int dragStartX_ = 0;
    int dragStartY_ = 0;
    bool manualPos_ = false;        // 用户手动摆过位置
    int manualX_ = 0;
    int manualY_ = 0;

    // 边缘拖拽自由缩放：贴边缘出现调整光标，拖左右/上下改宽窄高矮，拖角落整体等比缩放
    int hoverEdge_ = 0;             // 悬停边缘（位组合 1左 2右 4上 8下，0 = 不在边缘）
    bool resizing_ = false;
    int resizeEdges_ = 0;           // 本轮拖拽作用的边缘组合
    POINT resizeCursorStart_{0, 0};
    float resizeStartW_ = 0.0f;     // 起始卡片尺寸（design 单位）
    float resizeStartH_ = 0.0f;
    int resizeStartWinX_ = 0;       // 起始窗口位置（物理像素，左/上缘拖拽时补偿用）
    int resizeStartWinY_ = 0;
    float resizeRatio_ = 1.0f;      // 角落等比缩放的高宽比

    std::vector<std::wstring> tasks_;
    std::vector<bool> taskDone_;
    std::vector<int> taskAction_;
    std::vector<bool> taskDaily_;   // v3.6：每日重复
    std::vector<int> taskAt_;       // v3.6：每日定点提醒（分钟数，-1 = 无）
    std::vector<std::wstring> firedTaskKeys_;  // 已提醒过的任务（"YYYYMMDD|任务文字"）
    int firedTaskYmd_ = 0;
    std::vector<PanelShortcut> shortcuts_;
    int taskScroll_ = 0;            // 任务列表滚动起点
    std::vector<std::wstring> known_;
    size_t wordIndex_ = 0;
    std::wstring dataDir_;

    bool drawerOpen_ = false;  // 侧栏小齿轮展开的插件开关弹层
};

}  // namespace pet
