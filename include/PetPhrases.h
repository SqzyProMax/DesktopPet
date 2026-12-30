#pragma once

#include <cstddef>
#include <cstdint>

namespace pet {

// 气泡台词表：想换词只改这里。每句尽量控制在 12 个字以内，气泡才好看。
inline const wchar_t* pickPetPhrase(uint32_t seed) {
    static const wchar_t* const kLines[] = {
        L"主人，今天也要加油哦～",
        L"戳我干嘛呀～",
        L"嘿嘿，好痒～",
        L"蹦蹦跳跳最开心啦！",
        L"有点想喝下午茶了…",
        L"累了就休息一下吧～",
        L"我会一直陪着你的！",
        L"再戳要生气了哦…",
        L"今天天气真不错呀～",
        L"要摸摸头吗？",
        L"盯——",
        L"主人在忙什么呢？"
    };
    constexpr size_t kCount = sizeof(kLines) / sizeof(kLines[0]);
    return kLines[seed % kCount];
}

// 拖动 / 告别等场景的专属台词
inline const wchar_t* pickDragStartPhrase(uint32_t seed) {
    static const wchar_t* const kLines[] = {
        L"诶诶，要带我去哪儿～",
        L"哇，起飞啦！",
        L"轻点拎呀～"
    };
    constexpr size_t kCount = sizeof(kLines) / sizeof(kLines[0]);
    return kLines[seed % kCount];
}

inline const wchar_t* pickDragEndPhrase(uint32_t seed) {
    static const wchar_t* const kLines[] = {
        L"这里风景不错～",
        L"新家安顿好啦！",
        L"就待在这儿吧～"
    };
    constexpr size_t kCount = sizeof(kLines) / sizeof(kLines[0]);
    return kLines[seed % kCount];
}

// —— 生活小助手提醒台词 ——
inline const wchar_t* pickWaterPhrase(uint32_t seed) {
    static const wchar_t* const kLines[] = {
        L"主人，该喝口水啦～",
        L"记得补充水分哦！",
        L"喝一口水，元气满满～"
    };
    constexpr size_t kCount = sizeof(kLines) / sizeof(kLines[0]);
    return kLines[seed % kCount];
}

inline const wchar_t* pickSitPhrase(uint32_t seed) {
    static const wchar_t* const kLines[] = {
        L"坐太久啦，起来活动一下吧～",
        L"伸个懒腰，看看远处吧！",
        L"站起来走两步嘛～"
    };
    constexpr size_t kCount = sizeof(kLines) / sizeof(kLines[0]);
    return kLines[seed % kCount];
}

// 按小时给一句时段的问候（range: 0..23）
inline const wchar_t* greetingForHour(int hour) {
    if (hour >= 5 && hour < 9) return L"早安主人～今天也要元气满满！";
    if (hour >= 9 && hour < 12) return L"上午好呀，主人加油～";
    if (hour >= 12 && hour < 14) return L"中午啦，记得好好吃饭哦～";
    if (hour >= 14 && hour < 18) return L"下午好～要喝杯下午茶吗？";
    if (hour >= 18 && hour < 23) return L"晚上好呀，辛苦一天啦～";
    return L"夜深了，早点休息哦～";
}

}  // namespace pet
