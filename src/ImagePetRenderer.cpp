#include "ImagePetRenderer.h"

#include "DesktopPet.h"
#include "PetEffects.h"

#include <algorithm>
#include <cmath>
#include <deque>
#include <cstdio>
#include <cwchar>
#include <utility>

namespace pet {
namespace {

constexpr float kMaxDrawW = 220.0f;  // 画布加大后宠物也能画得更大
constexpr float kMaxDrawH = 162.0f;  // 顶部留给气泡台词 + 跳跃空间
constexpr BYTE kAlphaThreshold = 24;
constexpr int kColorKeyTolerance = 42;
constexpr int kColorKeyFeather = 24;

bool isSameFileTime(const FILETIME& a, const FILETIME& b) {
    return a.dwLowDateTime == b.dwLowDateTime &&
           a.dwHighDateTime == b.dwHighDateTime;
}

int channelDiff(BYTE a, BYTE b) {
    return std::abs(static_cast<int>(a) - static_cast<int>(b));
}

// 若图片几乎没有透明像素且四角同色，从四边向内 flood fill 抠掉与背景色接近的连通区域。
// 只处理「与外围相连」的背景，因此白色围裙、头饰、眼高光等内部白色不会被误抠。
void removeOuterBackground(Gdiplus::Bitmap& bitmap) {
    const int w = bitmap.GetWidth();
    const int h = bitmap.GetHeight();
    if (w <= 0 || h <= 0) return;

    std::vector<Gdiplus::Color> pixels(static_cast<size_t>(w) * h);
    int transparentCount = 0;
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            Gdiplus::Color& c = pixels[static_cast<size_t>(y) * w + x];
            if (bitmap.GetPixel(x, y, &c) != Gdiplus::Ok) return;
            if (c.GetAlpha() < 32) ++transparentCount;
        }
    }
    // 已经带透明通道，尊重原图，不处理
    if (transparentCount > w * h / 50) return;

    const Gdiplus::Color corner = pixels[0];
    const BYTE br = corner.GetR();
    const BYTE bg = corner.GetG();
    const BYTE bb = corner.GetB();
    auto dist = [&](const Gdiplus::Color& c) {
        return std::max({channelDiff(c.GetR(), br), channelDiff(c.GetG(), bg),
                         channelDiff(c.GetB(), bb)});
    };

    const int corners[4][2] = {{0, 0}, {w - 1, 0}, {0, h - 1}, {w - 1, h - 1}};
    for (const auto& p : corners) {
        if (dist(pixels[static_cast<size_t>(p[1]) * w + p[0]]) >
            kColorKeyTolerance) {
            return;  // 四角不一致，可能是照片，不冒险抠底
        }
    }

    const size_t total = pixels.size();
    std::vector<BYTE> isBg(total, 0);
    std::deque<int> q;
    auto push = [&](int x, int y) {
        const size_t i = static_cast<size_t>(y) * w + x;
        if (!isBg[i] && dist(pixels[i]) <= kColorKeyTolerance) {
            isBg[i] = 1;
            q.push_back(static_cast<int>(i));
        }
    };
    for (int x = 0; x < w; ++x) {
        push(x, 0);
        push(x, h - 1);
    }
    for (int y = 0; y < h; ++y) {
        push(0, y);
        push(w - 1, y);
    }
    while (!q.empty()) {
        const int idx = q.front();
        q.pop_front();
        const int x = idx % w;
        const int y = idx / w;
        if (x > 0) push(x - 1, y);
        if (x + 1 < w) push(x + 1, y);
        if (y > 0) push(x, y - 1);
        if (y + 1 < h) push(x, y + 1);
    }

    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const size_t i = static_cast<size_t>(y) * w + x;
            const Gdiplus::Color& c = pixels[i];
            BYTE alpha = c.GetAlpha();
            if (isBg[i]) {
                alpha = 0;
            } else {
                // 仅对外围背景紧邻的抗锯齿像素做羽化
                bool nearBg = false;
                for (int dy = -1; dy <= 1 && !nearBg; ++dy) {
                    for (int dx = -1; dx <= 1; ++dx) {
                        const int nx = x + dx;
                        const int ny = y + dy;
                        if (nx >= 0 && nx < w && ny >= 0 && ny < h &&
                            isBg[static_cast<size_t>(ny) * w + nx]) {
                            nearBg = true;
                            break;
                        }
                    }
                }
                const int d = dist(c);
                if (nearBg && d < kColorKeyTolerance + kColorKeyFeather) {
                    const float t = static_cast<float>(d - kColorKeyTolerance) /
                                    kColorKeyFeather;
                    alpha = static_cast<BYTE>(alpha * t);
                }
            }
            if (alpha != c.GetAlpha()) {
                if (bitmap.SetPixel(x, y,
                                    Gdiplus::Color(alpha, c.GetR(), c.GetG(),
                                                   c.GetB())) != Gdiplus::Ok) {
                    return;
                }
            }
        }
    }
}

void computeDrawSize(int srcW, int srcH, int& outW, int& outH) {
    const float s = std::min(kMaxDrawW / static_cast<float>(srcW),
                             kMaxDrawH / static_cast<float>(srcH));
    outW = std::max(1, static_cast<int>(srcW * s + 0.5f));
    outH = std::max(1, static_cast<int>(srcH * s + 0.5f));
}

// 简易占位绘制：图片加载失败时避免整块窗口空白
void drawPlaceholder(Gdiplus::Graphics& g, const PetFrame& frame) {
    const float cx = DesktopPet::kWidth * 0.5f;
    const float cy = DesktopPet::kHeight * 0.55f - frame.jumpOffset;
    Gdiplus::SolidBrush brush(Gdiplus::Color(230, 255, 205, 160));
    g.FillEllipse(&brush, cx - 32.0f, cy - 32.0f, 64.0f, 64.0f);
}

}  // namespace

ImagePetRenderer::ImagePetRenderer(const std::wstring& assetDir)
    : assetDir_(assetDir) {
    discoverFiles();
    reloadIfNeeded();  // 构造时即完成首次加载，便于调用方判断 loaded()
}

std::wstring ImagePetRenderer::description() const {
    if (paths_.empty()) return L"未找到图片资源";
    if (paths_.size() == 1) return L"单图模式：" + paths_.front();
    return L"帧序列模式：" + std::to_wstring(paths_.size()) + L" 帧（" +
           paths_.front() + L" ...）";
}

void ImagePetRenderer::discoverFiles() {
    // 相对路径一律以 exe 所在目录为基准，避免启动工作目录不同导致找不到图
    std::wstring dir = assetDir_;
    const bool isAbsolute =
        (dir.size() >= 2 && dir[1] == L':') ||
        (dir.size() >= 2 && dir[0] == L'\\' && dir[1] == L'\\');
    if (!isAbsolute) {
        wchar_t modulePath[MAX_PATH]{};
        const DWORD n = GetModuleFileNameW(nullptr, modulePath, MAX_PATH);
        if (n > 0 && n < MAX_PATH) {
            wchar_t* slash = std::wcsrchr(modulePath, L'\\');
            if (slash) {
                *slash = L'\0';
                dir = std::wstring(modulePath) + L"\\" + assetDir_;
            }
        }
    }
    if (dir.empty()) return;
    // 统一去掉末尾反斜杠
    while (dir.size() > 3 && dir.back() == L'\\') dir.pop_back();
    assetDir_ = dir;

    const wchar_t* singleNames[] = {
        L"pet.png", L"pet.jpg", L"pet.jpeg", L"pet.bmp", L"pet.gif"};
    for (const wchar_t* name : singleNames) {
        const std::wstring p = assetDir_ + L"\\" + name;
        FILETIME ft{};
        if (getFileTime(p, ft)) {
            paths_.push_back(p);
            break;
        }
    }
    // 单图未命中时，查找 idle_00.png / idle_01.png ... 帧序列
    if (paths_.empty()) {
        for (int i = 0; i < 120; ++i) {
            wchar_t name[64]{};
            std::swprintf(name, 64, L"idle_%02d.png", i);
            const std::wstring p = assetDir_ + L"\\" + name;
            FILETIME ft{};
            if (getFileTime(p, ft)) {
                paths_.push_back(p);
            } else {
                break;
            }
        }
    }
}

bool ImagePetRenderer::getFileTime(const std::wstring& path, FILETIME& out) {
    WIN32_FILE_ATTRIBUTE_DATA data{};
    if (!GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &data)) {
        return false;
    }
    if (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) return false;
    out = data.ftLastWriteTime;
    return true;
}

bool ImagePetRenderer::loadOne(const std::wstring& path, Frame& out) {
    Gdiplus::Bitmap src(path.c_str());
    if (src.GetLastStatus() != Gdiplus::Ok) return false;
    const int w = src.GetWidth();
    const int h = src.GetHeight();
    if (w <= 0 || h <= 0) return false;

    // 统一转成非预乘的 32bppARGB，方便按像素抠底与采样
    Gdiplus::Bitmap argb(w, h, PixelFormat32bppARGB);
    if (argb.GetLastStatus() != Gdiplus::Ok) return false;
    {
        Gdiplus::Graphics cg(&argb);
        if (cg.GetLastStatus() != Gdiplus::Ok) return false;
        cg.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
        if (cg.DrawImage(&src, 0, 0, w, h) != Gdiplus::Ok) return false;
    }

    removeOuterBackground(argb);

    // 计算非透明内容的包围盒
    int minX = w, minY = h, maxX = -1, maxY = -1;
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            Gdiplus::Color c;
            if (argb.GetPixel(x, y, &c) != Gdiplus::Ok) return false;
            if (c.GetAlpha() > kAlphaThreshold) {
                minX = std::min(minX, x);
                minY = std::min(minY, y);
                maxX = std::max(maxX, x);
                maxY = std::max(maxY, y);
            }
        }
    }
    if (maxX < minX || maxY < minY) return false;  // 抠完变全透明了

    const int pad = 2;
    const int cropX = std::max(0, minX - pad);
    const int cropY = std::max(0, minY - pad);
    const int cropW = std::min(w - cropX, maxX - minX + 1 + pad * 2);
    const int cropH = std::min(h - cropY, maxY - minY + 1 + pad * 2);

    // 缓存裁剪区域的 Alpha 掩码，命中测试直接查表，避免依赖 Clone 位图的 GetPixel
    std::vector<BYTE> mask(static_cast<size_t>(cropW) * cropH);
    for (int y = 0; y < cropH; ++y) {
        for (int x = 0; x < cropW; ++x) {
            Gdiplus::Color c;
            if (argb.GetPixel(cropX + x, cropY + y, &c) != Gdiplus::Ok) {
                return false;
            }
            mask[static_cast<size_t>(y) * cropW + x] = c.GetAlpha();
        }
    }

    std::unique_ptr<Gdiplus::Bitmap> cropped(
        new Gdiplus::Bitmap(cropW, cropH, PixelFormat32bppARGB));
    if (!cropped || cropped->GetLastStatus() != Gdiplus::Ok) return false;
    {
        Gdiplus::Graphics cg(cropped.get());
        if (cg.GetLastStatus() != Gdiplus::Ok) return false;
        cg.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
        if (cg.DrawImage(&argb, Gdiplus::Rect(0, 0, cropW, cropH),
                         cropX, cropY, cropW, cropH, Gdiplus::UnitPixel) !=
            Gdiplus::Ok) {
            return false;
        }
    }

    out.bitmap = std::move(cropped);
    out.alpha = std::move(mask);
    out.w = cropW;
    out.h = cropH;
    out.path = path;
    return getFileTime(path, out.mtime);
}

bool ImagePetRenderer::loadAll() const {
    std::vector<Frame> loaded;
    loaded.reserve(paths_.size());
    for (const std::wstring& p : paths_) {
        Frame f;
        if (!loadOne(p, f)) return false;
        loaded.push_back(std::move(f));
    }
    frames_ = std::move(loaded);
    return true;
}

void ImagePetRenderer::reloadIfNeeded() const {
    if (paths_.empty()) return;
    if (!triedLoad_) {
        triedLoad_ = true;
        loadAll();
        return;
    }
    if (frames_.size() != paths_.size()) {
        loadAll();
        return;
    }
    for (size_t i = 0; i < paths_.size(); ++i) {
        FILETIME ft{};
        if (getFileTime(paths_[i], ft) && !isSameFileTime(ft, frames_[i].mtime)) {
            loadAll();
            return;
        }
    }
}

void ImagePetRenderer::buildTransform(const PetFrame& frame, int imgW, int imgH,
                                      Gdiplus::Matrix& out) {
    constexpr float kAnchorX = DesktopPet::kAnchorX;
    constexpr float kAnchorY = DesktopPet::kAnchorY;
    const float squash = std::max(0.5f, frame.squash);
    const float uniform = std::max(0.05f, frame.scale);
    // Live2D 风格细节：眨眼时轻微下压点头；视线方向让身体微微前倾/平移
    const float blinkDip = 1.0f - 0.035f * frame.blink;
    const float sy = (1.0f + frame.breath * 0.028f) * squash * uniform * blinkDip;
    const float sx = (1.0f - frame.breath * 0.012f) / std::sqrt(squash) * uniform;
    const float lookTilt = frame.tiltDeg + frame.lookX * 4.5f;
    const float lookShiftX = frame.lookX * 6.5f;
    const float lookShiftY = frame.lookY * 3.2f + 1.5f * frame.blink;

    // 注意：GDI+ 的 MatrixOrderAppend 是「按调用顺序依次作用」到点上。
    // 因此按 图像坐标 -> 底边中心归零 -> 缩放 -> 绕脚底倾斜 -> 平移到锚点
    // 的顺序依次追加。
    out.Reset();
    out.Translate(-imgW * 0.5f, -static_cast<float>(imgH), Gdiplus::MatrixOrderAppend);
    out.Scale(sx, sy, Gdiplus::MatrixOrderAppend);
    out.Rotate(lookTilt, Gdiplus::MatrixOrderAppend);
    out.Translate(kAnchorX + lookShiftX,
                  kAnchorY - frame.jumpOffset + lookShiftY,
                  Gdiplus::MatrixOrderAppend);
}

void ImagePetRenderer::drawFrame(Gdiplus::Graphics& g,
                                 const PetFrame& frame) const {
    reloadIfNeeded();
    lastFrame_ = frame;
    if (frames_.empty()) {
        drawPlaceholder(g, frame);
        return;
    }

    const size_t idx = frames_.size() == 1
                           ? 0
                           : static_cast<size_t>(frame.idleFrame) *
                                 frames_.size() / 24u;
    // D3 表情帧：情绪有对应立绘（faces/sleepy.png 等）就整张替换
    const Frame* mood = moodFrame(frame.mood);
    const Frame& f = mood != nullptr ? *mood : frames_[std::min(idx, frames_.size() - 1)];
    if (!f.bitmap) return;

    int w = 0, h = 0;
    computeDrawSize(f.bitmap->GetWidth(), f.bitmap->GetHeight(), w, h);

    // 地面柔和投影：让立绘像是稳稳站在桌面上，跳跃 / 退出时同步缩小变淡
    {
        const float shadowScale =
            std::max(0.55f, 1.0f - frame.jumpOffset / 90.0f) * frame.scale;
        const float sw = static_cast<float>(w) * 0.62f * shadowScale;
        const float sh = 16.0f * shadowScale;
        const float scx = DesktopPet::kAnchorX + frame.lookX * 4.0f;
        const float scy = DesktopPet::kAnchorY - 2.0f;
        const BYTE outerA =
            static_cast<BYTE>(std::clamp(30.0f * shadowScale, 0.0f, 60.0f));
        const BYTE innerA =
            static_cast<BYTE>(std::clamp(44.0f * shadowScale, 0.0f, 70.0f));
        Gdiplus::SolidBrush outer(Gdiplus::Color(outerA, 40, 52, 86));
        g.FillEllipse(&outer, scx - sw * 0.5f - 6.0f, scy - sh * 0.5f - 2.0f,
                      sw + 12.0f, sh + 4.0f);
        Gdiplus::SolidBrush inner(Gdiplus::Color(innerA, 40, 52, 86));
        g.FillEllipse(&inner, scx - sw * 0.5f, scy - sh * 0.5f, sw, sh);
    }

    const Gdiplus::GraphicsState saved = g.Save();
    Gdiplus::Matrix m;
    buildTransform(frame, w, h, m);
    g.MultiplyTransform(&m, Gdiplus::MatrixOrderPrepend);
    g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
    g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality);
    g.SetCompositingMode(Gdiplus::CompositingModeSourceOver);
    g.DrawImage(f.bitmap.get(), 0, 0, w, h);
    g.Restore(saved);

    // 星光、小爱心、Zzz 与气泡台词画在画布坐标系，不随宠物旋转/缩放
    drawIdleSparkles(g, frame, static_cast<float>(DesktopPet::kWidth),
                     static_cast<float>(DesktopPet::kHeight));
    drawHeartsOverlay(g, frame, static_cast<float>(DesktopPet::kWidth),
                      static_cast<float>(DesktopPet::kHeight));
    drawZzzOverlay(g, frame, static_cast<float>(DesktopPet::kWidth),
                   static_cast<float>(DesktopPet::kHeight));
    drawSpeechBubble(g, frame, static_cast<float>(DesktopPet::kWidth),
                     static_cast<float>(DesktopPet::kHeight));
}

const ImagePetRenderer::Frame* ImagePetRenderer::moodFrame(int mood) const {
    if (mood <= 0 || mood >= 6) return nullptr;
    if (!moodTried_[mood]) {
        moodTried_[mood] = true;
        static const wchar_t* const kNames[6] = {L"", L"sleepy", L"happy",
                                                 L"angry", L"eat", L"shy"};
        // 与 discoverFiles 相同：相对路径以 exe 目录为基准
        std::wstring dir = assetDir_;
        const bool isAbsolute =
            (dir.size() >= 2 && dir[1] == L':') ||
            (dir.size() >= 2 && dir[0] == L'\\' && dir[1] == L'\\');
        if (!isAbsolute) {
            wchar_t modulePath[MAX_PATH]{};
            const DWORD n = GetModuleFileNameW(nullptr, modulePath, MAX_PATH);
            if (n > 0 && n < MAX_PATH) {
                wchar_t* slash = std::wcsrchr(modulePath, L'\\');
                if (slash) {
                    *slash = L'\0';
                    dir = std::wstring(modulePath) + L"\\" + assetDir_;
                }
            }
        }
        const std::wstring path = dir + L"\\faces\\" + kNames[mood] + L".png";
        Frame fr;
        if (loadOne(path, fr)) {
            moodFrames_[mood] = std::move(fr);
        }
    }
    const auto it = moodFrames_.find(mood);
    return it == moodFrames_.end() ? nullptr : &it->second;
}

bool ImagePetRenderer::hitTest(float localX, float localY) const {
    reloadIfNeeded();
    if (frames_.empty()) return true;  // 占位形象按整块画布响应

    const size_t idx = frames_.size() == 1
                           ? 0
                           : static_cast<size_t>(lastFrame_.idleFrame) *
                                 frames_.size() / 24u;
    const Frame* mood = moodFrame(lastFrame_.mood);
    const Frame& f = mood != nullptr
                         ? *mood
                         : frames_[std::min(idx, frames_.size() - 1)];
    if (!f.bitmap) return false;

    int w = 0, h = 0;
    computeDrawSize(f.bitmap->GetWidth(), f.bitmap->GetHeight(), w, h);

    Gdiplus::Matrix inv;
    buildTransform(lastFrame_, w, h, inv);
    if (inv.Invert() != Gdiplus::Ok) return true;

    Gdiplus::PointF pt(localX, localY);
    inv.TransformPoints(&pt);
    if (pt.X < 0.0f || pt.Y < 0.0f ||
        pt.X >= static_cast<float>(w) || pt.Y >= static_cast<float>(h)) {
        return false;
    }

    // inv 映射回的是「缩放到 w×h 后的绘制坐标」，需按比例换算回原图掩码坐标
    const int ix = static_cast<int>(pt.X * (static_cast<float>(f.w) / w));
    const int iy = static_cast<int>(pt.Y * (static_cast<float>(f.h) / h));
    if (ix < 0 || ix >= f.w || iy < 0 || iy >= f.h ||
        f.alpha.size() != static_cast<size_t>(f.w) * f.h) {
        return false;
    }
    return f.alpha[static_cast<size_t>(iy) * f.w + ix] > kAlphaThreshold;
}

}  // namespace pet
