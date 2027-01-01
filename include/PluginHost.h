#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "QuickPanelUi.h"

namespace pet {

class DesktopPet;
class Win32LayeredWindow;
class PluginHost;

// ---------------------------------------------------------------------------
// 插件接口：内置插件与第三方 DLL 插件都包装成这个形态。
// 生命周期：setEnabled(true) -> onEnable -> (onTick/onMessage/onFillModel)*
//           -> setEnabled(false) -> onDisable
// ---------------------------------------------------------------------------
class IPetPlugin {
public:
    virtual ~IPetPlugin() = default;

    virtual const wchar_t* id() const = 0;    // 唯一标识（持久化用，英文）
    virtual const wchar_t* name() const = 0;  // 显示名
    virtual const wchar_t* desc() const = 0;  // 设置页里的一句话说明
    virtual int icon() const = 0;             // PanelIcon 枚举值
    virtual bool enabled() const = 0;
    virtual bool isBuiltin() const { return true; }  // false = 第三方 DLL 插件
    virtual bool toggleable() const { return true; }  // false = 固化功能，始终启用、不出现在开关列表
    virtual void setEnabled(bool on) = 0;     // 内部会回调 onEnable/onDisable

    virtual void onEnable(PluginHost& host) { (void)host; }
    virtual void onDisable(PluginHost& host) { (void)host; }
    virtual void onTick(uint32_t dtMs, PluginHost& host) { (void)dtMs; (void)host; }
    // 主窗口消息转发（剪贴板 / AI 完成通知等），返回 true 表示已消费
    virtual bool onMessage(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp, PluginHost& host) {
        (void)hwnd; (void)msg; (void)wp; (void)lp; (void)host;
        return false;
    }
    // 面板重绘前把插件数据写进 PanelModel（倒计时 / 打卡 / 监控 / 聊天记录等）
    virtual void onFillModel(PanelModel& m) { (void)m; }
    virtual bool wantsClipboard() const { return false; }
};

// ---------------------------------------------------------------------------
// 插件宿主：持有全部插件实例，负责启停持久化、tick 分发、DLL 扫描加载。
// 由 Win32LayeredWindow 创建并持有，面板通过它聚合数据。
// ---------------------------------------------------------------------------
class PluginHost {
public:
    PluginHost();
    ~PluginHost();

    void init(Win32LayeredWindow* window, DesktopPet* pet, const std::wstring& dataDir);
    void shutdown();  // 停用全部插件并卸载 DLL

    void tick(uint32_t dtMs);
    bool routeMessage(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    void fillPanelModel(PanelModel& m);

    size_t count() const { return plugins_.size(); }
    IPetPlugin* at(size_t i) { return i < plugins_.size() ? plugins_[i].get() : nullptr; }
    IPetPlugin* find(const wchar_t* id);
    size_t indexOf(const IPetPlugin* plugin) const;

    // 启停（设置页开关）：即时生效并写 plugins_state.txt
    void setEnabled(size_t index, bool on);
    void saveState();

    DesktopPet* pet() { return pet_; }
    Win32LayeredWindow* window() { return window_; }
    const std::wstring& dataDir() const { return dataDir_; }

private:
    void registerBuiltins();
    void loadDllPlugins();
    void loadState();

    std::vector<std::unique_ptr<IPetPlugin>> plugins_;
    std::vector<HMODULE> dllModules_;
    Win32LayeredWindow* window_ = nullptr;
    DesktopPet* pet_ = nullptr;
    std::wstring dataDir_;
};

}  // namespace pet
