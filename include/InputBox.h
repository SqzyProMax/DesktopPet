#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <string>

namespace pet {

// 轻量输入对话框（无资源文件）：用于「告诉我怎么称呼你 / 你的生日」等单行输入。
// 返回用户输入的文本；取消或关闭返回空串。
std::wstring showInputBox(HWND parent, const std::wstring& title,
                          const std::wstring& label, const std::wstring& initial);

// 通用单行输入框（v3.6）：可指定最大长度，label 可用 '\n' 分成多行说明；
// 返回 true 表示点了确定/回车（结果写入 out，可能为空串），false 表示取消/关闭。
bool showInputBoxEx(HWND parent, const std::wstring& title, const std::wstring& label,
                    const std::wstring& initial, int maxLen, std::wstring& out);

}  // namespace pet
