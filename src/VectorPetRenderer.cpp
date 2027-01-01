#include "VectorPetRenderer.h"

#include "DesktopPet.h"
#include "FileUtil.h"
#include "PetEffects.h"

#include <algorithm>
#include <memory>
#include <utility>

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

// 圆角矩形填充（渲染器本地小工具，装扮图层用）
void fillRoundRect(Gdiplus::Graphics& g, Gdiplus::Brush& brush, float x, float y,
                   float w, float h, float r) {
    r = std::min(r, std::min(w, h) * 0.5f);
    const float d = r * 2.0f;
    Gdiplus::GraphicsPath p;
    p.AddArc(x, y, d, d, 180.0f, 90.0f);
    p.AddArc(x + w - d, y, d, d, 270.0f, 90.0f);
    p.AddArc(x + w - d, y + h - d, d, d, 0.0f, 90.0f);
    p.AddArc(x, y + h - d, d, d, 90.0f, 90.0f);
    p.CloseFigure();
    g.FillPath(&brush, &p);
}

}  // namespace

std::unique_ptr<IPetRenderer> makeVectorPetRenderer() {
    return std::make_unique<VectorPetRenderer>();
}

// ---------------------------------------------------------------------------
// D3 表情包：assets/faces/{sleepy,happy,angry,eat,shy}.png 惰性加载缓存。
// 用户把任意 PNG 放进 faces 目录即可换表情；没有对应图就回退内置矢量脸。
// ---------------------------------------------------------------------------
Gdiplus::Bitmap* VectorPetRenderer::moodBitmap(int mood) const {
    if (mood <= 0 || mood >= 6) return nullptr;
    if (!moodTried_[mood]) {
        moodTried_[mood] = true;
        static const wchar_t* const kNames[6] = {L"", L"sleepy", L"happy",
                                                 L"angry", L"eat", L"shy"};
        const std::wstring path =
            exeDir() + L"assets\\faces\\" + kNames[mood] + L".png";
        if (fileExists(path)) {
            std::unique_ptr<Gdiplus::Bitmap> bmp(Gdiplus::Bitmap::FromFile(path.c_str()));
            if (bmp && bmp->GetLastStatus() == Gdiplus::Ok) {
                moodCache_[mood] = std::move(bmp);
            }
        }
    }
    const auto it = moodCache_.find(mood);
    return it == moodCache_.end() ? nullptr : it->second.get();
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
        g.MultiplyTransform(&base, Gdiplus::MatrixOrderPrepend);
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
        // GDI+ 的 Append 按调用顺序作用：先把身体中心移到原点，旋转/缩放后再移回。
        // 这里只做「虚拟坐标内的局部变换」，再叠加到当前世界变换（已含 base 与 DPI 缩放）上。
        Gdiplus::Matrix m;
        m.Translate(-kCenterX, -kBodyCenterY, Gdiplus::MatrixOrderAppend);
        m.Scale(uniform, uniform, Gdiplus::MatrixOrderAppend);
        m.Rotate(rotation, Gdiplus::MatrixOrderAppend);
        m.Translate(kCenterX, kBodyCenterY, Gdiplus::MatrixOrderAppend);
        g.MultiplyTransform(&m, Gdiplus::MatrixOrderPrepend);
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
    Gdiplus::Pen facePen(Gdiplus::Color(255, 66, 52, 46), 2.0f);
    facePen.SetStartCap(Gdiplus::LineCapRound);
    facePen.SetEndCap(Gdiplus::LineCapRound);

    const float eyeX[2] = {bodyCx - 17.0f + frame.lookX * 2.2f,
                           bodyCx + 17.0f + frame.lookX * 2.2f};
    const bool shy = frame.petting > 0.5f || frame.mood == 5;

    // D3 表情包优先：faces 目录里有对应图就整张贴上去（圆形裁剪贴住脸）
    Gdiplus::Bitmap* faceImg = moodBitmap(frame.mood);
    if (faceImg != nullptr) {
        Gdiplus::GraphicsPath clip;
        clip.AddEllipse(bodyCx - 33.0f, top + 4.0f, 66.0f, 56.0f);
        const Gdiplus::GraphicsState st = g.Save();
        g.SetClip(&clip);
        g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
        g.DrawImage(faceImg, bodyCx - 31.0f, top + 6.0f, 62.0f, 52.0f);
        g.Restore(st);
    } else {
        for (int i = 0; i < 2; ++i) {
            if (eyeOpen > 0.15f) {
                if (frame.mood == 2 && eyeOpen > 0.8f) {
                    // 开心笑眼：向上弯的弧线
                    g.DrawArc(&facePen, eyeX[i] - 6.0f, eyeY - 4.5f, 12.0f, 9.0f,
                              200.0f, 140.0f);
                } else {
                    const float h = 11.0f * eyeOpen;
                    g.FillEllipse(&eyeBrush, eyeX[i] - 4.0f, eyeY - h * 0.5f, 8.0f, h);
                    if (eyeOpen > 0.55f) {
                        g.FillEllipse(&highlightBrush, eyeX[i] - 2.2f,
                                      eyeY - h * 0.5f + 1.5f, 2.6f, 2.6f);
                    }
                    if (frame.mood == 3) {
                        // 生气：眉毛向内斜压
                        const float innerSign = i == 0 ? 1.0f : -1.0f;
                        g.DrawLine(&facePen, eyeX[i] - innerSign * 4.0f,
                                   eyeY - 10.0f, eyeX[i] + innerSign * 5.0f,
                                   eyeY - 6.5f);
                    }
                }
            } else {
                g.DrawArc(&closedEyePen, eyeX[i] - 5.0f, eyeY - 1.0f, 10.0f, 6.0f,
                          15.0f, 150.0f);
            }
        }

        // 腮红（摸头/害羞时更红更明显）
        const BYTE blushA = shy ? 205 : 140;
        Gdiplus::SolidBrush blushBrush(Gdiplus::Color(blushA, 255, 130, 148));
        g.FillEllipse(&blushBrush, bodyCx - 31.0f, eyeY + 11.0f, 13.0f, 7.0f);
        g.FillEllipse(&blushBrush, bodyCx + 18.0f, eyeY + 11.0f, 13.0f, 7.0f);

        // 嘴：普通 w 嘴；按情绪换形状
        Gdiplus::Pen mouthPen(Gdiplus::Color(255, 128, 88, 76), 1.8f);
        mouthPen.SetStartCap(Gdiplus::LineCapRound);
        mouthPen.SetEndCap(Gdiplus::LineCapRound);
        switch (shy ? 5 : frame.mood) {
            case 1:  // 犯困：打哈欠小张嘴
                g.DrawArc(&mouthPen, bodyCx - 4.5f, eyeY + 11.0f, 9.0f, 8.0f,
                          0.0f, 180.0f);
                break;
            case 3:  // 生气：向下撇的嘴
                g.DrawArc(&mouthPen, bodyCx - 5.5f, eyeY + 17.0f, 11.0f, 7.0f,
                          200.0f, 140.0f);
                break;
            case 4:  // 吃东西：O 形嘴
            {
                Gdiplus::SolidBrush mouthFill(Gdiplus::Color(220, 128, 88, 76));
                g.FillEllipse(&mouthFill, bodyCx - 4.0f, eyeY + 12.0f, 8.0f, 8.0f);
                break;
            }
            case 5:  // 害羞/摸头：波浪小嘴
                g.DrawArc(&mouthPen, bodyCx - 6.5f, eyeY + 11.0f, 6.5f, 5.5f,
                          10.0f, 160.0f);
                g.DrawArc(&mouthPen, bodyCx, eyeY + 11.0f, 6.5f, 5.5f, 10.0f,
                          160.0f);
                break;
            default:  // 普通 w 嘴
                g.DrawArc(&mouthPen, bodyCx - 7.0f, eyeY + 11.0f, 7.0f, 6.0f,
                          10.0f, 160.0f);
                g.DrawArc(&mouthPen, bodyCx, eyeY + 11.0f, 7.0f, 6.0f, 10.0f,
                          160.0f);
                break;
        }
    }

    // D1 节日装扮：帽子/围巾叠加图层（画在五官之后，帽子自然盖住耳朵一部分）
    {
        const Gdiplus::SmoothingMode oldMode = g.GetSmoothingMode();
        const float hatBaseY = top + 6.0f;  // 头顶基线（含呼吸起伏）
        switch (frame.outfit) {
            case 1: {  // 圣诞帽：红锥 + 白边 + 绒球，微微歪着戴
                Gdiplus::SolidBrush red(Gdiplus::Color(255, 235, 84, 90));
                Gdiplus::SolidBrush white(Gdiplus::Color(255, 255, 252, 246));
                Gdiplus::PointF tri[3] = {
                    {bodyCx + 24.0f, hatBaseY + 2.0f},
                    {bodyCx - 30.0f, hatBaseY - 2.0f},
                    {bodyCx - 12.0f, hatBaseY - 34.0f}
                };
                g.FillPolygon(&red, tri, 3);
                g.FillEllipse(&white, bodyCx - 22.0f, hatBaseY - 40.0f, 12.0f, 12.0f);
                fillRoundRect(g, white, bodyCx - 34.0f, hatBaseY - 6.0f, 62.0f, 10.0f,
                              5.0f);
                break;
            }
            case 2: {  // 冬日围巾：厚厚一圈 + 垂下的一角（盖住项圈）
                Gdiplus::SolidBrush red(Gdiplus::Color(255, 235, 84, 90));
                const float scarfY = top + bodyH * 0.76f;
                fillRoundRect(g, red, bodyCx - 32.0f, scarfY - 8.0f, 64.0f, 13.0f,
                              6.5f);
                fillRoundRect(g, red, bodyCx + 12.0f, scarfY + 2.0f, 15.0f, 24.0f,
                              5.0f);
                Gdiplus::Pen tassel(Gdiplus::Color(255, 255, 220, 214), 1.6f);
                for (int i = 0; i < 3; ++i) {
                    const float tx = bodyCx + 14.0f + static_cast<float>(i) * 5.0f;
                    g.DrawLine(&tassel, tx, scarfY + 26.0f, tx, scarfY + 31.0f);
                }
                break;
            }
            case 3: {  // 兔耳：两只白色长耳从头顶立起来
                Gdiplus::SolidBrush white(Gdiplus::Color(255, 255, 252, 248));
                Gdiplus::SolidBrush pink(Gdiplus::Color(230, 255, 190, 205));
                g.FillEllipse(&white, bodyCx - 26.0f, hatBaseY - 52.0f, 14.0f, 48.0f);
                g.FillEllipse(&white, bodyCx + 12.0f, hatBaseY - 52.0f, 14.0f, 48.0f);
                g.FillEllipse(&pink, bodyCx - 22.0f, hatBaseY - 44.0f, 6.0f, 34.0f);
                g.FillEllipse(&pink, bodyCx + 16.0f, hatBaseY - 44.0f, 6.0f, 34.0f);
                break;
            }
            case 4: {  // 生日帽：粉紫圆锥 + 金色绒球
                Gdiplus::SolidBrush pink(Gdiplus::Color(255, 240, 150, 205));
                Gdiplus::SolidBrush gold(Gdiplus::Color(255, 255, 208, 84));
                Gdiplus::PointF tri[3] = {
                    {bodyCx - 24.0f, hatBaseY - 2.0f},
                    {bodyCx + 24.0f, hatBaseY - 2.0f},
                    {bodyCx, hatBaseY - 40.0f}
                };
                g.FillPolygon(&pink, tri, 3);
                g.FillEllipse(&gold, bodyCx - 6.0f, hatBaseY - 47.0f, 12.0f, 12.0f);
                break;
            }
            default:
                break;
        }
        if (frame.outfit != 0) g.SetSmoothingMode(oldMode);
    }

    g.Restore(saved);
    g.Restore(canvasSaved);

    // 星光、小爱心、Zzz 与气泡台词画在画布坐标系，不随宠物旋转/缩放
    drawIdleSparkles(g, frame, static_cast<float>(DesktopPet::kWidth),
                     static_cast<float>(DesktopPet::kHeight));
    drawHeartsOverlay(g, frame, static_cast<float>(DesktopPet::kWidth),
                      static_cast<float>(DesktopPet::kHeight));
    drawZzzOverlay(g, frame, static_cast<float>(DesktopPet::kWidth),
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
