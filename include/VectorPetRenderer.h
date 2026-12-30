#pragma once

#include <memory>

#include "IPetRenderer.h"

namespace pet {

// 默认渲染器：用 GDI+ 几何图形画一只会呼吸、眨眼、被点会跳的小团子
class VectorPetRenderer : public IPetRenderer {
public:
    void drawFrame(Gdiplus::Graphics& g, const PetFrame& frame) const override;
    bool hitTest(float localX, float localY) const override;
};

// 方便 main.cpp 一行替换成其它 IPetRenderer 实现（例如未来的 PngFrameRenderer）
std::unique_ptr<IPetRenderer> makeVectorPetRenderer();

}  // namespace pet
