#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
// 注意：不要用 WIN32_LEAN_AND_MEAN，gdiplus.h 需要完整的 COM/OLE 头文件
#include <windows.h>
#include <shellapi.h>
#include <gdiplus.h>

#include <cstdint>
#include <memory>
#include <string>

#include "DesktopPet.h"

namespace pet {

class QuickPanel;
class PluginHost;

// GDI+ 生命周期守卫：必须在任何 Gdiplus::Bitmap / Graphics 之前构造、
// 并在它们全部析构之后再析构。WinMain 里把它放在第一行即可。
class GdiplusLifetime {
public:
    GdiplusLifetime();
    ~GdiplusLifetime();
    GdiplusLifetime(const GdiplusLifetime&) = delete;
    GdiplusLifetime& operator=(const GdiplusLifetime&) = delete;

private:
    ULONG_PTR token_ = 0;
};

// Win32 分层窗口：透明背景、无边框、始终置顶，用 UpdateLayeredWindow 做逐像素 Alpha 合成
class Win32LayeredWindow {
public:
    Win32LayeredWindow(HINSTANCE hInst, DesktopPet& pet);
    ~Win32LayeredWindow();

    Win32LayeredWindow(const Win32LayeredWindow&) = delete;
    Win32LayeredWindow& operator=(const Win32LayeredWindow&) = delete;

    bool create(int x, int y);
    int run();
    const std::wstring& lastError() const { return lastError_; }

    // ---- 插件宿主能力（PluginHost / 内置插件使用） ----
    PluginHost* plugins() { return plugins_.get(); }
    static constexpr UINT aiDoneMsg() { return kAppMsgAiDone; }
    HWND windowHandle() const { return hwnd_; }
    void pluginSay(const std::wstring& text, uint32_t durationMs = 2600);
    void pluginCheer();
    // 平移桌宠窗口，自动 clamp 在虚拟桌面内；被拖动中返回 false
    bool pluginMovePetBy(int dx, int dy);
    int petWindowX() const { return pos_.x; }
    int petWindowY() const { return pos_.y; }
    // 全屏截图存到桌面（截图瞬间会短暂隐藏桌宠与面板）
    void takeScreenshot();

private:
    static LRESULT CALLBACK wndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    LRESULT handleMessage(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    bool createSurface();
    void render();
    void cleanup();
    // 按「角色本体」而非整块透明画布限制窗口位置：透明留白可以探出屏幕，
    // 这样角色能真正贴到屏幕边缘与角落（也防止拖丢）
    void clampWindowToBody(int& x, int& y) const;

    friend class QuickPanel;

    // 系统托盘图标与右键菜单
    void addTrayIcon();
    void removeTrayIcon();
    void showTrayMenu();
    void handleTrayCommand(UINT id);
    void moveToHome();
    void updateLookAtCursor();
    // 生活小助手：定时喝水/久坐提醒、专注计时与时段问候
    void updateAssistant(uint64_t nowMs);
    void greetOnStart();
    void setQuickReminder(int minutes);

    HINSTANCE hInst_ = nullptr;
    HWND hwnd_ = nullptr;
    DesktopPet& pet_;

    HDC hdcScreen_ = nullptr;
    HDC hdcMem_ = nullptr;
    HBITMAP hbm_ = nullptr;
    HBITMAP oldBmp_ = nullptr;
    void* bits_ = nullptr;
    std::unique_ptr<Gdiplus::Bitmap> bitmap_;
    std::unique_ptr<Gdiplus::Graphics> graphics_;
    std::wstring lastError_;

    POINT pos_{0, 0};
    bool dragging_ = false;
    POINT downScreen_{0, 0};
    POINT downWindow_{0, 0};

    NOTIFYICONDATAW nid_{};
    bool trayAdded_ = false;
    bool paused_ = false;
    uint32_t phraseSeed_ = 0;

    // 生活小助手状态
    bool waterReminderOn_ = true;
    bool sitReminderOn_ = true;
    uint64_t nextWaterMs_ = 0;
    uint64_t nextSitMs_ = 0;
    uint64_t focusEndMs_ = 0;  // 0 表示未开启专注计时
    uint64_t quickReminderMs_ = 0;  // 面板里设的临时提醒（0 表示未设置）
    uint32_t assistantSeed_ = 0;

    std::unique_ptr<QuickPanel> panel_;
    std::unique_ptr<PluginHost> plugins_;

    static constexpr UINT kTimerId = 1;
    static constexpr UINT kTrayMsg = WM_APP + 1;
    static constexpr UINT kAppMsgAiDone = WM_APP + 3;  // lp = new std::wstring, wp = 来源(0聊天/1剪贴板)
    static constexpr int kDragThreshold = 5;

    static constexpr UINT kMenuPause = 1001;
    static constexpr UINT kMenuSay = 1002;
    static constexpr UINT kMenuHome = 1003;
    static constexpr UINT kMenuExit = 1004;
    static constexpr UINT kMenuWater = 1005;
    static constexpr UINT kMenuSit = 1006;
    static constexpr UINT kMenuFocus = 1007;
    static constexpr UINT kMenuShot = 1008;      // 快捷截图
    static constexpr UINT kMenuSettings = 1009;  // 插件开关（打开面板并展开弹层）
};

// 桌宠默认的「家」位置（窗口左上角坐标）：角色本体贴在工作区右下角。
// 注意返回的是整块画布窗口的坐标，透明留白可能探出屏幕——这是有意的。
POINT defaultPetHome();

}  // namespace pet