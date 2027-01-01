#pragma once

// ---------------------------------------------------------------------------
// 内置插件声明。实现见 src/Plugins.cpp。
// QuickPanel 等模块通过 PluginHost::find(id) + static_cast 访问这些扩展方法。
// ---------------------------------------------------------------------------

#include "PluginHost.h"

#include <map>
#include <string>
#include <vector>

namespace pet {

// 1. 键盘反应：打字时桌宠跟着一起敲（WH_KEYBOARD_LL 低级钩子）
class TypingEchoPlugin : public IPetPlugin {
public:
    const wchar_t* id() const override { return L"typing"; }
    const wchar_t* name() const override { return L"键盘反应"; }
    const wchar_t* desc() const override { return L"打字时桌宠跟着敲，偶尔点评你的手速"; }
    int icon() const override { return kIconTerminal; }
    bool enabled() const override { return enabled_; }
    void setEnabled(bool on) override { enabled_ = on; }
    void onEnable(PluginHost& host) override;
    void onDisable(PluginHost& host) override;
    void onTick(uint32_t dtMs, PluginHost& host) override;
    // 键盘钩子回调入口（主线程内调用，轻量：只计数 + 打动画节拍）
    void onKeyboardPulse();

private:
    bool enabled_ = false;
    HHOOK hook_ = nullptr;
    uint64_t lastKeyTick_ = 0;
    uint32_t keyCount_ = 0;
    uint32_t nextPhraseAt_ = 24;
    uint64_t lastPhraseTick_ = 0;
    uint32_t rng_ = 0x1234567u;
    PluginHost* host_ = nullptr;
};

// 2. 剪贴板翻译：复制英文自动翻译并冒气泡（免费在线词典，不需要 API Key）
class ClipboardPlugin : public IPetPlugin {
public:
    const wchar_t* id() const override { return L"clipboard"; }
    const wchar_t* name() const override { return L"剪贴板翻译"; }
    const wchar_t* desc() const override { return L"复制英文自动翻译成气泡（免费词典）"; }
    int icon() const override { return kIconCopy; }
    bool enabled() const override { return enabled_; }
    void setEnabled(bool on) override { enabled_ = on; }
    bool wantsClipboard() const override { return true; }
    bool onMessage(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp, PluginHost& host) override;

private:
    bool enabled_ = false;
    std::wstring lastText_;
    uint64_t lastRespTick_ = 0;
    uint64_t lastAskTick_ = 0;
};

// 3. 节日倒计时：概览页横幅 + 每天开机播报（固化内容，不设开关）
class CountdownPlugin : public IPetPlugin {
public:
    const wchar_t* id() const override { return L"countdown"; }
    const wchar_t* name() const override { return L"节日倒计时"; }
    const wchar_t* desc() const override { return L"概览页显示最近的节日还有几天"; }
    int icon() const override { return kIconClock; }
    bool enabled() const override { return enabled_; }
    bool toggleable() const override { return false; }
    void setEnabled(bool on) override { enabled_ = on; }
    void onTick(uint32_t dtMs, PluginHost& host) override;
    void onFillModel(PanelModel& m) override;

private:
    bool enabled_ = false;
    int lastDay_ = -1;
};

// 4. 习惯打卡：每日三个小习惯 + 连续天数（固化内容，不设开关）
class HabitPlugin : public IPetPlugin {
public:
    const wchar_t* id() const override { return L"habits"; }
    const wchar_t* name() const override { return L"习惯打卡"; }
    const wchar_t* desc() const override { return L"每天打卡喝水/专注/早睡，攒连续天数"; }
    int icon() const override { return kIconCheck; }
    bool enabled() const override { return enabled_; }
    bool toggleable() const override { return false; }
    void setEnabled(bool on) override { enabled_ = on; }
    void onEnable(PluginHost& host) override { dataDir_ = host.dataDir(); }
    void onFillModel(PanelModel& m) override;

    // 切换今天的某个习惯（0=喝水 1=专注 2=早睡），返回切换后的状态
    bool toggle(int index, PluginHost& host);
    const wchar_t* habitName(int index) const;

private:
    void ensureLoaded();
    void loadFromDisk();
    void save();
    bool enabled_ = false;
    // 日期 "2026-12-31" -> 三个习惯是否完成
    std::map<std::wstring, std::vector<bool>> records_;
    bool loaded_ = false;
    std::wstring dataDir_;
};

// 5. 系统监控：CPU / 内存实时显示（侧栏底部）
class SysMonPlugin : public IPetPlugin {
public:
    const wchar_t* id() const override { return L"sysmon"; }
    const wchar_t* name() const override { return L"系统监控"; }
    const wchar_t* desc() const override { return L"侧栏显示 CPU / 内存实时状态"; }
    int icon() const override { return kIconPulse; }
    bool enabled() const override { return enabled_; }
    void setEnabled(bool on) override { enabled_ = on; }
    void onTick(uint32_t dtMs, PluginHost& host) override;
    void onFillModel(PanelModel& m) override;

private:
    bool enabled_ = false;
    uint32_t sampleAcc_ = 0;
    ULONGLONG lastIdle_ = 0, lastBusy_ = 0, lastTotal_ = 0;
    int cpuPercent_ = 0;
    int memPercent_ = 0;
};

// 由 Plugins.cpp 提供：把全部内置插件实例 push 进 out（PluginHost::init 调用）
void registerBuiltinPlugins(std::vector<std::unique_ptr<IPetPlugin>>& out);

}  // namespace pet
