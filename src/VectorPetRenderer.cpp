#include "VectorPetRenderer.h"

#include "DesktopPet.h"
#include "PetEffects.h"

#include <algorithm>
#include <cmath>
#include <memory>

namespace pet {
namespace {

// 矢量小猫按 160x160 的虚拟坐标绘制，再整体缩放到当前画布
constexpr float kScale = 1.45f;
constexpr float kCenterX = 80.0f;
constexpr float kGroundY = 132.0f;
constexpr float kBodyCenterY = 94.0f;
constexpr float kVirtualAnchorX = 80.0f;
constexpr float kVirtualAnchorY = 152.0f;

void shrinkTriangle(const Gdiplus::PointF in[3], float ratio, Gdiplus::PointF out[3]) {
    const float cx = (in[0].X + in[1].X + in[2].X) / 3.0f;
    const float cy = (in[0].Y + in[1].Y + in[2].Y) / 3.0f;
    for (int i = 0; i < 3; ++i) {
        out[i].X = cx + (in[i].X - cx) * ratio;
        out[i].Y = cy + (in[i].Y - cy) * ratio;
    }
}

}  // namespace

std::unique_ptr<IPetRenderer> makeVectorPetRenderer() {
    return std::make_unique<VectorPetRenderer>();
}

void VectorPetRenderer::drawFrame(Gdiplus::Graphics& g, const PetFrame& frame) const {
    // 虚拟坐标(160x160) -> 当前画布：脚底对齐锚点并按 kScale 放大
    const Gdiplus::GraphicsState canvasSaved = g.Save();
    {
        Gdiplus::Matrix base;
        base.Translate(-kVirtualAnchorX, -kVirtualAnchorY, Gdiplus::MatrixOrderAppend);
        base.Scale(kScale, kScale, Gdiplus::MatrixOrderAppend);
        base.Translate(DesktopPet::kAnchorX, DesktopPet::kAnchorY,
                       Gdiplus::MatrixOrderAppend);
        g.SetTransform(&base);
    }

    // 地面阴影固定在地板上，跳跃时缩小变淡，不随身体旋转
    const float shadowScale =
        std::max(0.55f, 1.0f - frame.jumpOffset / 85.0f);
    const BYTE shadowAlpha = static_cast<BYTE>(
        std::max(22.0f, 68.0f - frame.jumpOffset * 1.2f));
    Gdiplus::SolidBrush shadowBrush(Gdiplus::Color(shadowAlpha, 60, 56, 70));
    g.FillEllipse(&shadowBrush,
                  kCenterX - 34.0f * shadowScale,
                  kGroundY - 7.0f * shadowScale,
                  68.0f * shadowScale,
                  14.0f * shadowScale);

    // 旋转/整体缩放只作用于宠物本体，绕身体中心进行；视线会让它微微前倾
    const Gdiplus::GraphicsState saved = g.Save();
    const float rotation = frame.tiltDeg + frame.lookX * 3.5f;
    const float uniform = std::max(0.05f, frame.scale);
    {
        // GDI+ 的 Append 按调用顺序作用：身体中心旋转 -> 缩放 -> 对齐脚底锚点
        Gdiplus::Matrix m;
        m.Translate(-kCenterX, -kBodyCenterY, Gdiplus::MatrixOrderAppend);
        m.Scale(uniform, uniform, Gdiplus::MatrixOrderAppend);
        m.Rotate(rotation, Gdiplus::MatrixOrderAppend);
        m.Translate(kCenterX, kBodyCenterY, Gdiplus::MatrixOrderAppend);
        m.Translate(-kVirtualAnchorX, -kVirtualAnchorY, Gdiplus::MatrixOrderAppend);
        m.Scale(kScale, kScale, Gdiplus::MatrixOrderAppend);
        m.Translate(DesktopPet::kAnchorX, DesktopPet::kAnchorY,
                    Gdiplus::MatrixOrderAppend);
        g.SetTransform(&m);
    }

    const float bodyW = 76.0f + frame.breath * 3.0f;
    const float bodyH = (68.0f + frame.breath * 3.0f) * frame.squash;
    const float bodyCx = kCenterX + frame.lookX * 3.5f;
    const float bodyCy = kBodyCenterY - frame.jumpOffset + frame.lookY * 2.0f;
    const float left = bodyCx - bodyW * 0.5f;
    const float right = bodyCx + bodyW * 0.5f;
    const float top = bodyCy - bodyH * 0.5f;

    Gdiplus::SolidBrush bodyBrush(Gdiplus::Color(255, 250, 214, 156));
    Gdiplus::Pen outlinePen(Gdiplus::Color(255, 198, 146, 92), 1.5f);
    Gdiplus::SolidBrush innerEarBrush(Gdiplus::Color(220, 255, 172, 178));

    // 两只耳朵
    const Gdiplus::PointF leftEar[3] = {
        {left + 9.0f, top + 17.0f},
        {left + 3.0f, top - 16.0f},
        {left + 31.0f, top + 3.0f}
    };
    const Gdiplus::PointF rightEar[3] = {
        {right - 9.0f, top + 17.0f},
        {right - 3.0f, top - 16.0f},
        {right - 31.0f, top + 3.0f}
    };
    Gdiplus::PointF innerLeft[3], innerRight[3];
    shrinkTriangle(leftEar, 0.48f, innerLeft);
    shrinkTriangle(rightEar, 0.48f, innerRight);

    g.FillPolygon(&bodyBrush, leftEar, 3);
    g.FillPolygon(&bodyBrush, rightEar, 3);
    g.FillPolygon(&innerEarBrush, innerLeft, 3);
    g.FillPolygon(&innerEarBrush, innerRight, 3);
    g.DrawPolygon(&outlinePen, leftEar, 3);
    g.DrawPolygon(&outlinePen, rightEar, 3);

    // 圆滚滚的身体
    g.FillEllipse(&bodyBrush, left, top, bodyW, bodyH);
    g.DrawEllipse(&outlinePen, left, top, bodyW, bodyH);

    // 项圈与铃铛
    const float collarY = top + bodyH * 0.76f;
    Gdiplus::Pen collarPen(Gdiplus::Color(255, 232, 108, 84), 4.0f);
    g.DrawArc(&collarPen, bodyCx - 28.0f, collarY - 10.0f, 56.0f, 20.0f, 15.0f, 150.0f);
    Gdiplus::SolidBrush bellBrush(Gdiplus::Color(255, 245, 198, 72));
    g.FillEllipse(&bellBrush, bodyCx - 5.0f, collarY + 4.0f, 10.0f, 10.0f);

    // 眼睛：blink 从 0 到 1 逐渐闭合；look 让眼珠跟着鼠标偏一点
    const float eyeY = top + bodyH * 0.43f + frame.lookY * 1.6f;
    const float eyeOpen = 1.0f - frame.blink;
    Gdiplus::SolidBrush eyeBrush(Gdiplus::Color(255, 66, 52, 46));
    Gdiplus::SolidBrush highlightBrush(Gdiplus::Color(255, 255, 255, 255));
    Gdiplus::Pen closedEyePen(Gdiplus::Color(255, 66, 52, 46), 2.0f);

    const float eyeX[2] = {bodyCx - 17.0f + frame.lookX * 2.2f,
                           bodyCx + 17.0f + frame.lookX * 2.2f};
    for (int i = 0; i < 2; ++i) {
        if (eyeOpen > 0.15f) {
            const float h = 11.0f * eyeOpen;
            g.FillEllipse(&eyeBrush, eyeX[i] - 4.0f, eyeY - h * 0.5f, 8.0f, h);
            if (eyeOpen > 0.55f) {
                g.FillEllipse(&highlightBrush, eyeX[i] - 2.2f, eyeY - h * 0.5f + 1.5f,
                              2.6f, 2.6f);
            }
        } else {
            g.DrawArc(&closedEyePen, eyeX[i] - 5.0f, eyeY - 1.0f, 10.0f, 6.0f,
                      15.0f, 150.0f);
        }
    }

    // 腮红
    Gdiplus::SolidBrush blushBrush(Gdiplus::Color(140, 255, 145, 155));
    g.FillEllipse(&blushBrush, bodyCx - 31.0f, eyeY + 11.0f, 13.0f, 7.0f);
    g.FillEllipse(&blushBrush, bodyCx + 18.0f, eyeY + 11.0f, 13.0f, 7.0f);

    // 小 "w" 嘴
    Gdiplus::Pen mouthPen(Gdiplus::Color(255, 128, 88, 76), 1.8f);
    g.DrawArc(&mouthPen, bodyCx - 7.0f, eyeY + 11.0f, 7.0f, 6.0f, 10.0f, 160.0f);
    g.DrawArc(&mouthPen, bodyCx, eyeY + 11.0f, 7.0f, 6.0f, 10.0f, 160.0f);

    g.Restore(saved);
    g.Restore(canvasSaved);

    // 星光、小爱心与气泡台词画在画布坐标系，不随宠物旋转/缩放
    drawIdleSparkles(g, frame, static_cast<float>(DesktopPet::kWidth),
                     static_cast<float>(DesktopPet::kHeight));
    drawHeartsOverlay(g, frame, static_cast<float>(DesktopPet::kWidth),
                      static_cast<float>(DesktopPet::kHeight));
    drawSpeechBubble(g, frame, static_cast<float>(DesktopPet::kWidth),
                     static_cast<float>(DesktopPet::kHeight));
}

bool VectorPetRenderer::hitTest(float localX, float localY) const {
    // 先换算回 160x160 虚拟坐标，再近似身体椭圆与两只耳朵的覆盖范围
    const float vx = (localX - DesktopPet::kAnchorX) / kScale + kVirtualAnchorX;
    const float vy = (localY - DesktopPet::kAnchorY) / kScale + kVirtualAnchorY;
    const float dx = (vx - kCenterX) / 44.0f;
    const float dy = (vy - kBodyCenterY) / 42.0f;
    if (dx * dx + dy * dy <= 1.0f) return true;

    if (vy >= 44.0f && vy <= 82.0f &&
        ((vx >= 44.0f && vx <= 74.0f) || (vx >= 86.0f && vx <= 116.0f))) {
        return true;
    }
    return false;
}

}  // namespace pet
