#pragma once

// 高 DPI 支持：开启进程 DPI 感知，并提供「设计像素 -> 物理像素」的换算。
// 所有渲染（桌宠画布、气泡、面板）都以设计像素绘制，再按 uiScale() 放大到物理像素，
// 这样在 125% / 150% / 200% 缩放的屏幕上文字是原生渲染而不是被系统拉伸，不会发糊。
namespace pet {

// 必须在创建任何窗口、DC、GDI+ 对象之前调用（WinMain 第一行）。
void enableDpiAwareness();

// 在 DPI 感知开启之后调用：按主屏 DPI 计算缩放因子（96dpi -> 1.0，144dpi -> 1.5）。
void detectUiScale();

float uiScale();
int uiPx(float designPx);

}  // namespace pet
