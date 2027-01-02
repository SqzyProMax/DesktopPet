#include "InputBox.h"

#include <algorithm>

namespace pet {
namespace {

constexpr wchar_t kClass[] = L"DesktopPetInputBox";

struct BoxCtx {
    std::wstring value;
    bool confirmed = false;
    int maxLen = 60;
};

constexpr int kIdEdit = 101;
constexpr int kIdOk = 1;
constexpr int kIdCancel = 2;

void readEditText(HWND hwnd, BoxCtx* ctx) {
    const int cap = std::clamp(ctx->maxLen + 2, 66, 512);
    std::wstring buf(static_cast<size_t>(cap), L'\0');
    const int n = GetDlgItemTextW(hwnd, kIdEdit, buf.data(), cap);
    buf.resize(n > 0 ? static_cast<size_t>(n) : 0);
    ctx->value = buf;
    ctx->confirmed = true;
}

LRESULT CALLBACK boxProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    auto* ctx = reinterpret_cast<BoxCtx*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    switch (msg) {
        case WM_CREATE: {
            auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
            ctx = static_cast<BoxCtx*>(cs->lpCreateParams);
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(ctx));
            return 0;
        }
        case WM_COMMAND:
            if (ctx != nullptr && LOWORD(wp) == kIdOk) {
                readEditText(hwnd, ctx);
                DestroyWindow(hwnd);
            } else if (ctx != nullptr && LOWORD(wp) == kIdCancel) {
                ctx->value.clear();
                DestroyWindow(hwnd);
            }
            return 0;
        case WM_CLOSE:
            if (ctx != nullptr) ctx->value.clear();
            DestroyWindow(hwnd);
            return 0;
        case WM_CTLCOLORSTATIC: {  // 说明文字与白底融合
            HDC hdc = reinterpret_cast<HDC>(wp);
            SetBkMode(hdc, TRANSPARENT);
            SetTextColor(hdc, RGB(30, 30, 40));
            return reinterpret_cast<LRESULT>(GetStockObject(WHITE_BRUSH));
        }
        default:
            return DefWindowProcW(hwnd, msg, wp, lp);
    }
}

}  // namespace

bool showInputBoxEx(HWND parent, const std::wstring& title, const std::wstring& label,
                    const std::wstring& initial, int maxLen, std::wstring& out) {
    out.clear();
    WNDCLASSW wc{};
    wc.lpfnWndProc = boxProc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    wc.lpszClassName = kClass;
    RegisterClassW(&wc);

    BoxCtx ctx;
    ctx.maxLen = std::clamp(maxLen, 8, 500);

    // 居中参照：parent 窗口或整块桌面
    POINT center{};
    int dpi = 96;
    if (parent != nullptr) {
        RECT r{};
        GetWindowRect(parent, &r);
        center = {(r.left + r.right) / 2, (r.top + r.bottom) / 2};
        dpi = GetDpiForWindow(parent);
    } else {
        RECT r{};
        GetWindowRect(GetDesktopWindow(), &r);
        center = {(r.left + r.right) / 2, (r.top + r.bottom) / 2};
        dpi = GetDpiForSystem();
    }
    // 按参照窗口所在显示器的 DPI 等比放大（125% / 150% / 175% 都能正确缩放）
    const float sc = static_cast<float>(std::max(96, dpi)) / 96.0f;
    const auto px = [sc](float v) { return static_cast<int>(v * sc + 0.5f); };

    // 说明文字按 '\n' 分行（每行保持够短，避免自动换行后压到输入框）
    int labelLines = 1;
    for (wchar_t c : label) {
        if (c == L'\n') ++labelLines;
    }
    const int pad = px(16.0f);
    const int clientW = px(440.0f);
    const int labelW = clientW - pad * 2;
    const int lineH = px(20.0f);
    const int labelH = labelLines * lineH;
    const int editY = pad + labelH + px(6.0f);
    const int editH = px(28.0f);
    const int btnH = px(28.0f);
    const int btnW = px(78.0f);
    const int btnGap = px(8.0f);
    const int btnY = editY + editH + px(16.0f);
    const int clientH = btnY + btnH + pad;

    const DWORD style = WS_CAPTION | WS_SYSMENU | WS_POPUP;
    // 置顶：桌宠和效率面板都是 WS_EX_TOPMOST，不置顶的话输入框会被面板压在下面
    const DWORD exStyle = WS_EX_DLGMODALFRAME | WS_EX_TOPMOST;
    RECT wr{0, 0, clientW, clientH};
    AdjustWindowRectEx(&wr, style, FALSE, exStyle);
    const int winW = wr.right - wr.left;
    const int winH = wr.bottom - wr.top;

    const HINSTANCE hInst = GetModuleHandleW(nullptr);
    HWND hwnd = CreateWindowExW(
        exStyle, kClass, title.c_str(), style,
        center.x - winW / 2, center.y - winH / 2, winW, winH, parent, nullptr, hInst,
        &ctx);
    if (hwnd == nullptr) {
        UnregisterClassW(kClass, hInst);
        return false;
    }

    // 内容：说明文字 + 输入框 + 确定/取消
    CreateWindowExW(0, L"STATIC", label.c_str(), WS_CHILD | WS_VISIBLE | SS_LEFT,
                    pad, pad, labelW, labelH, hwnd, nullptr, hInst, nullptr);
    CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", initial.c_str(),
                    WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL,
                    pad, editY, labelW, editH, hwnd,
                    reinterpret_cast<HMENU>(static_cast<INT_PTR>(kIdEdit)),
                    hInst, nullptr);
    CreateWindowExW(0, L"BUTTON", L"确定",
                    WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON,
                    clientW - pad - btnW * 2 - btnGap, btnY, btnW, btnH, hwnd,
                    reinterpret_cast<HMENU>(static_cast<INT_PTR>(kIdOk)),
                    hInst, nullptr);
    CreateWindowExW(0, L"BUTTON", L"取消", WS_CHILD | WS_VISIBLE | WS_TABSTOP,
                    clientW - pad - btnW, btnY, btnW, btnH, hwnd,
                    reinterpret_cast<HMENU>(static_cast<INT_PTR>(kIdCancel)),
                    hInst, nullptr);
    SendMessageW(GetDlgItem(hwnd, kIdEdit), EM_SETLIMITTEXT, ctx.maxLen, 0);
    SendMessageW(GetDlgItem(hwnd, kIdEdit), EM_SETSEL, 0, -1);

    if (parent != nullptr) EnableWindow(parent, FALSE);
    ShowWindow(hwnd, SW_SHOWNORMAL);
    SetForegroundWindow(hwnd);
    SetFocus(GetDlgItem(hwnd, kIdEdit));

    // 手搭模式消息循环：窗口销毁（确定/取消/关闭）或按回车/Esc 结束
    MSG msg;
    while (IsWindow(hwnd) && GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (msg.message == WM_KEYDOWN &&
            (msg.hwnd == GetDlgItem(hwnd, kIdEdit) ||
             msg.hwnd == GetDlgItem(hwnd, kIdOk) ||
             msg.hwnd == GetDlgItem(hwnd, kIdCancel)) &&
            (msg.wParam == VK_RETURN || msg.wParam == VK_ESCAPE)) {
            if (msg.wParam == VK_RETURN) {
                readEditText(hwnd, &ctx);
            } else {
                ctx.value.clear();
            }
            DestroyWindow(hwnd);
            continue;
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    if (parent != nullptr) EnableWindow(parent, TRUE);
    if (parent != nullptr && IsWindow(parent)) SetFocus(parent);
    UnregisterClassW(kClass, hInst);
    out = ctx.confirmed ? ctx.value : std::wstring();
    return ctx.confirmed;
}

std::wstring showInputBox(HWND parent, const std::wstring& title,
                          const std::wstring& label, const std::wstring& initial) {
    std::wstring out;
    showInputBoxEx(parent, title, label, initial, 24, out);
    return out;
}

}  // namespace pet
