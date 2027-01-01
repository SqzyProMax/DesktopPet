#pragma once

#include <map>
#include <memory>

#include "IPetRenderer.h"

namespace pet {

// 默认渲染器：用 GDI+ 几何图形画一只会呼吸、眨眼、被点会跳的小团子。
// v3.5 情感版：支持节日装扮图层（圣诞帽/围巾/兔耳/生日帽）、
// 素材驱动的表情包（assets/faces/{sleepy,happy,angry,eat,shy}.png，缺省回退矢量脸）
class VectorPetRenderer : public IPetRenderer {
public:
    void drawFrame(Gdiplus::Graphics& g, const PetFrame& frame) const override;
    bool hitTest(float localX, float localY) const override;

private:
    // D3 表情包：assets/faces/<name>.png 按 mood 惰性加载并缓存；不存在返回 nullptr
    Gdiplus::Bitmap* moodBitmap(int mood) const;

    mutable std::map<int, std::unique_ptr<Gdiplus::Bitmap>> moodCache_;
    mutable bool moodTried_[6] = {};
};

// 方便 main.cpp 一行替换成其它 IPetRenderer 实现（例如未来的 PngFrameRenderer）
std::unique_ptr<IPetRenderer> makeVectorPetRenderer();

}  // namespace pet
