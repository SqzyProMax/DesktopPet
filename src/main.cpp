#ifndef NOMINMAX
#define NOMINMAX
#endif
// 注意：不要用 WIN32_LEAN_AND_MEAN，gdiplus.h 需要完整的 COM/OLE 头文件
#include <windows.h>

#include <cstdint>
#include <memory>
#include <string>
#include <utility>

#include "DesktopPet.h"
#include "ImagePetRenderer.h"
#include "PetPhrases.h"
#include "PetProfile.h"
#include "UiScale.h"
#include "VectorPetRenderer.h"
#include "Win32LayeredWindow.h"

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE, LPSTR, int) {
    // 第一行：开启高 DPI 感知，之后所有渲染都按物理像素在本地绘制（文字不再被系统拉伸发糊）
    pet::enableDpiAwareness();
    pet::detectUiScale();

    // v3.5 情感版：加载她的「记忆」——相遇日期、你的称呼/生日、好感度
    pet::PetProfile::instance().load();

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

    // 气泡台词与鼠标互动都接在事件回调里；台词表在 include/PetPhrases.h
    uint32_t phraseSeed = 0;
    desktopPet.setEventCallback([&desktopPet, &phraseSeed](const pet::PetEvent& ev) {
        // 台词里的「主人」自动替换成用户设置的称呼（v3.5 记得你）
        auto say = [&desktopPet](const wchar_t* line, uint32_t ms) {
            desktopPet.say(pet::PetProfile::instance().applyAddress(line), ms);
        };
        switch (ev.type) {
            case pet::EventType::Tap:
                OutputDebugStringW(L"[DesktopPet] Tap: reaction!\n");
                say(pet::pickPetPhrase(phraseSeed++), 2000);
                break;
            case pet::EventType::DoubleTap:
                OutputDebugStringW(L"[DesktopPet] DoubleTap\n");
                say(pet::pickPetPhrase(phraseSeed++), 2200);
                break;
            case pet::EventType::DragStart:
                OutputDebugStringW(L"[DesktopPet] DragStart\n");
                say(pet::pickDragStartPhrase(phraseSeed++), 1400);
                break;
            case pet::EventType::DragEnd:
                OutputDebugStringW(L"[DesktopPet] DragEnd\n");
                say(pet::pickDragEndPhrase(phraseSeed++), 1800);
                break;
            case pet::EventType::RightTap:
                // 右键：不弹窗，说句拜拜后播放挥手告别 + 缩小消失的退出动画
                OutputDebugStringW(L"[DesktopPet] RightTap: farewell\n");
                desktopPet.say(L"拜拜啦，要记得想我哦～", 1000);
                desktopPet.requestExit();
                break;
        }
    });

    // 初始位置：角色本体贴在工作区右下角（透明留白探出屏幕这边不碍事）
    const POINT startPos = pet::defaultPetHome();

    pet::Win32LayeredWindow window(hInst, desktopPet);
    if (!window.create(startPos.x, startPos.y)) {
        const std::wstring msg = std::wstring(L"创建桌面宠物窗口失败：\n") +
                                 window.lastError() +
                                 L"\n（诊断日志位于 exe 同目录）";
        MessageBoxW(nullptr, msg.c_str(), L"DesktopPet", MB_ICONERROR);
        return 1;
    }
    return window.run();
}
