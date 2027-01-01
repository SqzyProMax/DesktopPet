#pragma once

// ---------------------------------------------------------------------------
// 同步 HTTP GET（WinHTTP，带超时）：剪贴板翻译与 v3.5 天气感知共用。
// 会阻塞当前线程，只允许在后台线程里调用。
// ---------------------------------------------------------------------------

#include <windows.h>
#include <winhttp.h>

#include "FileUtil.h"

#include <string>

namespace pet {

// URL 查询串百分号编码（UTF-8 字节，空格编码为 %20）
inline std::string urlEncodeUtf8(const std::wstring& s) {
    const std::string utf8 = toUtf8(s);
    static const char kHex[] = "0123456789ABCDEF";
    std::string out;
    out.reserve(utf8.size() * 3);
    for (const unsigned char c : utf8) {
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
            c == '-' || c == '_' || c == '.' || c == '~') {
            out += static_cast<char>(c);
        } else {
            out += '%';
            out += kHex[c >> 4];
            out += kHex[c & 0x0F];
        }
    }
    return out;
}

inline std::wstring urlEncodeW(const std::wstring& s) {
    return fromUtf8(urlEncodeUtf8(s));
}

inline std::string httpGetSync(const std::wstring& url, bool& ok) {
    ok = false;
    std::string resp;
    bool https = true;
    const wchar_t* rest = nullptr;
    if (url.rfind(L"https://", 0) == 0) {
        rest = url.c_str() + 8;
    } else if (url.rfind(L"http://", 0) == 0) {
        https = false;
        rest = url.c_str() + 7;
    } else {
        return resp;
    }

    std::wstring host;
    std::wstring path = L"/";
    {
        const wchar_t* slash = wcschr(rest, L'/');
        if (slash == nullptr) {
            host = rest;
        } else {
            host.assign(rest, static_cast<size_t>(slash - rest));
            path = slash;
        }
        const wchar_t* colon = wcschr(host.c_str(), L':');
        if (colon != nullptr) host.resize(static_cast<size_t>(colon - host.c_str()));
    }

    HINTERNET session = WinHttpOpen(L"DesktopPet/3.5", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                                    WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (session == nullptr) return resp;
    HINTERNET connect = WinHttpConnect(session, host.c_str(),
                                       https ? INTERNET_DEFAULT_HTTPS_PORT
                                             : INTERNET_DEFAULT_HTTP_PORT, 0);
    HINTERNET request = nullptr;
    if (connect != nullptr) {
        request = WinHttpOpenRequest(connect, L"GET", path.c_str(), nullptr,
                                     WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                                     https ? WINHTTP_FLAG_SECURE : 0);
    }
    if (request != nullptr) {
        WinHttpSetTimeouts(request, 8000, 8000, 8000, 15000);
        if (WinHttpSendRequest(request, WINHTTP_NO_ADDITIONAL_HEADERS, 0, nullptr, 0, 0, 0) &&
            WinHttpReceiveResponse(request, nullptr)) {
            DWORD status = 0, size = sizeof(status);
            if (WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE |
                                                WINHTTP_QUERY_FLAG_NUMBER,
                                    WINHTTP_HEADER_NAME_BY_INDEX, &status, &size,
                                    WINHTTP_NO_HEADER_INDEX) &&
                status == 200) {
                char buf[4096];
                DWORD got = 0;
                while (WinHttpReadData(request, buf, sizeof(buf), &got) && got > 0) {
                    resp.append(buf, got);
                }
                ok = !resp.empty();
            }
        }
    }
    if (request != nullptr) WinHttpCloseHandle(request);
    if (connect != nullptr) WinHttpCloseHandle(connect);
    WinHttpCloseHandle(session);
    return resp;
}

}  // namespace pet
