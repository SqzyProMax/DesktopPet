#pragma once

// ---------------------------------------------------------------------------
// PetProfile：桌宠的「情感记忆」中心（v3.5 情感版）
//   - C1 相伴天数：第一次见面日期（first_met.txt，只写一次）
//   - C4 记得你：用户的称呼与生日（profile.txt），生日当天冒小蛋糕彩蛋
//   - A2 摸头好感：摸头微涨的好感计数，攒够换称呼语气
//   - C4 记得习惯：从任务清单里统计最常做的一件事，台词里偶尔提起
// 所有数据都在 %LOCALAPPDATA%\DesktopPet 下，纯本地。
// ---------------------------------------------------------------------------

#include <string>

namespace pet {

class PetProfile {
public:
    static PetProfile& instance();

    void load();  // 启动时读取；首次运行自动记下今天

    // ---- C1 相伴天数 ----
    int daysTogether() const;                 // 相遇第 N 天（首次运行当天 = 1）
    const std::wstring& firstMetYmd() const;  // YYYYMMDD

    // ---- C4 记得你 ----
    const std::wstring& userName() const;  // 可能为空（未设置）
    void setUserName(const std::wstring& n);
    // 对用户的称呼：设置过就用设置的名字，否则默认「主人」
    std::wstring address() const;
    // 把台词里的「主人」替换成用户的称呼（没设置时原样返回）
    std::wstring applyAddress(const std::wstring& line) const;

    int birthdayMonth() const;  // 1..12，0 表示未设置
    int birthdayDay() const;    // 1..31
    void setBirthday(int month, int day);
    bool isBirthdayToday() const;

    // ---- 好感度（摸头/互动微涨） ----
    int affection() const;
    void addAffection(int delta);
    // 0 刚认识 / 1 熟络了 / 2 喜欢你 / 3 形影不离（按好感值分段）
    int affectionLevel() const;

    // ---- C4 记得习惯：任务清单里最常出现的动作标签 ----
    // 返回形如「查一下天气」的文本；清单为空时返回空串。
    std::wstring favoriteTaskText() const;

    // ---- B2 作息时段 ----
    enum class DayPeriod { LateNight, EarlyMorning, Daytime, Evening };
    static DayPeriod currentPeriod(int hour);  // 23~5 深夜 / 6~8 清晨 / 白天 / 18~22 晚上

private:
    PetProfile() = default;
    void save();

    std::wstring firstMet_;  // YYYYMMDD
    std::wstring name_;
    int birthMonth_ = 0;
    int birthDay_ = 0;
    int affection_ = 0;
};

}  // namespace pet
