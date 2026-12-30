// 开发辅助工具：让状态机在离屏画布上自动演出「待机 -> 四种点击反应 -> 告别退出」，
// 把每一帧以 RGBA 原始像素写入文件，供 tools/make_gif.py 合成 docs/preview.gif。
// 不参与正式 exe 构建。
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <gdiplus.h>

#include <cstdio>
#include <cstdlib>
#include <memory>

#include "DesktopPet.h"
#include "ImagePetRenderer.h"
#include "PetPhrases.h"

#include <cmath>

namespace {

constexpr int kW = pet::DesktopPet::kWidth;
constexpr int kH = pet::DesktopPet::kHeight;

void dumpFrame(Gdiplus::Bitmap& bmp, FILE* fp) {
    for (int y = 0; y < kH; ++y) {
        for (int x = 0; x < kW; ++x) {
            Gdiplus::Color c;
            bmp.GetPixel(x, y, &c);
            unsigned char px[4] = {c.GetR(), c.GetG(), c.GetB(), c.GetAlpha()};
            std::fwrite(px, 1, 4, fp);
        }
    }
}

}  // namespace

int wmain(int argc, wchar_t** argv) {
    if (argc < 3) {
        std::wprintf(L"usage: preview_dump <assets_dir> <out.raw>\n");
        return 1;
    }

    Gdiplus::GdiplusStartupInput in;
    ULONG_PTR token = 0;
    Gdiplus::GdiplusStartup(&token, &in, nullptr);

    int frames = 0;
    {
        auto renderer = std::make_unique<pet::ImagePetRenderer>(argv[1]);
        if (!renderer->loaded()) {
            std::wprintf(L"assets not loaded: %s\n", argv[1]);
            Gdiplus::GdiplusShutdown(token);
            return 2;
        }
        pet::DesktopPet pet(std::move(renderer));

        Gdiplus::Bitmap bmp(kW, kH, PixelFormat32bppARGB);
        Gdiplus::Graphics g(&bmp);

        FILE* fp = nullptr;
        _wfopen_s(&fp, argv[2], L"wb");
        if (!fp) {
            Gdiplus::GdiplusShutdown(token);
            return 3;
        }

        auto capture = [&]() {
            g.Clear(Gdiplus::Color(0, 0, 0, 0));
            pet.renderer()->drawFrame(g, pet.frame());
            dumpFrame(bmp, fp);
            ++frames;
        };

        // 1. 待机一小段：让视线跟着一条正弦轨迹摆动，展示 Live2D 风格的视线跟随
        for (int i = 0; i < 18; ++i) {
            pet.setLook({std::sin(static_cast<float>(i) * 0.35f) * 0.8f, 0.15f});
            pet.tick();
            capture();
        }
        pet.say(pet::pickPetPhrase(0), 1500);
        for (int i = 0; i < 6; ++i) {
            pet.tick();
            capture();
        }
        // 2. 连点四次：在固定种子下依次是 摇头晃脑 / 转圈 / 冒爱心 / 跳跃
        for (int k = 0; k < 4; ++k) {
            pet.setLook({0.0f, 0.1f});
            pet.tap({170.0f, 220.0f}, {0.0f, 0.0f});
            pet.say(pet::pickPetPhrase(static_cast<uint32_t>(k) + 1), 1800);
            capture();
            int guard = 0;
            while (pet.state() != pet::PetState::Idle && guard++ < 60) {
                pet.tick();
                capture();
            }
            for (int i = 0; i < 3; ++i) {
                pet.tick();
                capture();
            }
        }
        // 3. 生活小助手提醒演示（喝口水 + 冒爱心）
        pet.playCheer();
        pet.say(pet::pickWaterPhrase(0), 1600);
        for (int i = 0; i < 22; ++i) {
            pet.tick();
            capture();
        }
        // 4. 右键告别动画
        pet.say(L"拜拜啦，要记得想我哦～", 900);
        pet.requestExit();
        capture();
        int guard = 0;
        while (!pet.exitFinished() && guard++ < 60) {
            pet.tick();
            capture();
        }

        std::fclose(fp);
    }

    Gdiplus::GdiplusShutdown(token);
    std::wprintf(L"frames=%d\n", frames);
    return 0;
}
