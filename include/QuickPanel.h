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
    // 托盘菜单直达：没打开就先打开，再切到「插件与设置」页
    void showSettings();
    // 截图短暂隐藏后原样恢复（不重置位置和页面）
    void showNearRestore();

private:
    static LRESULT CALLBACK wndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    LRESULT handleMessage(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);

    void ensureSurface(int w, int h);
    void destroySurface();
    void loadAssets();
    void loadTasks();
    void saveTasks();
    void loadKnown();
    void saveKnown();
    void pickWord();
    void buildModel(PanelModel& model) const;
    void paint();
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

    // AI 聊天 / AI 配置的小型输入窗（真实 Edit 控件，可激活接收键盘输入）
    void openInputDialog(bool aiMode);
    void closeInputDialog();
    static LRESULT CALLBACK inputBoxProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    void sendChatPhrase(int index);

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

    // 拖动换位：按住面板空白处拖动，位置记到 panel_pos.txt，下次打开仍在原地
    bool draggingPanel_ = false;
    bool dragMoved_ = false;
    POINT dragCursorStart_{0, 0};
    int dragStartX_ = 0;
    int dragStartY_ = 0;
    bool manualPos_ = false;        // 用户手动摆过位置
    int manualX_ = 0;
    int manualY_ = 0;

    std::vector<std::wstring> tasks_;
    std::vector<bool> taskDone_;
    std::vector<int> taskAction_;
    std::vector<std::wstring> known_;
    size_t wordIndex_ = 0;
    std::wstring dataDir_;

    // 输入小窗状态
    HWND dlgHwnd_ = nullptr;
    bool dlgAiMode_ = false;
};

}  // namespace pet
