#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
// 注意：不要用 WIN32_LEAN_AND_MEAN，gdiplus.h 需要完整的 COM/OLE 头文件
#include <windows.h>
#include <gdiplus.h>

#include <algorithm>
#include <cmath>
#include <cwchar>

#include "PetTypes.h"

namespace pet {

// 头顶飘起的小爱心特效（画在画布坐标系，不随宠物本体旋转/缩放）
inline void drawHeartsOverlay(Gdiplus::Graphics& g, const PetFrame& frame,
                              float canvasW, float canvasH) {
    if (frame.hearts <= 0.0f || frame.hearts >= 1.0f) return;

    constexpr float kPi = 3.14159265358979323846f;
    const float baseX = canvasW * 0.5f;
    const float baseY = canvasH - 138.0f;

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
        const float cx = baseX + offsets[i][0];
        const float cy = baseY + offsets[i][1] - local * 40.0f;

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

// 待机星光：宠物旁边缓慢明灭的几颗四角小星星（画在画布坐标系）
inline void drawIdleSparkles(Gdiplus::Graphics& g, const PetFrame& frame,
                             float canvasW, float canvasH) {
    if (frame.sparkle <= 0.0f || frame.sparkle >= 1.0f) return;

    constexpr float kPi = 3.14159265358979323846f;
    const float env = std::sin(kPi * frame.sparkle);  // 整体淡入淡出
    const float baseX = canvasW * 0.5f;
    const float baseY = canvasH;

    // 三颗星星的位置（相对画布）与大小、颜色
    const float pos[3][3] = {
        {baseX - 76.0f, baseY - 174.0f, 5.4f},
        {baseX + 80.0f, baseY - 190.0f, 6.4f},
        {baseX + 58.0f, baseY - 216.0f, 4.2f}
    };
    const Gdiplus::Color colors[3] = {
        Gdiplus::Color(255, 255, 214, 120),
        Gdiplus::Color(255, 255, 158, 196),
        Gdiplus::Color(255, 160, 200, 255)
    };

    const Gdiplus::SmoothingMode oldMode = g.GetSmoothingMode();
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);

    for (int i = 0; i < 3; ++i) {
        const float twinkle =
            0.55f + 0.45f * std::sin(frame.sparkle * 22.0f + static_cast<float>(i) * 2.1f);
        const float alpha =
            std::clamp(env * twinkle * 190.0f, 0.0f, 210.0f);
        if (alpha < 6.0f) continue;

        const float cx = pos[i][0];
        const float cy = pos[i][1] + std::sin(frame.sparkle * 9.0f + i) * 3.0f;
        const float s = pos[i][2] * (0.55f + 0.45f * twinkle);
        const float k = s * 0.22f;  // 星芒腰部宽度

        Gdiplus::PointF star[8] = {
            {cx, cy - s}, {cx + k, cy - k}, {cx + s, cy}, {cx + k, cy + k},
            {cx, cy + s}, {cx - k, cy + k}, {cx - s, cy}, {cx - k, cy - k}
        };
        const Gdiplus::Color c(colors[i].GetR(), colors[i].GetG(),
                               colors[i].GetB(), static_cast<BYTE>(alpha));
        Gdiplus::SolidBrush brush(c);
        g.FillPolygon(&brush, star, 8);

        // 中心一点白芯，更有光泽
        const float core = s * 0.22f;
        const Gdiplus::Color white(255, 255, 255, static_cast<BYTE>(alpha * 0.9f));
        Gdiplus::SolidBrush coreBrush(white);
        g.FillEllipse(&coreBrush, cx - core, cy - core, core * 2.0f, core * 2.0f);
    }

    g.SetSmoothingMode(oldMode);
}

// 选一个系统里装了的中文字体（GDI+ 字体缺失时中文会变方块）
inline const wchar_t* pickCjkFontFamily() {
    static const wchar_t* const kCandidates[] = {
        L"Microsoft YaHei UI", L"Microsoft YaHei",
        L"SimHei", L"SimSun", L"Segoe UI"
    };
    for (const wchar_t* name : kCandidates) {
        Gdiplus::FontFamily family(name);
        if (family.IsAvailable()) return name;
    }
    return L"Microsoft YaHei UI";
}

// 犯困冒 Zzz：头顶右上方几个「Z」错落上浮淡出（B2 深夜作息）
inline void drawZzzOverlay(Gdiplus::Graphics& g, const PetFrame& frame,
                           float canvasW, float canvasH) {
    if (frame.zzz <= 0.0f || frame.zzz >= 1.0f) return;

    constexpr float kPi = 3.14159265358979323846f;
    const Gdiplus::SmoothingMode oldMode = g.GetSmoothingMode();
    const Gdiplus::TextRenderingHint oldHint = g.GetTextRenderingHint();
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    g.SetTextRenderingHint(Gdiplus::TextRenderingHintAntiAliasGridFit);

    const float baseX = canvasW * 0.5f + 40.0f;
    const float baseY = canvasH - 150.0f;

    // 三个 Z 依次错开出发，大小递增，边飘边淡出
    for (int i = 0; i < 3; ++i) {
        const float local = std::clamp(frame.zzz * 1.5f - i * 0.22f, 0.0f, 1.0f);
        if (local <= 0.0f || local >= 1.0f) continue;

        const float alpha = std::sin(kPi * local);
        const float size = 10.0f + static_cast<float>(i) * 3.5f;
        const float cx = baseX + static_cast<float>(i) * 11.0f + local * 9.0f;
        const float cy = baseY - static_cast<float>(i) * 9.0f - local * 34.0f;

        const BYTE a = static_cast<BYTE>(std::clamp(alpha * 200.0f, 0.0f, 255.0f));
        Gdiplus::SolidBrush brush(Gdiplus::Color(a, 122, 138, 196));
        Gdiplus::StringFormat fmt;
        fmt.SetAlignment(Gdiplus::StringAlignmentCenter);
        fmt.SetLineAlignment(Gdiplus::StringAlignmentCenter);
        Gdiplus::Font f(pickCjkFontFamily(), size, Gdiplus::FontStyleBold,
                        Gdiplus::UnitPixel);
        g.DrawString(L"Z", 1, &f, Gdiplus::RectF(cx - 12.0f, cy - 12.0f, 24.0f, 24.0f),
                     &fmt, &brush);
    }

    g.SetTextRenderingHint(oldHint);
    g.SetSmoothingMode(oldMode);
}

// 圆角矩形路径
inline void buildRoundRectPath(Gdiplus::GraphicsPath& path, float left, float top,
                               float width, float height, float radius) {
    const float r = std::min({radius, width * 0.5f, height * 0.5f});
    const float d = r * 2.0f;
    path.AddArc(left, top, d, d, 180.0f, 90.0f);
    path.AddArc(left + width - d, top, d, d, 270.0f, 90.0f);
    path.AddArc(left + width - d, top + height - d, d, d, 0.0f, 90.0f);
    path.AddArc(left, top + height - d, d, d, 90.0f, 90.0f);
    path.CloseFigure();
}

// 头顶气泡台词：白色圆角气泡 + 小尾巴指向宠物
inline void drawSpeechBubble(Gdiplus::Graphics& g, const PetFrame& frame,
                             float canvasW, float canvasH) {
    if (frame.bubbleText == nullptr || frame.bubbleText[0] == L'\0' ||
        frame.bubbleAlpha <= 0.01f) {
        return;
    }

    const Gdiplus::SmoothingMode oldSmooth = g.GetSmoothingMode();
    const Gdiplus::TextRenderingHint oldHint = g.GetTextRenderingHint();
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    g.SetTextRenderingHint(Gdiplus::TextRenderingHintAntiAliasGridFit);

    Gdiplus::Font font(pickCjkFontFamily(), 14.0f, Gdiplus::FontStyleRegular,
                       Gdiplus::UnitPixel);
    const INT textLen = static_cast<INT>(std::wcslen(frame.bubbleText));

    Gdiplus::RectF bound;
    g.MeasureString(frame.bubbleText, textLen, &font,
                    Gdiplus::PointF(0.0f, 0.0f), &bound);

    constexpr float kPadX = 13.0f;
    constexpr float kPadY = 7.0f;
    const float maxW = canvasW - 14.0f;
    const float bubbleW = std::min(std::max(bound.Width + kPadX * 2.0f, 58.0f), maxW);
    const float bubbleH = std::max(bound.Height + kPadY * 2.0f, 34.0f);

    const float cx = canvasW * 0.5f;
    float left = cx - bubbleW * 0.5f;
    float top = canvasH - 190.0f - bubbleH;  // 默认：气泡底边（尾巴根部）贴近头顶

    // 贴屏幕边时窗口的透明留白会探出屏幕：把气泡整体推回屏幕内的可见区域
    if (frame.safeRight - frame.safeLeft > bubbleW) {
        if (left + bubbleW > frame.safeRight) left = frame.safeRight - bubbleW;
        if (left < frame.safeLeft) left = frame.safeLeft;
    }
    if (frame.safeBottom - frame.safeTop > bubbleH) {
        if (top < frame.safeTop) top = frame.safeTop;
        if (top + bubbleH > frame.safeBottom) top = frame.safeBottom - bubbleH;
    }
    const float bottom = top + bubbleH;  // 气泡底边（尾巴根部）
    // 尾巴根部优先指向头顶中心，但必须落在气泡底边范围内
    const float tailX = std::clamp(cx, left + 14.0f, left + bubbleW - 14.0f);
    const float pivotX = left + bubbleW * 0.5f;

    const float alpha = std::clamp(frame.bubbleAlpha, 0.0f, 1.0f);
    const BYTE fillA = static_cast<BYTE>(alpha * 246.0f);
    const BYTE borderA = static_cast<BYTE>(alpha * 220.0f);
    const BYTE textA = static_cast<BYTE>(alpha * 255.0f);

    const Gdiplus::GraphicsState saved = g.Save();
    if (std::abs(frame.bubbleScale - 1.0f) > 0.001f) {
        Gdiplus::Matrix m;
        // GDI+ 的 Append 按调用顺序作用于点：先平移到原点 -> 缩放 -> 再移回
        m.Translate(-pivotX, -bottom, Gdiplus::MatrixOrderAppend);
        m.Scale(frame.bubbleScale, frame.bubbleScale, Gdiplus::MatrixOrderAppend);
        m.Translate(pivotX, bottom, Gdiplus::MatrixOrderAppend);
        g.MultiplyTransform(&m, Gdiplus::MatrixOrderPrepend);
    }

    Gdiplus::SolidBrush fillBrush(Gdiplus::Color(fillA, 255, 255, 255));
    Gdiplus::Pen borderPen(Gdiplus::Color(borderA, 142, 168, 216), 1.3f);
    borderPen.SetLineJoin(Gdiplus::LineJoinRound);

    Gdiplus::GraphicsPath bubblePath;
    buildRoundRectPath(bubblePath, left, top, bubbleW, bubbleH, bubbleH * 0.46f);
    g.FillPath(&fillBrush, &bubblePath);
    g.DrawPath(&borderPen, &bubblePath);

    // 小尾巴：先盖掉底边一小段，再描两条斜边
    constexpr float kTailHalf = 5.5f;
    constexpr float kTailH = 8.0f;
    Gdiplus::PointF tail[3] = {
        {tailX - kTailHalf, bottom - 1.0f},
        {tailX + kTailHalf, bottom - 1.0f},
        {tailX, bottom + kTailH}
    };
    g.FillPolygon(&fillBrush, tail, 3);
    g.DrawLine(&borderPen, tail[0].X, tail[0].Y, tail[2].X, tail[2].Y);
    g.DrawLine(&borderPen, tail[1].X, tail[1].Y, tail[2].X, tail[2].Y);

    Gdiplus::StringFormat format;
    format.SetAlignment(Gdiplus::StringAlignmentCenter);
    format.SetLineAlignment(Gdiplus::StringAlignmentCenter);
    format.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap |
                          Gdiplus::StringFormatFlagsNoClip);
    Gdiplus::SolidBrush textBrush(Gdiplus::Color(textA, 72, 86, 124));
    Gdiplus::RectF textRect(left + 3.0f, top + 1.0f, bubbleW - 6.0f, bubbleH - 2.0f);
    g.DrawString(frame.bubbleText, textLen, &font, textRect, &format, &textBrush);

    g.Restore(saved);
    g.SetTextRenderingHint(oldHint);
    g.SetSmoothingMode(oldSmooth);
}

}  // namespace pet
