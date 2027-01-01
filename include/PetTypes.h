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
    float scale = 1.0f;         // 整体缩放（退出时缩小消失）
    float hearts = 0.0f;        // 0..1，头顶飘起小爱心的进度

    // Live2D 风格的视线/身体朝向：-1..1，由窗口层每帧读取鼠标位置后传入
    float lookX = 0.0f;
    float lookY = 0.0f;

    // 气泡台词：bubbleText 指向 DesktopPet 内部字符串，只在本次 drawFrame 调用期间有效
    const wchar_t* bubbleText = nullptr;
    float bubbleAlpha = 0.0f;   // 0..1 气泡整体透明度
    float bubbleScale = 1.0f;   // 弹出时的小缩放（0.86 -> 1）

    // 待机时的星光进度 0..1（渲染层据此在宠物旁边画几点闪烁的小星星）
    float sparkle = 0.0f;

    // ---- v3.5 情感版新增 ----
    float petting = 0.0f;   // 0..1 摸头中（闭眼蹭蹭，渲染层据此眯眼+偏头）
    float zzz = 0.0f;       // 0..1 犯困冒 Zzz 的循环进度（深夜作息）
    int outfit = 0;         // 节日装扮：0 无 / 1 圣诞帽 / 2 冬日围巾 / 3 兔耳 / 4 生日帽
    int mood = 0;           // 表情（表情包目录名/矢量脸微调）：0 普通 1 犯困 2 开心 3 生气 4 吃东西 5 害羞

    // 气泡的屏幕可见安全区（画布设计坐标）。窗口贴到屏幕边时透明留白会探出屏幕，
    // 窗口层每帧按「屏幕边界 vs 窗口位置」换算填进来；气泡会被推进这个区域里显示。
    // 默认值大到等于不限制。
    float safeLeft = -100000.0f;
    float safeTop = -100000.0f;
    float safeRight = 100000.0f;
    float safeBottom = 100000.0f;
};

// 交互事件回调：以后加台词气泡、音效、点击计数都从这里接
using PetEventCallback = std::function<void(const PetEvent&)>;

}  // namespace pet
