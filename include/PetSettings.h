#pragma once

// ---------------------------------------------------------------------------
// 桌宠设置（v3.6）：专注时长、喝水/久坐提醒间隔、提醒提示音。
// 存于 %LOCALAPPDATA%\DesktopPet\settings.txt（key=value，UTF-8）。
// ---------------------------------------------------------------------------

#include <string>

namespace pet {

struct PetSettings {
    int focusMinutes = 25;   // 专注时长（1..180 分钟）
    int waterMinutes = 45;   // 喝水提醒间隔（5..240 分钟）
    int sitMinutes = 60;     // 久坐提醒间隔（5..240 分钟）
    bool chimeOn = false;    // 提醒到点时是否响一声（默认关）

    void load();
    void save() const;
    void clamp();
};

}  // namespace pet
