#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
// 注意：不要用 WIN32_LEAN_AND_MEAN，gdiplus.h 需要完整的 COM/OLE 头文件
#include <windows.h>
#include <gdiplus.h>

#include "PetTypes.h"

namespace pet {

// 渲染抽象层。
// 想从「程序绘制」换成「PNG 帧序列」时，只需另写一个实现本接口的类，
// 在 main.cpp 里替换 VectorPetRenderer 即可；定时器、拖动、事件回调都不用动。
class IPetRenderer {
public:
    virtual ~IPetRenderer() = default;

    // 把一帧画到透明的 32bpp ARGB 画布上
    virtual void drawFrame(Gdiplus::Graphics& g, const PetFrame& frame) const = 0;

    // 命中测试：宠物四周的透明空白返回 false，避免挡住桌面上的点击
    virtual bool hitTest(float localX, float localY) const = 0;
};

}  // namespace pet
