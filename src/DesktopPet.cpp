#include "DesktopPet.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace pet {
namespace {

constexpr float kPi = 3.14159265358979323846f;
constexpr uint32_t kBreathPeriodMs = 2400;
constexpr uint32_t kBlinkPeriodMs = 3700;
constexpr uint32_t kBlinkDurationMs = 150;
constexpr uint32_t kJumpMs = 650;
constexpr uint32_t kWiggleMs = 700;
constexpr uint32_t kSpinMs = 850;
constexpr uint32_t kHeartsMs = 900;
constexpr uint32_t kExitMs = 900;
constexpr uint32_t kIdleActionMinMs = 7000;
constexpr uint32_t kIdleActionRangeMs = 6000;

float clampf(float v, float lo, float hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

float smoothStep(float t) {
    return t * t * (3.0f - 2.0f * t);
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

    // 气泡计时与淡入淡出
    if (bubbleActive_) {
        bubbleMs_ += kTickMs;
        if (bubbleMs_ >= bubbleDurationMs_) {
            bubbleActive_ = false;
            bubbleMs_ = 0;
        }
    }

    // 视线平滑跟随光标（指数缓动）
    lookX_ += (lookTargetX_ - lookX_) * 0.22f;
    lookY_ += (lookTargetY_ - lookY_) * 0.22f;

    if (state_ == PetState::Feedback) {
        feedbackMs_ += kTickMs;
        if (feedbackMs_ >= reactionDurationMs_) {
            feedbackMs_ = 0;
            state_ = PetState::Idle;
            // 下次自己卖萌的时间：7~13 秒后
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
        dragTilt_ *= 0.88f;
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

void DesktopPet::computeFeedback(float t) {
    switch (reaction_) {
        case Reaction::Jump: {
            frame_.jumpOffset = 34.0f * std::sin(kPi * t);
            // 起跳前压扁 -> 空中拉伸 -> 落地回弹
            if (t < 0.15f) {
                frame_.squash = 1.0f - 0.16f * (t / 0.15f);
            } else if (t < 0.85f) {
                frame_.squash = 0.84f + 0.30f * ((t - 0.15f) / 0.70f);
            } else {
                frame_.squash = 1.14f - 0.14f * ((t - 0.85f) / 0.15f);
            }
            break;
        }
        case Reaction::Wiggle: {
            // 左右摇摆，幅度逐渐衰减
            frame_.tiltDeg = 15.0f * std::sin(t * 6.0f * kPi) * (1.0f - t);
            frame_.jumpOffset = 10.0f * std::sin(kPi * t);
            frame_.squash =
                1.0f + 0.05f * std::sin(t * 4.0f * kPi) * (1.0f - t);
            break;
        }
        case Reaction::Spin: {
            // 原地转一整圈，带一点起跳
            const float ease = smoothStep(t);
            frame_.spinDeg = 360.0f * ease;
            frame_.jumpOffset = 18.0f * std::sin(kPi * t);
            frame_.squash = 1.0f + 0.06f * std::sin(kPi * t);
            break;
        }
        case Reaction::Hearts: {
            // 害羞地晃两下，头顶飘爱心
            frame_.tiltDeg = 6.0f * std::sin(t * 4.0f * kPi) * (1.0f - t);
            frame_.jumpOffset = 9.0f * std::sin(kPi * t);
            frame_.hearts = t;
            break;
        }
    }
}

void DesktopPet::computeExiting(float t) {
    // 前 45%：左右挥手告别 + 小跳；后 55%：转半圈缩小消失
    const float kWaveEnd = 0.45f;
    if (t < kWaveEnd) {
        const float u = t / kWaveEnd;
        frame_.tiltDeg = 12.0f * std::sin(u * 4.0f * kPi) * (1.0f - 0.25f * u);
        frame_.jumpOffset = 10.0f * std::sin(kPi * u);
    } else {
        const float u = clampf((t - kWaveEnd) / (1.0f - kWaveEnd), 0.0f, 1.0f);
        const float ease = smoothStep(u);
        frame_.scale = 1.0f - 0.92f * ease;
        frame_.spinDeg = 180.0f * ease;
        frame_.jumpOffset = 10.0f * (1.0f - ease);
    }
    frame_.hearts = t;  // 全程飘着爱心说再见
}

void DesktopPet::computeFrame() {
    frame_ = PetFrame{};  // 先全部恢复默认，避免上一帧的旋转/缩放残留
    frame_.state = state_;
    // 24 帧循环，与 2.4 秒呼吸周期同步；换成 PNG 序列时可直接用这个序号取图
    frame_.idleFrame = static_cast<int>((elapsedMs_ / 100u) % 24u);

    const float breathPhase =
        static_cast<float>(elapsedMs_ % kBreathPeriodMs) / kBreathPeriodMs;
    const float breath = std::sin(2.0f * kPi * breathPhase);

    const uint32_t blinkPos = elapsedMs_ % kBlinkPeriodMs;
    float blink = 0.0f;
    if (blinkPos < kBlinkDurationMs) {
        blink = std::sin(kPi * static_cast<float>(blinkPos) / kBlinkDurationMs);
    }

    frame_.breath = (state_ == PetState::Dragging) ? breath * 0.25f : breath;
    frame_.blink = (state_ == PetState::Dragging) ? 0.0f : blink;
    frame_.tiltDeg = (state_ == PetState::Dragging) ? dragTilt_ : 0.0f;

    // Live2D 风格的视线/朝向：挤出/退出时不跟随鼠标
    if (state_ == PetState::Dragging || state_ == PetState::Exiting) {
        frame_.lookX = 0.0f;
        frame_.lookY = 0.0f;
    } else {
        frame_.lookX = lookX_;
        frame_.lookY = lookY_;
    }

    // 气泡台词：弹出 12% 时间放大回弹，最后 18% 时间淡出
    if (bubbleActive_ && !bubbleText_.empty()) {
        const float p = clampf(
            static_cast<float>(bubbleMs_) / static_cast<float>(bubbleDurationMs_),
            0.0f, 1.0f);
        const float fadeIn = clampf(p / 0.12f, 0.0f, 1.0f);
        const float fadeOut = clampf((1.0f - p) / 0.18f, 0.0f, 1.0f);
        frame_.bubbleText = bubbleText_.c_str();
        frame_.bubbleAlpha = std::min(fadeIn, fadeOut);
        frame_.bubbleScale = 0.86f + 0.14f * smoothStep(fadeIn);
    }

    if (state_ == PetState::Feedback) {
        const float t =
            clampf(static_cast<float>(feedbackMs_) / reactionDurationMs_, 0.0f, 1.0f);
        computeFeedback(t);
    } else if (state_ == PetState::Exiting) {
        const float t =
            clampf(static_cast<float>(exitMs_) / kExitMs, 0.0f, 1.0f);
        computeExiting(t);
    }
}

}  // namespace pet
