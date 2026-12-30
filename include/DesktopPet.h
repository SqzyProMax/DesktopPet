#pragma once

#include <cstdint>
#include <memory>

#include "IPetRenderer.h"
#include "PetTypes.h"

namespace pet {

// 平台无关的宠物核心：负责动画状态机、帧参数计算与交互事件分发
class DesktopPet {
public:
    static constexpr int kWidth = 160;
    static constexpr int kHeight = 160;
    static constexpr uint32_t kTickMs = 50;  // 20 FPS 的定时器间隔

    explicit DesktopPet(std::unique_ptr<IPetRenderer> renderer);

    void setRenderer(std::unique_ptr<IPetRenderer> renderer);
    void setEventCallback(PetEventCallback cb);

    void tick();  // 由定时器每 kTickMs 调用一次

    void beginDrag(Vec2 local, Vec2 screen);
    void updateDrag(float deltaX);
    void endDrag(Vec2 local, Vec2 screen);

    void tap(Vec2 local, Vec2 screen);
    void doubleTap(Vec2 local, Vec2 screen);
    void rightTap(Vec2 local, Vec2 screen);

    // 播放告别动画并退出；播完后 exitFinished() 变为 true，由窗口层负责关闭
    void requestExit();
    bool exitFinished() const;

    const PetFrame& frame() const { return frame_; }
    PetState state() const { return state_; }
    const IPetRenderer* renderer() const { return renderer_.get(); }
    bool hitTest(float localX, float localY) const;

private:
    // 点击/待机时随机播放的互动动作
    enum class Reaction {
        Jump,    // 跳一下（压扁 -> 腾空 -> 回弹）
        Wiggle,  // 摇头晃脑
        Spin,    // 原地转个圈
        Hearts   // 害羞晃两下，头顶冒爱心
    };

    void emit(EventType type, Vec2 local, Vec2 screen);
    void computeFrame();
    void startReaction(Reaction reaction);
    void computeFeedback(float t);
    void computeExiting(float t);
    uint32_t nextRandom();

    std::unique_ptr<IPetRenderer> renderer_;
    PetEventCallback callback_;

    PetState state_ = PetState::Idle;
    uint32_t elapsedMs_ = 0;
    uint32_t feedbackMs_ = 0;
    uint32_t exitMs_ = 0;
    uint32_t reactionDurationMs_ = 650;
    uint32_t nextIdleActionMs_ = 7000;
    Reaction reaction_ = Reaction::Jump;
    uint32_t rngState_ = 0x9E3779B9u;
    float dragTilt_ = 0.0f;
    PetFrame frame_{};
};

}  // namespace pet
