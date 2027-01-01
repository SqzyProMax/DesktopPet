#include "PetProfile.h"

#include "FileUtil.h"

#include <windows.h>

#include <algorithm>
#include <cstdlib>
#include <map>

namespace pet {
namespace {

std::wstring todayYmd() {
    SYSTEMTIME st{};
    GetLocalTime(&st);
    wchar_t buf[16]{};
    std::swprintf(buf, 16, L"%04d%02d%02d", st.wYear, st.wMonth, st.wDay);
    return buf;
}

// YYYYMMDD -> 天数（用 SYSTEMTIME 换算，不做时区折腾）
int ymdToDays(const std::wstring& ymd) {
    if (ymd.size() != 8) return 0;
    const int y = std::wcstol(ymd.substr(0, 4).c_str(), nullptr, 10);
    const int m = std::wcstol(ymd.substr(4, 2).c_str(), nullptr, 10);
    const int d = std::wcstol(ymd.substr(6, 2).c_str(), nullptr, 10);
    if (y < 2000 || m < 1 || m > 12 || d < 1 || d > 31) return 0;
    // 简化：以 2000-01-01 为基准累计天数（平年 365，闰年 366）
    auto isLeap = [](int yy) { return (yy % 4 == 0 && yy % 100 != 0) || yy % 400 == 0; };
    static const int kMonthDays[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    auto daysOf = [&](int yy, int mm, int dd) {
        int total = dd;
        for (int i = 0; i < mm - 1; ++i) total += kMonthDays[i];
        if (mm > 2 && isLeap(yy)) total += 1;
        yy -= 1;  // 从 0 年起算的完整年数
        total += yy * 365 + yy / 4 - yy / 100 + yy / 400;
        return total;
    };
    return daysOf(y, m, d);
}

}  // namespace

PetProfile& PetProfile::instance() {
    static PetProfile inst;
    return inst;
}

void PetProfile::load() {
    const std::wstring dir = localDataDir();

    // 首次见面：文件不存在就记下今天
    firstMet_ = trim(readTextFile(dir + L"\\first_met.txt"));
    if (firstMet_.size() != 8) {
        firstMet_ = todayYmd();
        writeTextFile(dir + L"\\first_met.txt", firstMet_);
    }

    // 用户档案：name=xxx / birthday=MMDD / affection=N
    const std::wstring text = readTextFile(dir + L"\\profile.txt");
    for (const std::wstring& raw : splitLines(text)) {
        const std::wstring line = trim(raw);
        const size_t eq = line.find(L'=');
        if (eq == std::wstring::npos) continue;
        const std::wstring key = trim(line.substr(0, eq));
        const std::wstring val = trim(line.substr(eq + 1));
        if (key == L"name") {
            name_ = val;
        } else if (key == L"birthday" && val.size() >= 4) {
            const int m = std::wcstol(val.substr(0, 2).c_str(), nullptr, 10);
            const int d = std::wcstol(val.substr(2, 2).c_str(), nullptr, 10);
            if (m >= 1 && m <= 12 && d >= 1 && d <= 31) {
                birthMonth_ = m;
                birthDay_ = d;
            }
        } else if (key == L"affection") {
            affection_ = std::clamp(std::wcstol(val.c_str(), nullptr, 10), 0L, 999999L);
        }
    }
}

void PetProfile::save() {
    const std::wstring dir = localDataDir();
    wchar_t birth[8]{};
    std::swprintf(birth, 8, L"%02d%02d", birthMonth_, birthDay_);
    std::wstring text;
    text += L"name=" + name_ + L"\n";
    text += std::wstring(L"birthday=") + (birthMonth_ > 0 ? birth : L"") + L"\n";
    text += L"affection=" + std::to_wstring(affection_) + L"\n";
    writeTextFile(dir + L"\\profile.txt", text);
}

int PetProfile::daysTogether() const {
    const int a = ymdToDays(firstMet_);
    const int b = ymdToDays(todayYmd());
    if (a <= 0 || b < a) return 1;
    return b - a + 1;
}

const std::wstring& PetProfile::userName() const {
    return name_;
}

int PetProfile::birthdayMonth() const {
    return birthMonth_;
}

int PetProfile::birthdayDay() const {
    return birthDay_;
}

int PetProfile::affection() const {
    return affection_;
}

void PetProfile::setUserName(const std::wstring& n) {
    name_ = trim(n);
    save();
}

std::wstring PetProfile::address() const {
    return name_.empty() ? L"主人" : name_;
}

std::wstring PetProfile::applyAddress(const std::wstring& line) const {
    if (name_.empty()) return line;
    std::wstring out = line;
    const std::wstring key = L"主人";
    size_t pos = out.find(key);
    while (pos != std::wstring::npos) {
        out.replace(pos, key.size(), name_);
        pos = out.find(key, pos + name_.size());
    }
    return out;
}

void PetProfile::setBirthday(int month, int day) {
    if (month < 1 || month > 12 || day < 1 || day > 31) return;
    birthMonth_ = month;
    birthDay_ = day;
    save();
}

bool PetProfile::isBirthdayToday() const {
    if (birthMonth_ <= 0) return false;
    const std::wstring today = todayYmd();
    wchar_t buf[8]{};
    std::swprintf(buf, 8, L"%02d%02d", birthMonth_, birthDay_);
    return today.substr(4, 4) == buf;
}

void PetProfile::addAffection(int delta) {
    affection_ = std::clamp(affection_ + delta, 0, 999999);
    save();
}

int PetProfile::affectionLevel() const {
    if (affection_ >= 500) return 3;  // 形影不离
    if (affection_ >= 150) return 2;  // 喜欢你
    if (affection_ >= 40) return 1;   // 熟络了
    return 0;                         // 刚认识
}

std::wstring PetProfile::favoriteTaskText() const {
    // 任务清单在 dataDir\tasks.txt，每行一条「任务文本 |动作」。
    // 统计出现次数最多的「任务文本」，就算记得你常做什么。
    const std::wstring text = readTextFile(localDataDir() + L"\\tasks.txt");
    std::map<std::wstring, int> count;
    for (const std::wstring& raw : splitLines(text)) {
        std::wstring line = trim(raw);
        if (line.empty()) continue;
        const size_t bar = line.find(L'|');
        if (bar != std::wstring::npos) line = trim(line.substr(0, bar));
        if (line.size() < 2) continue;
        ++count[line];
    }
    std::wstring best;
    int bestN = 1;
    for (const auto& kv : count) {
        if (kv.second > bestN) {
            bestN = kv.second;
            best = kv.first;
        }
    }
    return best;
}

PetProfile::DayPeriod PetProfile::currentPeriod(int hour) {
    if (hour >= 23 || hour < 5) return DayPeriod::LateNight;
    if (hour < 8) return DayPeriod::EarlyMorning;
    if (hour >= 18) return DayPeriod::Evening;
    return DayPeriod::Daytime;
}

}  // namespace pet
