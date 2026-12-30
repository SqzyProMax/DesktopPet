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
constexpr uint32_t kSpinMs = 920;
constexpr uint32_t kHeartsMs = 1000;
constexpr uint32_t kExitMs = 1050;
constexpr uint32_t kIdleActionMinMs = 8000;
constexpr uint32_t kIdleActionRangeMs = 7000;

float clampf(float v, float lo, float hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

float smoothStep(float t) {
    return t * t * (3.0f - 2.0f * t);
}

// easeInOutCubic：转圈这种有头有尾的动作更顺
float easeInOutCubic(float t) {
    return t < 0.5f ? 4.0f * t * t * t
                    : 1.0f - std::pow(-2.0f * t + 2.0f, 3.0f) * 0.5f;
}

}  // namespace

DesktopPet::DesktopPet(std::unique_ptr<IPetRenderer> renderer)
    : renderer_(std::move(renderer)) {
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
        case Reaction::Spin:
            reactionDurationMs_ = kSpinMs;
            break;
        case Reaction::Hearts:
            reactionDurationMs_ = kHeartsMs;
            break;
    }
    state_ = PetState::Feedback;
    feedbackMs_ = 0;
}

void DesktopPet::tick() {
    elapsedMs_ += kTickMs;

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
        feedbackMs_ += kTickMs;
        if (feedbackMs_ >= reactionDurationMs_) {
            feedbackMs_ = 0;
            state_ = PetState::Idle;
            // 下次自己卖萌的时间：8~15 秒后
            nextIdleActionMs_ =
                elapsedMs_ + kIdleActionMinMs + nextRandom() % kIdleActionRangeMs;
        }
    } else if (state_ == PetState::Exiting) {
        exitMs_ += kTickMs;
    } else if (state_ == PetState::Idle && elapsedMs_ >= nextIdleActionMs_) {
        // 待机时偶尔自己做个小动作，并通知上层（可以顺带说句话）
        const uint32_t pick = nextRandom() % 4u;
        startReaction(pick == 0   ? Reaction::Jump
                      : pick == 1 ? Reaction::Wiggle
                      : pick == 2 ? Reaction::Spin
                                  : Reaction::Hearts);
        emit(EventType::IdleAction, {0.0f, 0.0f}, {0.0f, 0.0f});
    }

    // 拖动倾斜会慢慢回正，让手感有点弹性
    if (state_ == PetState::Dragging) {
        dragTilt_ *= 0.86f;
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
    nextIdleActionMs_ = elapsedMs_ + kIdleActionMinMs;
    computeFrame();
    emit(EventType::DragEnd, local, screen);
}

void DesktopPet::tap(Vec2 local, Vec2 screen) {
    if (state_ == PetState::Exiting) return;
    startReaction(static_cast<Reaction>(nextRandom() % 4u));
    computeFrame();
    emit(EventType::Tap, local, screen);
}

void DesktopPet::doubleTap(Vec2 local, Vec2 screen) {
    if (state_ == PetState::Exiting) return;
    // 双击固定给更热烈的反馈：转圈或冒爱心
    startReaction((nextRandom() & 1u) ? Reaction::Spin : Reaction::Hearts);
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
        case Reaction::Spin: {
            // 原地转一整圈：缓入缓出，带一点起跳与压扁
            const float ease = easeInOutCubic(t);
            out.spinDeg = 360.0f * ease;
            out.jumpOffset = 22.0f * std::sin(kPi * t);
            out.squash = 1.0f + 0.07f * std::sin(kPi * t);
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
    }
}

void DesktopPet::computeExiting(float t, PetFrame& out) {
    // 前 42%：左右挥手告别 + 小跳；后 58%：转半圈缩小消失
    constexpr float kWaveEnd = 0.42f;
    if (t < kWaveEnd) {
        const float u = t / kWaveEnd;
        out.tiltDeg = 11.0f * std::sin(u * 3.0f * kPi) * (1.0f - 0.2f * u);
        out.jumpOffset = 10.0f * std::sin(kPi * u);
    } else {
        const float u = clampf((t - kWaveEnd) / (1.0f - kWaveEnd), 0.0f, 1.0f);
        const float ease = smoothStep(u);
        out.scale = 1.0f - 0.93f * ease;
        out.spinDeg = 180.0f * ease;
        out.jumpOffset = 10.0f * (1.0f - ease);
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

    if (state_ == PetState::Dragging) {
        target.tiltDeg = dragTilt_;
    } else if (state_ == PetState::Idle) {
        // 待机时缓慢的左右轻摆，比完全静止自然得多
        target.tiltDeg = 0.9f * std::sin(static_cast<float>(elapsedMs_) * 0.0016f);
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

        // 角度按最短路径逼近，转圈结束时不会反向倒着转回来
        float tiltDelta = target.tiltDeg - visual_.tiltDeg;
        if (tiltDelta > 180.0f) tiltDelta -= 360.0f;
        if (tiltDelta < -180.0f) tiltDelta += 360.0f;
        visual_.tiltDeg += tiltDelta * 0.45f;

        float spinDelta = target.spinDeg - visual_.spinDeg;
        while (spinDelta > 180.0f) spinDelta -= 360.0f;
        while (spinDelta < -180.0f) spinDelta += 360.0f;
        visual_.spinDeg += spinDelta * 0.50f;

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
}

}  // namespace pet
