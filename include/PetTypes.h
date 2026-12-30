#pragma once

#include <cstdint>
#include <functional>

namespace pet {

// 宠物状态：待机 / 拖动 / 点击反馈 / 告别退出
enum class PetState {
    Idle,      // 待机：呼吸 + 眨眼，偶尔自己做个小动作
    Dragging,  // 被鼠标拎着移动
    Feedback,  // 点击反馈：随机播放一种互动动作
    Exiting    // 退出动画：挥手告别 -> 缩小消失，播完自动关闭
};

// 对外发布的交互事件类型
enum class EventType {
    Tap,        // 单击（拖动距离小于阈值时判定）
    DoubleTap,  // 双击
    RightTap,   // 右键单击
    DragStart,  // 开始拖动
    DragEnd     // 结束拖动
};

struct Vec2 {
    float x = 0.0f;
    float y = 0.0f;
};

struct PetEvent {
    EventType type = EventType::Tap;
    Vec2 localPos;   // 相对宠物窗口左上角的坐标
    Vec2 screenPos;  // 屏幕绝对坐标
};

// 一帧动画的全部参数：状态机只算数据，渲染层只按数据画
struct PetFrame {
    PetState state = PetState::Idle;
    int idleFrame = 0;          // 0..23，预留给未来的 PNG 帧序列
    float breath = 0.0f;        // -1..1，呼吸起伏
    float blink = 0.0f;         // 0..1，闭眼程度
    float jumpOffset = 0.0f;    // >0 表示向上跳跃的像素数
    float squash = 1.0f;        // 纵向缩放：<1 压扁，>1 拉伸
    float tiltDeg = 0.0f;       // 倾斜角度（拖动 / 摇头晃脑 / 告别挥手）
    float spinDeg = 0.0f;       // 绕身体中心的额外旋转角度（转圈动作）
    float scale = 1.0f;         // 整体缩放（退出时缩小消失）
    float hearts = 0.0f;        // 0..1，头顶飘起小爱心的进度
};

// 交互事件回调：以后加台词气泡、音效、点击计数都从这里接
using PetEventCallback = std::function<void(const PetEvent&)>;

}  // namespace pet
