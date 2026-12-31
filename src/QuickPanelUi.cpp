#include "QuickPanelUi.h"

#include "UiScale.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cwchar>
#include <initializer_list>
#include <vector>

namespace pet {
namespace {

// ---------------------------------------------------------------------------
// 尺寸常量（设计坐标；实际像素由 uiScale 放大）
// ---------------------------------------------------------------------------
constexpr float kPad = 14.0f;       // 四周阴影留白
constexpr float kCardW = 560.0f;    // 卡片宽度
constexpr float kSideW = 132.0f;    // 左侧导航栏宽度
constexpr float kCardR = 14.0f;     // 卡片圆角
constexpr float kContentX = kSideW + 20.0f;               // 内容区左边界（相对卡片）
constexpr float kContentW = kCardW - kContentX - 20.0f;   // 内容区宽度 388
constexpr float kMinCardH = 470.0f;  // 侧栏 7 个导航项 + 底部时钟区的最小高度

// ---------------------------------------------------------------------------
// 配色：深靛蓝侧栏 + 明亮的多彩语义色，克制但不再一片灰
// ---------------------------------------------------------------------------
Gdiplus::Color rgba(BYTE a, int r, int g, int b) {
    return Gdiplus::Color(a, static_cast<BYTE>(r), static_cast<BYTE>(g),
                          static_cast<BYTE>(b));
}
const Gdiplus::Color kWhite(255, 255, 255, 255);
const Gdiplus::Color kSideText(255, 224, 231, 255);  // #E0E7FF 侧栏文字
const Gdiplus::Color kInk(255, 15, 23, 42);          // #0F172A 主文字
const Gdiplus::Color kInk2(255, 51, 65, 85);         // #334155 次文字
const Gdiplus::Color kInkSub(255, 100, 116, 139);    // #64748B 辅助
const Gdiplus::Color kInkFaint(255, 148, 163, 184);  // #94A3B8
const Gdiplus::Color kLine(255, 226, 232, 240);      // #E2E8F0 边框
const Gdiplus::Color kSurface(255, 248, 250, 252);   // #F8FAFC
const Gdiplus::Color kHover(255, 238, 242, 255);     // #EEF2FF 浅靛蓝
const Gdiplus::Color kIndigo(255, 79, 70, 229);      // #4F46E5 主色
const Gdiplus::Color kIndigoDark(255, 67, 56, 202);  // #4338CA
const Gdiplus::Color kIndigoSoft(255, 238, 242, 255);
const Gdiplus::Color kIndigoLine(255, 199, 210, 254);  // #C7D2FE
const Gdiplus::Color kViolet(255, 124, 58, 237);     // #7C3AED
const Gdiplus::Color kSky(255, 14, 165, 233);        // #0EA5E9
const Gdiplus::Color kEmerald(255, 16, 185, 129);    // #10B981
const Gdiplus::Color kDanger(255, 239, 68, 68);      // #EF4444
const Gdiplus::Color kSuccessText(255, 5, 150, 105); // #059669

// 侧栏
const Gdiplus::Color kSideTop(255, 30, 27, 75);      // #1E1B4B
const Gdiplus::Color kSideBottom(255, 55, 48, 163);  // #3730A3
const Gdiplus::Color kSideMuted(255, 165, 180, 252); // #A5B4FC
const Gdiplus::Color kSideLine(30, 255, 255, 255);  // 白色 12% 分隔线

void verticalGradient(Gdiplus::Graphics& g, float x, float y, float w, float h,
                      const Gdiplus::Color& top, const Gdiplus::Color& bottom) {
    Gdiplus::LinearGradientBrush grad(Gdiplus::PointF(x, y), Gdiplus::PointF(x, y + h),
                                      top, bottom);
    g.FillRectangle(&grad, x, y, w, h);
}

// ---------------------------------------------------------------------------
// 字体：Microsoft YaHei UI（中文在原生像素下最清晰），设备像素对齐
// ---------------------------------------------------------------------------
const wchar_t* uiFamily() {
    static const wchar_t* fam = [] {
        static const wchar_t* cands[] = {L"Microsoft YaHei UI", L"Microsoft YaHei",
                                         L"Segoe UI", L"SimSun"};
        for (const wchar_t* c : cands) {
            Gdiplus::FontFamily f(c);
            if (f.GetLastStatus() == Gdiplus::Ok) return c;
        }
        return L"Microsoft YaHei";
    }();
    return fam;
}

Gdiplus::Font makeFont(float size, bool bold) {
    return Gdiplus::Font(uiFamily(), size,
                         bold ? Gdiplus::FontStyleBold : Gdiplus::FontStyleRegular,
                         Gdiplus::UnitPixel);
}

// 把设计坐标吸附到物理像素网格上，避免高 DPI 下文字落在半个像素上发虚
float snap(float v) {
    return static_cast<float>(std::lround(v * uiScale())) / uiScale();
}

void text(Gdiplus::Graphics& g, const std::wstring& s, float x, float y, float size,
          const Gdiplus::Color& color, bool bold = false, int align = 0,
          bool vcenter = true) {
    if (s.empty()) return;
    Gdiplus::Font font = makeFont(size, bold);
    Gdiplus::StringFormat fmt;
    fmt.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap |
                       Gdiplus::StringFormatFlagsNoClip |
                       Gdiplus::StringFormatFlagsMeasureTrailingSpaces);
    fmt.SetAlignment(align == 1   ? Gdiplus::StringAlignmentCenter
                     : align == 2 ? Gdiplus::StringAlignmentFar
                                  : Gdiplus::StringAlignmentNear);
    fmt.SetLineAlignment(vcenter ? Gdiplus::StringAlignmentCenter
                                 : Gdiplus::StringAlignmentNear);
    Gdiplus::SolidBrush brush(color);
    g.DrawString(s.c_str(), static_cast<INT>(s.size()), &font,
                 Gdiplus::PointF(snap(x), snap(y)), &fmt, &brush);
}

Gdiplus::SizeF measure(Gdiplus::Graphics& g, const std::wstring& s, float size,
                       bool bold = false) {
    Gdiplus::Font font = makeFont(size, bold);
    Gdiplus::StringFormat fmt;
    fmt.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap |
                       Gdiplus::StringFormatFlagsNoClip |
                       Gdiplus::StringFormatFlagsMeasureTrailingSpaces);
    Gdiplus::RectF bound;
    g.MeasureString(s.c_str(), static_cast<INT>(s.size()), &font,
                    Gdiplus::PointF(0.0f, 0.0f), &fmt, &bound);
    return Gdiplus::SizeF(bound.Width, bound.Height);
}

std::wstring ellipsize(Gdiplus::Graphics& g, const std::wstring& s, float size,
                       bool bold, float maxW) {
    if (measure(g, s, size, bold).Width <= maxW) return s;
    std::wstring out = s;
    while (out.size() > 1) {
        out.pop_back();
        if (measure(g, out + L"…", size, bold).Width <= maxW) break;
    }
    return out + L"…";
}

// ---------------------------------------------------------------------------
// 基础图形
// ---------------------------------------------------------------------------
void addRoundRect(Gdiplus::GraphicsPath& path, float x, float y, float w, float h,
                  float r) {
    const float rr = std::min({r, w * 0.5f, h * 0.5f});
    const float d = rr * 2.0f;
    path.AddArc(x, y, d, d, 180.0f, 90.0f);
    path.AddArc(x + w - d, y, d, d, 270.0f, 90.0f);
    path.AddArc(x + w - d, y + h - d, d, d, 0.0f, 90.0f);
    path.AddArc(x, y + h - d, d, d, 90.0f, 90.0f);
    path.CloseFigure();
}

void fillRound(Gdiplus::Graphics& g, float x, float y, float w, float h, float r,
               const Gdiplus::Color& c) {
    Gdiplus::GraphicsPath p;
    addRoundRect(p, x, y, w, h, r);
    Gdiplus::SolidBrush b(c);
    g.FillPath(&b, &p);
}

void strokeRound(Gdiplus::Graphics& g, float x, float y, float w, float h, float r,
                 const Gdiplus::Color& c, float width = 1.0f) {
    Gdiplus::GraphicsPath p;
    addRoundRect(p, x, y, w, h, r);
    Gdiplus::Pen pen(c, width);
    pen.SetLineJoin(Gdiplus::LineJoinRound);
    g.DrawPath(&pen, &p);
}

// 圆角渐变填充
void fillRoundGradient(Gdiplus::Graphics& g, float x, float y, float w, float h, float r,
                       const Gdiplus::Color& from, const Gdiplus::Color& to,
                       bool horizontal = true) {
    Gdiplus::GraphicsPath p;
    addRoundRect(p, x, y, w, h, r);
    Gdiplus::LinearGradientBrush grad(
        Gdiplus::PointF(x, y), horizontal ? Gdiplus::PointF(x + w, y) : Gdiplus::PointF(x, y + h),
        from, to);
    g.FillPath(&grad, &p);
}

// ---------------------------------------------------------------------------
// 线性图标（24×24 网格，圆头线条）
// ---------------------------------------------------------------------------
void drawIcon(Gdiplus::Graphics& g, int icon, float cx, float cy, float size,
              const Gdiplus::Color& color, float stroke = 1.7f) {
    const float k = size / 24.0f;
    const float ox = cx - size * 0.5f;
    const float oy = cy - size * 0.5f;
    auto X = [&](float v) { return ox + v * k; };
    auto Y = [&](float v) { return oy + v * k; };
    Gdiplus::Pen pen(color, std::max(1.25f, stroke * k));
    pen.SetStartCap(Gdiplus::LineCapRound);
    pen.SetEndCap(Gdiplus::LineCapRound);
    pen.SetLineJoin(Gdiplus::LineJoinRound);
    Gdiplus::SolidBrush brush(color);

    auto line = [&](float x1, float y1, float x2, float y2) {
        g.DrawLine(&pen, X(x1), Y(y1), X(x2), Y(y2));
    };
    auto P = [&](float x, float y) { return Gdiplus::PointF(X(x), Y(y)); };
    auto poly = [&](std::initializer_list<Gdiplus::PointF> pts) {
        std::vector<Gdiplus::PointF> v(pts.begin(), pts.end());
        g.DrawLines(&pen, v.data(), static_cast<INT>(v.size()));
    };
    auto rrect = [&](float x, float y, float w, float h, float r, bool fill) {
        Gdiplus::GraphicsPath path;
        addRoundRect(path, X(x), Y(y), w * k, h * k, r * k);
        if (fill) g.FillPath(&brush, &path);
        else g.DrawPath(&pen, &path);
    };
    auto circle = [&](float x, float y, float w, float h) {
        g.DrawEllipse(&pen, X(x), Y(y), w * k, h * k);
    };
    auto dot = [&](float x, float y, float r) {
        g.FillEllipse(&brush, X(x - r), Y(y - r), r * 2.0f * k, r * 2.0f * k);
    };

    switch (icon) {
        case kIconDashboard:
            rrect(4.0f, 12.0f, 4.2f, 8.0f, 1.2f, true);
            rrect(9.9f, 7.4f, 4.2f, 12.6f, 1.2f, true);
            rrect(15.8f, 4.2f, 4.2f, 15.8f, 1.2f, true);
            break;
        case kIconTasks:
            rrect(4.0f, 4.0f, 16.0f, 16.0f, 4.0f, false);
            poly({P(8.0f, 12.2f), P(11.0f, 15.2f), P(16.2f, 9.4f)});
            break;
        case kIconTimer:
            circle(4.5f, 5.2f, 15.0f, 15.0f);
            line(9.5f, 3.0f, 14.5f, 3.0f);
            poly({P(12.0f, 9.2f), P(12.0f, 13.0f), P(15.0f, 14.8f)});
            break;
        case kIconBook:
            rrect(3.8f, 5.6f, 7.6f, 13.0f, 1.4f, false);
            rrect(12.6f, 5.6f, 7.6f, 13.0f, 1.4f, false);
            line(11.4f, 8.4f, 12.6f, 8.4f);
            line(11.4f, 11.0f, 12.6f, 11.0f);
            break;
        case kIconApps:
            rrect(4.0f, 4.0f, 7.0f, 7.0f, 2.0f, false);
            rrect(13.0f, 4.0f, 7.0f, 7.0f, 2.0f, false);
            rrect(4.0f, 13.0f, 7.0f, 7.0f, 2.0f, false);
            rrect(13.0f, 13.0f, 7.0f, 7.0f, 2.0f, false);
            break;
        case kIconChat:
            rrect(4.0f, 5.0f, 16.0f, 11.0f, 5.0f, false);
            poly({P(8.2f, 16.0f), P(7.0f, 19.6f), P(11.6f, 16.0f)});
            dot(8.2f, 10.5f, 0.95f);
            dot(12.0f, 10.5f, 0.95f);
            dot(15.8f, 10.5f, 0.95f);
            break;
        case kIconGlobe:
            circle(4.0f, 4.0f, 16.0f, 16.0f);
            circle(8.6f, 4.0f, 6.8f, 16.0f);
            line(4.0f, 12.0f, 20.0f, 12.0f);
            break;
        case kIconNote:
            rrect(5.0f, 3.6f, 14.0f, 16.8f, 2.6f, false);
            line(8.8f, 8.6f, 15.2f, 8.6f);
            line(8.8f, 12.0f, 15.2f, 12.0f);
            line(8.8f, 15.4f, 12.8f, 15.4f);
            break;
        case kIconCalc:
            rrect(5.0f, 3.6f, 14.0f, 16.8f, 2.6f, false);
            rrect(8.0f, 7.0f, 8.0f, 2.9f, 0.9f, true);
            dot(9.4f, 13.5f, 1.05f);
            dot(14.6f, 13.5f, 1.05f);
            dot(9.4f, 16.7f, 1.05f);
            dot(14.6f, 16.7f, 1.05f);
            break;
        case kIconFolder: {
            Gdiplus::GraphicsPath p;
            std::vector<Gdiplus::PointF> v = {P(3.5f, 7.2f), P(9.3f, 7.2f),
                                              P(11.3f, 9.4f), P(20.5f, 9.4f),
                                              P(20.5f, 18.4f), P(3.5f, 18.4f)};
            p.AddLines(v.data(), static_cast<INT>(v.size()));
            p.CloseFigure();
            g.DrawPath(&pen, &p);
            break;
        }
        case kIconTerminal:
            rrect(3.5f, 4.6f, 17.0f, 14.8f, 2.6f, false);
            poly({P(7.4f, 9.6f), P(10.4f, 12.0f), P(7.4f, 14.4f)});
            line(12.6f, 15.4f, 16.4f, 15.4f);
            break;
        case kIconSliders:
            line(4.0f, 7.0f, 7.3f, 7.0f);
            line(11.7f, 7.0f, 20.0f, 7.0f);
            g.DrawEllipse(&pen, X(7.3f), Y(4.8f), 4.4f * k, 4.4f * k);
            line(4.0f, 12.0f, 12.8f, 12.0f);
            line(17.2f, 12.0f, 20.0f, 12.0f);
            g.DrawEllipse(&pen, X(12.8f), Y(9.8f), 4.4f * k, 4.4f * k);
            line(4.0f, 17.0f, 5.8f, 17.0f);
            line(10.2f, 17.0f, 20.0f, 17.0f);
            g.DrawEllipse(&pen, X(5.8f), Y(14.8f), 4.4f * k, 4.4f * k);
            break;
        case kIconPulse:
            poly({P(3.5f, 13.0f), P(8.0f, 13.0f), P(10.5f, 7.4f),
                  P(13.5f, 17.0f), P(16.0f, 11.0f), P(18.2f, 13.0f),
                  P(20.5f, 13.0f)});
            break;
        case kIconPalette:
            circle(3.5f, 4.6f, 17.0f, 14.8f);
            dot(8.4f, 9.4f, 1.0f);
            dot(12.8f, 7.6f, 1.0f);
            dot(16.2f, 10.8f, 1.0f);
            circle(13.0f, 14.4f, 3.6f, 3.6f);
            break;
        case kIconBin:
            line(4.6f, 7.0f, 19.4f, 7.0f);
            poly({P(9.5f, 7.0f), P(9.5f, 4.8f), P(14.5f, 4.8f), P(14.5f, 7.0f)});
            poly({P(6.5f, 7.0f), P(7.5f, 19.6f), P(16.5f, 19.6f), P(17.5f, 7.0f)});
            line(10.0f, 10.6f, 10.0f, 16.4f);
            line(14.0f, 10.6f, 14.0f, 16.4f);
            break;
        case kIconDroplet: {
            Gdiplus::GraphicsPath p;
            p.AddArc(X(6.5f), Y(10.0f), 11.0f * k, 11.0f * k, 0.0f, 180.0f);
            p.AddLine(X(6.5f), Y(15.5f), X(12.0f), Y(3.8f));
            p.AddLine(X(12.0f), Y(3.8f), X(17.5f), Y(15.5f));
            p.CloseFigure();
            g.DrawPath(&pen, &p);
            break;
        }
        case kIconArrowRight:
            line(5.0f, 12.0f, 19.0f, 12.0f);
            poly({P(13.5f, 6.6f), P(19.0f, 12.0f), P(13.5f, 17.4f)});
            break;
        case kIconCopy:
            rrect(4.5f, 4.5f, 11.0f, 11.0f, 2.2f, false);
            rrect(8.5f, 8.5f, 11.0f, 11.0f, 2.2f, false);
            break;
        case kIconExternal:
            rrect(4.5f, 4.5f, 15.0f, 15.0f, 3.0f, false);
            line(11.0f, 13.0f, 19.0f, 5.0f);
            poly({P(14.4f, 5.0f), P(19.0f, 5.0f), P(19.0f, 9.6f)});
            break;
        case kIconRefresh:
            g.DrawArc(&pen, X(5.0f), Y(5.0f), 14.0f * k, 14.0f * k, 35.0f, 285.0f);
            poly({P(15.4f, 4.4f), P(18.6f, 7.6f), P(14.6f, 8.2f)});
            break;
        case kIconCheck:
            poly({P(5.5f, 12.5f), P(10.0f, 17.0f), P(18.5f, 6.8f)});
            break;
        case kIconClock:
            circle(4.5f, 4.5f, 15.0f, 15.0f);
            poly({P(12.0f, 8.0f), P(12.0f, 12.2f), P(15.4f, 14.0f)});
            break;
        case kIconSearch:
            circle(4.5f, 4.5f, 11.0f, 11.0f);
            line(14.0f, 14.0f, 19.0f, 19.0f);
            break;
        case kIconPlus:
            line(12.0f, 5.0f, 12.0f, 19.0f);
            line(5.0f, 12.0f, 19.0f, 12.0f);
            break;
        case kIconCamera:
            rrect(3.5f, 7.2f, 17.0f, 12.2f, 2.5f, false);
            poly({P(8.6f, 7.2f), P(9.8f, 4.6f), P(14.2f, 4.6f), P(15.4f, 7.2f)});
            circle(8.2f, 9.6f, 7.6f, 7.6f);
            break;
        case kIconBattery:
            rrect(3.0f, 8.2f, 15.4f, 7.6f, 2.0f, false);
            rrect(18.8f, 10.4f, 2.4f, 3.2f, 1.0f, true);
            rrect(5.0f, 10.2f, 6.4f, 3.6f, 1.0f, true);
            break;
        default:
            break;
    }
}

// ---------------------------------------------------------------------------
// 控件
// ---------------------------------------------------------------------------
void drawToggle(Gdiplus::Graphics& g, float rightX, float cy, bool on) {
    const float w = 38.0f, h = 22.0f;
    const float x = rightX - w, y = cy - h * 0.5f;
    if (on) {
        fillRoundGradient(g, x, y, w, h, h * 0.5f, kIndigo, kViolet);
    } else {
        fillRound(g, x, y, w, h, h * 0.5f, rgba(255, 203, 213, 225));
    }
    const float kx = on ? x + w - 11.0f : x + 11.0f;
    Gdiplus::SolidBrush knob(kWhite);
    g.FillEllipse(&knob, kx - 8.0f, cy - 8.0f, 16.0f, 16.0f);
}

void drawCheckbox(Gdiplus::Graphics& g, float x, float y, float s, bool done) {
    if (done) {
        fillRoundGradient(g, x, y, s, s, 5.5f, kIndigo, kViolet);
        Gdiplus::Pen pen(kWhite, 2.0f);
        pen.SetStartCap(Gdiplus::LineCapRound);
        pen.SetEndCap(Gdiplus::LineCapRound);
        pen.SetLineJoin(Gdiplus::LineJoinRound);
        const float cx = x + s * 0.5f, cy = y + s * 0.5f;
        Gdiplus::PointF pts[3] = {{cx - 4.4f, cy + 0.2f},
                                  {cx - 1.3f, cy + 3.3f},
                                  {cx + 4.4f, cy - 3.2f}};
        g.DrawLines(&pen, pts, 3);
    } else {
        fillRound(g, x, y, s, s, 5.5f, kWhite);
        strokeRound(g, x, y, s, s, 5.5f, rgba(255, 203, 213, 225), 1.6f);
    }
}

void drawPill(Gdiplus::Graphics& g, float rightX, float cy, const std::wstring& s,
              const Gdiplus::Color& bg, const Gdiplus::Color& fg, float fontSize = 11.5f,
              float height = 20.0f) {
    const Gdiplus::SizeF sz = measure(g, s, fontSize, true);
    const float w = sz.Width + 14.0f;
    fillRound(g, rightX - w, cy - height * 0.5f, w, height, height * 0.5f, bg);
    text(g, s, rightX - w * 0.5f, cy, fontSize, fg, true, 1, true);
}

void drawSoftShadow(Gdiplus::Graphics& g, float x, float y, float w, float h,
                    float r) {
    for (int i = 8; i >= 1; --i) {
        const float inflate = static_cast<float>(i) * 1.6f;
        const BYTE a = static_cast<BYTE>(3 + i);
        fillRound(g, x - inflate, y - inflate + 4.0f, w + inflate * 2.0f,
                  h + inflate * 2.0f, r + inflate, rgba(a, 16, 24, 40));
    }
}

std::wstring formatSeconds(int sec) {
    if (sec < 0) sec = 0;
    wchar_t buf[32]{};
    std::swprintf(buf, 32, L"%02d:%02d", sec / 60, sec % 60);
    return buf;
}

// 动作标签的名字与配色（彩色 chip）
const wchar_t* actionTag(int action) {
    switch (action) {
        case kTaskActionWater: return L"喝水";
        case kTaskActionFocus: return L"专注";
        case kTaskActionWord: return L"单词";
        case kTaskActionWeChat: return L"微信";
        case kTaskActionBrowse: return L"浏览";
        case kTaskActionBreak: return L"休息";
        case kTaskActionSleep: return L"作息";
        case kTaskActionNotepad: return L"记录";
        default: return nullptr;
    }
}

struct ChipColors {
    Gdiplus::Color bg;
    Gdiplus::Color fg;
};

ChipColors actionChip(int action) {
    switch (action) {
        case kTaskActionWater: return {rgba(255, 224, 242, 254), rgba(255, 2, 132, 199)};
        case kTaskActionFocus: return {rgba(255, 237, 233, 254), rgba(255, 109, 40, 217)};
        case kTaskActionWord: return {rgba(255, 209, 250, 229), rgba(255, 4, 120, 87)};
        case kTaskActionWeChat: return {rgba(255, 220, 252, 231), rgba(255, 21, 128, 61)};
        case kTaskActionBrowse: return {rgba(255, 224, 242, 254), rgba(255, 3, 105, 161)};
        case kTaskActionBreak: return {rgba(255, 254, 243, 199), rgba(255, 180, 83, 9)};
        case kTaskActionSleep: return {rgba(255, 224, 231, 255), rgba(255, 67, 56, 202)};
        case kTaskActionNotepad: return {rgba(255, 241, 245, 249), rgba(255, 71, 85, 105)};
        default: return {rgba(255, 241, 245, 249), rgba(255, 100, 116, 139)};
    }
}

void pushHit(std::vector<PanelHit>& hits, int id, float x, float y, float w,
             float h) {
    PanelHit hh;
    hh.id = id;
    hh.x = x;
    hh.y = y;
    hh.w = w;
    hh.h = h;
    hits.push_back(hh);
}

// 按钮样式：Primary（靛蓝→紫渐变）、Outline、Subtle
enum class BtnStyle { Primary, Outline, Subtle };

void drawButton(Gdiplus::Graphics& g, float x, float y, float w, float h,
                const std::wstring& label, BtnStyle style, bool hovered, bool pressed,
                float fontSize = 13.0f, int icon = -1) {
    const bool hot = hovered || pressed;
    Gdiplus::Color textColor = kInk2;
    if (style == BtnStyle::Primary) {
        if (hot) {
            fillRoundGradient(g, x, y, w, h, 8.0f, kIndigoDark, rgba(255, 109, 40, 217));
        } else {
            fillRoundGradient(g, x, y, w, h, 8.0f, kIndigo, kViolet);
        }
        textColor = kWhite;
    } else if (style == BtnStyle::Outline) {
        fillRound(g, x, y, w, h, 8.0f, hot ? kIndigoSoft : kWhite);
        strokeRound(g, x, y, w, h, 8.0f, hot ? kIndigoLine : rgba(255, 203, 213, 225), 1.0f);
        if (hot) textColor = kIndigo;
    } else {
        fillRound(g, x, y, w, h, 8.0f, hot ? kIndigoSoft : kSurface);
        strokeRound(g, x, y, w, h, 8.0f, hot ? kIndigoLine : kLine, 1.0f);
        if (hot) textColor = kIndigo;
    }
    if (icon >= 0) {
        const float iconSize = 14.0f;
        const float tw = measure(g, label, fontSize, true).Width;
        const float total = iconSize + 6.0f + tw;
        const float startX = x + (w - total) * 0.5f;
        drawIcon(g, icon, startX + iconSize * 0.5f, y + h * 0.5f, iconSize, textColor, 2.0f);
        text(g, label, startX + iconSize + 6.0f, y + h * 0.5f, fontSize, textColor, true, 0,
             true);
    } else {
        text(g, label, x + w * 0.5f, y + h * 0.5f, fontSize, textColor, true, 1, true);
    }
}

void drawSectionTitle(Gdiplus::Graphics& g, float x, float y, const wchar_t* title,
                      float rightX = -1.0f, const std::wstring& rightText = L"",
                      const Gdiplus::Color& rightColor = kIndigo) {
    text(g, title, x, y, 12.0f, kInk2, true, 0, true);
    if (rightX > 0.0f && !rightText.empty()) {
        text(g, rightText, rightX, y, 12.0f, rightColor, false, 2, true);
    }
}

// ---------------------------------------------------------------------------
// 卡片高度
// ---------------------------------------------------------------------------
float cardHeight(const PanelModel& m) {
    float h = kMinCardH;
    switch (m.view) {
        case PanelView::Overview:
            h = 76.0f + 40.0f + 8.0f + 82.0f + 18.0f + 24.0f + 3.0f * 44.0f + 14.0f +
                24.0f + 64.0f + 16.0f;
            break;
        case PanelView::Tasks: {
            const size_t n = std::min<size_t>(m.tasks.size(), 6);
            const float rows = n == 0 ? 46.0f
                                      : static_cast<float>(n) * 46.0f +
                                            static_cast<float>(n - 1) * 4.0f;
            h = 76.0f + 46.0f + 12.0f + rows + 12.0f + 40.0f + 12.0f + 18.0f + 12.0f;
            break;
        }
        case PanelView::Focus:
            h = 76.0f + 170.0f + 18.0f + 24.0f + 38.0f + 12.0f + 96.0f + 16.0f;
            break;
        case PanelView::Word:
            h = 76.0f + 200.0f + 12.0f + 36.0f + 16.0f + 4.0f + 10.0f + 16.0f + 14.0f;
            break;
        case PanelView::Tools:
            h = 76.0f + 4.0f * 76.0f + 3.0f * 10.0f + 14.0f + 16.0f + 12.0f;
            break;
        case PanelView::Chat:
            h = 76.0f + 292.0f + 10.0f + 2.0f * 40.0f + 6.0f + 44.0f + 16.0f;
            break;
        case PanelView::Settings: {
            const float rows = static_cast<float>(std::max<size_t>(m.plugins.size(), 1)) *
                               42.0f;
            h = 76.0f + 24.0f + rows + 10.0f + 46.0f + 10.0f + 40.0f + 16.0f;
            break;
        }
    }
    return std::max(h, kMinCardH);
}

struct TaskRef {
    size_t index = 0;
    bool done = false;
};

void pickTaskRefs(const PanelModel& m, size_t limit, std::vector<TaskRef>& out) {
    out.clear();
    for (size_t i = 0; i < m.tasks.size(); ++i) {
        if (!m.tasks[i].done) {
            out.push_back({i, false});
            if (out.size() >= limit) return;
        }
    }
    for (size_t i = 0; i < m.tasks.size(); ++i) {
        if (m.tasks[i].done) {
            out.push_back({i, true});
            if (out.size() >= limit) return;
        }
    }
}

// ---------------------------------------------------------------------------
// 侧栏：深靛蓝渐变 + 白色文字 + 高亮选中
// ---------------------------------------------------------------------------
void drawSidebar(Gdiplus::Graphics& g, const PanelModel& m, float cardX, float cardY,
                 float cardH, std::vector<PanelHit>& hits) {
    // 品牌区
    const float ax = cardX + 16.0f, ay = cardY + 16.0f;
    constexpr float aS = 28.0f;
    if (m.avatar != nullptr) {
        Gdiplus::GraphicsPath clip;
        addRoundRect(clip, ax, ay, aS, aS, 8.0f);
        const Gdiplus::GraphicsState st = g.Save();
        g.SetClip(&clip);
        g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
        g.DrawImage(m.avatar, ax, ay, aS, aS);
        g.Restore(st);
        strokeRound(g, ax, ay, aS, aS, 8.0f, rgba(110, 255, 255, 255), 1.0f);
    } else {
        fillRound(g, ax, ay, aS, aS, 8.0f, rgba(46, 255, 255, 255));
        drawIcon(g, kIconApps, ax + aS * 0.5f, ay + aS * 0.5f, 16.0f, kWhite, 2.0f);
    }
    text(g, L"桌宠助手", cardX + 51.0f, cardY + 25.0f, 13.5f, kWhite, true, 0, true);
    text(g, L"v3.2 · 插件版", cardX + 51.0f, cardY + 42.0f, 10.0f, kSideMuted, false, 0, true);

    Gdiplus::Pen divider(kSideLine, 1.0f);
    g.DrawLine(&divider, cardX + 14.0f, cardY + 62.5f, cardX + kSideW - 14.0f,
               cardY + 62.5f);

    struct NavItem {
        int id;
        int icon;
        const wchar_t* label;
        PanelView view;
    };
    const NavItem items[7] = {
        {kPanelNavOverview, kIconDashboard, L"概览", PanelView::Overview},
        {kPanelNavTasks, kIconTasks, L"今日任务", PanelView::Tasks},
        {kPanelNavFocus, kIconTimer, L"专注提醒", PanelView::Focus},
        {kPanelNavWord, kIconBook, L"每日一词", PanelView::Word},
        {kPanelNavTools, kIconApps, L"快捷工具", PanelView::Tools},
        {kPanelNavChat, kIconChat, L"AI 聊天", PanelView::Chat},
        {kPanelNavSettings, kIconSliders, L"插件设置", PanelView::Settings},
    };
    int undone = 0;
    for (const PanelTask& t : m.tasks)
        if (!t.done) ++undone;

    float y = cardY + 74.0f;
    for (const NavItem& it : items) {
        const bool active = m.view == it.view;
        const bool hover = m.hoverId == it.id;
        const bool pressed = m.pressId == it.id;
        if (active) {
            fillRound(g, cardX + 10.0f, y, kSideW - 20.0f, 40.0f, 10.0f,
                      rgba(34, 255, 255, 255));
            fillRoundGradient(g, cardX + 10.0f, y + 9.0f, 3.0f, 22.0f, 1.5f,
                              rgba(255, 165, 180, 252), rgba(255, 232, 121, 249), false);
        } else if (hover || pressed) {
            fillRound(g, cardX + 10.0f, y, kSideW - 20.0f, 40.0f, 10.0f,
                      rgba(pressed ? 28 : 14, 255, 255, 255));
        }
        const Gdiplus::Color fg = active || hover ? kWhite : kSideText;
        drawIcon(g, it.icon, cardX + 32.0f, y + 20.0f, 18.0f,
                 active || hover ? kWhite : kSideMuted, active ? 2.0f : 1.7f);
        text(g, it.label, cardX + 50.0f, y + 20.0f, 13.0f, fg, active, 0, true);
        if (it.view == PanelView::Tasks && undone > 0) {
            // 未完成数量做成叠在图标右上角的小通知徽章，不挤占文字
            wchar_t buf[16]{};
            std::swprintf(buf, 16, L"%d", undone);
            const std::wstring b = buf;
            const float bw = std::max(17.0f, measure(g, b, 9.5f, true).Width + 9.0f);
            const float bx = cardX + 36.0f;
            const float by = y + 5.0f;
            fillRound(g, bx, by, bw, 17.0f, 8.5f, rgba(255, 244, 63, 94));
            strokeRound(g, bx, by, bw, 17.0f, 8.5f, rgba(255, 30, 27, 75), 1.5f);
            text(g, b, bx + bw * 0.5f, by + 8.5f, 9.5f, kWhite, true, 1, true);
        }
        pushHit(hits, it.id, cardX + 10.0f, y, kSideW - 20.0f, 40.0f);
        y += 44.0f;
    }

    // 底部：时钟 + 日期 + 状态（CPU / 内存 / 电量，来自系统监控插件）
    const float bottomY = cardY + cardH;
    g.DrawLine(&divider, cardX + 14.0f, bottomY - 74.5f, cardX + kSideW - 14.0f,
               bottomY - 74.5f);
    text(g, m.clock, cardX + 16.0f, bottomY - 54.0f, 20.0f, kWhite, true, 0, true);
    text(g, m.dateLine, cardX + 16.0f, bottomY - 34.0f, 10.5f, kSideMuted, false, 0, true);
    Gdiplus::SolidBrush dot(rgba(255, 52, 211, 153));
    g.FillEllipse(&dot, cardX + 16.0f, bottomY - 19.0f, 6.0f, 6.0f);
    wchar_t status[64]{};
    if (m.batteryPercent >= 0) {
        std::swprintf(status, 64, L"CPU %d%% · 内存 %d%% · 电量 %d%%%s", m.cpuPercent,
                      m.memPercent, m.batteryPercent,
                      m.batteryCharging ? L"⚡" : L"");
    } else {
        std::swprintf(status, 64, L"CPU %d%% · 内存 %d%%", m.cpuPercent, m.memPercent);
    }
    text(g, status, cardX + 27.0f, bottomY - 16.0f, 9.5f, kSideMuted, false, 0, true);
}

// ---------------------------------------------------------------------------
// 页头（带页面主题色竖条）
// ---------------------------------------------------------------------------
void pageTheme(PanelView view, Gdiplus::Color& a, Gdiplus::Color& b, const wchar_t*& sub) {
    switch (view) {
        case PanelView::Overview:
            a = kIndigo; b = rgba(255, 129, 140, 248); sub = L"今天也要高效一点";
            break;
        case PanelView::Tasks:
            a = kSky; b = rgba(255, 56, 189, 248); sub = L"点击任务右侧「去做」直接执行对应动作";
            break;
        case PanelView::Focus:
            a = kViolet; b = rgba(255, 167, 139, 250); sub = L"番茄工作法，到点用气泡安静提醒";
            break;
        case PanelView::Word:
            a = kEmerald; b = rgba(255, 52, 211, 153); sub = L"每天多认识一个词，顺手就能记住";
            break;
        case PanelView::Tools:
            a = rgba(255, 245, 158, 11); b = rgba(255, 251, 191, 36); sub = L"常用程序与内置页面，一键直达";
            break;
        case PanelView::Chat:
            a = rgba(255, 20, 184, 166); b = rgba(255, 45, 212, 191); sub = L"和桌宠的 AI 大脑聊聊天";
            break;
        case PanelView::Settings:
            a = kIndigo; b = kViolet; sub = L"插件随开随关，按需组合你的桌面助手";
            break;
    }
}

void drawHeader(Gdiplus::Graphics& g, const PanelModel& m, float cardX, float cardY,
                std::vector<PanelHit>& hits) {
    const float x = cardX + kContentX;
    const float cy = cardY + 32.0f;
    const float subY = cardY + 56.0f;

    int undone = 0;
    for (const PanelTask& t : m.tasks)
        if (!t.done) ++undone;

    std::wstring title, sub;
    switch (m.view) {
        case PanelView::Overview:
            title = L"概览";
            sub = m.greeting + L"，今天有 " + std::to_wstring(undone) + L" 项待办未完成";
            if (undone == 0) sub = m.greeting + L"，今天的待办都完成啦";
            break;
        case PanelView::Tasks:
            title = L"今日任务";
            sub = L"点击任务右侧「去做」直接执行对应动作";
            break;
        case PanelView::Focus:
            title = L"专注与提醒";
            sub = L"番茄工作法，到点用气泡安静提醒";
            break;
        case PanelView::Word:
            title = L"每日一词";
            sub = L"每天多认识一个词，顺手就能记住";
            break;
        case PanelView::Tools:
            title = L"快捷工具";
            sub = L"常用程序与内置页面，一键直达";
            break;
        case PanelView::Chat:
            title = L"AI 聊天";
            sub = L"点短语快聊，或「自由输入」说任何事";
            break;
        case PanelView::Settings:
            title = L"插件与设置";
            sub = L"每个功能都是一个插件，点开关随时启停";
            break;
    }
    Gdiplus::Color ta, tb;
    const wchar_t* unusedSub = L"";
    pageTheme(m.view, ta, tb, unusedSub);

    // 主题色圆角竖条
    fillRoundGradient(g, x, cy - 11.0f, 4.0f, 22.0f, 2.0f, ta, tb, false);
    text(g, title, x + 13.0f, cy, 20.0f, kInk, true, 0, true);
    text(g, sub, x + 13.0f, subY, 12.5f, kInkSub, false, 0, true);

    // 右上角「收起面板」按钮：圆形淡色底，悬停加深。面板打开后会一直留在桌面，只有点这里才收起
    {
        const float bx = cardX + kCardW - 42.0f;
        const float by = cardY + 18.0f;
        const bool hover = m.hoverId == kPanelClose;
        const bool press = m.pressId == kPanelClose;
        if (hover || press) {
            Gdiplus::SolidBrush bg(press ? rgba(255, 226, 232, 240) : rgba(255, 241, 245, 249));
            g.FillEllipse(&bg, bx, by, 28.0f, 28.0f);
        }
        const Gdiplus::Color fg = hover ? kInk : kInkSub;
        Gdiplus::Pen pen(fg, 1.8f);
        pen.SetStartCap(Gdiplus::LineCapRound);
        pen.SetEndCap(Gdiplus::LineCapRound);
        const float cx = bx + 14.0f;
        const float cyy = by + 14.0f;
        g.DrawLine(&pen, cx - 5.0f, cyy - 5.0f, cx + 5.0f, cyy + 5.0f);
        g.DrawLine(&pen, cx + 5.0f, cyy - 5.0f, cx - 5.0f, cyy + 5.0f);
        pushHit(hits, kPanelClose, bx, by, 28.0f, 28.0f);
    }
}

// ---------------------------------------------------------------------------
// 任务行（概览与任务页共用）
// ---------------------------------------------------------------------------
void drawTaskRow(Gdiplus::Graphics& g, const PanelModel& m, const PanelTask& t,
                 size_t index, float x, float y, float w, float h,
                 std::vector<PanelHit>& hits) {
    const int checkId = kPanelTaskCheckBase + static_cast<int>(index);
    const int goId = kPanelTaskGoBase + static_cast<int>(index);
    const bool hoverCheck = m.hoverId == checkId;
    const bool hoverGo = m.hoverId == goId;
    const bool pressCheck = m.pressId == checkId;
    const bool pressGo = m.pressId == goId;
    const float cy = y + h * 0.5f;

    if (hoverCheck || hoverGo || pressCheck || pressGo) {
        fillRound(g, x, y, w, h, 8.0f, pressCheck || pressGo ? rgba(255, 224, 231, 255) : kHover);
    }

    drawCheckbox(g, x + 8.0f, cy - 10.0f, 20.0f, t.done);

    // 右侧「去做」按钮
    const float goW = 62.0f, goH = 28.0f;
    const float goX = x + w - 8.0f - goW;
    const bool hotGo = hoverGo || pressGo;
    if (hotGo) {
        fillRoundGradient(g, goX, cy - goH * 0.5f, goW, goH, 7.0f, kIndigo, kViolet);
    } else {
        fillRound(g, goX, cy - goH * 0.5f, goW, goH, 7.0f,
                  t.done ? rgba(255, 250, 250, 252) : kWhite);
    }
    strokeRound(g, goX, cy - goH * 0.5f, goW, goH, 7.0f,
                hotGo ? kIndigo : kIndigoLine, 1.0f);
    const Gdiplus::Color goFg = hotGo ? kWhite : kIndigo;
    text(g, L"去做", goX + 24.0f, cy, 12.5f, goFg, true, 1, true);
    drawIcon(g, kIconArrowRight, goX + 46.0f, cy, 11.0f, goFg, 2.2f);

    // 动作标签（彩色）
    float textRight = goX - 8.0f;
    const wchar_t* tag = actionTag(t.action);
    if (tag != nullptr) {
        const std::wstring tagStr = tag;
        const ChipColors cc = actionChip(t.action);
        const float tagW = measure(g, tagStr, 11.0f, true).Width + 12.0f;
        const float tagX = textRight - tagW;
        fillRound(g, tagX, cy - 10.0f, tagW, 20.0f, 6.0f, cc.bg);
        text(g, tagStr, tagX + tagW * 0.5f, cy, 11.0f, cc.fg, true, 1, true);
        textRight = tagX - 8.0f;
    }

    // 任务文字
    const std::wstring shown =
        ellipsize(g, t.text, 14.0f, false, std::max(40.0f, textRight - (x + 38.0f)));
    text(g, shown, x + 38.0f, cy, 14.0f, t.done ? kInkFaint : kInk, false, 0, true);
    if (t.done) {
        const float tw = measure(g, shown, 14.0f, false).Width;
        Gdiplus::Pen strike(kInkFaint, 1.1f);
        g.DrawLine(&strike, x + 38.0f, cy + 1.0f, x + 38.0f + tw, cy + 1.0f);
    }

    pushHit(hits, goId, goX, cy - goH * 0.5f, goW, goH);
    pushHit(hits, goId, x + 38.0f, y, std::max(10.0f, goX - 40.0f - x), h);
    pushHit(hits, checkId, x, y, 38.0f, h);
}

// ---------------------------------------------------------------------------
// 概览页
// ---------------------------------------------------------------------------
void drawStatCard(Gdiplus::Graphics& g, const PanelModel& m, int id, float x, float y,
                  float w, float h, const wchar_t* label, int icon,
                  const Gdiplus::Color& accent, const Gdiplus::Color& bgTop,
                  const Gdiplus::Color& border, const std::wstring& value, float barFrac,
                  const wchar_t* hint, std::vector<PanelHit>& hits) {
    const bool hot = m.hoverId == id || m.pressId == id;
    Gdiplus::GraphicsPath path;
    addRoundRect(path, x, y, w, h, 10.0f);
    {
        Gdiplus::LinearGradientBrush grad(Gdiplus::PointF(x, y), Gdiplus::PointF(x, y + h),
                                          bgTop, kWhite);
        g.FillPath(&grad, &path);
    }
    {
        Gdiplus::Pen pen(hot ? accent : border, hot ? 1.4f : 1.0f);
        g.DrawPath(&pen, &path);
    }

    text(g, label, x + 12.0f, y + 18.0f, 11.5f, kInkSub, false, 0, true);
    drawIcon(g, icon, x + w - 16.0f, y + 18.0f, 14.0f, accent, 1.8f);
    text(g, value, x + 12.0f, y + 43.0f, 21.0f, accent, true, 0, true);
    if (barFrac >= 0.0f) {
        const float bx = x + 12.0f, by = y + 65.0f, bw = w - 24.0f, bh = 5.0f;
        fillRound(g, bx, by, bw, bh, bh * 0.5f, rgba(255, 226, 232, 240));
        if (barFrac > 0.001f) {
            fillRound(g, bx, by, std::max(bh, bw * std::min(1.0f, barFrac)), bh, bh * 0.5f,
                      accent);
        }
    } else if (hint != nullptr) {
        text(g, hint, x + 12.0f, y + 66.0f, 11.0f, kInkFaint, false, 0, true);
    }
    pushHit(hits, id, x, y, w, h);
}

void drawQuickEntry(Gdiplus::Graphics& g, const PanelModel& m, int id, int icon,
                    const Gdiplus::Color& accent, const Gdiplus::Color& soft,
                    const wchar_t* label, float x, float y, float w, float h,
                    std::vector<PanelHit>& hits) {
    const bool hot = m.hoverId == id || m.pressId == id;
    fillRound(g, x, y, w, h, 10.0f, hot ? rgba(250, 251, 255, 255) : kWhite);
    strokeRound(g, x, y, w, h, 10.0f, hot ? accent : kLine, hot ? 1.4f : 1.0f);
    fillRound(g, x + w * 0.5f - 15.0f, y + 9.0f, 30.0f, 30.0f, 9.0f, soft);
    drawIcon(g, icon, x + w * 0.5f, y + 24.0f, 16.0f, accent, 1.8f);
    text(g, label, x + w * 0.5f, y + 52.0f, 12.5f, hot ? accent : kInk2, hot, 1, true);
    pushHit(hits, id, x, y, w, h);
}

void drawOverview(Gdiplus::Graphics& g, const PanelModel& m, float cardX, float cardY,
                  std::vector<PanelHit>& hits) {
    const float x = cardX + kContentX;
    const float w = kContentW;

    int done = 0;
    for (const PanelTask& t : m.tasks)
        if (t.done) ++done;
    const int total = static_cast<int>(m.tasks.size());

    // ---- 节日倒计时横幅（倒计时插件填充；关闭插件时整条隐藏） ----
    float y = cardY + 76.0f;
    const float bannerShift = m.countdownLine.empty() ? 0.0f : 48.0f;
    if (!m.countdownLine.empty()) {
        fillRoundGradient(g, x, y, w, 40.0f, 10.0f, kIndigo, kViolet);
        text(g, m.countdownLine, x + 14.0f, y + 20.0f, 13.0f, kWhite, false, 0, true);
        y += 48.0f;
    }

    // ---- 统计卡 ----
    const float gap = 8.0f;
    const float cw = (w - gap * 2.0f) / 3.0f;
    {
        wchar_t buf[32]{};
        std::swprintf(buf, 32, L"%d / %d", done, total);
        const float frac = total > 0 ? static_cast<float>(done) / static_cast<float>(total)
                                     : 0.0f;
        drawStatCard(g, m, kPanelStatTasks, x, y, cw, 82.0f, L"今日待办", kIconTasks, kIndigo,
                     rgba(255, 238, 242, 255), kIndigoLine, buf, frac, nullptr, hits);
    }
    {
        std::wstring val;
        float frac = -1.0f;
        const wchar_t* hint = L"25 分钟一轮";
        if (m.focusOn) {
            val = formatSeconds(m.focusRemainSec);
            frac = m.focusTotalSec > 0
                       ? static_cast<float>(m.focusRemainSec) /
                             static_cast<float>(m.focusTotalSec)
                       : 0.0f;
        } else {
            val = L"未开始";
        }
        drawStatCard(g, m, kPanelStatFocus, x + cw + gap, y, cw, 82.0f, L"专注计时", kIconTimer,
                     kViolet, rgba(255, 245, 243, 255), rgba(255, 221, 214, 254), val, frac,
                     hint, hits);
    }
    {
        wchar_t buf[32]{};
        std::swprintf(buf, 32, L"%d / %d", m.knownCount, m.wordTotal);
        const float frac = m.wordTotal > 0
                               ? static_cast<float>(m.knownCount) /
                                     static_cast<float>(m.wordTotal)
                               : 0.0f;
        drawStatCard(g, m, kPanelStatWord, x + (cw + gap) * 2.0f, y, cw, 82.0f, L"每日一词",
                     kIconBook, kSuccessText, rgba(255, 236, 253, 245), rgba(255, 167, 243, 208),
                     buf, frac, nullptr, hits);
    }

    // ---- 今日待办 ----
    y += 82.0f + 18.0f;
    drawSectionTitle(g, x, y + 8.0f, L"今日待办", x + w, L"查看全部 ›", kIndigo);
    pushHit(hits, kPanelOverviewAll, x + w - 80.0f, y, 80.0f, 22.0f);
    y += 24.0f;

    std::vector<TaskRef> refs;
    pickTaskRefs(m, 3, refs);
    if (refs.empty()) {
        text(g, L"今天还没有待办，去「今日任务」添加一条吧", x + 8.0f, y + 22.0f, 13.0f,
             kInkFaint, false, 0, true);
    } else {
        for (const TaskRef& ref : refs) {
            drawTaskRow(g, m, m.tasks[ref.index], ref.index, x, y, w, 44.0f, hits);
            y += 44.0f;
        }
    }
    y = cardY + 76.0f + bannerShift + 82.0f + 18.0f + 24.0f + 3.0f * 44.0f;

    // ---- 快捷入口（彩色图标徽章） ----
    y += 14.0f;
    drawSectionTitle(g, x, y + 8.0f, L"快捷入口");
    y += 24.0f;
    const float qw = (w - 3.0f * gap) / 4.0f;
    drawQuickEntry(g, m, kPanelQuickWeChat, kIconChat, rgba(255, 22, 163, 74),
                   rgba(255, 220, 252, 231), L"微信", x, y, qw, 64.0f, hits);
    drawQuickEntry(g, m, kPanelQuickBrowser, kIconGlobe, kSky, rgba(255, 224, 242, 254),
                   L"浏览器", x + (qw + gap), y, qw, 64.0f, hits);
    drawQuickEntry(g, m, kPanelQuickNotepad, kIconNote, rgba(255, 217, 119, 6),
                   rgba(255, 254, 243, 199), L"记事本", x + (qw + gap) * 2.0f, y, qw, 64.0f,
                   hits);
    drawQuickEntry(g, m, kPanelQuickCalc, kIconCalc, rgba(255, 236, 72, 153),
                   rgba(255, 252, 231, 243), L"计算器", x + (qw + gap) * 3.0f, y, qw, 64.0f,
                   hits);
}

// ---------------------------------------------------------------------------
// 今日任务页
// ---------------------------------------------------------------------------
void drawTasks(Gdiplus::Graphics& g, const PanelModel& m, float cardX, float cardY,
               float cardH, std::vector<PanelHit>& hits) {
    const float x = cardX + kContentX;
    const float w = kContentW;

    const bool hotEdit = m.hoverId == kPanelEditTasks || m.pressId == kPanelEditTasks;
    fillRound(g, x + w - 92.0f, cardY + 32.0f - 15.0f, 92.0f, 30.0f, 8.0f,
              hotEdit ? kIndigoSoft : kWhite);
    strokeRound(g, x + w - 92.0f, cardY + 32.0f - 15.0f, 92.0f, 30.0f, 8.0f,
                hotEdit ? kIndigoLine : kLine);
    text(g, L"编辑清单", x + w - 46.0f, cardY + 32.0f, 12.5f, hotEdit ? kIndigo : kInk2, true,
         1, true);
    pushHit(hits, kPanelEditTasks, x + w - 94.0f, cardY + 16.0f, 96.0f, 32.0f);

    int done = 0;
    for (const PanelTask& t : m.tasks)
        if (t.done) ++done;
    const int total = static_cast<int>(m.tasks.size());

    // 进度卡
    float y = cardY + 76.0f;
    fillRound(g, x, y, w, 46.0f, 10.0f, rgba(255, 248, 250, 252));
    strokeRound(g, x, y, w, 46.0f, 10.0f, kLine);
    wchar_t buf[48]{};
    std::swprintf(buf, 48, L"已完成 %d / %d", done, total);
    text(g, buf, x + 14.0f, y + 23.0f, 13.5f, kInk2, true, 0, true);
    const float pbW = 150.0f, pbH = 6.0f;
    const float pbX = x + w - 14.0f - 40.0f - pbW;
    fillRound(g, pbX, y + 23.0f - pbH * 0.5f, pbW, pbH, 3.0f, rgba(255, 226, 232, 240));
    const float frac = total > 0 ? static_cast<float>(done) / static_cast<float>(total)
                                 : 0.0f;
    if (frac > 0.001f) {
        const float fillW = std::max(pbH, pbW * frac);
        if (frac >= 1.0f) {
            fillRoundGradient(g, pbX, y + 23.0f - pbH * 0.5f, fillW, pbH, 3.0f, kEmerald,
                              rgba(255, 52, 211, 153));
        } else {
            fillRoundGradient(g, pbX, y + 23.0f - pbH * 0.5f, fillW, pbH, 3.0f, kIndigo,
                              kViolet);
        }
    }
    wchar_t pct[16]{};
    std::swprintf(pct, 16, L"%d%%", static_cast<int>(frac * 100.0f + 0.5f));
    text(g, pct, x + w - 14.0f, y + 23.0f, 12.5f, frac >= 1.0f ? kSuccessText : kIndigo, true,
         2, true);

    y += 46.0f + 12.0f;

    const size_t n = std::min<size_t>(m.tasks.size(), 6);
    if (n == 0) {
        text(g, L"暂无待办。点击下方按钮，用记事本写下今天的任务。", x + 6.0f, y + 22.0f,
             13.0f, kInkFaint, false, 0, true);
        y += 46.0f;
    } else {
        for (size_t i = 0; i < n; ++i) {
            drawTaskRow(g, m, m.tasks[i], i, x, y, w, 46.0f, hits);
            y += 46.0f + (i + 1 < n ? 4.0f : 0.0f);
        }
        y += 12.0f;
    }

    // 底部：新建 / 编辑任务
    const bool hotNew = m.hoverId == kPanelEditTasks || m.pressId == kPanelEditTasks;
    fillRound(g, x, y, w, 40.0f, 9.0f, hotNew ? kIndigoSoft : kSurface);
    {
        Gdiplus::GraphicsPath p;
        addRoundRect(p, x + 0.5f, y + 0.5f, w - 1.0f, 39.0f, 9.0f);
        Gdiplus::Pen pen(hotNew ? kIndigoLine : rgba(255, 203, 213, 225), 1.0f);
        pen.SetDashStyle(Gdiplus::DashStyleDash);
        g.DrawPath(&pen, &p);
    }
    drawIcon(g, kIconPlus, x + w * 0.5f - 64.0f, y + 20.0f, 14.0f,
             hotNew ? kIndigo : kInkSub, 2.0f);
    text(g, L"新建 / 编辑任务清单", x + w * 0.5f + 8.0f, y + 20.0f, 13.0f,
         hotNew ? kIndigo : kInk2, true, 1, true);
    pushHit(hits, kPanelEditTasks, x, y, w, 40.0f);
    y += 40.0f;

    text(g, L"提示：任务行尾加 |focus、|word、|wechat、|water 等可指定「去做」动作", x + 2.0f,
         cardY + cardH - 22.0f, 11.5f, kInkFaint, false, 0, true);
}

// ---------------------------------------------------------------------------
// 专注与提醒页
// ---------------------------------------------------------------------------
void drawFocus(Gdiplus::Graphics& g, const PanelModel& m, float cardX, float cardY,
               std::vector<PanelHit>& hits) {
    const float x = cardX + kContentX;
    const float w = kContentW;

    float y = cardY + 76.0f;
    fillRound(g, x, y, w, 170.0f, 10.0f, kWhite);
    strokeRound(g, x, y, w, 170.0f, 10.0f, kLine);

    // 圆环
    const float rcx = x + 68.0f, rcy = y + 85.0f;
    constexpr float r = 46.0f;
    const float ringW = 8.0f;
    Gdiplus::Pen track(rgba(255, 224, 231, 255), ringW);
    g.DrawEllipse(&track, rcx - r, rcy - r, r * 2.0f, r * 2.0f);
    if (m.focusOn) {
        const float frac = m.focusTotalSec > 0
                               ? std::clamp(static_cast<float>(m.focusRemainSec) /
                                                static_cast<float>(m.focusTotalSec),
                                            0.0f, 1.0f)
                               : 0.0f;
        if (frac > 0.003f) {
            Gdiplus::Pen arc(rgba(255, 124, 58, 237), ringW);
            arc.SetStartCap(Gdiplus::LineCapRound);
            arc.SetEndCap(Gdiplus::LineCapRound);
            g.DrawArc(&arc, rcx - r, rcy - r, r * 2.0f, r * 2.0f, -90.0f, 360.0f * frac);
        }
    }
    text(g, formatSeconds(m.focusOn ? m.focusRemainSec : m.focusTotalSec), rcx,
         rcy - 4.0f, 20.0f, kInk, true, 1, true);
    text(g, m.focusOn ? L"专注中" : L"准备开始", rcx, rcy + 17.0f, 11.5f,
         m.focusOn ? kViolet : kInkFaint, false, 1, true);

    // 右侧：主按钮 + 两个开关
    const float rx = x + 138.0f;
    const float rightX = x + w - 14.0f;
    const bool hotToggle = m.hoverId == kPanelFocusToggle || m.pressId == kPanelFocusToggle;
    if (m.focusOn) {
        fillRound(g, rx, y + 18.0f, 122.0f, 34.0f, 8.0f,
                  hotToggle ? rgba(255, 254, 242, 242) : kWhite);
        strokeRound(g, rx, y + 18.0f, 122.0f, 34.0f, 8.0f, kDanger, 1.2f);
        text(g, L"结束专注", rx + 61.0f, y + 35.0f, 13.5f, kDanger, true, 1, true);
    } else {
        if (hotToggle) {
            fillRoundGradient(g, rx, y + 18.0f, 122.0f, 34.0f, 8.0f, kIndigoDark,
                              rgba(255, 109, 40, 217));
        } else {
            fillRoundGradient(g, rx, y + 18.0f, 122.0f, 34.0f, 8.0f, kIndigo, kViolet);
        }
        drawIcon(g, kIconTimer, rx + 28.0f, y + 35.0f, 14.0f, kWhite, 2.0f);
        text(g, L"开始专注", rx + 70.0f, y + 35.0f, 13.5f, kWhite, true, 1, true);
    }
    pushHit(hits, kPanelFocusToggle, rx, y + 18.0f, 122.0f, 34.0f);
    text(g, L"25 分钟一轮 · 结束用气泡提醒", rx, y + 68.0f, 11.5f, kInkSub, false, 0, true);

    // 喝水提醒（天蓝图标）
    const float row1 = y + 100.0f;
    const bool hotWater = m.hoverId == kPanelWater || m.pressId == kPanelWater;
    if (hotWater) {
        fillRound(g, rx - 8.0f, row1 - 17.0f, rightX - rx + 8.0f, 34.0f, 7.0f, rgba(255, 240, 249, 255));
    }
    drawIcon(g, kIconDroplet, rx + 8.0f, row1, 16.0f, kSky, 1.8f);
    text(g, L"喝水提醒", rx + 24.0f, row1, 13.5f, kInk, false, 0, true);
    text(g, L"每 45 分钟", rx + 88.0f, row1, 11.5f, kInkSub, false, 0, true);
    drawToggle(g, rightX, row1, m.waterOn);
    pushHit(hits, kPanelWater, rx - 8.0f, row1 - 17.0f, rightX - rx + 8.0f, 34.0f);

    // 久坐提醒（琥珀图标）
    const float row2 = y + 138.0f;
    const bool hotSit = m.hoverId == kPanelSit || m.pressId == kPanelSit;
    if (hotSit) {
        fillRound(g, rx - 8.0f, row2 - 17.0f, rightX - rx + 8.0f, 34.0f, 7.0f, rgba(255, 255, 251, 235));
    }
    drawIcon(g, kIconPulse, rx + 8.0f, row2, 16.0f, rgba(255, 217, 119, 6), 1.8f);
    text(g, L"久坐提醒", rx + 24.0f, row2, 13.5f, kInk, false, 0, true);
    text(g, L"每 60 分钟", rx + 88.0f, row2, 11.5f, kInkSub, false, 0, true);
    drawToggle(g, rightX, row2, m.sitOn);
    pushHit(hits, kPanelSit, rx - 8.0f, row2 - 17.0f, rightX - rx + 8.0f, 34.0f);

    // ---- 临时提醒 ----
    y += 170.0f + 18.0f;
    drawSectionTitle(g, x, y + 8.0f, L"临时提醒");
    if (m.quickRemainSec > 0) {
        text(g, L"已设置 · 剩 " + formatSeconds(m.quickRemainSec), x + w, y + 8.0f, 12.0f,
             kViolet, false, 2, true);
    } else {
        text(g, L"到点用气泡提醒", x + w, y + 8.0f, 12.0f, kInkFaint, false, 2, true);
    }
    y += 24.0f;

    const float gap = 8.0f;
    const float bw = (w - gap * 3.0f) / 4.0f;
    const wchar_t* labels[4] = {L"5 分钟", L"15 分钟", L"30 分钟", L"60 分钟"};
    const int ids[4] = {kPanelQuick5, kPanelQuick15, kPanelQuick30, kPanelQuick60};
    for (int i = 0; i < 4; ++i) {
        const float bx = x + static_cast<float>(i) * (bw + gap);
        drawButton(g, bx, y, bw, 38.0f, labels[i], BtnStyle::Outline, m.hoverId == ids[i],
                   m.pressId == ids[i], 13.0f);
        pushHit(hits, ids[i], bx, y, bw, 38.0f);
    }

    // ---- 今日打卡（习惯打卡插件） ----
    y += 38.0f + 14.0f;
    drawSectionTitle(g, x, y + 8.0f, L"今日打卡");
    if (m.habitStreak > 0) {
        wchar_t sbuf[32]{};
        std::swprintf(sbuf, 32, L"连续 %d 天", m.habitStreak);
        text(g, sbuf, x + w, y + 8.0f, 12.0f, rgba(255, 217, 119, 6), false, 2, true);
    } else {
        text(g, L"点亮今天的第一枚徽章", x + w, y + 8.0f, 12.0f, kInkFaint, false, 2, true);
    }
    y += 24.0f;
    const wchar_t* hlabels[3] = {L"喝水达标", L"专注一轮", L"早睡打卡"};
    const Gdiplus::Color hAccent[3] = {kSky, kViolet, kEmerald};
    const Gdiplus::Color hSoft[3] = {rgba(255, 224, 242, 254), rgba(255, 237, 233, 254),
                                     rgba(255, 209, 250, 229)};
    const float hw = (w - gap * 2.0f) / 3.0f;
    Gdiplus::Pen emptyCircle(kInkFaint, 1.4f);
    for (int i = 0; i < 3; ++i) {
        const int hid = kPanelHabitBase + i;
        const float bx = x + static_cast<float>(i) * (hw + gap);
        const bool hot = m.hoverId == hid || m.pressId == hid;
        const bool done = m.habitDone[i];
        fillRound(g, bx, y, hw, 44.0f, 9.0f,
                  done ? hSoft[i] : (hot ? rgba(250, 251, 255, 255) : kWhite));
        strokeRound(g, bx, y, hw, 44.0f, 9.0f, done ? hAccent[i] : kLine,
                    done ? 1.4f : 1.0f);
        if (done) {
            drawIcon(g, kIconCheck, bx + 18.0f, y + 22.0f, 15.0f, hAccent[i], 2.2f);
        } else {
            g.DrawEllipse(&emptyCircle, bx + 12.0f, y + 16.0f, 12.0f, 12.0f);
        }
        text(g, hlabels[i], bx + 30.0f, y + 22.0f, 12.5f, done ? hAccent[i] : kInk2,
             done, 0, true);
        pushHit(hits, hid, bx, y, hw, 44.0f);
    }
}

// ---------------------------------------------------------------------------
// 每日一词页
// ---------------------------------------------------------------------------
void drawWord(Gdiplus::Graphics& g, const PanelModel& m, float cardX, float cardY,
              float cardH, std::vector<PanelHit>& hits) {
    const float x = cardX + kContentX;
    const float w = kContentW;

    // 词库进度 pill
    {
        wchar_t buf[48]{};
        std::swprintf(buf, 48, L"已记 %d / %d", m.knownCount, m.wordTotal);
        drawPill(g, x + w, cardY + 32.0f, buf, rgba(255, 209, 250, 229), kSuccessText, 11.5f,
                 22.0f);
    }

    float y = cardY + 76.0f;
    {
        Gdiplus::GraphicsPath path;
        addRoundRect(path, x, y, w, 200.0f, 10.0f);
        Gdiplus::LinearGradientBrush grad(Gdiplus::PointF(x, y),
                                          Gdiplus::PointF(x + w, y + 200.0f),
                                          rgba(255, 247, 245, 255), kWhite);
        g.FillPath(&grad, &path);
        Gdiplus::Pen pen(rgba(255, 224, 231, 255), 1.0f);
        g.DrawPath(&pen, &path);
    }

    text(g, L"WORD OF THE DAY", x + 20.0f, y + 22.0f, 10.0f, rgba(255, 139, 92, 246), true, 0,
         true);
    if (m.wordKnownNow) {
        drawPill(g, x + w - 18.0f, y + 22.0f, L"已掌握", rgba(255, 209, 250, 229),
                 kSuccessText, 11.0f, 20.0f);
    }
    text(g, m.word, x + 20.0f, y + 54.0f, 30.0f, kInk, true, 0, true);
    text(g, m.phonetic, x + 20.0f, y + 84.0f, 13.0f, kInkSub, false, 0, true);

    Gdiplus::Pen sep(rgba(255, 226, 232, 240), 1.0f);
    g.DrawLine(&sep, x + 20.0f, y + 102.5f, x + w - 20.0f, y + 102.5f);

    text(g, m.meaning, x + 20.0f, y + 124.0f, 15.0f, kInk, true, 0, true);

    fillRound(g, x + 20.0f, y + 142.0f, 2.5f, 24.0f, 1.25f, rgba(255, 167, 139, 250));
    text(g, ellipsize(g, m.example, 12.5f, false, w - 52.0f), x + 30.0f, y + 154.0f, 12.5f,
         kInk2, false, 0, true);
    text(g, L"内置词库 · 每日一词", x + 20.0f, y + 184.0f, 11.0f, kInkFaint, false, 0, true);

    // 按钮行
    y += 200.0f + 12.0f;
    drawButton(g, x, y, 88.0f, 36.0f, L"换一个", BtnStyle::Outline, m.hoverId == kPanelWordNext,
               m.pressId == kPanelWordNext, 13.0f, kIconRefresh);
    pushHit(hits, kPanelWordNext, x, y, 88.0f, 36.0f);

    if (m.wordKnownNow) {
        fillRound(g, x + 98.0f, y, 100.0f, 36.0f, 8.0f, rgba(255, 236, 253, 243));
        strokeRound(g, x + 98.0f, y, 100.0f, 36.0f, 8.0f, rgba(255, 167, 243, 208), 1.0f);
        drawIcon(g, kIconCheck, x + 98.0f + 26.0f, y + 18.0f, 14.0f, kSuccessText, 2.2f);
        text(g, L"已掌握", x + 98.0f + 62.0f, y + 18.0f, 13.0f, kSuccessText, true, 1, true);
    } else {
        drawButton(g, x + 98.0f, y, 100.0f, 36.0f, L"标记已掌握", BtnStyle::Primary,
                   m.hoverId == kPanelWordKnown, m.pressId == kPanelWordKnown, 13.0f);
    }
    pushHit(hits, kPanelWordKnown, x + 98.0f, y, 100.0f, 36.0f);

    // 图标按钮：复制 / 查词典
    const float ibx2 = x + w - 36.0f;
    const float ibx1 = ibx2 - 42.0f;
    auto iconButton = [&](float bx, int id, int icon) {
        const bool hot = m.hoverId == id || m.pressId == id;
        fillRound(g, bx, y, 36.0f, 36.0f, 8.0f, hot ? kIndigoSoft : kWhite);
        strokeRound(g, bx, y, 36.0f, 36.0f, 8.0f, hot ? kIndigoLine : kLine, 1.0f);
        drawIcon(g, icon, bx + 18.0f, y + 18.0f, 16.0f, hot ? kIndigo : kInkSub, 1.8f);
        pushHit(hits, id, bx, y, 36.0f, 36.0f);
    };
    iconButton(ibx1, kPanelWordCopy, kIconCopy);
    iconButton(ibx2, kPanelWordLookup, kIconExternal);

    // 词库进度
    y += 36.0f + 16.0f;
    fillRound(g, x, y, w, 4.0f, 2.0f, rgba(255, 226, 232, 240));
    const float frac = m.wordTotal > 0
                           ? std::clamp(static_cast<float>(m.knownCount) /
                                            static_cast<float>(m.wordTotal),
                                        0.0f, 1.0f)
                           : 0.0f;
    if (frac > 0.001f) {
        fillRoundGradient(g, x, y, std::max(4.0f, w * frac), 4.0f, 2.0f, kEmerald,
                          rgba(255, 52, 211, 153));
    }
    wchar_t buf[64]{};
    std::swprintf(buf, 64, L"词库进度 %d%% · 复制与查词都只差一次点击",
                  static_cast<int>(frac * 100.0f + 0.5f));
    text(g, buf, x, y + 18.0f, 11.5f, kInkFaint, false, 0, true);
    (void)cardH;
}

// ---------------------------------------------------------------------------
// 快捷工具页（每个工具一个专属色 + 浅色图标徽章）
// ---------------------------------------------------------------------------
void toolColor(size_t index, Gdiplus::Color& accent, Gdiplus::Color& soft) {
    switch (index % 12) {
        case 0: accent = rgba(255, 22, 163, 74); soft = rgba(255, 220, 252, 231); break;
        case 1: accent = kSky; soft = rgba(255, 224, 242, 254); break;
        case 2: accent = rgba(255, 217, 119, 6); soft = rgba(255, 254, 243, 199); break;
        case 3: accent = rgba(255, 236, 72, 153); soft = rgba(255, 252, 231, 243); break;
        case 4: accent = rgba(255, 249, 115, 22); soft = rgba(255, 255, 237, 213); break;
        case 5: accent = kIndigo; soft = rgba(255, 224, 231, 255); break;
        case 6: accent = rgba(255, 100, 116, 139); soft = rgba(255, 241, 245, 249); break;
        case 7: accent = kDanger; soft = rgba(255, 254, 226, 226); break;
        case 8: accent = rgba(255, 168, 85, 247); soft = rgba(255, 243, 232, 255); break;
        case 9: accent = rgba(255, 13, 148, 136); soft = rgba(255, 204, 251, 241); break;
        case 10: accent = kViolet; soft = rgba(255, 237, 233, 254); break;
        default: accent = kEmerald; soft = rgba(255, 209, 250, 229); break;
    }
}

void drawTools(Gdiplus::Graphics& g, const PanelModel& m, float cardX, float cardY,
               float cardH, std::vector<PanelHit>& hits) {
    const float x = cardX + kContentX;
    const float w = kContentW;
    const float gap = 10.0f;
    const float cw = (w - gap * 3.0f) / 4.0f;
    const float ch = 76.0f;

    size_t count = 0;
    const PanelToolDef* tools = panelTools(count);
    float y = cardY + 76.0f;
    for (size_t i = 0; i < count; ++i) {
        const int col = static_cast<int>(i % 4);
        const int row = static_cast<int>(i / 4);
        const float bx = x + static_cast<float>(col) * (cw + gap);
        const float by = y + static_cast<float>(row) * (ch + gap);
        const int id = kPanelToolBase + static_cast<int>(i);
        const bool hot = m.hoverId == id || m.pressId == id;
        Gdiplus::Color accent, soft;
        toolColor(i, accent, soft);
        fillRound(g, bx, by, cw, ch, 10.0f, kWhite);
        strokeRound(g, bx, by, cw, ch, 10.0f, hot ? accent : kLine, hot ? 1.4f : 1.0f);
        fillRound(g, bx + cw * 0.5f - 15.0f, by + 10.0f, 30.0f, 30.0f, 9.0f, soft);
        drawIcon(g, tools[i].icon, bx + cw * 0.5f, by + 25.0f, 16.0f, accent, 1.8f);
        text(g, tools[i].name, bx + cw * 0.5f, by + 55.0f, 12.5f, hot ? accent : kInk2, hot, 1,
             true);
        pushHit(hits, id, bx, by, cw, ch);
    }

    const float yEnd = y + 4.0f * ch + 3.0f * gap + 14.0f;
    wchar_t buf[96]{};
    if (m.diskTotalGB > 0) {
        std::swprintf(buf, 96, L"系统状态：内存占用 %d%% · C 盘可用 %d GB / %d GB",
                      m.memPercent, m.diskFreeGB, m.diskTotalGB);
    } else {
        std::swprintf(buf, 96, L"系统状态：内存占用 %d%%", m.memPercent);
    }
    text(g, buf, x, yEnd + 8.0f, 11.5f, kInkFaint, false, 0, true);
    (void)cardH;
}

// ---------------------------------------------------------------------------
// AI 聊天页
// ---------------------------------------------------------------------------
void drawChat(Gdiplus::Graphics& g, const PanelModel& m, float cardX, float cardY,
              float cardH, std::vector<PanelHit>& hits) {
    const float x = cardX + kContentX;
    const float w = kContentW;

    // ---- 消息区 ----
    float y = cardY + 76.0f;
    fillRound(g, x, y, w, 292.0f, 10.0f, kSurface);
    strokeRound(g, x, y, w, 292.0f, 10.0f, kLine);

    if (!m.aiConfigured && m.chat.empty()) {
        text(g, L"还没有接入 AI", x + 16.0f, y + 92.0f, 15.0f, kInk2, true, 0, true);
        text(g, L"在「插件与设置」里填好 API Key（智谱 GLM / DeepSeek 都可以），", x + 16.0f,
             y + 124.0f, 11.5f, kInkSub, false, 0, true);
        text(g, L"就能在这里和桌宠聊天、让它帮你翻译剪贴板啦。", x + 16.0f, y + 144.0f,
             11.5f, kInkSub, false, 0, true);
    } else {
        // 显示最近 6 条，每条 44px 单行气泡（超长截断）
        const size_t n = m.chat.size();
        const size_t start = n > 6 ? n - 6 : 0;
        float my = y + 10.0f;
        for (size_t i = start; i < n; ++i) {
            const PanelModel::ChatMsg& c = m.chat[i];
            const float maxBubbleW = w * 0.72f;
            const std::wstring shown = ellipsize(g, c.text, 12.5f, false, maxBubbleW - 24.0f);
            const float tw = std::min(maxBubbleW - 24.0f,
                                      measure(g, shown, 12.5f, false).Width) + 24.0f;
            const float bh = 36.0f;
            if (c.mine) {
                const float bx = x + w - 12.0f - tw;
                fillRoundGradient(g, bx, my, tw, bh, 9.0f, kIndigo, kViolet);
                text(g, shown, bx + tw * 0.5f, my + bh * 0.5f, 12.5f, kWhite, false, 1,
                     true);
            } else {
                const float bx = x + 12.0f;
                fillRound(g, bx, my, tw, bh, 9.0f, kWhite);
                strokeRound(g, bx, my, tw, bh, 9.0f, kLine);
                text(g, shown, bx + 12.0f, my + bh * 0.5f, 12.5f, kInk, false, 0, true);
            }
            my += 44.0f + 6.0f;
        }
        if (m.aiBusy) {
            text(g, L"对方正在输入…", x + 16.0f, y + 292.0f - 22.0f, 11.0f, kIndigo,
                 false, 0, true);
        }
    }

    // ---- 快捷短语 2x2 ----
    y += 292.0f + 10.0f;
    const float gap = 8.0f;
    const float bw = (w - gap) / 2.0f;
    const wchar_t* phrases[4] = {L"帮我看看今天的待办", L"用一句话鼓励我",
                                 L"教我一个单词", L"提醒我喝水"};
    for (int i = 0; i < 4; ++i) {
        const int id = kPanelChatPhraseBase + i;
        const float bx = x + static_cast<float>(i % 2) * (bw + gap);
        const float by = y + static_cast<float>(i / 2) * 46.0f;
        drawButton(g, bx, by, bw, 40.0f, phrases[i], BtnStyle::Outline,
                   m.hoverId == id, m.pressId == id, 12.5f);
        pushHit(hits, id, bx, by, bw, 40.0f);
    }

    // ---- 底部：自由输入（或配置 AI） ----
    y += 2.0f * 46.0f + 4.0f;
    const bool hotSend = m.hoverId == kPanelChatSend || m.pressId == kPanelChatSend;
    fillRoundGradient(g, x, y, w, 44.0f, 10.0f, kIndigo, kViolet);
    drawIcon(g, m.aiConfigured ? kIconChat : kIconSliders, x + 26.0f, y + 22.0f, 16.0f,
             kWhite, 2.0f);
    const wchar_t* sendLabel =
        m.aiConfigured ? (m.aiBusy ? L"等待 AI 回复中…" : L"自由输入 · 跟桌宠说点什么")
                       : L"先去配置 AI";
    text(g, sendLabel, x + 46.0f, y + 22.0f, 13.5f, kWhite, hotSend, 0, true);
    pushHit(hits, kPanelChatSend, x, y, w, 44.0f);
    (void)cardH;
}

// ---------------------------------------------------------------------------
// 插件与设置页
// ---------------------------------------------------------------------------
void drawSettings(Gdiplus::Graphics& g, const PanelModel& m, float cardX, float cardY,
                  std::vector<PanelHit>& hits) {
    const float x = cardX + kContentX;
    const float w = kContentW;

    float y = cardY + 76.0f;
    drawSectionTitle(g, x, y + 8.0f, L"功能插件", x + w, L"点开关立即生效");
    y += 24.0f;

    for (size_t i = 0; i < m.plugins.size(); ++i) {
        const PanelModel::PluginRow& row = m.plugins[i];
        const int id = kPanelPluginBase + static_cast<int>(i);
        const bool hot = m.hoverId == id || m.pressId == id;
        const float rowH = 42.0f;
        if (hot) fillRound(g, x, y, w, rowH, 8.0f, kHover);
        if (!row.builtin) {
            text(g, L"扩展", x, y + rowH * 0.5f - 14.0f, 9.5f, kViolet, true, 0, true);
        }
        fillRound(g, x + 44.0f, y + 7.0f, 28.0f, 28.0f, 8.0f,
                  row.enabled ? rgba(255, 238, 242, 255) : rgba(255, 241, 245, 249));
        drawIcon(g, row.icon, x + 58.0f, y + 21.0f, 15.0f,
                 row.enabled ? kIndigo : kInkFaint, 1.7f);
        text(g, row.name, x + 82.0f, y + 15.0f, 13.0f, row.enabled ? kInk : kInkFaint,
             false, 0, true);
        text(g, row.desc, x + 82.0f, y + 32.0f, 10.5f, kInkFaint, false, 0, true);
        drawToggle(g, x + w - 6.0f, y + rowH * 0.5f, row.enabled);
        pushHit(hits, id, x, y, w, rowH);
        y += rowH;
    }

    // ---- AI 配置 ----
    y += 10.0f;
    const bool hotAi = m.hoverId == kPanelAiConfig || m.pressId == kPanelAiConfig;
    fillRound(g, x, y, w, 46.0f, 10.0f, hotAi ? rgba(250, 251, 255, 255) : kWhite);
    strokeRound(g, x, y, w, 46.0f, 10.0f, hotAi ? kIndigoLine : kLine);
    fillRound(g, x + 8.0f, y + 9.0f, 28.0f, 28.0f, 8.0f, rgba(255, 238, 242, 255));
    drawIcon(g, kIconChat, x + 22.0f, y + 23.0f, 15.0f, kIndigo, 1.7f);
    text(g, L"AI 聊天服务", x + 46.0f, y + 16.0f, 13.0f, kInk, false, 0, true);
    text(g, m.aiConfigured ? L"已配置 · 可在 AI 聊天页对话" : L"未配置 · 填入 API Key 后可用",
         x + 46.0f, y + 33.0f, 10.5f, m.aiConfigured ? kSuccessText : kInkFaint, false, 0,
         true);
    drawButton(g, x + w - 74.0f, y + 8.0f, 62.0f, 30.0f, m.aiConfigured ? L"修改" : L"配置",
               BtnStyle::Primary, m.hoverId == kPanelAiConfig,
               m.pressId == kPanelAiConfig, 12.5f);
    pushHit(hits, kPanelAiConfig, x, y, w, 46.0f);

    // ---- 版本信息 ----
    y += 46.0f + 10.0f;
    fillRound(g, x, y, w, 40.0f, 10.0f, kSurface);
    drawIcon(g, kIconDashboard, x + 16.0f, y + 20.0f, 15.0f, kInkFaint, 1.6f);
    text(g, m.versionLine, x + 34.0f, y + 14.0f, 12.0f, kInk2, false, 0, true);
    text(g, L"github.com/SqzyProMax/DesktopPet", x + 34.0f, y + 30.0f, 9.5f, kInkFaint,
         false, 0, true);
}

// ---------------------------------------------------------------------------
// 点击涟漪（画在最上层，裁在卡片圆角内）
// ---------------------------------------------------------------------------
void drawRipple(Gdiplus::Graphics& g, const Gdiplus::GraphicsPath& clipPath, float x,
                float y, float t) {
    if (t < 0.0f || t > 1.0f) return;
    const float e = 1.0f - std::pow(1.0f - t, 3.0f);
    const float r = 12.0f + 40.0f * e;
    const BYTE a = static_cast<BYTE>((1.0f - t) * 130.0f);
    const Gdiplus::GraphicsState st = g.Save();
    g.SetClip(&clipPath);
    Gdiplus::SolidBrush fill(Gdiplus::Color(static_cast<BYTE>(a / 4), 99, 102, 241));
    g.FillEllipse(&fill, x - r, y - r, r * 2.0f, r * 2.0f);
    Gdiplus::Pen ring(Gdiplus::Color(a, 79, 70, 229), 2.4f - 1.6f * e);
    g.DrawEllipse(&ring, x - r, y - r, r * 2.0f, r * 2.0f);
    g.Restore(st);
}

}  // namespace

void renderQuickPanel(Gdiplus::Graphics& g, int& outWidth, int& outHeight,
                      const PanelModel& m, std::vector<PanelHit>& outHits) {
    outHits.clear();
    const float scale = uiScale();
    // 重要：本函数会被同一个 Graphics（面板的持久画布）反复调用。
    // 先把调用前的状态存起来，并从单位变换开始，结束时恢复，
    // 否则 ScaleTransform 会随每次重绘不断累积（1.5^n 倍放大）。
    const Gdiplus::GraphicsState outerState = g.Save();
    g.ResetTransform();
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    g.SetTextRenderingHint(Gdiplus::TextRenderingHintAntiAliasGridFit);
    g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality);

    const float cardX = kPad;
    const float cardY = kPad;
    const float cardH = cardHeight(m);
    const float designW = kCardW + kPad * 2.0f;
    const float designH = cardH + kPad * 2.0f;
    outWidth = static_cast<int>(std::lround(designW * scale));
    outHeight = static_cast<int>(std::lround(designH * scale));

    // 之后全部使用设计坐标绘制，由变换统一放大到物理像素
    if (scale != 1.0f) g.ScaleTransform(scale, scale);

    drawSoftShadow(g, cardX, cardY, kCardW, cardH, kCardR);

    Gdiplus::GraphicsPath cardPath;
    addRoundRect(cardPath, cardX, cardY, kCardW, cardH, kCardR);
    {
        Gdiplus::SolidBrush white(kWhite);
        g.FillPath(&white, &cardPath);
    }

    // 侧栏渐变、顶部浅色渐变与柔光装饰（裁在卡片圆角内）
    {
        const Gdiplus::GraphicsState st = g.Save();
        g.SetClip(&cardPath);
        // 顶部淡淡的蓝紫渐变，避免大面积纯白显得单调
        verticalGradient(g, cardX + kSideW, cardY, kCardW - kSideW, 120.0f,
                         rgba(255, 238, 242, 255), rgba(0, 255, 255, 255));
        // 右上角两枚柔光圆
        Gdiplus::SolidBrush glowBlue(rgba(34, 165, 180, 252));
        g.FillEllipse(&glowBlue, cardX + kCardW - 150.0f, cardY - 100.0f, 240.0f, 240.0f);
        Gdiplus::SolidBrush glowPink(rgba(26, 244, 114, 182));
        g.FillEllipse(&glowPink, cardX + kCardW - 70.0f, cardY - 34.0f, 150.0f, 150.0f);
        // 深靛蓝侧栏
        verticalGradient(g, cardX, cardY, kSideW, cardH, kSideTop, kSideBottom);
        Gdiplus::Pen sideLine(rgba(28, 255, 255, 255), 1.0f);
        g.DrawLine(&sideLine, cardX + kSideW - 0.5f, cardY, cardX + kSideW - 0.5f,
                   cardY + cardH);
        g.Restore(st);
    }
    {
        Gdiplus::Pen border(kLine, 1.0f);
        g.DrawPath(&border, &cardPath);
    }

    drawSidebar(g, m, cardX, cardY, cardH, outHits);
    drawHeader(g, m, cardX, cardY, outHits);

    switch (m.view) {
        case PanelView::Overview:
            drawOverview(g, m, cardX, cardY, outHits);
            break;
        case PanelView::Tasks:
            drawTasks(g, m, cardX, cardY, cardH, outHits);
            break;
        case PanelView::Focus:
            drawFocus(g, m, cardX, cardY, outHits);
            break;
        case PanelView::Word:
            drawWord(g, m, cardX, cardY, cardH, outHits);
            break;
        case PanelView::Tools:
            drawTools(g, m, cardX, cardY, cardH, outHits);
            break;
        case PanelView::Chat:
            drawChat(g, m, cardX, cardY, cardH, outHits);
            break;
        case PanelView::Settings:
            drawSettings(g, m, cardX, cardY, outHits);
            break;
    }

    // 点击涟漪画在最上层
    drawRipple(g, cardPath, m.rippleX, m.rippleY, m.rippleT);

    // 命中区域换算到物理像素
    for (PanelHit& h : outHits) {
        h.x *= scale;
        h.y *= scale;
        h.w *= scale;
        h.h *= scale;
    }
    g.Restore(outerState);
}

}  // namespace pet
