#include "QuickPanelUi.h"

#include "PetProfile.h"
#include "UiScale.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cwchar>
#include <initializer_list>
#include <map>
#include <memory>
#include <vector>

namespace pet {
namespace {

// ---------------------------------------------------------------------------
// 尺寸常量（设计坐标；实际像素由 uiScale 放大）
// 自由变换：卡片尺寸由用户拖拽边缘/角落决定，布局随尺寸连续自适应
// ---------------------------------------------------------------------------
float kPad = 14.0f;       // 四周阴影留白（固定）
constexpr float kCardR = 14.0f;  // 卡片圆角
float kCardW = 560.0f;    // 卡片宽度（用户拖拽决定）
float kUserCardH = 480.0f;  // 用户拖拽的卡片高度（实际高度会取 max(内容最小高)）
float kSideW = 132.0f;    // 左侧导航栏宽度（窄卡收成图标栏）
float kContentX = kSideW + 20.0f;  // 内容区左边界（相对卡片）
float kContentW = kCardW - kContentX - 20.0f;  // 内容区宽度
float gCardH = 480.0f;    // 本次渲染的卡片实际高度（cardHeight 计算后缓存）

// 尺寸上下限（design 单位）
constexpr float kCardWMin = 400.0f, kCardWMax = 900.0f;
constexpr float kCardHMin = 340.0f, kCardHMax = 1000.0f;

bool compactSide();   // 窄卡：侧栏收成图标栏（定义在下方）
void applyLayout();   // 按当前卡片宽度重算侧栏/内容区常量

// 按用户尺寸重算布局常量（renderQuickPanel 每次绘制前调用）
void applyLayout() {
    const bool compact = compactSide();
    kSideW = compact ? 56.0f : kCardW >= 620.0f ? 150.0f : 132.0f;
    const float inset = compact ? 14.0f : kCardW >= 620.0f ? 24.0f : 20.0f;
    kContentX = kSideW + inset;
    kContentW = kCardW - kContentX - inset;
}

// ---- 尺寸自适应的内容开关与尺寸（绘制与 cardHeight 共用，保证两者一致） ----
bool compactSide() { return kCardW < 520.0f; }  // 窄卡：侧栏收成图标栏
float headerH() {  // 页头高度：窄卡无副标题
    return compactSide() ? 60.0f : 76.0f;
}
float statCardH() {  // 概览统计卡高度：宽卡更高、信息更舒展
    return kCardW >= 620.0f ? 88.0f : 82.0f;
}
float taskRowH() { return 46.0f; }  // 任务行高固定，高度变化体现在行数上
float focusCardH() { return 206.0f; }  // 专注页顶部卡片：圆环 + 时长选择 + 两个提醒 + 提示音
bool showHeaderSub() { return !compactSide(); }    // 页头副标题
bool showSideLabels() { return !compactSide(); }   // 侧栏导航文字
bool showSideDate() { return !compactSide(); }     // 侧栏日期 + 大时钟
bool showSideStatus() { return !compactSide(); }   // 侧栏底部状态行
bool showTasksTip() { return kCardW >= 500.0f; }   // 任务页底部提示
bool showWordProgress() { return kCardW >= 500.0f; }  // 单词页底部词库进度
bool showToolsStatus() { return !compactSide(); }  // 工具页底部系统状态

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

// 字体缓存：Gdiplus::Font 构造要做字体匹配（较贵），一帧要画几百段文字，
// 全部按「字号 × 粗细」缓存起来，渲染热路径省掉这一大截
struct FontKey {
    int size;  // 0.25px 精度
    bool bold;
    bool operator<(const FontKey& o) const {
        return size != o.size ? size < o.size : (!bold && o.bold);
    }
};

std::map<FontKey, std::unique_ptr<Gdiplus::Font>>& fontCache() {
    static std::map<FontKey, std::unique_ptr<Gdiplus::Font>> cache;
    return cache;
}

const Gdiplus::Font* cachedFont(float size, bool bold) {
    auto& cache = fontCache();
    const FontKey key{static_cast<int>(std::lround(size * 4.0f)), bold};
    auto it = cache.find(key);
    if (it == cache.end()) {
        it = cache
                 .emplace(key,
                          std::make_unique<Gdiplus::Font>(
                              uiFamily(), size,
                              bold ? Gdiplus::FontStyleBold : Gdiplus::FontStyleRegular,
                              Gdiplus::UnitPixel))
                 .first;
    }
    return it->second.get();
}

// 把设计坐标吸附到物理像素网格上，避免高 DPI 下文字落在半个像素上发虚
float snap(float v) {
    return static_cast<float>(std::lround(v * uiScale())) / uiScale();
}

void text(Gdiplus::Graphics& g, const std::wstring& s, float x, float y, float size,
          const Gdiplus::Color& color, bool bold = false, int align = 0,
          bool vcenter = true) {
    if (s.empty()) return;
    const Gdiplus::Font* font = cachedFont(size, bold);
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
    g.DrawString(s.c_str(), static_cast<INT>(s.size()), font,
                 Gdiplus::PointF(snap(x), snap(y)), &fmt, &brush);
}

Gdiplus::SizeF measure(Gdiplus::Graphics& g, const std::wstring& s, float size,
                       bool bold = false) {
    const Gdiplus::Font* font = cachedFont(size, bold);
    Gdiplus::StringFormat fmt;
    fmt.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap |
                       Gdiplus::StringFormatFlagsNoClip |
                       Gdiplus::StringFormatFlagsMeasureTrailingSpaces);
    Gdiplus::RectF bound;
    g.MeasureString(s.c_str(), static_cast<INT>(s.size()), font,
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
        case kIconGear: {
            circle(7.4f, 7.4f, 9.2f, 9.2f);
            circle(10.3f, 10.3f, 3.4f, 3.4f);
            for (int i = 0; i < 8; ++i) {
                const float a = static_cast<float>(i) * 0.78539816f;
                const float c = std::cos(a), sn = std::sin(a);
                line(12.0f + 5.9f * c, 12.0f + 5.9f * sn, 12.0f + 7.9f * c,
                     12.0f + 7.9f * sn);
            }
            break;
        }
        case kIconBell:
            // 铃铛：顶部小环 + 钟形 + 底边 + 铃舌
            g.DrawEllipse(&pen, X(10.4f), Y(3.0f), 3.2f * k, 3.2f * k);
            poly({P(6.2f, 16.6f), P(7.0f, 9.2f), P(9.0f, 6.6f), P(12.0f, 5.8f),
                  P(15.0f, 6.6f), P(17.0f, 9.2f), P(17.8f, 16.6f)});
            line(4.6f, 16.6f, 19.4f, 16.6f);
            poly({P(10.4f, 19.2f), P(12.0f, 20.3f), P(13.6f, 19.2f)});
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
// 卡片高度：内容最小高度与用户拖拽高度取大（与各页绘制共用同一套推导）
// 各页最小高按「1 行待办 / 核心区块」估算，保证内容永远放得下
// ---------------------------------------------------------------------------
bool showQuickReminders() {  // 专注页临时提醒：高度富余时才显示（打卡永远保留）
    return gCardH - headerH() - focusCardH() - 18.0f - (24.0f + 44.0f + 16.0f) >=
           24.0f + 38.0f + 14.0f;
}

// 概览页布局推导：行数优先，剩余空间依次给快捷入口、系统状态条
void layoutOverview(const PanelModel& m, int& rows, bool& quick, bool& sys) {
    const float banner = m.countdownLine.empty() ? 0.0f : 48.0f;
    const float fixed = headerH() + banner + statCardH() + 18.0f + 24.0f + 16.0f;
    const float avail = gCardH - fixed;
    rows = static_cast<int>((avail + 4.0f) / (taskRowH() + 4.0f));
    rows = std::clamp(rows, 1, 8);
    float used = static_cast<float>(rows) * taskRowH();
    quick = false;
    sys = false;
    if (avail - used >= 14.0f + 24.0f + 64.0f) {  // 快捷入口整块 102
        quick = true;
        used += 102.0f;
    }
    if (kCardW >= 600.0f && avail - used >= 12.0f + 30.0f) {  // 系统状态条 42
        sys = true;
    }
}

// 任务页行数推导
int layoutTasksRows() {
    const float avail = gCardH - headerH() - 46.0f - 12.0f - 40.0f - 12.0f -
                        (showTasksTip() ? 30.0f : 8.0f);
    return std::clamp(static_cast<int>((avail + 4.0f) / (taskRowH() + 4.0f)), 1, 8);
}

float cardHeight(const PanelModel& m) {
    float minH = kCardHMin;
    switch (m.view) {
        case PanelView::Overview: {
            const float banner = m.countdownLine.empty() ? 0.0f : 48.0f;
            minH = headerH() + banner + statCardH() + 18.0f + 24.0f + taskRowH() + 16.0f;
            break;
        }
        case PanelView::Tasks:
            minH = headerH() + 46.0f + 12.0f + taskRowH() + 12.0f + 40.0f +
                   (showTasksTip() ? 30.0f : 8.0f);
            break;
        case PanelView::Focus:
            minH = headerH() + focusCardH() + 18.0f + 24.0f + 44.0f + 16.0f;
            break;
        case PanelView::Word:
            minH = headerH() + 200.0f + 12.0f + 36.0f + 12.0f;
            break;
        case PanelView::Tools: {
            // 内置 13 个 + 自定义入口 + 「添加入口」，4 列铺满
            const float ch = kCardW >= 620.0f ? 84.0f : 76.0f;
            const size_t tiles = 13 + m.shortcuts.size() + 1;
            const size_t rows = (tiles + 3) / 4;
            minH = headerH() + static_cast<float>(rows) * ch +
                   static_cast<float>(rows - 1) * 10.0f + 12.0f +
                   (showToolsStatus() ? 14.0f + 16.0f + 12.0f : 0.0f);
            break;
        }
    }
    gCardH = std::max(std::max(minH, kCardHMin), kUserCardH);
    return gCardH;
}

// ---------------------------------------------------------------------------
// 侧栏：深靛蓝渐变 + 白色文字 + 高亮选中
// 紧凑档收窄成图标栏：只留头像、5 个导航图标（带徽章）、小时钟和齿轮
// ---------------------------------------------------------------------------
void drawSidebar(Gdiplus::Graphics& g, const PanelModel& m, float cardX, float cardY,
                 float cardH, std::vector<PanelHit>& hits) {
    const bool compact = compactSide();

    // 品牌区：紧凑只留居中头像；标准/展开头像 + 名称 + 版本
    constexpr float aS = 28.0f;
    const float ax = compact ? cardX + (kSideW - aS) * 0.5f : cardX + 16.0f;
    const float ay = compact ? cardY + 14.0f : cardY + 16.0f;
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
    if (!compact) {
        text(g, L"桌宠助手", cardX + 51.0f, cardY + 25.0f, 13.5f, kWhite, true, 0, true);
        // C1 相伴天数：版本行换成「相伴 N 天」——比版本号更有温度
        text(g, L"♥ 相伴 " + std::to_wstring(PetProfile::instance().daysTogether()) +
                    L" 天",
             cardX + 51.0f, cardY + 42.0f, 10.0f, kSideMuted, false, 0,
             true);
    }

    Gdiplus::Pen divider(kSideLine, 1.0f);
    const float divY = compact ? cardY + 50.0f : cardY + 62.5f;
    g.DrawLine(&divider, cardX + 14.0f, divY, cardX + kSideW - 14.0f, divY);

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

    float y = compact ? cardY + 62.0f : cardY + 74.0f;
    for (const NavItem& it : items) {
        const bool active = m.view == it.view;
        const bool hover = m.hoverId == it.id;
        const bool pressed = m.pressId == it.id;
        if (active) {
            fillRound(g, cardX + 8.0f, y, kSideW - 16.0f, 40.0f, 10.0f,
                      rgba(34, 255, 255, 255));
            fillRoundGradient(g, cardX + 10.0f, y + 9.0f, 3.0f, 22.0f, 1.5f,
                              rgba(255, 165, 180, 252), rgba(255, 232, 121, 249), false);
        } else if (hover || pressed) {
            fillRound(g, cardX + 8.0f, y, kSideW - 16.0f, 40.0f, 10.0f,
                      rgba(pressed ? 28 : 14, 255, 255, 255));
        }
        const Gdiplus::Color fg = active || hover ? kWhite : kSideText;
        const float iconCx = compact ? cardX + kSideW * 0.5f : cardX + 32.0f;
        drawIcon(g, it.icon, iconCx, y + 20.0f, 18.0f,
                 active || hover ? kWhite : kSideMuted, active ? 2.0f : 1.7f);
        if (!compact) {
            text(g, it.label, cardX + 50.0f, y + 20.0f, 13.0f, fg, active, 0, true);
        }
        if (it.view == PanelView::Tasks && undone > 0) {
            // 未完成数量做成叠在图标右上角的小通知徽章，不挤占文字
            wchar_t buf[16]{};
            std::swprintf(buf, 16, L"%d", undone);
            const std::wstring b = buf;
            const float bw = std::max(17.0f, measure(g, b, 9.5f, true).Width + 9.0f);
            const float bx = compact ? iconCx + 5.0f : cardX + 36.0f;
            const float by = compact ? y + 4.0f : y + 5.0f;
            fillRound(g, bx, by, bw, 17.0f, 8.5f, rgba(255, 244, 63, 94));
            strokeRound(g, bx, by, bw, 17.0f, 8.5f, rgba(255, 30, 27, 75), 1.5f);
            text(g, b, bx + bw * 0.5f, by + 8.5f, 9.5f, kWhite, true, 1, true);
        }
        pushHit(hits, it.id, cardX + 8.0f, y, kSideW - 16.0f, 40.0f);
        y += compact ? 42.0f : 44.0f;
    }

    // 底部：时钟 + 状态区 + 小齿轮（插件开关弹层入口）
    const float bottomY = cardY + cardH;
    auto drawGear = [&](float gx, float gy, float iconSize) {
        const bool hover = m.hoverId == kPanelGear;
        const bool press = m.pressId == kPanelGear;
        if (m.drawerOpen || hover || press) {
            Gdiplus::SolidBrush gbg(m.drawerOpen ? rgba(52, 255, 255, 255)
                                                  : rgba(press ? 44 : 24, 255, 255, 255));
            g.FillEllipse(&gbg, gx, gy, 24.0f, 24.0f);
        }
        drawIcon(g, kIconGear, gx + 12.0f, gy + 12.0f, iconSize,
                 m.drawerOpen || hover ? kWhite : kSideMuted, 1.5f);
        pushHit(hits, kPanelGear, gx - 2.0f, gy - 2.0f, 28.0f, 28.0f);
    };
    if (compact) {
        // 紧凑侧栏底部：分隔线 + 居中小时钟 + 居中齿轮
        g.DrawLine(&divider, cardX + 12.0f, bottomY - 58.0f, cardX + kSideW - 12.0f,
                   bottomY - 58.0f);
        text(g, m.clock, cardX + kSideW * 0.5f, bottomY - 44.0f, 13.0f, kWhite, true, 1,
             true);
        drawGear(cardX + (kSideW - 24.0f) * 0.5f, bottomY - 32.0f, 14.0f);
        return;
    }

    // 标准/展开：时钟 + 日期 + 状态行（CPU / 内存）
    g.DrawLine(&divider, cardX + 14.0f, bottomY - 74.5f, cardX + kSideW - 14.0f,
               bottomY - 74.5f);
    text(g, m.clock, cardX + 16.0f, bottomY - 54.0f, 20.0f, kWhite, true, 0, true);
    text(g, m.dateLine, cardX + 16.0f, bottomY - 34.0f, 10.5f, kSideMuted, false, 0, true);

    // 小齿轮：底部时钟行右侧，点开插件开关弹层
    drawGear(cardX + kSideW - 34.0f, bottomY - 58.0f, 15.0f);

    // 状态行：只留 CPU / 内存，控制长度不溢出侧栏；监控关掉时显示「运行中」
    Gdiplus::SolidBrush dot(rgba(255, 52, 211, 153));
    g.FillEllipse(&dot, cardX + 16.0f, bottomY - 19.0f, 6.0f, 6.0f);
    if (m.sysmonOn) {
        wchar_t status[48]{};
        std::swprintf(status, 48, L"CPU %d%% · 内存 %d%%", m.cpuPercent, m.memPercent);
        text(g, status, cardX + 27.0f, bottomY - 16.0f, 8.8f, kSideMuted, false, 0, true);
    } else {
        text(g, L"运行中", cardX + 27.0f, bottomY - 16.0f, 10.0f, kSideMuted, false, 0,
             true);
    }
}

// ---------------------------------------------------------------------------
// 页头（带页面主题色竖条）
// ---------------------------------------------------------------------------
void pageTheme(PanelView view, Gdiplus::Color& a, Gdiplus::Color& b) {
    switch (view) {
        case PanelView::Overview:
            a = kIndigo; b = rgba(255, 129, 140, 248);
            break;
        case PanelView::Tasks:
            a = kSky; b = rgba(255, 56, 189, 248);
            break;
        case PanelView::Focus:
            a = kViolet; b = rgba(255, 167, 139, 250);
            break;
        case PanelView::Word:
            a = kEmerald; b = rgba(255, 52, 211, 153);
            break;
        case PanelView::Tools:
            a = rgba(255, 245, 158, 11); b = rgba(255, 251, 191, 36);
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
           
            break;
        case PanelView::Focus:
            title = L"专注与提醒";
           
            break;
        case PanelView::Word:
            title = L"每日一词";
           
            break;
        case PanelView::Tools:
            title = L"快捷工具";
           
            break;
    }
    Gdiplus::Color ta, tb;
    pageTheme(m.view, ta, tb);

    // 主题色圆角竖条
    fillRoundGradient(g, x, cy - 11.0f, 4.0f, 22.0f, 2.0f, ta, tb, false);
    text(g, title, x + 13.0f, cy, 20.0f, kInk, true, 0, true);
    if (showHeaderSub()) {
        text(g, sub, x + 13.0f, subY, 12.5f, kInkSub, false, 0, true);
    }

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
// slot = 当前可见行槽位（0..15），用于生成点击 id；点文字区域 = 编辑该任务
void drawTaskRow(Gdiplus::Graphics& g, const PanelModel& m, const PanelTask& t,
                 int slot, float x, float y, float w, float h,
                 std::vector<PanelHit>& hits) {
    const int checkId = kPanelTaskCheckBase + slot;
    const int goId = kPanelTaskGoBase + slot;
    const int editId = kPanelTaskEditBase + slot;
    const bool hoverCheck = m.hoverId == checkId;
    const bool hoverGo = m.hoverId == goId;
    const bool hoverEdit = m.hoverId == editId;
    const bool pressCheck = m.pressId == checkId;
    const bool pressGo = m.pressId == goId;
    const float cy = y + h * 0.5f;

    if (hoverCheck || hoverGo || hoverEdit || pressCheck || pressGo) {
        fillRound(g, x, y, w, h, 8.0f,
                  pressCheck || pressGo ? rgba(255, 224, 231, 255)
                                        : (hoverEdit ? rgba(250, 250, 255, 255) : kHover));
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

    // 右侧彩色小标签：动作 → 定时 → 每日（从右往左排）
    float textRight = goX - 8.0f;
    auto chip = [&](const std::wstring& label, const Gdiplus::Color& bg,
                    const Gdiplus::Color& fg, float minLeft) {
        const float chipW = measure(g, label, 11.0f, true).Width + 12.0f;
        const float chipX = textRight - chipW;
        if (chipX < minLeft) return false;  // 空间不够就不画，优先保住任务文字
        fillRound(g, chipX, cy - 10.0f, chipW, 20.0f, 6.0f, bg);
        text(g, label, chipX + chipW * 0.5f, cy, 11.0f, fg, true, 1, true);
        textRight = chipX - 6.0f;
        return true;
    };
    const float minTextLeft = x + 38.0f + 56.0f;  // 至少给任务文字留 56px
    if (const wchar_t* tag = actionTag(t.action)) {
        const ChipColors cc = actionChip(t.action);
        chip(tag, cc.bg, cc.fg, minTextLeft);
    }
    if (t.atMinute >= 0) {
        wchar_t buf[16]{};
        std::swprintf(buf, 16, L"%02d:%02d", t.atMinute / 60, t.atMinute % 60);
        chip(buf, rgba(255, 254, 243, 199), rgba(255, 180, 83, 9), minTextLeft);
    }
    if (t.daily) {
        chip(L"每日", rgba(255, 224, 231, 255), rgba(255, 67, 56, 202), minTextLeft);
    }

    // 任务文字（点击进入编辑）
    const float textX = x + 38.0f;
    const std::wstring shown =
        ellipsize(g, t.text, 14.0f, false, std::max(40.0f, textRight - textX));
    text(g, shown, textX, cy, 14.0f, t.done ? kInkFaint : kInk, false, 0, true);
    if (t.done) {
        const float tw = measure(g, shown, 14.0f, false).Width;
        Gdiplus::Pen strike(kInkFaint, 1.1f);
        g.DrawLine(&strike, textX, cy + 1.0f, textX + tw, cy + 1.0f);
    }

    pushHit(hits, goId, goX, cy - goH * 0.5f, goW, goH);
    pushHit(hits, editId, textX, y, std::max(10.0f, goX - 8.0f - textX), h);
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
        // 进度条贴卡片底部，三种档位的卡高都能对齐
        const float bx = x + 12.0f, by = y + h - 16.0f, bw = w - 24.0f, bh = 5.0f;
        fillRound(g, bx, by, bw, bh, bh * 0.5f, rgba(255, 226, 232, 240));
        if (barFrac > 0.001f) {
            fillRound(g, bx, by, std::max(bh, bw * std::min(1.0f, barFrac)), bh, bh * 0.5f,
                      accent);
        }
    } else if (hint != nullptr) {
        text(g, hint, x + 12.0f, y + h - 16.0f, 11.0f, kInkFaint, false, 0, true);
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
    float y = cardY + headerH();
    const float bannerShift = m.countdownLine.empty() ? 0.0f : 48.0f;
    if (!m.countdownLine.empty()) {
        fillRoundGradient(g, x, y, w, 40.0f, 10.0f, kIndigo, kViolet);
        text(g, m.countdownLine, x + 14.0f, y + 20.0f, 13.0f, kWhite, false, 0, true);
        y += 48.0f;
    }

    // ---- 统计卡 ----
    const float gap = 8.0f;
    const float cw = (w - gap * 2.0f) / 3.0f;
    const float sh = statCardH();
    {
        wchar_t buf[32]{};
        std::swprintf(buf, 32, L"%d / %d", done, total);
        const float frac = total > 0 ? static_cast<float>(done) / static_cast<float>(total)
                                     : 0.0f;
        drawStatCard(g, m, kPanelStatTasks, x, y, cw, sh, L"今日待办", kIconTasks, kIndigo,
                     rgba(255, 238, 242, 255), kIndigoLine, buf, frac, nullptr, hits);
    }
    {
        std::wstring val;
        float frac = -1.0f;
        const std::wstring hint =
            L"每轮 " + std::to_wstring(m.focusMinutes) + L" 分钟";
        if (m.focusOn) {
            val = formatSeconds(m.focusRemainSec);
            frac = m.focusTotalSec > 0
                       ? static_cast<float>(m.focusRemainSec) /
                             static_cast<float>(m.focusTotalSec)
                       : 0.0f;
        } else {
            val = L"未开始";
        }
        drawStatCard(g, m, kPanelStatFocus, x + cw + gap, y, cw, sh, L"专注计时", kIconTimer,
                     kViolet, rgba(255, 245, 243, 255), rgba(255, 221, 214, 254), val, frac,
                     hint.c_str(), hits);
    }
    {
        wchar_t buf[32]{};
        std::swprintf(buf, 32, L"%d / %d", m.knownCount, m.wordTotal);
        const float frac = m.wordTotal > 0
                               ? static_cast<float>(m.knownCount) /
                                     static_cast<float>(m.wordTotal)
                               : 0.0f;
        drawStatCard(g, m, kPanelStatWord, x + (cw + gap) * 2.0f, y, cw, sh, L"每日一词",
                     kIconBook, kSuccessText, rgba(255, 236, 253, 245), rgba(255, 167, 243, 208),
                     buf, frac, nullptr, hits);
    }

    // ---- 今日待办 ----
    y += sh + 18.0f;
    // 行数由卡片高度推导；空间富余时依次显示快捷入口、系统状态条
    const float rowH = taskRowH();
    int rows = 0;
    bool quick = false, sys = false;
    layoutOverview(m, rows, quick, sys);
    const int scroll = std::clamp(m.taskScroll, 0, std::max(0, total - rows));

    if (total > rows) {
        wchar_t hint[48]{};
        std::swprintf(hint, 48, L"共 %d 条 · 滚轮翻看 ›", total);
        drawSectionTitle(g, x, y + 8.0f, L"今日待办", x + w, hint, kIndigo);
    } else {
        drawSectionTitle(g, x, y + 8.0f, L"今日待办", x + w, L"查看全部 ›", kIndigo);
    }
    pushHit(hits, kPanelOverviewAll, x + w - 100.0f, y, 100.0f, 22.0f);
    y += 24.0f;

    // 任务按清单顺序显示；超出可视行数时用滚轮翻看（m.taskScroll 为起始下标）
    const int visible = std::min(rows, total - scroll);
    if (visible <= 0) {
        text(g, L"今天还没有待办，去「今日任务」添加一条吧", x + 8.0f, y + 20.0f, 13.0f,
             kInkFaint, false, 0, true);
    } else {
        for (int slot = 0; slot < visible; ++slot) {
            const int idx = scroll + slot;
            drawTaskRow(g, m, m.tasks[static_cast<size_t>(idx)], slot, x, y, w, rowH, hits);
            y += rowH;
        }
    }

    // 与 cardHeight/layoutOverview 同口径的定位：待办区固定行数
    y = cardY + headerH() + bannerShift + sh + 18.0f + 24.0f +
        static_cast<float>(rows) * rowH;

    // ---- 快捷入口（空间够才显示；彩色图标徽章） ----
    if (quick) {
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
        y += 64.0f;
    }

    // ---- 系统状态条（宽卡且空间富余时显示） ----
    if (sys) {
        y += 12.0f;
        fillRound(g, x, y, w, 30.0f, 8.0f, kSurface);
        strokeRound(g, x, y, w, 30.0f, 8.0f, kLine);
        wchar_t buf[96]{};
        if (m.diskTotalGB > 0) {
            std::swprintf(buf, 96, L"CPU %d%% · 内存 %d%% · C 盘可用 %d / %d GB",
                          m.sysmonOn ? m.cpuPercent : 0, m.memPercent, m.diskFreeGB,
                          m.diskTotalGB);
        } else {
            std::swprintf(buf, 96, L"CPU %d%% · 内存 %d%%", m.sysmonOn ? m.cpuPercent : 0,
                          m.memPercent);
        }
        text(g, buf, x + 14.0f, y + 15.0f, 11.5f, kInkSub, false, 0, true);
    }
}

// ---------------------------------------------------------------------------
// 今日任务页
// ---------------------------------------------------------------------------
void drawTasks(Gdiplus::Graphics& g, const PanelModel& m, float cardX, float cardY,
               float cardH, std::vector<PanelHit>& hits) {
    const float x = cardX + kContentX;
    const float w = kContentW;

    // 「编辑清单」放在右上角收起按钮左侧（× 占 42 宽，留 10 间距）
    const float editRight = cardX + kCardW - 52.0f;
    const bool hotEdit = m.hoverId == kPanelEditTasks || m.pressId == kPanelEditTasks;
    fillRound(g, editRight - 92.0f, cardY + 32.0f - 15.0f, 92.0f, 30.0f, 8.0f,
              hotEdit ? kIndigoSoft : kWhite);
    strokeRound(g, editRight - 92.0f, cardY + 32.0f - 15.0f, 92.0f, 30.0f, 8.0f,
                hotEdit ? kIndigoLine : kLine);
    text(g, L"编辑清单", editRight - 46.0f, cardY + 32.0f, 12.5f, hotEdit ? kIndigo : kInk2,
         true, 1, true);
    pushHit(hits, kPanelEditTasks, editRight - 94.0f, cardY + 16.0f, 96.0f, 32.0f);

    int done = 0;
    for (const PanelTask& t : m.tasks)
        if (t.done) ++done;
    const int total = static_cast<int>(m.tasks.size());

    // 进度卡
    float y = cardY + headerH();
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

    // 任务行数由卡片高度推导（1~8 行）；超出部分用滚轮翻看（m.taskScroll 为起始下标）
    const int rowsCap = layoutTasksRows();
    const int scroll = std::clamp(m.taskScroll, 0, std::max(0, total - rowsCap));
    const int visible = std::min(rowsCap, total - scroll);
    const float rowH = taskRowH();
    if (visible <= 0) {
        text(g, L"暂无待办。点下面的「新建任务」记一条吧。", x + 6.0f, y + 22.0f,
             13.0f, kInkFaint, false, 0, true);
        y += 46.0f;
    } else {
        const float listTop = y;
        for (int i = 0; i < visible; ++i) {
            const int idx = scroll + i;
            drawTaskRow(g, m, m.tasks[static_cast<size_t>(idx)], i, x, y, w, rowH, hits);
            y += rowH + (i + 1 < visible ? 4.0f : 0.0f);
        }
        if (total > rowsCap) {
            // 细滚动条：贴在内容区右侧留白里，标示当前位置
            const float tX = x + w + 7.0f;
            const float tY = listTop + 2.0f;
            const float tH = static_cast<float>(visible) * rowH +
                             static_cast<float>(visible - 1) * 4.0f - 4.0f;
            fillRound(g, tX, tY, 4.0f, tH, 2.0f, rgba(255, 226, 232, 240));
            const float thumbH = std::max(24.0f, tH * static_cast<float>(rowsCap) /
                                                    static_cast<float>(total));
            const float maxScroll = static_cast<float>(total - rowsCap);
            const float thumbY = tY + (tH - thumbH) *
                                         (maxScroll > 0.0f ? static_cast<float>(scroll) / maxScroll
                                                            : 0.0f);
            fillRound(g, tX, thumbY, 4.0f, thumbH, 2.0f, rgba(255, 129, 140, 248));
        }
        y += 12.0f;
    }

    // 底部：新建任务（面板内直接输入，支持行尾标签）
    const bool hotNew = m.hoverId == kPanelTaskAdd || m.pressId == kPanelTaskAdd;
    fillRound(g, x, y, w, 40.0f, 9.0f, hotNew ? kIndigoSoft : kSurface);
    {
        Gdiplus::GraphicsPath p;
        addRoundRect(p, x + 0.5f, y + 0.5f, w - 1.0f, 39.0f, 9.0f);
        Gdiplus::Pen pen(hotNew ? kIndigoLine : rgba(255, 203, 213, 225), 1.0f);
        pen.SetDashStyle(Gdiplus::DashStyleDash);
        g.DrawPath(&pen, &p);
    }
    drawIcon(g, kIconPlus, x + w * 0.5f - 48.0f, y + 20.0f, 14.0f,
             hotNew ? kIndigo : kInkSub, 2.0f);
    text(g, L"新建任务", x + w * 0.5f + 8.0f, y + 20.0f, 13.0f,
         hotNew ? kIndigo : kInk2, true, 1, true);
    pushHit(hits, kPanelTaskAdd, x, y, w, 40.0f);

    // 底部提示：紧凑档不显示
    if (showTasksTip()) {
        if (total > rowsCap) {
            wchar_t tip[64]{};
            std::swprintf(tip, 64, L"共 %d 条 · 滚轮翻看 · 点任务文字可编辑", total);
            text(g, tip, x + 2.0f, cardY + cardH - 22.0f, 11.5f, kInkFaint, false, 0, true);
        } else {
            text(g, L"点任务文字可编辑 · 标签：|daily |at=18:30 |focus 等", x + 2.0f,
                 cardY + cardH - 22.0f, 11.5f, kInkFaint, false, 0, true);
        }
    }
}

// ---------------------------------------------------------------------------
// 专注与提醒页
// ---------------------------------------------------------------------------
void drawFocus(Gdiplus::Graphics& g, const PanelModel& m, float cardX, float cardY,
               std::vector<PanelHit>& hits) {
    const float x = cardX + kContentX;
    const float w = kContentW;

    float y = cardY + headerH();
    fillRound(g, x, y, w, focusCardH(), 10.0f, kWhite);
    strokeRound(g, x, y, w, focusCardH(), 10.0f, kLine);

    // 圆环
    const float rcx = x + 66.0f, rcy = y + focusCardH() * 0.5f;
    constexpr float r = 44.0f;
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

    // 右侧：主按钮 + 时长选择 + 两个提醒开关 + 提示音
    const float rx = x + 132.0f;
    const float rightX = x + w - 14.0f;
    const float rightW = rightX - rx;
    const float btnY = y + 14.0f;
    const bool hotToggle = m.hoverId == kPanelFocusToggle || m.pressId == kPanelFocusToggle;
    if (m.focusOn) {
        fillRound(g, rx, btnY, 122.0f, 34.0f, 8.0f,
                  hotToggle ? rgba(255, 254, 242, 242) : kWhite);
        strokeRound(g, rx, btnY, 122.0f, 34.0f, 8.0f, kDanger, 1.2f);
        text(g, L"结束专注", rx + 61.0f, btnY + 17.0f, 13.5f, kDanger, true, 1, true);
    } else {
        if (hotToggle) {
            fillRoundGradient(g, rx, btnY, 122.0f, 34.0f, 8.0f, kIndigoDark,
                              rgba(255, 109, 40, 217));
        } else {
            fillRoundGradient(g, rx, btnY, 122.0f, 34.0f, 8.0f, kIndigo, kViolet);
        }
        drawIcon(g, kIconTimer, rx + 28.0f, btnY + 17.0f, 14.0f, kWhite, 2.0f);
        text(g, L"开始专注", rx + 70.0f, btnY + 17.0f, 13.5f, kWhite, true, 1, true);
    }
    pushHit(hits, kPanelFocusToggle, rx, btnY, 122.0f, 34.0f);

    // 专注时长：4 个预设 + 自定义（选中项高亮；专注进行中则高亮当前这一轮的时长）
    {
        const float chipY = y + 56.0f;
        const float chipH = 24.0f;
        const int presets[4] = {15, 25, 45, 60};
        const float gap = 4.0f;
        const float customW = rightW >= 214.0f ? 54.0f : 40.0f;
        const float presetW = std::max(20.0f, (rightW - customW - gap * 4.0f) / 4.0f);
        const int curMin = m.focusOn ? (m.focusTotalSec + 59) / 60 : m.focusMinutes;
        bool presetSel = false;
        for (int v : presets) {
            if (v == curMin) presetSel = true;
        }
        float cx = rx;
        for (int i = 0; i < 4; ++i) {
            const int id = kPanelFocusDurBase + i;
            const bool sel = curMin == presets[i];
            const bool hot = m.hoverId == id || m.pressId == id;
            if (sel) {
                fillRoundGradient(g, cx, chipY, presetW, chipH, 7.0f, kIndigo, kViolet);
            } else {
                fillRound(g, cx, chipY, presetW, chipH, 7.0f, hot ? kIndigoSoft : kWhite);
                strokeRound(g, cx, chipY, presetW, chipH, 7.0f, hot ? kIndigoLine : kLine, 1.0f);
            }
            wchar_t lb[16]{};
            std::swprintf(lb, 16, L"%d", presets[i]);
            text(g, lb, cx + presetW * 0.5f, chipY + chipH * 0.5f, 11.5f,
                 sel ? kWhite : (hot ? kIndigo : kInk2), sel || hot, 1, true);
            pushHit(hits, id, cx, chipY, presetW, chipH);
            cx += presetW + gap;
        }
        const bool selCustom = !presetSel;
        const bool hotCustom = m.hoverId == kPanelFocusCustom || m.pressId == kPanelFocusCustom;
        if (selCustom) {
            fillRoundGradient(g, cx, chipY, customW, chipH, 7.0f, kIndigo, kViolet);
        } else {
            fillRound(g, cx, chipY, customW, chipH, 7.0f, hotCustom ? kIndigoSoft : kWhite);
            strokeRound(g, cx, chipY, customW, chipH, 7.0f, hotCustom ? kIndigoLine : kLine,
                        1.0f);
        }
        const std::wstring clabel =
            selCustom ? (std::to_wstring(curMin) + L"分")
                      : (rightW >= 214.0f ? std::wstring(L"自定义") : std::wstring(L"自定"));
        text(g, clabel, cx + customW * 0.5f, chipY + chipH * 0.5f,
             selCustom ? 11.0f : 11.5f, selCustom ? kWhite : (hotCustom ? kIndigo : kInk2),
             selCustom || hotCustom, 1, true);
        pushHit(hits, kPanelFocusCustom, cx, chipY, customW, chipH);
    }

    // 提醒行（喝水 / 久坐）：点文字改间隔，点右侧开关启停
    auto drawReminderRow = [&](float cy, int icon, const Gdiplus::Color& accent,
                               const Gdiplus::Color& soft, const wchar_t* name,
                               int minutes, int editId, int toggleId, bool on) {
        const bool hotToggle = m.hoverId == toggleId || m.pressId == toggleId;
        const bool hotEdit = m.hoverId == editId || m.pressId == editId;
        if (hotToggle || hotEdit) {
            fillRound(g, rx - 8.0f, cy - 17.0f, rightW + 8.0f, 34.0f, 7.0f, soft);
        }
        drawIcon(g, icon, rx + 8.0f, cy, 16.0f, accent, 1.8f);
        if (rightW >= 196.0f) {
            text(g, name, rx + 24.0f, cy, 13.5f, kInk, false, 0, true);
            const std::wstring every = L"每 " + std::to_wstring(minutes) + L" 分钟";
            const float ix = rx + 24.0f + measure(g, name, 13.5f, false).Width + 10.0f;
            text(g, every, ix, cy, 11.5f, hotEdit ? kIndigo : kInkSub, hotEdit, 0, true);
            if (hotEdit) {
                Gdiplus::Pen ul(kIndigo, 1.0f);
                g.DrawLine(&ul, ix, cy + 9.0f, ix + measure(g, every, 11.5f, false).Width,
                           cy + 9.0f);
            }
        } else {
            const std::wstring compactName =
                std::wstring(name) + L" " + std::to_wstring(minutes) + L"分";
            text(g, compactName, rx + 24.0f, cy, 12.5f, hotEdit ? kIndigo : kInk, hotEdit, 0,
                 true);
        }
        drawToggle(g, rightX, cy, on);
        pushHit(hits, toggleId, rightX - 44.0f, cy - 17.0f, 44.0f, 34.0f);
        pushHit(hits, editId, rx + 12.0f, cy - 17.0f, std::max(10.0f, rightW - 56.0f), 34.0f);
    };
    drawReminderRow(y + 106.0f, kIconDroplet, kSky, rgba(255, 240, 249, 255), L"喝水提醒",
                    m.waterMinutes, kPanelWaterEvery, kPanelWater, m.waterOn);
    drawReminderRow(y + 140.0f, kIconPulse, rgba(255, 217, 119, 6), rgba(255, 255, 251, 235),
                    L"久坐提醒", m.sitMinutes, kPanelSitEvery, kPanelSit, m.sitOn);

    // 提示音开关（默认关）
    {
        const float cy = y + 174.0f;
        const bool hot = m.hoverId == kPanelChime || m.pressId == kPanelChime;
        if (hot) {
            fillRound(g, rx - 8.0f, cy - 17.0f, rightW + 8.0f, 34.0f, 7.0f,
                      rgba(255, 245, 243, 255));
        }
        drawIcon(g, kIconBell, rx + 8.0f, cy, 16.0f,
                 m.chimeOn ? kViolet : kInkSub, 1.8f);
        text(g, L"提醒提示音", rx + 24.0f, cy, 13.5f, kInk, false, 0, true);
        if (rightW >= 196.0f) {
            text(g, L"到点响一声", rx + 24.0f + measure(g, L"提醒提示音", 13.5f, false).Width + 10.0f,
                 cy, 11.5f, kInkFaint, false, 0, true);
        }
        drawToggle(g, rightX, cy, m.chimeOn);
        pushHit(hits, kPanelChime, rx - 8.0f, cy - 17.0f, rightW + 8.0f, 34.0f);
    }

    // ---- 临时提醒（紧凑档收起，只保留核心提醒开关） ----
    y += focusCardH() + 18.0f;
    if (showQuickReminders()) {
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
        y += 38.0f + 14.0f;
    }

    // ---- 今日打卡（习惯打卡插件） ----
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
    const float gap2 = 8.0f;
    const float hw = (w - gap2 * 2.0f) / 3.0f;
    Gdiplus::Pen emptyCircle(kInkFaint, 1.4f);
    for (int i = 0; i < 3; ++i) {
        const int hid = kPanelHabitBase + i;
        const float bx = x + static_cast<float>(i) * (hw + gap2);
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

    // 词库进度 pill：放在右上角收起按钮左侧（× 占 42 宽，留 10 间距）
    {
        wchar_t buf[48]{};
        std::swprintf(buf, 48, L"已记 %d / %d", m.knownCount, m.wordTotal);
        drawPill(g, cardX + kCardW - 52.0f, cardY + 32.0f, buf, rgba(255, 209, 250, 229),
                 kSuccessText, 11.5f, 22.0f);
    }

    float y = cardY + headerH();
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

    // 词库进度：紧凑档不显示
    if (showWordProgress()) {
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
    }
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
    const float ch = kCardW >= 620.0f ? 84.0f : 76.0f;

    size_t count = 0;
    const PanelToolDef* tools = panelTools(count);
    const size_t nShort = std::min<size_t>(m.shortcuts.size(), 16);
    const size_t tiles = count + nShort + 1;  // 内置 + 自定义 + 「添加入口」
    const size_t rows = (tiles + 3) / 4;
    const float y = cardY + headerH();

    auto tilePos = [&](size_t idx, float& bx, float& by) {
        const size_t col = idx % 4;
        const size_t row = idx / 4;
        bx = x + static_cast<float>(col) * (cw + gap);
        by = y + static_cast<float>(row) * (ch + gap);
    };

    // 内置 13 个入口
    for (size_t i = 0; i < count; ++i) {
        float bx = 0.0f, by = 0.0f;
        tilePos(i, bx, by);
        const int id = kPanelToolBase + static_cast<int>(i);
        const bool hot = m.hoverId == id || m.pressId == id;
        Gdiplus::Color accent, soft;
        toolColor(i, accent, soft);
        fillRound(g, bx, by, cw, ch, 10.0f, kWhite);
        strokeRound(g, bx, by, cw, ch, 10.0f, hot ? accent : kLine, hot ? 1.4f : 1.0f);
        fillRound(g, bx + cw * 0.5f - 15.0f, by + 10.0f, 30.0f, 30.0f, 9.0f, soft);
        drawIcon(g, tools[i].icon, bx + cw * 0.5f, by + 25.0f, 16.0f, accent, 1.8f);
        text(g, tools[i].name, bx + cw * 0.5f, by + ch - 21.0f, 12.5f, hot ? accent : kInk2,
             hot, 1, true);
        pushHit(hits, id, bx, by, cw, ch);
    }

    // 自定义快捷入口（右上角小 × 可移除）
    for (size_t j = 0; j < nShort; ++j) {
        float bx = 0.0f, by = 0.0f;
        tilePos(count + j, bx, by);
        const PanelShortcut& sc = m.shortcuts[j];
        const int id = kPanelShortcutBase + static_cast<int>(j);
        const int delId = kPanelShortcutDelBase + static_cast<int>(j);
        const bool hot = m.hoverId == id || m.pressId == id;
        const bool hotDel = m.hoverId == delId || m.pressId == delId;
        Gdiplus::Color accent, soft;
        toolColor(count + j, accent, soft);
        fillRound(g, bx, by, cw, ch, 10.0f, kWhite);
        strokeRound(g, bx, by, cw, ch, 10.0f, hot ? accent : kLine, hot ? 1.4f : 1.0f);
        fillRound(g, bx + cw * 0.5f - 15.0f, by + 10.0f, 30.0f, 30.0f, 9.0f, soft);
        const bool isUrl = sc.target.rfind(L"http://", 0) == 0 ||
                           sc.target.rfind(L"https://", 0) == 0;
        drawIcon(g, isUrl ? kIconGlobe : kIconFolder, bx + cw * 0.5f, by + 25.0f, 16.0f,
                 accent, 1.8f);
        text(g, ellipsize(g, sc.name, 12.5f, hot, cw - 12.0f), bx + cw * 0.5f, by + ch - 21.0f,
             12.5f, hot ? accent : kInk2, hot, 1, true);
        // 删除按钮（小圆形 ×）
        {
            const float dcx = bx + cw - 13.0f, dcy = by + 13.0f;
            if (hotDel) {
                Gdiplus::SolidBrush b(kDanger);
                g.FillEllipse(&b, dcx - 8.0f, dcy - 8.0f, 16.0f, 16.0f);
            } else {
                Gdiplus::SolidBrush b(rgba(hot ? 235 : 170, 226, 232, 240));
                g.FillEllipse(&b, dcx - 8.0f, dcy - 8.0f, 16.0f, 16.0f);
            }
            Gdiplus::Pen xp(hotDel ? kWhite : kInkSub, 1.5f);
            xp.SetStartCap(Gdiplus::LineCapRound);
            xp.SetEndCap(Gdiplus::LineCapRound);
            g.DrawLine(&xp, dcx - 3.2f, dcy - 3.2f, dcx + 3.2f, dcy + 3.2f);
            g.DrawLine(&xp, dcx + 3.2f, dcy - 3.2f, dcx - 3.2f, dcy + 3.2f);
            pushHit(hits, delId, dcx - 10.0f, dcy - 10.0f, 20.0f, 20.0f);
        }
        pushHit(hits, id, bx, by, cw, ch);
    }

    // 「添加快捷入口」瓦片
    {
        float bx = 0.0f, by = 0.0f;
        tilePos(count + nShort, bx, by);
        const bool hot = m.hoverId == kPanelShortcutAdd || m.pressId == kPanelShortcutAdd;
        fillRound(g, bx, by, cw, ch, 10.0f, hot ? kIndigoSoft : kSurface);
        Gdiplus::GraphicsPath p;
        addRoundRect(p, bx + 0.5f, by + 0.5f, cw - 1.0f, ch - 1.0f, 10.0f);
        Gdiplus::Pen pen(hot ? kIndigoLine : rgba(255, 203, 213, 225), 1.0f);
        pen.SetDashStyle(Gdiplus::DashStyleDash);
        g.DrawPath(&pen, &p);
        fillRound(g, bx + cw * 0.5f - 15.0f, by + 10.0f, 30.0f, 30.0f, 9.0f,
                  hot ? rgba(255, 224, 231, 255) : kWhite);
        drawIcon(g, kIconPlus, bx + cw * 0.5f, by + 25.0f, 15.0f, hot ? kIndigo : kInkSub,
                 2.0f);
        text(g, L"添加入口", bx + cw * 0.5f, by + ch - 21.0f, 12.5f, hot ? kIndigo : kInk2, hot,
             1, true);
        pushHit(hits, kPanelShortcutAdd, bx, by, cw, ch);
    }

    if (showToolsStatus()) {
        const float yEnd = y + static_cast<float>(rows) * ch +
                           static_cast<float>(rows - 1) * gap + 14.0f;
        wchar_t buf[96]{};
        if (m.diskTotalGB > 0) {
            std::swprintf(buf, 96, L"系统状态：内存占用 %d%% · C 盘可用 %d GB / %d GB",
                          m.memPercent, m.diskFreeGB, m.diskTotalGB);
        } else {
            std::swprintf(buf, 96, L"系统状态：内存占用 %d%%", m.memPercent);
        }
        text(g, buf, x, yEnd + 8.0f, 11.5f, kInkFaint, false, 0, true);
    }
    (void)cardH;
}

// ---------------------------------------------------------------------------
// 插件开关弹层（侧栏小齿轮展开）：只有 3 个小开关，点开关立即生效
// ---------------------------------------------------------------------------
void drawDrawer(Gdiplus::Graphics& g, const PanelModel& m, float cardX, float cardY,
                float cardH, std::vector<PanelHit>& hits) {
    const float boxW = 318.0f;
    const float padX = 14.0f;
    const float rowH = 50.0f;
    const float headH = 40.0f;
    const float rowsH =
        static_cast<float>(std::max<size_t>(m.plugins.size(), 1)) * rowH;
    const float boxH = headH + rowsH + 8.0f;
    const float bx = cardX + 8.0f;
    const float by = cardY + cardH - 82.0f - boxH;

    drawSoftShadow(g, bx, by, boxW, boxH, 12.0f);
    fillRound(g, bx, by, boxW, boxH, 12.0f, rgba(253, 254, 255, 255));
    strokeRound(g, bx, by, boxW, boxH, 12.0f, kIndigoLine, 1.2f);

    text(g, L"插件开关", bx + padX, by + 21.0f, 13.0f, kInk, true, 0, true);
    text(g, L"点开关立即生效 · 点空白处收起", bx + boxW - padX, by + 21.0f, 9.8f,
         kInkFaint, false, 2, true);

    std::vector<PanelHit> dh;
    float y = by + headH;
    for (size_t i = 0; i < m.plugins.size(); ++i) {
        const PanelModel::PluginRow& row = m.plugins[i];
        const int id = kPanelPluginBase + static_cast<int>(i);
        const bool hot = m.hoverId == id || m.pressId == id;
        if (hot) fillRound(g, bx + 6.0f, y, boxW - 12.0f, rowH - 4.0f, 9.0f, kHover);
        fillRound(g, bx + padX, y + 8.0f, 30.0f, 30.0f, 8.0f,
                  row.enabled ? rgba(255, 238, 242, 255) : rgba(255, 241, 245, 249));
        drawIcon(g, row.icon, bx + padX + 15.0f, y + 23.0f, 15.0f,
                 row.enabled ? kIndigo : kInkFaint, 1.7f);
        text(g, row.name, bx + padX + 42.0f, y + 17.0f, 12.5f,
             row.enabled ? kInk : kInkFaint, false, 0, true);
        // 描述文字过长时截断到 22 字（避免顶到开关）
        std::wstring descShort = row.desc.size() > 22 ? row.desc.substr(0, 22) + L"…"
                                                       : row.desc;
        text(g, descShort, bx + padX + 42.0f, y + 33.0f, 9.8f, kInkFaint, false, 0, true);
        drawToggle(g, bx + boxW - padX - 2.0f, y + 23.0f, row.enabled);
        pushHit(dh, id, bx + 6.0f, y, boxW - 12.0f, rowH - 4.0f);
        y += rowH;
    }
    if (m.plugins.empty()) {
        text(g, L"没有可开关的插件", bx + padX, y + 24.0f, 11.5f, kInkFaint, false, 0,
             true);
    }
    // 弹层命中区放到最前，优先盖住下面的页面元素
    hits.insert(hits.begin(), dh.begin(), dh.end());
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

// 静态缓存若留到进程退出时才析构，会在 GdiplusShutdown 之后调用 GDI+，
// 导致退出时访问冲突（0xc0000005）；由 GdiplusLifetime 在关闭前显式清理。
void clearUiFontCache() { fontCache().clear(); }

// ---- 公开 API：用户拖拽出的卡片尺寸（design 单位） ----
void setUserCardSize(float w, float h) {
    kCardW = std::clamp(w, kCardWMin, kCardWMax);
    kUserCardH = std::clamp(h, kCardHMin, kCardHMax);
    applyLayout();
}

float userCardW() { return kCardW; }
float userCardH() { return kUserCardH; }

int panelTaskVisibleRows(const PanelModel& m) {
    setUserCardSize(m.userCardW, m.userCardH);
    cardHeight(m);
    if (m.view == PanelView::Tasks) return layoutTasksRows();
    if (m.view == PanelView::Overview) {
        int rows = 0;
        bool quick = false, sys = false;
        layoutOverview(m, rows, quick, sys);
        return rows;
    }
    return 0;
}

void renderQuickPanel(Gdiplus::Graphics& g, int& outWidth, int& outHeight,
                      const PanelModel& m, std::vector<PanelHit>& outHits) {
    outHits.clear();
    // 自由变换：卡片尺寸由用户拖拽决定，内容布局随尺寸自适应
    setUserCardSize(m.userCardW, m.userCardH);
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
    }

    // 插件开关弹层：画在页面之上、涟漪之下
    if (m.drawerOpen) {
        drawDrawer(g, m, cardX, cardY, cardH, outHits);
    }

    // 边缘拖拽提示：鼠标悬停在卡片边缘时，沿对应边画一条靛蓝高亮线
    if (m.hoverEdge != 0) {
        Gdiplus::Pen edgePen(rgba(255, 79, 70, 229), 3.0f);
        edgePen.SetStartCap(Gdiplus::LineCapRound);
        edgePen.SetEndCap(Gdiplus::LineCapRound);
        const float l = cardX + 2.0f, r = cardX + kCardW - 2.0f;
        const float t = cardY + 2.0f, b = cardY + cardH - 2.0f;
        if (m.hoverEdge & 1) g.DrawLine(&edgePen, l, t + 10.0f, l, b - 10.0f);
        if (m.hoverEdge & 2) g.DrawLine(&edgePen, r, t + 10.0f, r, b - 10.0f);
        if (m.hoverEdge & 4) g.DrawLine(&edgePen, l + 10.0f, t, r - 10.0f, t);
        if (m.hoverEdge & 8) g.DrawLine(&edgePen, l + 10.0f, b, r - 10.0f, b);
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
