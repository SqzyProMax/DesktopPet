#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
// 注意：不要用 WIN32_LEAN_AND_MEAN，gdiplus.h 需要完整的 COM/OLE 头文件
#include <windows.h>
#include <gdiplus.h>

#include <algorithm>
#include <cmath>

#include "PetTypes.h"

namespace pet {

// 头顶飘起的小爱心特效（画在画布坐标系，不随宠物本体旋转/缩放）
inline void drawHeartsOverlay(Gdiplus::Graphics& g, const PetFrame& frame) {
    if (frame.hearts <= 0.0f || frame.hearts >= 1.0f) return;

    constexpr float kPi = 3.14159265358979323846f;
    constexpr float kBaseX = 80.0f;
    constexpr float kBaseY = 66.0f;

    const Gdiplus::SmoothingMode oldMode = g.GetSmoothingMode();
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);

    const float offsets[3][2] = {{-16.0f, 0.0f}, {14.0f, -4.0f}, {0.0f, -10.0f}};
    const float sizes[3] = {5.2f, 4.4f, 6.2f};

    for (int i = 0; i < 3; ++i) {
        // 每颗爱心错开一点出发时间，形成连续飘起的效果
        const float local = std::clamp(frame.hearts * 1.35f - i * 0.16f, 0.0f, 1.0f);
        if (local <= 0.0f || local >= 1.0f) continue;

        const float alpha = std::sin(kPi * local);
        const float s = sizes[i];
        const float cx = kBaseX + offsets[i][0];
        const float cy = kBaseY + offsets[i][1] - local * 40.0f;

        Gdiplus::GraphicsPath path;
        path.AddBezier(cx, cy + s * 0.35f,
                       cx - s * 0.95f, cy - s * 0.30f,
                       cx - s * 0.45f, cy - s * 0.95f,
                       cx, cy - s * 0.35f);
        path.AddBezier(cx, cy - s * 0.35f,
                       cx + s * 0.45f, cy - s * 0.95f,
                       cx + s * 0.95f, cy - s * 0.30f,
                       cx, cy + s * 0.35f);
        path.CloseFigure();

        const BYTE a = static_cast<BYTE>(std::clamp(alpha * 235.0f, 0.0f, 255.0f));
        Gdiplus::SolidBrush brush(Gdiplus::Color(a, 255, 122, 156));
        g.FillPath(&brush, &path);
    }

    g.SetSmoothingMode(oldMode);
}

}  // namespace pet
