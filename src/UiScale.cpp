#include "UiScale.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <cmath>

// 老版本 SDK 头里可能没有这个宏：Per-Monitor V2 的上下文常量固定为 -4
#ifndef DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2
#define DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2 \
    reinterpret_cast<DPI_AWARENESS_CONTEXT>(static_cast<LONG_PTR>(-4))
#endif

namespace pet {
namespace {

float g_uiScale = 1.0f;

}  // namespace

void enableDpiAwareness() {
    // 优先 Per-Monitor V2（Win10 1703+），动态取地址以便在旧系统上自动退化
    HMODULE user32 = GetModuleHandleW(L"user32.dll");
    if (user32 != nullptr) {
        using SetDpiAwarenessContextFn = BOOL(WINAPI*)(DPI_AWARENESS_CONTEXT);
        auto fn = reinterpret_cast<SetDpiAwarenessContextFn>(
            reinterpret_cast<void*>(GetProcAddress(user32, "SetProcessDpiAwarenessContext")));
        if (fn != nullptr && fn(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2)) {
            return;
        }
    }
    // Win7 / Win8.1 退化方案
    SetProcessDPIAware();
}

void detectUiScale() {
    int dpi = 96;
    HDC dc = GetDC(nullptr);
    if (dc != nullptr) {
        dpi = GetDeviceCaps(dc, LOGPIXELSX);
        ReleaseDC(nullptr, dc);
    }
    if (dpi < 72) dpi = 96;
    float s = static_cast<float>(dpi) / 96.0f;
    if (s < 1.0f) s = 1.0f;
    if (s > 3.0f) s = 3.0f;
    g_uiScale = s;
}

float uiScale() { return g_uiScale; }

int uiPx(float designPx) {
    return static_cast<int>(std::lround(designPx * g_uiScale));
}

}  // namespace pet
