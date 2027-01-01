#include "InputBox.h"

namespace pet {
namespace {

constexpr wchar_t kClass[] = L"DesktopPetInputBox";

struct BoxCtx {
    std::wstring value;
    bool confirmed = false;
};

constexpr int kIdEdit = 101;
constexpr int kIdOk = 1;
constexpr int kIdCancel = 2;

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
                wchar_t buf[64]{};
                GetDlgItemTextW(hwnd, kIdEdit, buf, 64);
                ctx->value = buf;
                ctx->confirmed = true;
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
        default:
            return DefWindowProcW(hwnd, msg, wp, lp);
    }
}

}  // namespace

std::wstring showInputBox(HWND parent, const std::wstring& title,
                          const std::wstring& label, const std::wstring& initial) {
    WNDCLASSW wc{};
    wc.lpfnWndProc = boxProc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    wc.lpszClassName = kClass;
    RegisterClassW(&wc);

    BoxCtx ctx;

    // 居中参照：parent 窗口或整块桌面
    POINT center{};
    if (parent != nullptr) {
        RECT r{};
        GetWindowRect(parent, &r);
        center = {(r.left + r.right) / 2, (r.top + r.bottom) / 2};
    } else {
        RECT r{};
        GetWindowRect(GetDesktopWindow(), &r);
        center = {(r.left + r.right) / 2, (r.top + r.bottom) / 2};
    }

    const HINSTANCE hInst = GetModuleHandleW(nullptr);
    HWND hwnd = CreateWindowExW(
        WS_EX_DLGMODALFRAME, kClass, title.c_str(),
        WS_CAPTION | WS_SYSMENU | WS_POPUP, 0, 0, 366, 148, parent, nullptr,
        hInst, &ctx);
    if (hwnd == nullptr) {
        UnregisterClassW(kClass, hInst);
        return L"";
    }

    const int dpi = GetDpiForWindow(hwnd);
    const int s = dpi > 0 ? dpi / 96 : 1;
    // 内容：说明文字 + 输入框 + 确定/取消
    CreateWindowExW(0, L"STATIC", label.c_str(), WS_CHILD | WS_VISIBLE,
                    16 * s, 14 * s, 320 * s, 20 * s, hwnd, nullptr, hInst, nullptr);
    CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", initial.c_str(),
                    WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL,
                    16 * s, 40 * s, 320 * s, 24 * s, hwnd,
                    reinterpret_cast<HMENU>(static_cast<INT_PTR>(kIdEdit)),
                    hInst, nullptr);
    CreateWindowExW(0, L"BUTTON", L"确定",
                    WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON,
                    188 * s, 76 * s, 70 * s, 26 * s, hwnd,
                    reinterpret_cast<HMENU>(static_cast<INT_PTR>(kIdOk)),
                    hInst, nullptr);
    CreateWindowExW(0, L"BUTTON", L"取消", WS_CHILD | WS_VISIBLE | WS_TABSTOP,
                    266 * s, 76 * s, 70 * s, 26 * s, hwnd,
                    reinterpret_cast<HMENU>(static_cast<INT_PTR>(kIdCancel)),
                    hInst, nullptr);
    SendMessageW(GetDlgItem(hwnd, kIdEdit), EM_SETLIMITTEXT, 24, 0);
    SendMessageW(GetDlgItem(hwnd, kIdEdit), EM_SETSEL, 0, -1);

    // 居中显示
    RECT wr{};
    GetWindowRect(hwnd, &wr);
    SetWindowPos(hwnd, nullptr, center.x - (wr.right - wr.left) / 2,
                 center.y - (wr.bottom - wr.top) / 2, 0, 0,
                 SWP_NOZORDER | SWP_NOSIZE | SWP_NOACTIVATE);

    if (parent != nullptr) EnableWindow(parent, FALSE);
    ShowWindow(hwnd, SW_SHOWNORMAL);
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
                wchar_t buf[64]{};
                GetDlgItemTextW(hwnd, kIdEdit, buf, 64);
                ctx.value = buf;
                ctx.confirmed = true;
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
    return ctx.confirmed ? ctx.value : std::wstring();
}

}  // namespace pet
