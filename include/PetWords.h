#pragma once

#include <cstddef>

namespace pet {

// 每日一词词库：想换词/加词只改这张表。例句尽量不超过 46 个字符，方便放进卡片。
struct WordEntry {
    const wchar_t* word;
    const wchar_t* phonetic;
    const wchar_t* meaning;
    const wchar_t* example;
};

inline const WordEntry* wordList(std::size_t& count) {
    static const WordEntry kWords[] = {
        {L"serendipity", L"/ˌserənˈdɪpəti/", L"n. 意外发现珍奇事物的运气",
         L"Finding this cafe was pure serendipity."},
        {L"cozy", L"/ˈkoʊzi/", L"adj. 温暖舒适的，惬意的",
         L"This little corner feels so cozy."},
        {L"resilient", L"/rɪˈzɪliənt/", L"adj. 有韧性的，能迅速恢复的",
         L"She is resilient and never gives up."},
        {L"cherish", L"/ˈtʃerɪʃ/", L"v. 珍惜，珍爱",
         L"Cherish every small moment of your day."},
        {L"curiosity", L"/ˌkjʊriˈɑːsəti/", L"n. 好奇心",
         L"Curiosity makes learning fun."},
        {L"glimpse", L"/ɡlɪmps/", L"n. 一瞥；短暂的感受",
         L"I caught a glimpse of the sunrise."},
        {L"mellow", L"/ˈmeloʊ/", L"adj. 柔和丰富的；醇厚的",
         L"The evening light was warm and mellow."},
        {L"sparkle", L"/ˈspɑːrkl/", L"v. 闪烁；焕发光彩",
         L"Her eyes sparkle when she smiles."},
        {L"wholesome", L"/ˈhoʊlsəm/", L"adj. 有益健康的；温馨治愈的",
         L"That was a wholesome little story."},
        {L"ponder", L"/ˈpɑːndər/", L"v. 仔细思考，琢磨",
         L"Take a moment to ponder your next step."},
        {L"breeze", L"/briːz/", L"n. 微风；轻而易举的事",
         L"A gentle breeze came through the window."},
        {L"accomplish", L"/əˈkɑːmplɪʃ/", L"v. 完成，实现",
         L"You can accomplish a lot in 25 minutes."},
        {L"gratitude", L"/ˈɡrætɪtuːd/", L"n. 感激，感恩",
         L"Write down three things with gratitude."},
        {L"tranquil", L"/ˈtræŋkwɪl/", L"adj. 平静的，宁静的",
         L"The morning park was quiet and tranquil."},
        {L"nourish", L"/ˈnɜːrɪʃ/", L"v. 滋养；培养",
         L"Good food and sleep nourish the body."},
        {L"vivid", L"/ˈvɪvɪd/", L"adj. 生动的；鲜艳的",
         L"I still remember that vivid dream."},
        {L"unwind", L"/ˌʌnˈwaɪnd/", L"v. 放松，松弛",
         L"Listen to music and unwind after work."},
        {L"attentive", L"/əˈtentɪv/", L"adj. 专注的；体贴的",
         L"Be attentive to what you are doing now."},
        {L"flourish", L"/ˈflɜːrɪʃ/", L"v. 茁壮成长；繁荣",
         L"Small habits flourish into big changes."},
        {L"linger", L"/ˈlɪŋɡər/", L"v. 逗留，徘徊；久久不散",
         L"The smell of coffee lingered in the room."},
        {L"petal", L"/ˈpetl/", L"n. 花瓣",
         L"A pink petal landed on the open book."},
        {L"relish", L"/ˈrelɪʃ/", L"v. 享受，品味",
         L"Relish the quiet time before the day starts."},
        {L"sincere", L"/sɪnˈsɪr/", L"adj. 真诚的，诚挚的",
         L"A sincere thank-you can brighten a day."},
        {L"uplift", L"/ˌʌpˈlɪft/", L"v. 鼓舞；使振奋",
         L"Kind words can uplift the whole team."}
    };
    count = sizeof(kWords) / sizeof(kWords[0]);
    return kWords;
}

}  // namespace pet
