#pragma once

#include <cstdint>
#include <memory>
#include <string>

#include "IPetRenderer.h"
#include "PetTypes.h"

namespace pet {

// 平台无关的宠物核心：负责动画状态机、帧参数计算与交互事件分发
class DesktopPet {
public:
    // 画布：下半部分是宠物本体，顶部约 100px 给气泡台词
    static constexpr int kWidth = 340;
    static constexpr int kHeight = 320;
    static constexpr float kAnchorX = kWidth * 0.5f;   // 宠物脚底中心
    static constexpr float kAnchorY = kHeight - 8.0f;
    static constexpr uint32_t kTickMs = 33;  // 约 30 FPS 的定时器间隔，动作更顺滑

    // 角色本体在画布内的可见范围（设计坐标，静止姿态的紧致包围盒）。
    // 四周透明留白只给气泡/跳跃/特效用，不参与「贴屏幕边」的边界判断——
    // 这样桌宠能真正坐到屏幕边缘和角落里，而不是被透明边框提前挡住。
    static constexpr float kBodyLeft = 74.0f;
    static constexpr float kBodyRight = kWidth - 74.0f;
    static constexpr float kBodyTop = 144.0f;
    static constexpr float kBodyBottom = kHeight - 2.0f;

    explicit DesktopPet(std::unique_ptr<IPetRenderer> renderer);

    void setRenderer(std::unique_ptr<IPetRenderer> renderer);
    void setEventCallback(PetEventCallback cb);

    void tick();  // 由定时器每 kTickMs 调用一次

    // 暂停动画时只推进气泡计时并重绘，保证提示气泡能正常淡出
    void tickAmbient();

    void beginDrag(Vec2 local, Vec2 screen);
    void updateDrag(float deltaX);
    void endDrag(Vec2 local, Vec2 screen);

    void tap(Vec2 local, Vec2 screen);
    void doubleTap(Vec2 local, Vec2 screen);
    void rightTap(Vec2 local, Vec2 screen);

    // 头顶冒出气泡台词；再次调用会替换当前台词并重新计时
    void say(const std::wstring& text, uint32_t durationMs = 2600);

    // 设置视线/身体朝向目标（-1..1），状态机会在 tick() 里把它平滑过去
    void setLook(Vec2 look);

    // 生活小助手提醒时用的「开心一下」动作（不触发交互事件，也不覆盖当前气泡）
    void playCheer();

    // 外部动画脉冲（插件用）：键盘反应的敲击节拍 / 走路时的弹跳节奏。
    // 只让 squash 短暂压扁再回弹，不改变状态机。
    void nudgeTyping();
    void nudgeStep();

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
        Hearts   // 害羞晃两下，头顶冒爱心
    };

    void emit(EventType type, Vec2 local, Vec2 screen);
    void computeFrame();
    void startReaction(Reaction reaction);
    void computeFeedback(float t, PetFrame& out);
    void computeExiting(float t, PetFrame& out);
    uint32_t nextRandom();

    std::unique_ptr<IPetRenderer> renderer_;
    PetEventCallback callback_;

    PetState state_ = PetState::Idle;
    uint32_t elapsedMs_ = 0;
    uint32_t feedbackMs_ = 0;
    uint32_t exitMs_ = 0;
    uint32_t reactionDurationMs_ = 650;
    Reaction reaction_ = Reaction::Jump;
    uint32_t rngState_ = 0x9E3779B9u;
    float dragTilt_ = 0.0f;

    std::wstring bubbleText_;
    uint32_t bubbleMs_ = 0;
    uint32_t bubbleDurationMs_ = 0;
    bool bubbleActive_ = false;

    float lookX_ = 0.0f;
    float lookY_ = 0.0f;
    float lookTargetX_ = 0.0f;
    float lookTargetY_ = 0.0f;

    // 外部脉冲剩余时间（nudgeTyping/nudgeStep 设置，tick 中衰减）
    uint32_t pulseMs_ = 0;

    // 动作平滑：把目标帧的连续参数用指数缓动追到显示帧上，打断/切换动作时不会跳变
    PetFrame visual_{};
    bool visualInit_ = false;

    PetFrame frame_{};
};

}  // namespace pet
