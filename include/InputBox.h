#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <string>

namespace pet {

// 轻量输入对话框（居中、无资源文件）：用于「告诉我怎么称呼你 / 你的生日」。
// 返回用户输入的文本；取消或关闭返回空串。
std::wstring showInputBox(HWND parent, const std::wstring& title,
                          const std::wstring& label, const std::wstring& initial);

}  // namespace pet
