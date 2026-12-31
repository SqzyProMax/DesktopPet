#pragma once

// ---------------------------------------------------------------------------
// DesktopPet 插件 SDK（C ABI，v1）
// 第三方插件编译成 DLL 放进 plugins/ 目录，主程序启动时自动扫描加载。
// 写法：实现 petplugin_def() 导出函数，返回 PetPluginDefV1 结构体即可。
// 参考 plugins/ExamplePlugin.cpp 的完整示例。
// ---------------------------------------------------------------------------

#define PET_PLUGIN_API_VERSION 1

typedef struct PetPluginApiV1 {
    // 宿主上下文句柄：调用下列函数时原样回传第一个参数即可
    void* user;
    // 桌宠头顶冒气泡（durationMs 最短 400）
    void (*say)(void* user, const wchar_t* text, unsigned durationMs);
    // 让桌宠开心一下（害羞晃动 + 爱心）
    void (*cheer)(void* user);
    // 桌宠主窗口当前位置（物理像素）
    long (*pet_x)(void* user);
    long (*pet_y)(void* user);
    // 平移桌宠窗口（内部自动 clamp 在虚拟桌面内）；被拖动/移动失败返回 0
    void (*pet_move_by)(void* user, long dx, long dy);
    // 系统开机毫秒数（GetTickCount64）
    unsigned long long (*tick64)(void* user);
    // 宿主随机数（xorshift，非线程安全）
    unsigned (*rand32)(void* user);
} PetPluginApiV1;

typedef struct PetPluginDefV1 {
    unsigned apiVersion;          // 必须等于 PET_PLUGIN_API_VERSION
    const wchar_t* id;            // 唯一标识（持久化启停状态用，勿用中文）
    const wchar_t* name;          // 显示名（可中文）
    const wchar_t* desc;          // 一句话描述
    void (*on_enable)(const PetPluginApiV1* api);   // 插件被启用时调用一次
    void (*on_tick)(unsigned dtMs);                 // 约 30FPS 的节拍（仅启用时）
    void (*on_disable)(void);                       // 插件被停用/程序退出时调用
} PetPluginDefV1;

// 插件 DLL 必须导出（建议 extern "C" __cdecl）：
//   const PetPluginDefV1* petplugin_def(void);
