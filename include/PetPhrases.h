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
        L"转个圈圈给你看！",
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

}  // namespace pet
