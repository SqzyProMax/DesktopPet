#include "QuickPanelUi.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cwchar>
#include <initializer_list>
#include <vector>

namespace pet {
namespace {

// ---------------------------------------------------------------------------
// 尺寸常量（窗口坐标，含四周阴影留白）
// ---------------------------------------------------------------------------
constexpr float kPad = 14.0f;       // 四周阴影留白
constexpr float kCardW = 560.0f;    // 卡片宽度
constexpr float kSideW = 132.0f;    // 左侧导航栏宽度
constexpr float kCardR = 14.0f;     // 卡片圆角
constexpr float kContentX = kSideW + 20.0f;       // 内容区左边界（相对卡片）
constexpr float kContentW = kCardW - kContentX - 20.0f;  // 内容区宽度 388
constexpr float kHeaderH = 76.0f;   // 页头高度（相对卡片顶）
constexpr float kMinCardH = 372.0f;

// ---------------------------------------------------------------------------
// 配色：中性灰阶 + 单一主色，克制、清晰
// ---------------------------------------------------------------------------
Gdiplus::Color rgba(BYTE a, int r, int g, int b) {
    return Gdiplus::Color(a, static_cast<BYTE>(r), static_cast<BYTE>(g),
                          static_cast<BYTE>(b));
}
const Gdiplus::Color kInk(255, 16, 24, 40);        // 主文字 #101828
const Gdiplus::Color kInk2(255, 52, 64, 84);       // 次文字 #344054
const Gdiplus::Color kInkSub(255, 102, 112, 133);  // 辅助 #667085
const Gdiplus::Color kInkFaint(255, 152, 162, 179);// 更弱 #98A2B3
const Gdiplus::Color kLine(255, 228, 231, 236);    // 边框 #E4E7EC
const Gdiplus::Color kLineSoft(255, 238, 240, 243);
const Gdiplus::Color kSurface(255, 249, 250, 251); // #F9FAFB
const Gdiplus::Color kSidebar(255, 248, 250, 252);// #F8FAFC
const Gdiplus::Color kHover(255, 245, 248, 255);   // #F5F8FF
const Gdiplus::Color kAccent(255, 37, 99, 235);    // #2563EB
const Gdiplus::Color kAccentDark(255, 29, 78, 216);// #1D4ED8
const Gdiplus::Color kAccentSoft(255, 239, 244, 255);  // #EFF4FF
const Gdiplus::Color kAccentLine(255, 191, 211, 255);  // #BFD3FF
const Gdiplus::Color kSuccess(255, 18, 183, 106);  // #12B76A
const Gdiplus::Color kSuccessSoft(255, 236, 253, 243); // #ECFDF3
const Gdiplus::Color kSuccessLine(255, 166, 244, 197); // #A6F4C5
const Gdiplus::Color kDanger(255, 240, 68, 56);    // #F04438

// ---------------------------------------------------------------------------
// 字体：优先 Microsoft YaHei UI（中文清晰度与字重最均衡）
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
                 Gdiplus::PointF(std::round(x), std::round(y)), &fmt, &brush);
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

void drawChevron(Gdiplus::Graphics& g, float cx, float cy, float dir,
                 const Gdiplus::Color& color, float scale = 1.0f) {
    Gdiplus::Pen pen(color, 1.6f);
    pen.SetStartCap(Gdiplus::LineCapRound);
    pen.SetEndCap(Gdiplus::LineCapRound);
    pen.SetLineJoin(Gdiplus::LineJoinRound);
    Gdiplus::PointF pts[3] = {{cx - 2.6f * dir * scale, cy - 5.0f * scale},
                              {cx + 2.4f * dir * scale, cy},
                              {cx - 2.6f * dir * scale, cy + 5.0f * scale}};
    g.DrawLines(&pen, pts, 3);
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
    fillRound(g, x, y, w, h, h * 0.5f, on ? kAccent : rgba(255, 208, 213, 221));
    const float kx = on ? x + w - 11.0f : x + 11.0f;
    Gdiplus::SolidBrush knob(rgba(255, 255, 255, 255));
    g.FillEllipse(&knob, kx - 8.0f, cy - 8.0f, 16.0f, 16.0f);
}

void drawCheckbox(Gdiplus::Graphics& g, float x, float y, float s, bool done) {
    if (done) {
        fillRound(g, x, y, s, s, 5.5f, kAccent);
        Gdiplus::Pen pen(rgba(255, 255, 255, 255), 2.0f);
        pen.SetStartCap(Gdiplus::LineCapRound);
        pen.SetEndCap(Gdiplus::LineCapRound);
        pen.SetLineJoin(Gdiplus::LineJoinRound);
        const float cx = x + s * 0.5f, cy = y + s * 0.5f;
        Gdiplus::PointF pts[3] = {{cx - 4.4f, cy + 0.2f},
                                  {cx - 1.3f, cy + 3.3f},
                                  {cx + 4.4f, cy - 3.2f}};
        g.DrawLines(&pen, pts, 3);
    } else {
        fillRound(g, x, y, s, s, 5.5f, rgba(255, 255, 255, 255));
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

// 主按钮 / 次按钮
enum class BtnStyle { Primary, Outline, Subtle };

void drawButton(Gdiplus::Graphics& g, float x, float y, float w, float h,
                const std::wstring& label, BtnStyle style, bool hovered,
                float fontSize = 13.0f, int icon = -1) {
    Gdiplus::Color textColor = kInk2;
    if (style == BtnStyle::Primary) {
        fillRound(g, x, y, w, h, 8.0f, hovered ? kAccentDark : kAccent);
        textColor = rgba(255, 255, 255, 255);
    } else if (style == BtnStyle::Outline) {
        fillRound(g, x, y, w, h, 8.0f,
                  hovered ? rgba(255, 249, 250, 251) : rgba(255, 255, 255, 255));
        strokeRound(g, x, y, w, h, 8.0f,
                    hovered ? rgba(255, 152, 162, 179) : rgba(255, 208, 213, 221), 1.0f);
    } else {
        fillRound(g, x, y, w, h, 8.0f, hovered ? rgba(255, 242, 244, 247) : kSurface);
        strokeRound(g, x, y, w, h, 8.0f, kLine, 1.0f);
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

// 节标题：小号加粗 + 右侧可选操作文字
void drawSectionTitle(Gdiplus::Graphics& g, float x, float y, const wchar_t* title,
                      float rightX = -1.0f, const std::wstring& rightText = L"",
                      const Gdiplus::Color& rightColor = kAccent) {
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
            h = 76.0f + 82.0f + 18.0f + 24.0f + 3.0f * 44.0f + 14.0f + 24.0f + 64.0f + 16.0f;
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
            h = 76.0f + 170.0f + 18.0f + 24.0f + 38.0f + 12.0f + 20.0f + 16.0f;
            break;
        case PanelView::Word:
            h = 76.0f + 200.0f + 12.0f + 36.0f + 16.0f + 4.0f + 10.0f + 16.0f + 14.0f;
            break;
        case PanelView::Tools:
            h = 76.0f + 3.0f * 76.0f + 2.0f * 10.0f + 14.0f + 16.0f + 12.0f;
            break;
    }
    return std::max(h, kMinCardH);
}

// 取要展示的任务：未完成优先，返回按展示顺序排列的 (原始下标, 是否完成)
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
// 侧栏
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
        strokeRound(g, ax, ay, aS, aS, 8.0f, kLine, 1.0f);
    } else {
        fillRound(g, ax, ay, aS, aS, 8.0f, kAccent);
        drawIcon(g, kIconApps, ax + aS * 0.5f, ay + aS * 0.5f, 16.0f,
                 rgba(255, 255, 255, 255), 2.0f);
    }
    text(g, L"桌宠助手", cardX + 51.0f, cardY + 25.0f, 13.5f, kInk, true, 0, true);
    text(g, L"v3.0 · 在线", cardX + 51.0f, cardY + 42.0f, 10.5f, kInkFaint, false, 0, true);

    Gdiplus::Pen divider(kLine, 1.0f);
    g.DrawLine(&divider, cardX + 14.0f, cardY + 62.5f, cardX + kSideW - 14.0f,
               cardY + 62.5f);

    // 导航项
    struct NavItem {
        int id;
        int icon;
        const wchar_t* label;
        PanelView view;
    };
    const NavItem items[5] = {
        {kPanelNavOverview, kIconDashboard, L"概览", PanelView::Overview},
        {kPanelNavTasks, kIconTasks, L"今日任务", PanelView::Tasks},
        {kPanelNavFocus, kIconTimer, L"专注提醒", PanelView::Focus},
        {kPanelNavWord, kIconBook, L"每日一词", PanelView::Word},
        {kPanelNavTools, kIconApps, L"快捷工具", PanelView::Tools},
    };
    int undone = 0;
    for (const PanelTask& t : m.tasks)
        if (!t.done) ++undone;

    float y = cardY + 74.0f;
    for (const NavItem& it : items) {
        const bool active = m.view == it.view;
        const bool hover = m.hoverId == it.id;
        if (active) {
            fillRound(g, cardX + 10.0f, y, kSideW - 20.0f, 40.0f, 8.0f, kAccentSoft);
            fillRound(g, cardX + 10.0f, y + 10.0f, 3.0f, 20.0f, 1.5f, kAccent);
        } else if (hover) {
            fillRound(g, cardX + 10.0f, y, kSideW - 20.0f, 40.0f, 8.0f,
                      rgba(255, 241, 245, 249));
        }
        const Gdiplus::Color fg = active ? kAccent : (hover ? kInk : kInkSub);
        drawIcon(g, it.icon, cardX + 32.0f, y + 20.0f, 18.0f, fg, active ? 1.9f : 1.7f);
        text(g, it.label, cardX + 50.0f, y + 20.0f, 13.0f, active ? kAccent : kInk2, active,
             0, true);
        if (it.view == PanelView::Tasks && undone > 0) {
            wchar_t buf[16]{};
            std::swprintf(buf, 16, L"%d", undone);
            const std::wstring b = buf;
            const float bw = std::max(18.0f, measure(g, b, 10.5f, true).Width + 10.0f);
            fillRound(g, cardX + kSideW - 22.0f - bw, y + 11.0f, bw, 18.0f, 9.0f,
                      active ? kAccent : rgba(255, 224, 234, 255));
            text(g, b, cardX + kSideW - 22.0f - bw * 0.5f, y + 20.0f, 10.5f,
                 active ? rgba(255, 255, 255, 255) : kAccent, true, 1, true);
        }
        pushHit(hits, it.id, cardX + 10.0f, y, kSideW - 20.0f, 40.0f);
        y += 44.0f;
    }

    // 侧栏底部：时钟 + 运行状态
    const float bottomY = cardY + cardH;
    g.DrawLine(&divider, cardX + 14.0f, bottomY - 70.5f, cardX + kSideW - 14.0f,
               bottomY - 70.5f);
    text(g, m.clock, cardX + 16.0f, bottomY - 45.0f, 19.0f, kInk, true, 0, true);
    Gdiplus::SolidBrush dot(kSuccess);
    g.FillEllipse(&dot, cardX + 16.0f, bottomY - 29.5f, 6.0f, 6.0f);
    wchar_t status[48]{};
    std::swprintf(status, 48, L"运行中 · 内存 %d%%", m.memPercent);
    text(g, status, cardX + 27.0f, bottomY - 26.0f, 10.5f, kInkSub, false, 0, true);
}

// ---------------------------------------------------------------------------
// 页头
// ---------------------------------------------------------------------------
void drawHeader(Gdiplus::Graphics& g, const PanelModel& m, float cardX, float cardY) {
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
    }
    text(g, title, x, cy, 20.0f, kInk, true, 0, true);
    text(g, sub, x, subY, 12.5f, kInkSub, false, 0, true);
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
    const float cy = y + h * 0.5f;

    if (hoverCheck || hoverGo) {
        fillRound(g, x, y, w, h, 8.0f, kHover);
    }

    // 打勾圆圈 / 方框
    drawCheckbox(g, x + 8.0f, cy - 10.0f, 20.0f, t.done);

    // 右侧「去做」按钮
    const float goW = 62.0f, goH = 28.0f;
    const float goX = x + w - 8.0f - goW;
    fillRound(g, goX, cy - goH * 0.5f, goW, goH, 7.0f,
              hoverGo ? kAccent : (t.done ? rgba(255, 249, 250, 251) : rgba(255, 255, 255, 255)));
    strokeRound(g, goX, cy - goH * 0.5f, goW, goH, 7.0f,
                hoverGo ? kAccent : kAccentLine, 1.0f);
    const Gdiplus::Color goFg = hoverGo ? rgba(255, 255, 255, 255) : kAccent;
    text(g, L"去做", goX + 24.0f, cy, 12.5f, goFg, true, 1, true);
    drawIcon(g, kIconArrowRight, goX + 46.0f, cy, 11.0f, goFg, 2.2f);

    // 动作标签
    float textRight = goX - 8.0f;
    const wchar_t* tag = actionTag(t.action);
    if (tag != nullptr) {
        const std::wstring tagStr = tag;
        const float tagW = measure(g, tagStr, 11.0f, true).Width + 12.0f;
        const float tagX = textRight - tagW;
        fillRound(g, tagX, cy - 10.0f, tagW, 20.0f, 5.0f,
                  hoverGo ? rgba(255, 230, 238, 255) : rgba(255, 242, 244, 247));
        text(g, tagStr, tagX + tagW * 0.5f, cy, 11.0f, kInk2, true, 1, true);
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

    // 点击区域：按钮 -> 打勾 -> 行内文本（也触发去做）
    pushHit(hits, goId, goX, cy - goH * 0.5f, goW, goH);
    pushHit(hits, goId, x + 38.0f, y, std::max(10.0f, goX - 40.0f - x), h);
    pushHit(hits, checkId, x, y, 38.0f, h);
}

// ---------------------------------------------------------------------------
// 概览页
// ---------------------------------------------------------------------------
void drawStatCard(Gdiplus::Graphics& g, const PanelModel& m, int id, float x, float y,
                  float w, float h, const wchar_t* label, const std::wstring& value,
                  const Gdiplus::Color& valueColor, float barFrac, const wchar_t* hint,
                  std::vector<PanelHit>& hits) {
    const bool hover = m.hoverId == id;
    fillRound(g, x, y, w, h, 10.0f, hover ? kHover : rgba(255, 255, 255, 255));
    strokeRound(g, x, y, w, h, 10.0f, hover ? kAccentLine : kLine, 1.0f);

    text(g, label, x + 12.0f, y + 18.0f, 11.5f, kInkSub, false, 0, true);
    text(g, value, x + 12.0f, y + 42.0f, 21.0f, valueColor, true, 0, true);
    if (barFrac >= 0.0f) {
        const float bx = x + 12.0f, by = y + 64.0f, bw = w - 24.0f, bh = 5.0f;
        fillRound(g, bx, by, bw, bh, bh * 0.5f, rgba(255, 232, 236, 241));
        if (barFrac > 0.001f) {
            fillRound(g, bx, by, std::max(bh, bw * std::min(1.0f, barFrac)), bh, bh * 0.5f,
                      valueColor);
        }
    } else if (hint != nullptr) {
        text(g, hint, x + 12.0f, y + 66.0f, 11.0f, kInkFaint, false, 0, true);
    }
    pushHit(hits, id, x, y, w, h);
}

void drawQuickEntry(Gdiplus::Graphics& g, const PanelModel& m, int id, int icon,
                    const wchar_t* label, float x, float y, float w, float h,
                    std::vector<PanelHit>& hits) {
    const bool hover = m.hoverId == id;
    fillRound(g, x, y, w, h, 10.0f, hover ? kHover : rgba(255, 255, 255, 255));
    strokeRound(g, x, y, w, h, 10.0f, hover ? kAccentLine : kLine, 1.0f);
    drawIcon(g, icon, x + w * 0.5f, y + 23.0f, 22.0f, hover ? kAccent : kInk2, 1.7f);
    text(g, label, x + w * 0.5f, y + 48.0f, 12.5f, hover ? kAccent : kInk2, false, 1, true);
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

    // ---- 统计卡 ----
    float y = cardY + 76.0f;
    const float gap = 8.0f;
    const float cw = (w - gap * 2.0f) / 3.0f;
    {
        wchar_t buf[32]{};
        std::swprintf(buf, 32, L"%d / %d", done, total);
        const float frac = total > 0 ? static_cast<float>(done) / static_cast<float>(total)
                                     : 0.0f;
        drawStatCard(g, m, kPanelStatTasks, x, y, cw, 82.0f, L"今日待办", buf, kAccent,
                     frac, nullptr, hits);
    }
    {
        std::wstring val;
        float frac = -1.0f;
        const wchar_t* hint = L"番茄工作法";
        if (m.focusOn) {
            val = formatSeconds(m.focusRemainSec);
            frac = m.focusTotalSec > 0
                       ? static_cast<float>(m.focusRemainSec) /
                             static_cast<float>(m.focusTotalSec)
                       : 0.0f;
        } else {
            val = L"未开始";
            hint = L"25 分钟一轮";
        }
        drawStatCard(g, m, kPanelStatFocus, x + cw + gap, y, cw, 82.0f, L"专注计时", val,
                     m.focusOn ? kAccent : kInk, frac, hint, hits);
    }
    {
        wchar_t buf[32]{};
        std::swprintf(buf, 32, L"%d / %d", m.knownCount, m.wordTotal);
        const float frac = m.wordTotal > 0
                               ? static_cast<float>(m.knownCount) /
                                     static_cast<float>(m.wordTotal)
                               : 0.0f;
        drawStatCard(g, m, kPanelStatWord, x + (cw + gap) * 2.0f, y, cw, 82.0f,
                     L"每日一词", buf, kSuccess, frac, nullptr, hits);
    }

    // ---- 今日待办 ----
    y += 82.0f + 18.0f;
    drawSectionTitle(g, x, y + 8.0f, L"今日待办", x + w, L"查看全部 ›", kAccent);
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
    y = cardY + 76.0f + 82.0f + 18.0f + 24.0f + 3.0f * 44.0f;

    // ---- 快捷入口 ----
    y += 14.0f;
    drawSectionTitle(g, x, y + 8.0f, L"快捷入口");
    y += 24.0f;
    const float qw = (w - 3.0f * gap) / 4.0f;
    drawQuickEntry(g, m, kPanelQuickWeChat, kIconChat, L"微信", x, y, qw, 64.0f, hits);
    drawQuickEntry(g, m, kPanelQuickBrowser, kIconGlobe, L"浏览器", x + (qw + gap), y, qw,
                   64.0f, hits);
    drawQuickEntry(g, m, kPanelQuickNotepad, kIconNote, L"记事本", x + (qw + gap) * 2.0f,
                   y, qw, 64.0f, hits);
    drawQuickEntry(g, m, kPanelQuickCalc, kIconCalc, L"计算器", x + (qw + gap) * 3.0f, y,
                   qw, 64.0f, hits);
}

// ---------------------------------------------------------------------------
// 今日任务页
// ---------------------------------------------------------------------------
void drawTasks(Gdiplus::Graphics& g, const PanelModel& m, float cardX, float cardY,
               float cardH, std::vector<PanelHit>& hits) {
    const float x = cardX + kContentX;
    const float w = kContentW;

    if (m.hoverId == kPanelEditTasks) {
        fillRound(g, x + w - 92.0f, cardY + 32.0f - 15.0f, 92.0f, 30.0f, 8.0f, kHover);
        strokeRound(g, x + w - 92.0f, cardY + 32.0f - 15.0f, 92.0f, 30.0f, 8.0f, kAccentLine);
    } else {
        fillRound(g, x + w - 92.0f, cardY + 32.0f - 15.0f, 92.0f, 30.0f, 8.0f,
                  rgba(255, 255, 255, 255));
        strokeRound(g, x + w - 92.0f, cardY + 32.0f - 15.0f, 92.0f, 30.0f, 8.0f, kLine);
    }
    text(g, L"编辑清单", x + w - 46.0f, cardY + 32.0f, 12.5f, kInk2, true, 1, true);
    pushHit(hits, kPanelEditTasks, x + w - 94.0f, cardY + 16.0f, 96.0f, 32.0f);

    int done = 0;
    for (const PanelTask& t : m.tasks)
        if (t.done) ++done;
    const int total = static_cast<int>(m.tasks.size());

    // 进度卡
    float y = cardY + 76.0f;
    fillRound(g, x, y, w, 46.0f, 10.0f, rgba(255, 249, 250, 251));
    strokeRound(g, x, y, w, 46.0f, 10.0f, kLine);
    wchar_t buf[48]{};
    std::swprintf(buf, 48, L"已完成 %d / %d", done, total);
    text(g, buf, x + 14.0f, y + 23.0f, 13.5f, kInk2, true, 0, true);
    const float pbW = 150.0f, pbH = 6.0f;
    const float pbX = x + w - 14.0f - 40.0f - pbW;
    fillRound(g, pbX, y + 23.0f - pbH * 0.5f, pbW, pbH, 3.0f, rgba(255, 232, 236, 241));
    const float frac = total > 0 ? static_cast<float>(done) / static_cast<float>(total)
                                 : 0.0f;
    if (frac > 0.001f) {
        fillRound(g, pbX, y + 23.0f - pbH * 0.5f, std::max(pbH, pbW * frac), pbH, 3.0f,
                  frac >= 1.0f ? kSuccess : kAccent);
    }
    wchar_t pct[16]{};
    std::swprintf(pct, 16, L"%d%%", static_cast<int>(frac * 100.0f + 0.5f));
    text(g, pct, x + w - 14.0f, y + 23.0f, 12.5f, kInkSub, true, 2, true);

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
    const bool hoverEdit = m.hoverId == kPanelEditTasks;
    fillRound(g, x, y, w, 40.0f, 9.0f, hoverEdit ? kAccentSoft : kSurface);
    {
        Gdiplus::GraphicsPath p;
        addRoundRect(p, x + 0.5f, y + 0.5f, w - 1.0f, 39.0f, 9.0f);
        Gdiplus::Pen pen(hoverEdit ? kAccentLine : kLine, 1.0f);
        pen.SetDashStyle(Gdiplus::DashStyleDash);
        g.DrawPath(&pen, &p);
    }
    drawIcon(g, kIconPlus, x + w * 0.5f - 64.0f, y + 20.0f, 14.0f,
             hoverEdit ? kAccent : kInkSub, 2.0f);
    text(g, L"新建 / 编辑任务清单", x + w * 0.5f + 8.0f, y + 20.0f, 13.0f,
         hoverEdit ? kAccent : kInk2, true, 1, true);
    pushHit(hits, kPanelEditTasks, x, y, w, 40.0f);
    y += 40.0f;

    text(g, L"行尾加 |focus / |word / |wechat / |water / |browse 可指定「去做」动作", x + 2.0f,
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
    fillRound(g, x, y, w, 170.0f, 10.0f, rgba(255, 255, 255, 255));
    strokeRound(g, x, y, w, 170.0f, 10.0f, kLine);

    // 圆环
    const float rcx = x + 68.0f, rcy = y + 85.0f;
    constexpr float r = 46.0f;
    const float ringW = 8.0f;
    Gdiplus::Pen track(rgba(255, 234, 238, 243), ringW);
    g.DrawEllipse(&track, rcx - r, rcy - r, r * 2.0f, r * 2.0f);
    if (m.focusOn) {
        const float frac = m.focusTotalSec > 0
                               ? std::clamp(static_cast<float>(m.focusRemainSec) /
                                                static_cast<float>(m.focusTotalSec),
                                            0.0f, 1.0f)
                               : 0.0f;
        if (frac > 0.003f) {
            Gdiplus::Pen arc(kAccent, ringW);
            arc.SetStartCap(Gdiplus::LineCapRound);
            arc.SetEndCap(Gdiplus::LineCapRound);
            g.DrawArc(&arc, rcx - r, rcy - r, r * 2.0f, r * 2.0f, -90.0f, 360.0f * frac);
        }
    }
    text(g, formatSeconds(m.focusOn ? m.focusRemainSec : m.focusTotalSec), rcx,
         rcy - 4.0f, 20.0f, kInk, true, 1, true);
    text(g, m.focusOn ? L"专注中" : L"准备开始", rcx, rcy + 17.0f, 11.5f,
         m.focusOn ? kAccent : kInkFaint, false, 1, true);

    // 右侧：主按钮 + 两个开关
    const float rx = x + 138.0f;
    const float rightX = x + w - 14.0f;
    const bool hoverToggle = m.hoverId == kPanelFocusToggle;
    if (m.focusOn) {
        fillRound(g, rx, y + 18.0f, 122.0f, 34.0f, 8.0f,
                  hoverToggle ? rgba(255, 254, 242, 242) : rgba(255, 255, 255, 255));
        strokeRound(g, rx, y + 18.0f, 122.0f, 34.0f, 8.0f, kDanger, 1.2f);
        text(g, L"结束专注", rx + 61.0f, y + 35.0f, 13.5f, kDanger, true, 1, true);
    } else {
        fillRound(g, rx, y + 18.0f, 122.0f, 34.0f, 8.0f,
                  hoverToggle ? kAccentDark : kAccent);
        drawIcon(g, kIconTimer, rx + 28.0f, y + 35.0f, 14.0f, rgba(255, 255, 255, 255),
                 2.0f);
        text(g, L"开始专注", rx + 70.0f, y + 35.0f, 13.5f, rgba(255, 255, 255, 255), true,
             1, true);
    }
    pushHit(hits, kPanelFocusToggle, rx, y + 18.0f, 122.0f, 34.0f);
    text(g, L"25 分钟一轮 · 结束用气泡提醒", rx, y + 68.0f, 11.5f, kInkSub, false, 0, true);

    // 喝水提醒
    const float row1 = y + 100.0f;
    if (m.hoverId == kPanelWater) {
        fillRound(g, rx - 8.0f, row1 - 17.0f, rightX - rx + 8.0f, 34.0f, 7.0f, kHover);
    }
    drawIcon(g, kIconDroplet, rx + 8.0f, row1, 16.0f, kInkSub, 1.6f);
    text(g, L"喝水提醒", rx + 24.0f, row1, 13.5f, kInk, false, 0, true);
    text(g, L"每 45 分钟", rx + 88.0f, row1, 11.5f, kInkSub, false, 0, true);
    drawToggle(g, rightX, row1, m.waterOn);
    pushHit(hits, kPanelWater, rx - 8.0f, row1 - 17.0f, rightX - rx + 8.0f, 34.0f);

    // 久坐提醒
    const float row2 = y + 138.0f;
    if (m.hoverId == kPanelSit) {
        fillRound(g, rx - 8.0f, row2 - 17.0f, rightX - rx + 8.0f, 34.0f, 7.0f, kHover);
    }
    drawIcon(g, kIconPulse, rx + 8.0f, row2, 16.0f, kInkSub, 1.6f);
    text(g, L"久坐提醒", rx + 24.0f, row2, 13.5f, kInk, false, 0, true);
    text(g, L"每 60 分钟", rx + 88.0f, row2, 11.5f, kInkSub, false, 0, true);
    drawToggle(g, rightX, row2, m.sitOn);
    pushHit(hits, kPanelSit, rx - 8.0f, row2 - 17.0f, rightX - rx + 8.0f, 34.0f);

    // ---- 临时提醒 ----
    y += 170.0f + 18.0f;
    drawSectionTitle(g, x, y + 8.0f, L"临时提醒");
    if (m.quickRemainSec > 0) {
        text(g, L"已设置 · 剩 " + formatSeconds(m.quickRemainSec), x + w, y + 8.0f, 12.0f,
             kAccent, false, 2, true);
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
        drawButton(g, bx, y, bw, 38.0f, labels[i], BtnStyle::Outline,
                   m.hoverId == ids[i], 13.0f);
        pushHit(hits, ids[i], bx, y, bw, 38.0f);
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
        drawPill(g, x + w, cardY + 32.0f, buf, kAccentSoft, kAccent, 11.5f, 22.0f);
    }

    float y = cardY + 76.0f;
    fillRound(g, x, y, w, 200.0f, 10.0f, rgba(255, 255, 255, 255));
    strokeRound(g, x, y, w, 200.0f, 10.0f, kLine);

    text(g, L"WORD OF THE DAY", x + 20.0f, y + 22.0f, 10.0f, kInkFaint, true, 0, true);
    if (m.wordKnownNow) {
        drawPill(g, x + w - 18.0f, y + 22.0f, L"已掌握", kSuccessSoft, kSuccess, 11.0f, 20.0f);
    }
    text(g, m.word, x + 20.0f, y + 54.0f, 30.0f, kInk, true, 0, true);
    text(g, m.phonetic, x + 20.0f, y + 84.0f, 13.0f, kInkSub, false, 0, true);

    Gdiplus::Pen sep(kLine, 1.0f);
    g.DrawLine(&sep, x + 20.0f, y + 102.5f, x + w - 20.0f, y + 102.5f);

    text(g, m.meaning, x + 20.0f, y + 124.0f, 15.0f, kInk, true, 0, true);

    fillRound(g, x + 20.0f, y + 142.0f, 2.5f, 24.0f, 1.25f, kAccentLine);
    text(g, ellipsize(g, m.example, 12.5f, false, w - 52.0f), x + 30.0f, y + 154.0f, 12.5f,
         kInk2, false, 0, true);
    text(g, L"内置词库 · 每日一词", x + 20.0f, y + 184.0f, 11.0f, kInkFaint, false, 0, true);

    // 按钮行
    y += 200.0f + 12.0f;
    drawButton(g, x, y, 88.0f, 36.0f, L"换一个", BtnStyle::Outline,
               m.hoverId == kPanelWordNext, 13.0f, kIconRefresh);
    pushHit(hits, kPanelWordNext, x, y, 88.0f, 36.0f);

    if (m.wordKnownNow) {
        fillRound(g, x + 98.0f, y, 100.0f, 36.0f, 8.0f, kSuccessSoft);
        strokeRound(g, x + 98.0f, y, 100.0f, 36.0f, 8.0f, kSuccessLine, 1.0f);
        drawIcon(g, kIconCheck, x + 98.0f + 26.0f, y + 18.0f, 14.0f, kSuccess, 2.2f);
        text(g, L"已掌握", x + 98.0f + 62.0f, y + 18.0f, 13.0f, kSuccess, true, 1, true);
    } else {
        drawButton(g, x + 98.0f, y, 100.0f, 36.0f, L"标记已掌握", BtnStyle::Primary,
                   m.hoverId == kPanelWordKnown, 13.0f);
    }
    pushHit(hits, kPanelWordKnown, x + 98.0f, y, 100.0f, 36.0f);

    // 图标按钮：查词典 / 复制
    const float ibx2 = x + w - 36.0f;
    const float ibx1 = ibx2 - 42.0f;
    auto iconButton = [&](float bx, int id, int icon) {
        const bool hov = m.hoverId == id;
        fillRound(g, bx, y, 36.0f, 36.0f, 8.0f, hov ? kHover : rgba(255, 255, 255, 255));
        strokeRound(g, bx, y, 36.0f, 36.0f, 8.0f, hov ? kAccentLine : kLine, 1.0f);
        drawIcon(g, icon, bx + 18.0f, y + 18.0f, 16.0f, hov ? kAccent : kInkSub, 1.8f);
        pushHit(hits, id, bx, y, 36.0f, 36.0f);
    };
    iconButton(ibx1, kPanelWordCopy, kIconCopy);
    iconButton(ibx2, kPanelWordLookup, kIconExternal);

    // 词库进度
    y += 36.0f + 16.0f;
    fillRound(g, x, y, w, 4.0f, 2.0f, rgba(255, 232, 236, 241));
    const float frac = m.wordTotal > 0
                           ? std::clamp(static_cast<float>(m.knownCount) /
                                            static_cast<float>(m.wordTotal),
                                        0.0f, 1.0f)
                           : 0.0f;
    if (frac > 0.001f) {
        fillRound(g, x, y, std::max(4.0f, w * frac), 4.0f, 2.0f, kSuccess);
    }
    wchar_t buf[64]{};
    std::swprintf(buf, 64, L"词库进度 %d%% · 复制与查词都只差一次点击", (int)(frac * 100.0f + 0.5f));
    text(g, buf, x, y + 18.0f, 11.5f, kInkFaint, false, 0, true);
    (void)cardH;
}

// ---------------------------------------------------------------------------
// 快捷工具页
// ---------------------------------------------------------------------------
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
        const bool hover = m.hoverId == id;
        fillRound(g, bx, by, cw, ch, 10.0f, hover ? kHover : rgba(255, 255, 255, 255));
        strokeRound(g, bx, by, cw, ch, 10.0f, hover ? kAccentLine : kLine, 1.0f);
        drawIcon(g, tools[i].icon, bx + cw * 0.5f, by + 26.0f, 22.0f,
                 hover ? kAccent : kInk2, 1.7f);
        text(g, tools[i].name, bx + cw * 0.5f, by + 54.0f, 12.5f,
             hover ? kAccent : kInk2, false, 1, true);
        pushHit(hits, id, bx, by, cw, ch);
    }

    const float yEnd = y + 3.0f * ch + 2.0f * gap + 14.0f;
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

}  // namespace

void renderQuickPanel(Gdiplus::Graphics& g, int& outWidth, int& outHeight,
                      const PanelModel& m, std::vector<PanelHit>& outHits) {
    outHits.clear();
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    g.SetTextRenderingHint(Gdiplus::TextRenderingHintAntiAliasGridFit);
    g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality);

    const float cardX = kPad;
    const float cardY = kPad;
    const float cardH = cardHeight(m);
    outWidth = static_cast<int>(std::lround(kCardW + kPad * 2.0f));
    outHeight = static_cast<int>(std::lround(cardH + kPad * 2.0f));

    drawSoftShadow(g, cardX, cardY, kCardW, cardH, kCardR);

    Gdiplus::GraphicsPath cardPath;
    addRoundRect(cardPath, cardX, cardY, kCardW, cardH, kCardR);
    {
        Gdiplus::SolidBrush white(rgba(255, 255, 255, 255));
        g.FillPath(&white, &cardPath);
    }

    // 侧栏底色与分隔线（裁在卡片圆角内）
    {
        const Gdiplus::GraphicsState st = g.Save();
        g.SetClip(&cardPath);
        Gdiplus::SolidBrush side(kSidebar);
        g.FillRectangle(&side, cardX, cardY, kSideW, cardH);
        Gdiplus::Pen sep(kLine, 1.0f);
        g.DrawLine(&sep, cardX + kSideW - 0.5f, cardY, cardX + kSideW - 0.5f, cardY + cardH);
        g.Restore(st);
    }
    {
        Gdiplus::Pen border(kLine, 1.0f);
        g.DrawPath(&border, &cardPath);
    }

    drawSidebar(g, m, cardX, cardY, cardH, outHits);
    drawHeader(g, m, cardX, cardY);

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
    }
}

}  // namespace pet
