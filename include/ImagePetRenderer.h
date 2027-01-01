#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
// 注意：不要用 WIN32_LEAN_AND_MEAN，gdiplus.h 需要完整的 COM/OLE 头文件
#include <windows.h>
#include <gdiplus.h>

#include <map>
#include <memory>
#include <string>
#include <vector>

#include "IPetRenderer.h"

namespace pet {

// 用用户自己的图片（PNG/JPG/BMP 等 GDI+ 支持的格式）作为宠物外观。
//
// 资源约定（放在 exe 同目录下的 assets 文件夹）：
//   单图模式：assets/pet.png
//   序列模式：assets/idle_00.png, idle_01.png, ...（按帧号循环播放）
//
// 特性：
//   - 自动从四边 flood fill 抠掉纯色背景（白底立绘也能透明，且不误伤白色衣物）
//   - 自动裁掉四周全透明空白，再等比缩放居中
//   - 复用 PetFrame 的呼吸、压扁、跳跃、倾斜变换
//   - 热重载：替换图片文件后下一帧自动生效，无需重启程序
//   - 命中测试按图片真实 Alpha 判断，透明区域不挡桌面点击
class ImagePetRenderer : public IPetRenderer {
public:
    explicit ImagePetRenderer(const std::wstring& assetDir = L"assets");

    bool loaded() const { return !frames_.empty(); }
    std::wstring description() const;

    void drawFrame(Gdiplus::Graphics& g, const PetFrame& frame) const override;
    bool hitTest(float localX, float localY) const override;

private:
    struct Frame {
        std::wstring path;
        FILETIME mtime{};
        std::unique_ptr<Gdiplus::Bitmap> bitmap;  // 已抠底并裁剪到有效内容区域
        std::vector<BYTE> alpha;                  // 与 bitmap 同尺寸的 Alpha 掩码
        int w = 0;
        int h = 0;
    };

    void discoverFiles();
    void reloadIfNeeded() const;
    bool loadAll() const;
    static bool loadOne(const std::wstring& path, Frame& out);
    static bool getFileTime(const std::wstring& path, FILETIME& out);
    static void buildTransform(const PetFrame& frame, int imgW, int imgH,
                               Gdiplus::Matrix& out);
    static void drawFallback(Gdiplus::Graphics& g, const PetFrame& frame);

    // D3 表情帧：assets/faces/{sleepy,happy,angry,eat,shy}.png 存在时整张替换立绘
    // （用户给同一角色画不同表情的立绘包），惰性加载并缓存；没有对应图返回 nullptr
    const Frame* moodFrame(int mood) const;

    std::wstring assetDir_;
    std::vector<std::wstring> paths_;
    mutable std::vector<Frame> frames_;
    mutable std::map<int, Frame> moodFrames_;
    mutable bool moodTried_[6] = {};
    mutable PetFrame lastFrame_{};
    mutable bool triedLoad_ = false;
};

}  // namespace pet
