#include "PetSettings.h"

#include "FileUtil.h"

#include <algorithm>

namespace pet {
namespace {

int parseBounded(const std::wstring& s, int lo, int hi, int def) {
    try {
        const int v = std::stoi(s);
        return std::clamp(v, lo, hi);
    } catch (...) {
        return def;
    }
}

std::wstring lowerAscii(std::wstring s) {
    for (wchar_t& c : s) {
        if (c >= L'A' && c <= L'Z') c += L'a' - L'A';
    }
    return s;
}

}  // namespace

void PetSettings::clamp() {
    focusMinutes = std::clamp(focusMinutes, 1, 180);
    waterMinutes = std::clamp(waterMinutes, 5, 240);
    sitMinutes = std::clamp(sitMinutes, 5, 240);
}

void PetSettings::load() {
    const std::wstring path = localDataDir() + L"\\settings.txt";
    if (!fileExists(path)) return;
    for (const std::wstring& raw : splitLines(readTextFile(path))) {
        const std::wstring line = trim(raw);
        if (line.empty() || line[0] == L'#') continue;
        const size_t eq = line.find(L'=');
        if (eq == std::wstring::npos) continue;
        const std::wstring key = lowerAscii(trim(line.substr(0, eq)));
        const std::wstring val = trim(line.substr(eq + 1));
        if (key == L"focus_min") focusMinutes = parseBounded(val, 1, 180, focusMinutes);
        else if (key == L"water_min") waterMinutes = parseBounded(val, 5, 240, waterMinutes);
        else if (key == L"sit_min") sitMinutes = parseBounded(val, 5, 240, sitMinutes);
        else if (key == L"chime") chimeOn = (val == L"1" || lowerAscii(val) == L"true");
    }
    clamp();
}

void PetSettings::save() const {
    std::wstring out;
    out += L"# DesktopPet 设置（手动改后重启生效）\r\n";
    out += L"focus_min=" + std::to_wstring(focusMinutes) + L"\r\n";
    out += L"water_min=" + std::to_wstring(waterMinutes) + L"\r\n";
    out += L"sit_min=" + std::to_wstring(sitMinutes) + L"\r\n";
    out += std::wstring(L"chime=") + (chimeOn ? L"1" : L"0") + L"\r\n";
    writeTextFile(localDataDir() + L"\\settings.txt", out);
}

}  // namespace pet
