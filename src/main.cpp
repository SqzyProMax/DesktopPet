#ifndef NOMINMAX
#define NOMINMAX
#endif
// 注意：不要用 WIN32_LEAN_AND_MEAN，gdiplus.h 需要完整的 COM/OLE 头文件
#include <windows.h>

#include <memory>
#include <string>
#include <utility>

#include "DesktopPet.h"
#include "ImagePetRenderer.h"
#include "VectorPetRenderer.h"
#include "Win32LayeredWindow.h"

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE, LPSTR, int) {
    // 必须先启动 GDI+，再构造任何图片/绘制对象；最后析构，避免关闭时访问已释放的 GDI+
    pet::GdiplusLifetime gdiplus;

    // 优先加载 exe 同目录 assets 下的图片；没放图时自动回退到程序绘制的小团子
    auto imageRenderer = std::make_unique<pet::ImagePetRenderer>(L"assets");
    const std::wstring desc = imageRenderer->description();
    const bool hasImage = imageRenderer->loaded();

    std::unique_ptr<pet::IPetRenderer> renderer =
        hasImage ? std::move(imageRenderer) : pet::makeVectorPetRenderer();
    OutputDebugStringW((std::wstring(L"[DesktopPet] renderer: ") +
                        (hasImage ? desc : L"内置矢量小团子（assets 下未找到图片）") +
                        L"\n")
                           .c_str());

    pet::DesktopPet desktopPet(std::move(renderer));

    // 交互事件接口示例：后续加气泡台词、音效、点击计数都接在这里
    desktopPet.setEventCallback([&desktopPet](const pet::PetEvent& ev) {
        switch (ev.type) {
            case pet::EventType::Tap:
                OutputDebugStringW(L"[DesktopPet] Tap: reaction!\n");
                break;
            case pet::EventType::DoubleTap:
                OutputDebugStringW(L"[DesktopPet] DoubleTap\n");
                break;
            case pet::EventType::DragStart:
                OutputDebugStringW(L"[DesktopPet] DragStart\n");
                break;
            case pet::EventType::DragEnd:
                OutputDebugStringW(L"[DesktopPet] DragEnd\n");
                break;
            case pet::EventType::RightTap:
                // 右键：不弹窗，直接播放挥手告别 + 缩小消失的退出动画
                OutputDebugStringW(L"[DesktopPet] RightTap: farewell\n");
                desktopPet.requestExit();
                break;
        }
    });

    // 初始位置放在主屏右下角偏上一点
    const int x = GetSystemMetrics(SM_CXSCREEN) - pet::DesktopPet::kWidth - 60;
    const int y = GetSystemMetrics(SM_CYSCREEN) - pet::DesktopPet::kHeight - 120;

    pet::Win32LayeredWindow window(hInst, desktopPet);
    if (!window.create(x, y)) {
        const std::wstring msg = std::wstring(L"创建桌面宠物窗口失败：\n") +
                                 window.lastError() +
                                 L"\n（诊断日志位于 exe 同目录）";
        MessageBoxW(nullptr, msg.c_str(), L"DesktopPet", MB_ICONERROR);
        return 1;
    }
    return window.run();
}
