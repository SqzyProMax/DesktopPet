#include "DesktopPet.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace pet {
namespace {

constexpr float kPi = 3.14159265358979323846f;
constexpr uint32_t kBreathPeriodMs = 2600;
constexpr uint32_t kBlinkPeriodMs = 3700;
constexpr uint32_t kBlinkDurationMs = 170;
constexpr uint32_t kJumpMs = 760;
constexpr uint32_t kWiggleMs = 820;
constexpr uint32_t kHeartsMs = 1000;
constexpr uint32_t kExitMs = 1050;
// v3.5 情感版：摸头持续上限（正常由松手结束）与待机小动作时长
constexpr uint32_t kPurrMaxMs = 30000;
constexpr uint32_t kStretchMs = 1500;
constexpr uint32_t kDozeMs = 2200;
constexpr uint32_t kPeekMs = 1300;
constexpr uint32_t kHopMs = 900;

float clampf(float v, float lo, float hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

float smoothStep(float t) {
    return t * t * (3.0f - 2.0f * t);
}

}  // namespace

DesktopPet::DesktopPet(std::unique_ptr<IPetRenderer> renderer)
    : renderer_(std::move(renderer)) {
    nextGestureMs_ = 14000u;  // 启动先安静 14 秒，第一个随机待机小动作稍后到来
    computeFrame();
}

void DesktopPet::setRenderer(std::unique_ptr<IPetRenderer> renderer) {
    renderer_ = std::move(renderer);
    computeFrame();
}

void DesktopPet::setEventCallback(PetEventCallback cb) {
    callback_ = std::move(cb);
}

uint32_t DesktopPet::nextRandom() {
    // xorshift32，足够做动作随机，不引入 <random> 的额外开销
    rngState_ ^= rngState_ << 13;
    rngState_ ^= rngState_ >> 17;
    rngState_ ^= rngState_ << 5;
    return rngState_;
}

void DesktopPet::startReaction(Reaction reaction) {
    reaction_ = reaction;
    switch (reaction) {
        case Reaction::Jump:
            reactionDurationMs_ = kJumpMs;
            break;
        case Reaction::Wiggle:
            reactionDurationMs_ = kWiggleMs;
            break;
        case Reaction::Hearts:
            reactionDurationMs_ = kHeartsMs;
            break;
        case Reaction::Purr:            // 摸头：持续型，不设自然结束
            reactionDurationMs_ = kPurrMaxMs;
            break;
        case Reaction::Stretch:         // E2 待机小动作：各自有自然时长
            reactionDurationMs_ = kStretchMs;
            break;
        case Reaction::Doze:
            reactionDurationMs_ = kDozeMs;
            break;
        case Reaction::Peek:
            reactionDurationMs_ = kPeekMs;
            break;
        case Reaction::Hop:
            reactionDurationMs_ = kHopMs;
            break;
    }
    state_ = PetState::Feedback;
    feedbackMs_ = 0;
    // 播完/打断这个动作后，再等 18~45 秒才会随机安排下一个待机小动作
    nextGestureMs_ =
        elapsedMs_ + 18000u + (nextRandom() % 27000u);
}

void DesktopPet::tick() {
    elapsedMs_ += kTickMs;

    // 外部脉冲衰减（键盘节拍 / 走路弹跳）
    if (pulseMs_ > 0) {
        pulseMs_ = pulseMs_ > kTickMs ? pulseMs_ - kTickMs : 0;
    }

    // 气泡计时
    if (bubbleActive_) {
        bubbleMs_ += kTickMs;
        if (bubbleMs_ >= bubbleDurationMs_) {
            bubbleActive_ = false;
            bubbleMs_ = 0;
        }
    }

    // 视线平滑跟随光标（30FPS 下稍微放慢一点，跟手不抖）
    lookX_ += (lookTargetX_ - lookX_) * 0.16f;
    lookY_ += (lookTargetY_ - lookY_) * 0.16f;

    if (state_ == PetState::Feedback) {
        if (reaction_ == Reaction::Purr) {
            // 摸头是持续型动作：只要还在摸就一直保持，由 endPetting 结束
            petMs_ += kTickMs;
            if (petMs_ >= reactionDurationMs_) endPetting();  // 兜底：摸太久自动放开
        } else {
            feedbackMs_ += kTickMs;
            if (feedbackMs_ >= reactionDurationMs_) {
                feedbackMs_ = 0;
                state_ = PetState::Idle;
            }
        }
    } else if (state_ == PetState::Exiting) {
        exitMs_ += kTickMs;
    } else if (state_ == PetState::Idle) {
        // E2 待机小动作库：安静一会儿后随机做个小动作（伸懒腰/打盹/仰望/小跳/摇摆）
        if (elapsedMs_ >= nextGestureMs_) {
            const uint32_t pick = nextRandom() % 5u;
            const Reaction gesture[] = {Reaction::Stretch, Reaction::Doze,
                                        Reaction::Peek, Reaction::Hop,
                                        Reaction::Wiggle};
            startReaction(gesture[pick]);
        }
    }

    // 拖动倾斜会慢慢回正，让手感有点弹性
    if (state_ == PetState::Dragging) {
        dragTilt_ *= 0.86f;
    }

    computeFrame();
}

void DesktopPet::tickAmbient() {
    if (bubbleActive_) {
        bubbleMs_ += kTickMs;
        if (bubbleMs_ >= bubbleDurationMs_) {
            bubbleActive_ = false;
            bubbleMs_ = 0;
        }
    }
    computeFrame();
}

void DesktopPet::beginDrag(Vec2 local, Vec2 screen) {
    if (state_ == PetState::Exiting) return;  // 告别中不再响应拖动
    feedbackMs_ = 0;
    dragTilt_ = -6.0f;  // 被拎起来时先歪一下头
    state_ = PetState::Dragging;
    computeFrame();
    emit(EventType::DragStart, local, screen);
}

void DesktopPet::updateDrag(float deltaX) {
    // 横向拖得越快，身体倾斜越明显，上限 ±14 度
    dragTilt_ = clampf(dragTilt_ - deltaX * 0.6f, -14.0f, 14.0f);
    computeFrame();
}

void DesktopPet::endDrag(Vec2 local, Vec2 screen) {
    dragTilt_ = 0.0f;
    state_ = PetState::Idle;
    computeFrame();
    emit(EventType::DragEnd, local, screen);
}

void DesktopPet::tap(Vec2 local, Vec2 screen) {
    if (state_ == PetState::Exiting) return;
    startReaction(static_cast<Reaction>(nextRandom() % 3u));
    computeFrame();
    emit(EventType::Tap, local, screen);
}

void DesktopPet::doubleTap(Vec2 local, Vec2 screen) {
    if (state_ == PetState::Exiting) return;
    // 双击固定给更热烈的反馈：冒爱心
    startReaction(Reaction::Hearts);
    computeFrame();
    emit(EventType::DoubleTap, local, screen);
}

void DesktopPet::rightTap(Vec2 local, Vec2 screen) {
    // 右键默认只发事件，不打断待机动画；是否退出由上层回调决定
    emit(EventType::RightTap, local, screen);
}

void DesktopPet::say(const std::wstring& text, uint32_t durationMs) {
    if (text.empty()) return;
    bubbleText_ = text;
    bubbleMs_ = 0;
    bubbleDurationMs_ = durationMs < 400u ? 400u : durationMs;
    bubbleActive_ = true;
    computeFrame();
}

void DesktopPet::setLook(Vec2 look) {
    lookTargetX_ = clampf(look.x, -1.0f, 1.0f);
    lookTargetY_ = clampf(look.y, -1.0f, 1.0f);
}

void DesktopPet::playCheer() {
    if (state_ == PetState::Exiting) return;
    startReaction(Reaction::Hearts);
    computeFrame();
}

bool DesktopPet::isHeadArea(float localX, float localY) const {
    // 换算回 160x160 虚拟坐标：头部 = 身体椭圆上半 + 两只耳朵的范围
    const float vx = (localX - DesktopPet::kAnchorX) / 1.45f + 80.0f;
    const float vy = (localY - DesktopPet::kAnchorY) / 1.45f + 152.0f;
    return vx >= 42.0f && vx <= 118.0f && vy >= 38.0f && vy <= 96.0f;
}

void DesktopPet::beginPetting() {
    if (state_ == PetState::Exiting) return;
    reaction_ = Reaction::Purr;
    reactionDurationMs_ = kPurrMaxMs;
    petMs_ = 0;
    petPhase_ = 0.0f;
    state_ = PetState::Feedback;
    feedbackMs_ = 0;
    computeFrame();
}

void DesktopPet::updatePetting(float deltaX) {
    if (state_ != PetState::Feedback || reaction_ != Reaction::Purr) return;
    petPhase_ += deltaX;  // 横向位移累积成「蹭蹭」的摆动相位
    if (petMs_ < 260) petMs_ = 260;  // 一摸就给反应，不等动画爬坡
    computeFrame();
}

void DesktopPet::endPetting() {
    if (state_ == PetState::Feedback && reaction_ == Reaction::Purr) {
        state_ = PetState::Idle;
        feedbackMs_ = 0;
        nextGestureMs_ = elapsedMs_ + 6000u + (nextRandom() % 12000u);
        computeFrame();
    }
}

void DesktopPet::setSleepiness(float s) {
    sleepiness_ = clampf(s, 0.0f, 1.0f);
}

void DesktopPet::setOutfit(int outfit) {
    outfit_ = outfit;
}

void DesktopPet::setMood(int mood) {
    mood_ = mood;
}

void DesktopPet::nudgeTyping() {
    pulseMs_ = 140;
}

void DesktopPet::nudgeStep() {
    pulseMs_ = 120;
}

void DesktopPet::requestExit() {
    if (state_ == PetState::Exiting) return;
    state_ = PetState::Exiting;
    exitMs_ = 0;
    computeFrame();
}

bool DesktopPet::exitFinished() const {
    return state_ == PetState::Exiting && exitMs_ >= kExitMs;
}

bool DesktopPet::hitTest(float localX, float localY) const {
    return renderer_ != nullptr && renderer_->hitTest(localX, localY);
}

void DesktopPet::emit(EventType type, Vec2 local, Vec2 screen) {
    if (!callback_) return;
    PetEvent ev;
    ev.type = type;
    ev.localPos = local;
    ev.screenPos = screen;
    callback_(ev);
}

void DesktopPet::computeFeedback(float t, PetFrame& out) {
    switch (reaction_) {
        case Reaction::Jump: {
            // 预蹲蓄力 -> 弧形腾空（带一点前倾） -> 落地缓冲回弹
            constexpr float kCrouchEnd = 0.16f;
            constexpr float kAirEnd = 0.80f;
            if (t < kCrouchEnd) {
                const float u = t / kCrouchEnd;
                out.squash = 1.0f - 0.17f * smoothStep(u);
                out.tiltDeg = -2.5f * smoothStep(u);
            } else if (t < kAirEnd) {
                const float u = (t - kCrouchEnd) / (kAirEnd - kCrouchEnd);
                out.jumpOffset = 44.0f * std::sin(kPi * u);
                out.squash =
                    1.0f + 0.16f * std::sin(kPi * u) * (1.0f - 0.40f * u);
                out.tiltDeg =
                    3.0f * std::sin(2.0f * kPi * u) * (1.0f - u);
            } else {
                const float u = (t - kAirEnd) / (1.0f - kAirEnd);
                out.squash = 1.0f - 0.15f * std::sin(kPi * u);
            }
            break;
        }
        case Reaction::Wiggle: {
            // 左右摆动三下，幅度自然衰减
            const float decay = std::pow(1.0f - t, 1.3f);
            out.tiltDeg = 14.0f * std::sin(t * 3.0f * kPi) * decay;
            out.jumpOffset = 10.0f * std::sin(kPi * t);
            out.squash =
                1.0f + 0.045f * std::sin(t * 4.0f * kPi) * decay;
            break;
        }
        case Reaction::Hearts: {
            // 害羞地晃两下，头顶飘爱心
            const float decay = std::pow(1.0f - t, 1.2f);
            out.tiltDeg = 7.0f * std::sin(t * 3.0f * kPi) * decay;
            out.jumpOffset = 10.0f * std::sin(kPi * t);
            out.hearts = t;
            break;
        }
        case Reaction::Purr: {
            // A2 摸头呼噜：闭眼左右蹭蹭 + 身体轻轻起伏 + 爱心周期飘
            out.tiltDeg = 5.5f * std::sin(petPhase_ * 0.11f);
            out.squash = 1.0f + 0.045f * std::sin(static_cast<float>(petMs_) * 0.009f);
            const float hc = static_cast<float>(petMs_ % 1300u) / 1300.0f;
            out.hearts = hc * 0.75f;
            break;
        }
        case Reaction::Stretch: {
            // E2 伸懒腰：后半段往上抻一下再软软落下
            if (t < 0.55f) {
                const float u = t / 0.55f;
                out.squash = 1.0f - 0.10f * smoothStep(u);  // 先蹲一下
            } else {
                const float u = (t - 0.55f) / 0.45f;
                const float wave = std::sin(kPi * u);
                out.squash = 1.0f + 0.16f * wave;
                out.jumpOffset = 14.0f * wave;
                out.tiltDeg = -3.0f * wave;
            }
            break;
        }
        case Reaction::Doze: {
            // E2 打盹点头：闭着眼睛点两下头（squash 轻压 + 前倾）
            out.tiltDeg = 4.0f * std::sin(t * 2.0f * kPi);
            out.squash = 1.0f - 0.07f * std::sin(t * 2.0f * kPi);
            break;
        }
        case Reaction::Peek: {
            // E2 好奇仰望：lookY 往上看再回来（渲染层的视线向上抬）
            out.lookY = -0.7f * std::sin(kPi * t);
            out.jumpOffset = 4.0f * std::sin(kPi * t);
            break;
        }
        case Reaction::Hop: {
            // E2 小碎跳：原地轻轻跳两下
            out.jumpOffset = 16.0f * std::abs(std::sin(t * 2.0f * kPi));
            out.squash = 1.0f + 0.08f * std::sin(t * 4.0f * kPi);
            break;
        }
    }
}

void DesktopPet::computeExiting(float t, PetFrame& out) {
    // 前 42%：左右挥手告别 + 小跳；后 58%：轻轻缩小消失（不再转圈）
    constexpr float kWaveEnd = 0.42f;
    if (t < kWaveEnd) {
        const float u = t / kWaveEnd;
        out.tiltDeg = 11.0f * std::sin(u * 3.0f * kPi) * (1.0f - 0.2f * u);
        out.jumpOffset = 10.0f * std::sin(kPi * u);
    } else {
        const float u = clampf((t - kWaveEnd) / (1.0f - kWaveEnd), 0.0f, 1.0f);
        const float ease = smoothStep(u);
        out.scale = 1.0f - 0.93f * ease;
        // 挥手阶段结束时 jumpOffset 已回到 0，这里不再赋值，避免缩小瞬间又弹一下
    }
    out.hearts = t;  // 全程飘着爱心说再见
}

void DesktopPet::computeFrame() {
    PetFrame target{};  // 本帧的目标姿态
    target.state = state_;
    // 24 帧循环；换成 PNG 序列时可直接用这个序号取图
    target.idleFrame = static_cast<int>((elapsedMs_ / 100u) % 24u);

    const float breathPhase =
        static_cast<float>(elapsedMs_ % kBreathPeriodMs) / kBreathPeriodMs;
    const float breath = std::sin(2.0f * kPi * breathPhase);

    const uint32_t blinkPos = elapsedMs_ % kBlinkPeriodMs;
    float blink = 0.0f;
    if (blinkPos < kBlinkDurationMs) {
        blink = std::sin(kPi * static_cast<float>(blinkPos) / kBlinkDurationMs);
    }

    target.breath = (state_ == PetState::Dragging) ? breath * 0.25f : breath;
    target.blink = (state_ == PetState::Dragging) ? 0.0f : blink;

    // B2 作息：犯困时眼皮耷拉（blink 基线抬高）、呼吸变浅、待机摆动放慢
    if (state_ != PetState::Dragging && state_ != PetState::Exiting) {
        target.blink = std::max(target.blink, 0.52f * sleepiness_);
        target.breath *= 1.0f - 0.35f * sleepiness_;
        // 深夜安静待机时头顶冒 Zzz（循环进度交给渲染层画）
        if (sleepiness_ > 0.55f && state_ == PetState::Idle) {
            target.zzz = static_cast<float>(elapsedMs_ % 3400u) / 3400.0f;
        }
    }

    if (state_ == PetState::Dragging) {
        target.tiltDeg = dragTilt_;
    } else if (state_ == PetState::Idle) {
        // 待机时缓慢的左右轻摆，比完全静止自然得多（犯困时幅度减半）
        target.tiltDeg = 0.9f * std::sin(static_cast<float>(elapsedMs_) * 0.0016f) *
                         (1.0f - 0.5f * sleepiness_);
        // 约 6.2 秒一轮的星光闪烁（进度交给渲染层算透明度）
        target.sparkle =
            static_cast<float>(elapsedMs_ % 6200u) / 6200.0f;
    }

    // A2 摸头 / 打盹：闭眼（渲染层据此画眯眼与蹭蹭偏头）
    if (state_ == PetState::Feedback &&
        (reaction_ == Reaction::Purr || reaction_ == Reaction::Doze)) {
        target.blink = 1.0f;
        target.petting = reaction_ == Reaction::Purr ? 1.0f : 0.0f;
    }

    // Live2D 风格的视线/朝向：拎起或退出时不跟随鼠标
    if (state_ == PetState::Dragging || state_ == PetState::Exiting) {
        target.lookX = 0.0f;
        target.lookY = 0.0f;
    } else {
        target.lookX = lookX_;
        target.lookY = lookY_;
    }

    // 气泡台词：12% 时间弹出回弹，最后 18% 时间淡出
    if (bubbleActive_ && !bubbleText_.empty()) {
        const float p = clampf(
            static_cast<float>(bubbleMs_) / static_cast<float>(bubbleDurationMs_),
            0.0f, 1.0f);
        const float fadeIn = clampf(p / 0.12f, 0.0f, 1.0f);
        const float fadeOut = clampf((1.0f - p) / 0.18f, 0.0f, 1.0f);
        target.bubbleText = bubbleText_.c_str();
        target.bubbleAlpha = std::min(fadeIn, fadeOut);
        target.bubbleScale = 0.86f + 0.14f * smoothStep(fadeIn);
    }

    if (state_ == PetState::Feedback) {
        const float t = clampf(
            static_cast<float>(feedbackMs_) / reactionDurationMs_, 0.0f, 1.0f);
        computeFeedback(t, target);
    } else if (state_ == PetState::Exiting) {
        const float t = clampf(static_cast<float>(exitMs_) / kExitMs, 0.0f, 1.0f);
        computeExiting(t, target);
    }

    // —— 动作平滑：显示值 visual_ 指数缓动追赶目标值，打断/切换动作不会跳变 ——
    if (!visualInit_) {
        visual_ = target;
        visualInit_ = true;
    } else {
        auto approach = [](float& cur, float goal, float alpha) {
            cur += (goal - cur) * alpha;
        };
        approach(visual_.jumpOffset, target.jumpOffset, 0.55f);
        approach(visual_.squash, target.squash, 0.55f);
        approach(visual_.scale, target.scale, 0.50f);
        approach(visual_.hearts, target.hearts, 0.65f);

        // 倾倒角度按最短路径逼近，动作切换时不会甩头
        float tiltDelta = target.tiltDeg - visual_.tiltDeg;
        if (tiltDelta > 180.0f) tiltDelta -= 360.0f;
        if (tiltDelta < -180.0f) tiltDelta += 360.0f;
        visual_.tiltDeg += tiltDelta * 0.45f;

        if (target.hearts <= 0.0f && visual_.hearts < 0.02f) visual_.hearts = 0.0f;
    }

    // 把目标帧里所有非过渡字段覆盖到显示帧上
    frame_ = visual_;
    frame_.state = target.state;
    frame_.idleFrame = target.idleFrame;
    frame_.breath = target.breath;
    frame_.blink = target.blink;
    frame_.lookX = target.lookX;
    frame_.lookY = target.lookY;
    frame_.bubbleText = target.bubbleText;
    frame_.bubbleAlpha = target.bubbleAlpha;
    frame_.bubbleScale = target.bubbleScale;
    frame_.petting = target.petting;
    frame_.zzz = target.zzz;
    frame_.outfit = outfit_;   // 装扮/表情由窗口层按日期与情绪设置
    frame_.mood = mood_;

    // 外部脉冲叠加：squash 先压一下再回弹（半正弦），打字/走路时产生节奏感
    if (pulseMs_ > 0 && state_ != PetState::Exiting) {
        const float p = static_cast<float>(pulseMs_) / 140.0f;  // 1 -> 0
        frame_.squash -= 0.10f * std::sin(p * kPi);
    }
}

}  // namespace pet
