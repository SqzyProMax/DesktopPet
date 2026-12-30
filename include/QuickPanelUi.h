#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
// 注意：不要用 WIN32_LEAN_AND_MEAN，gdiplus.h 需要完整的 COM/OLE 头文件
#include <windows.h>
#include <gdiplus.h>

#include <string>
#include <vector>

#include "PetTypes.h"

namespace pet {

// 快捷助手面板的四个页面
enum class PanelView {
    Home,       // 首页：微信 / 今日任务 / 提醒与专注 / 每日一词
    Tasks,      // 今日任务清单
    Reminders,  // 提醒开关与专注计时
    Word        // 每日一词
};

// 面板里可点击元素的 id（QuickPanel 按 id 分发动作）
enum PanelHitId {
    kPanelNone = 0,
    kPanelBack = 1,
    kPanelWeChat = 10,
    kPanelTasks = 11,
    kPanelReminders = 12,
    kPanelWord = 13,
    kPanelTaskRowBase = 20,  // 20 + 行号
    kPanelEditTasks = 29,
    kPanelWater = 40,
    kPanelSit = 41,
    kPanelFocus = 42,
    kPanelQuick5 = 45,
    kPanelQuick15 = 46,
    kPanelQuick30 = 47,
    kPanelWordNext = 50,
    kPanelWordKnown = 51
};

// 渲染面板需要的一帧数据（纯数据，不依赖窗口）
struct PanelModel {
    PanelView view = PanelView::Home;
    int hoverId = kPanelNone;
    Gdiplus::Bitmap* avatar = nullptr;  // 非拥有，可为空（DrawImage 需要非 const）

    std::wstring greeting;
    std::wstring dateLine;

    std::vector<std::wstring> tasks;
    std::vector<bool> taskDone;

    bool waterOn = true;
    bool sitOn = true;
    bool focusOn = false;
    int focusRemainSec = 0;
    int quickRemainSec = 0;

    std::wstring word;
    std::wstring phonetic;
    std::wstring meaning;
    std::wstring example;
    int knownCount = 0;
    int wordTotal = 0;
};

struct PanelHit {
    int id = kPanelNone;
    float x = 0.0f;
    float y = 0.0f;
    float w = 0.0f;
    float h = 0.0f;

    bool contains(float px, float py) const {
        return px >= x && px < x + w && py >= y && py < y + h;
    }
};

// 绘制整个面板到 g；返回面板窗口尺寸（含四周阴影留白），并填充可点击区域（窗口坐标）
void renderQuickPanel(Gdiplus::Graphics& g, int& outWidth, int& outHeight,
                      const PanelModel& model, std::vector<PanelHit>& outHits);

}  // namespace pet
