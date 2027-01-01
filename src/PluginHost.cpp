#include "PluginHost.h"

#include "BuiltinPlugins.h"
#include "Win32LayeredWindow.h"
#include "plugin_sdk.h"

#include <shlobj.h>

#include <cstdio>
#include <utility>

namespace pet {
namespace {

// ---- DLL 插件使用的宿主 API 表（C ABI -> Win32LayeredWindow 能力） ----
void apiSay(void* user, const wchar_t* text, unsigned durationMs) {
    auto* w = static_cast<Win32LayeredWindow*>(user);
    if (w != nullptr && text != nullptr) {
        w->pluginSay(std::wstring(text), static_cast<uint32_t>(durationMs));
    }
}

void apiCheer(void* user) {
    auto* w = static_cast<Win32LayeredWindow*>(user);
    if (w != nullptr) w->pluginCheer();
}

long apiPetX(void* user) {
    auto* w = static_cast<Win32LayeredWindow*>(user);
    return w != nullptr ? static_cast<long>(w->petWindowX()) : 0L;
}

long apiPetY(void* user) {
    auto* w = static_cast<Win32LayeredWindow*>(user);
    return w != nullptr ? static_cast<long>(w->petWindowY()) : 0L;
}

void apiPetMoveBy(void* user, long dx, long dy) {
    auto* w = static_cast<Win32LayeredWindow*>(user);
    if (w != nullptr) w->pluginMovePetBy(static_cast<int>(dx), static_cast<int>(dy));
}

unsigned long long apiTick64(void*) {
    return GetTickCount64();
}

unsigned apiRand32(void*) {
    const unsigned long long t = GetTickCount64();
    return static_cast<unsigned>(t ^ (t >> 32) ^ 0x9E3779B9u) * 2654435761u + 1u;
}

PetPluginApiV1 makeApi(Win32LayeredWindow* w) {
    PetPluginApiV1 api{};
    api.user = w;
    api.say = &apiSay;
    api.cheer = &apiCheer;
    api.pet_x = &apiPetX;
    api.pet_y = &apiPetY;
    api.pet_move_by = &apiPetMoveBy;
    api.tick64 = &apiTick64;
    api.rand32 = &apiRand32;
    return api;
}

// ---------------------------------------------------------------------------
// 第三方 DLL 插件适配器：把 C ABI 包装成 IPetPlugin
// ---------------------------------------------------------------------------
class DllPluginAdapter : public IPetPlugin {
public:
    explicit DllPluginAdapter(const PetPluginDefV1* def) : def_(def) {
        api_ = PetPluginApiV1{};  // onEnable 时补全
    }

    const wchar_t* id() const override { return def_->id; }
    const wchar_t* name() const override { return def_->name; }
    const wchar_t* desc() const override { return def_->desc; }
    int icon() const override { return kIconApps; }
    bool enabled() const override { return enabled_; }
    bool isBuiltin() const override { return false; }

    void setEnabled(bool on) override { enabled_ = on; }

    void onEnable(PluginHost& host) override {
        api_ = makeApi(host.window());
        if (def_->on_enable != nullptr) def_->on_enable(&api_);
    }

    void onDisable(PluginHost&) override {
        if (def_->on_disable != nullptr) def_->on_disable();
    }

    void onTick(uint32_t dtMs, PluginHost&) override {
        if (def_->on_tick != nullptr) def_->on_tick(static_cast<unsigned>(dtMs));
    }

private:
    const PetPluginDefV1* def_ = nullptr;
    PetPluginApiV1 api_{};
    bool enabled_ = false;
};

}  // namespace

PluginHost::PluginHost() = default;

PluginHost::~PluginHost() {
    shutdown();
}

void PluginHost::init(Win32LayeredWindow* window, DesktopPet* pet,
                      const std::wstring& dataDir) {
    window_ = window;
    pet_ = pet;
    dataDir_ = dataDir;

    registerBuiltins();   // src/Plugins.cpp
    loadDllPlugins();     // plugins/*.dll
    loadState();          // plugins_state.txt
    // 固化功能（倒计时 / 习惯打卡）始终启用，不进开关列表
    for (const auto& p : plugins_) {
        if (!p->toggleable()) p->setEnabled(true);
    }

    for (const auto& p : plugins_) {
        if (p->enabled()) p->onEnable(*this);
    }
    saveState();  // 把新加载的 DLL 插件 id 写进状态文件
}

void PluginHost::shutdown() {
    for (const auto& p : plugins_) {
        if (p->enabled()) p->onDisable(*this);
    }
    plugins_.clear();
    for (HMODULE m : dllModules_) {
        if (m != nullptr) FreeLibrary(m);
    }
    dllModules_.clear();
    window_ = nullptr;
    pet_ = nullptr;
}

void PluginHost::registerBuiltins() {
    registerBuiltinPlugins(plugins_);
}

void PluginHost::loadDllPlugins() {
    const std::wstring dir = dataDir_ + L"\\plugins";
    SHCreateDirectoryExW(nullptr, dir.c_str(), nullptr);

    WIN32_FIND_DATAW fd{};
    const std::wstring pattern = dir + L"\\*.dll";
    HANDLE find = FindFirstFileW(pattern.c_str(), &fd);
    if (find == INVALID_HANDLE_VALUE) return;

    do {
        const std::wstring full = dir + L"\\" + fd.cFileName;
        HMODULE mod = LoadLibraryW(full.c_str());
        if (mod == nullptr) {
            OutputDebugStringA("[DesktopPet] plugin LoadLibrary failed\n");
            continue;
        }
        using DefFn = const PetPluginDefV1*(__cdecl*)();
        const DefFn defFn = reinterpret_cast<DefFn>(
            GetProcAddress(mod, "petplugin_def"));
        if (defFn == nullptr) {
            FreeLibrary(mod);
            continue;
        }
        const PetPluginDefV1* def = defFn();
        if (def == nullptr || def->apiVersion != PET_PLUGIN_API_VERSION ||
            def->id == nullptr || def->name == nullptr) {
            FreeLibrary(mod);
            continue;
        }
        dllModules_.push_back(mod);
        plugins_.push_back(std::make_unique<DllPluginAdapter>(def));
        OutputDebugStringA("[DesktopPet] plugin loaded\n");
    } while (FindNextFileW(find, &fd));
    FindClose(find);
}

void PluginHost::loadState() {
    const std::wstring path = dataDir_ + L"\\plugins_state.txt";
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return;  // 默认全部启用
    std::string bytes;
    char buf[256];
    DWORD got = 0;
    while (ReadFile(h, buf, sizeof(buf), &got, nullptr) && got > 0) {
        bytes.append(buf, got);
    }
    CloseHandle(h);

    // 每行 id=0 或 id=1（UTF-8；内置 id 都是 ASCII，DLL 插件 id 建议也用 ASCII）
    size_t start = 0;
    while (start <= bytes.size()) {
        size_t pos = bytes.find('\n', start);
        std::string line = bytes.substr(
            start, pos == std::string::npos ? std::string::npos : pos - start);
        start = pos == std::string::npos ? bytes.size() + 1 : pos + 1;
        // 去掉 \r 和空白
        size_t a = 0, b = line.size();
        while (a < b && static_cast<unsigned char>(line[a]) <= ' ') ++a;
        while (b > a && static_cast<unsigned char>(line[b - 1]) <= ' ') --b;
        line = line.substr(a, b - a);
        if (line.size() < 2) continue;
        const size_t eq = line.rfind('=');
        if (eq == std::string::npos) continue;
        const std::string idStr = line.substr(0, eq);
        const int val = line[eq + 1] == '1' ? 1 : 0;
        // 插件 id 都是 ASCII，直接逐字节比较（固化功能不参与开关）
        for (const auto& p : plugins_) {
            if (!p->toggleable()) continue;
            const wchar_t* pid = p->id();
            bool match = pid != nullptr;
            for (size_t i = 0; match && i < idStr.size(); ++i) {
                match = pid[i] != L'\0' &&
                        static_cast<char>(pid[i]) == idStr[i];
            }
            if (match && pid[idStr.size()] == L'\0') {
                p->setEnabled(val != 0);
                break;
            }
        }
    }
}

void PluginHost::saveState() {
    std::string out;
    for (const auto& p : plugins_) {
        if (!p->toggleable()) continue;  // 只持久化有开关的插件
        const wchar_t* pid = p->id();
        if (pid == nullptr) continue;
        for (int i = 0; pid[i] != L'\0'; ++i) out.push_back(static_cast<char>(pid[i]));
        out += p->enabled() ? "=1\n" : "=0\n";
    }
    const std::wstring path = dataDir_ + L"\\plugins_state.txt";
    HANDLE h = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                           FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return;
    DWORD written = 0;
    WriteFile(h, out.c_str(), static_cast<DWORD>(out.size()), &written, nullptr);
    CloseHandle(h);
}

void PluginHost::tick(uint32_t dtMs) {
    for (const auto& p : plugins_) {
        if (p->enabled()) p->onTick(dtMs, *this);
    }
}

bool PluginHost::routeMessage(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    for (const auto& p : plugins_) {
        if (p->enabled() && p->onMessage(hwnd, msg, wp, lp, *this)) return true;
    }
    return false;
}

void PluginHost::fillPanelModel(PanelModel& m) {
    for (const auto& p : plugins_) {
        if (p->enabled()) p->onFillModel(m);
    }
}

IPetPlugin* PluginHost::find(const wchar_t* id) {
    if (id == nullptr) return nullptr;
    for (const auto& p : plugins_) {
        if (wcscmp(p->id(), id) == 0) return p.get();
    }
    return nullptr;
}

size_t PluginHost::indexOf(const IPetPlugin* plugin) const {
    for (size_t i = 0; i < plugins_.size(); ++i) {
        if (plugins_[i].get() == plugin) return i;
    }
    return static_cast<size_t>(-1);
}

void PluginHost::setEnabled(size_t index, bool on) {
    if (index >= plugins_.size()) return;
    IPetPlugin* p = plugins_[index].get();
    if (p->enabled() == on) return;
    p->setEnabled(on);
    if (on) p->onEnable(*this);
    else p->onDisable(*this);
    saveState();
}

}  // namespace pet
