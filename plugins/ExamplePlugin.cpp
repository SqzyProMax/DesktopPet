// ---------------------------------------------------------------------------
// DesktopPet 第三方插件示例：每隔一段时间冒泡说一句冷知识
//
// 编译（任选其一）：
//   1. MSVC 命令行：
//      cl /LD /utf-8 /EHsc ExamplePlugin.cpp /Fe:ExamplePlugin.dll
//   2. CMake（本项目主程序）：cmake -DPET_BUILD_EXAMPLE_PLUGIN=ON ..
//   3. 任何能生成 DLL 的编译器，导出 petplugin_def 即可
//
// 安装：把生成的 ExamplePlugin.dll 放进
//   %LOCALAPPDATA%\DesktopPet\plugins\  （或 exe 旁边的 plugins\ 目录）
// 重启桌宠，点面板侧栏左下角小齿轮即可看到它，可以随时开关。
// ---------------------------------------------------------------------------

#include "plugin_sdk.h"

#include <cstdio>

namespace {

unsigned gRng = 0xC0FFEEu;
unsigned long long gLastSayTick = 0;
PetPluginApiV1 gApi{};

unsigned rnd() {
    gRng ^= gRng << 13;
    gRng ^= gRng >> 17;
    gRng ^= gRng << 5;
    return gRng;
}

const wchar_t* pickTrivia() {
    static const wchar_t* kTrivia[] = {
        L"章鱼有三颗心脏哦！",
        L"蜂蜜放一千年也不会坏。",
        L"长颈鹿的脖子虽然长，但颈椎只有 7 节。",
        L"海獭睡觉时会手牵手，防止漂散。",
        L"香蕉在植物学上其实是一种浆果。",
        L"打哈欠会传染，看到这里你是不是也想打了？"
    };
    return kTrivia[rnd() % 6u];
}

void onEnable(const PetPluginApiV1* api) {
    gApi = *api;
    gLastSayTick = api->tick64(api->user);
}

void onTick(unsigned dtMs) {
    (void)dtMs;
    const unsigned long long now = gApi.tick64(gApi.user);
    if (gLastSayTick == 0) {
        gLastSayTick = now;
        return;
    }
    // 每 90 秒说一句冷知识
    if (now - gLastSayTick >= 90ull * 1000ull) {
        gLastSayTick = now;
        gApi.say(gApi.user, pickTrivia(), 3600);
    }
}

void onDisable() {
    gApi = PetPluginApiV1{};
}

PetPluginDefV1 gDef = {
    PET_PLUGIN_API_VERSION,
    L"example_trivia",                 // id（英文，持久化用）
    L"冷知识广播",                      // 名称
    L"示例插件：每 90 秒冒泡讲一条冷知识",
    &onEnable,
    &onTick,
    &onDisable
};

}  // namespace

extern "C" __declspec(dllexport) const PetPluginDefV1* __cdecl petplugin_def(void) {
    return &gDef;
}
