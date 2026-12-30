#include "QuickPanelUi.h"

#include "PetEffects.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cwchar>

namespace pet {
namespace {

// ---- 画布尺寸常量（窗口坐标含阴影留白） ----
constexpr float kPad = 14.0f;          // 四周阴影留白
constexpr float kCardW = 320.0f;
constexpr float kCardR = 20.0f;
constexpr float kHeaderH = 74.0f;
constexpr float kFooterH = 30.0f;
constexpr float kInnerPad = 10.0f;

// 调色板
Gdiplus::Color rgba(BYTE a, int r, int g, int b) {
    return Gdiplus::Color(a, static_cast<BYTE>(r), static_cast<BYTE>(g),
                          static_cast<BYTE>(b));
}
const Gdiplus::Color kInk(255, 46, 62, 102);       // 主文字（深蓝灰）
const Gdiplus::Color kInkSub(255, 139, 154, 184);  // 次级文字
const Gdiplus::Color kInkFaint(255, 154, 169, 198);
const Gdiplus::Color kLine(255, 227, 234, 247);
const Gdiplus::Color kHover(255, 242, 247, 255);
const Gdiplus::Color kAccent(255, 74, 107, 214);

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

void fillRoundRect(Gdiplus::Graphics& g, float x, float y, float w, float h,
                   float r, const Gdiplus::Color& color) {
    Gdiplus::GraphicsPath p;
    addRoundRect(p, x, y, w, h, r);
    Gdiplus::SolidBrush b(color);
    g.FillPath(&b, &p);
}

void strokeRoundRect(Gdiplus::Graphics& g, float x, float y, float w, float h,
                     float r, const Gdiplus::Color& color, float width = 1.0f) {
    Gdiplus::GraphicsPath p;
    addRoundRect(p, x, y, w, h, r);
    Gdiplus::Pen pen(color, width);
    pen.SetLineJoin(Gdiplus::LineJoinRound);
    g.DrawPath(&pen, &p);
}

struct FontSet {
    explicit FontSet(bool bold)
        : font(pickCjkFontFamily(), 13.0f,
               bold ? Gdiplus::FontStyleBold : Gdiplus::FontStyleRegular,
               Gdiplus::UnitPixel) {}
    Gdiplus::Font font;
};

Gdiplus::SizeF measureText(Gdiplus::Graphics& g, const std::wstring& s, float size,
                           bool bold = false) {
    Gdiplus::Font font(pickCjkFontFamily(), size,
                       bold ? Gdiplus::FontStyleBold : Gdiplus::FontStyleRegular,
                       Gdiplus::UnitPixel);
    Gdiplus::RectF bound;
    g.MeasureString(s.c_str(), static_cast<INT>(s.size()), &font,
                    Gdiplus::PointF(0.0f, 0.0f), &bound);
    return Gdiplus::SizeF(bound.Width, bound.Height);
}

// align: 0 左对齐 1 居中 2 右对齐；verticalCenter: 以 y 为垂直中心
void drawText(Gdiplus::Graphics& g, const std::wstring& s, float x, float y,
              float size, const Gdiplus::Color& color, bool bold = false,
              int align = 0, bool verticalCenter = false) {
    if (s.empty()) return;
    Gdiplus::Font font(pickCjkFontFamily(), size,
                       bold ? Gdiplus::FontStyleBold : Gdiplus::FontStyleRegular,
                       Gdiplus::UnitPixel);
    Gdiplus::StringFormat fmt;
    fmt.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap |
                       Gdiplus::StringFormatFlagsNoClip);
    fmt.SetAlignment(align == 1   ? Gdiplus::StringAlignmentCenter
                     : align == 2 ? Gdiplus::StringAlignmentFar
                                  : Gdiplus::StringAlignmentNear);
    fmt.SetLineAlignment(verticalCenter ? Gdiplus::StringAlignmentCenter
                                        : Gdiplus::StringAlignmentNear);
    Gdiplus::SolidBrush brush(color);
    g.DrawString(s.c_str(), static_cast<INT>(s.size()), &font,
                 Gdiplus::PointF(x, y), &fmt, &brush);
}

void drawChevron(Gdiplus::Graphics& g, float cx, float cy, float dir,
                 const Gdiplus::Color& color, float scale = 1.0f) {
    Gdiplus::Pen pen(color, 1.8f);
    pen.SetStartCap(Gdiplus::LineCapRound);
    pen.SetEndCap(Gdiplus::LineCapRound);
    pen.SetLineJoin(Gdiplus::LineJoinRound);
    Gdiplus::PointF pts[3] = {{cx - 2.4f * dir * scale, cy - 5.2f * scale},
                              {cx + 2.8f * dir * scale, cy},
                              {cx - 2.4f * dir * scale, cy + 5.2f * scale}};
    g.DrawLines(&pen, pts, 3);
}

void drawCheck(Gdiplus::Graphics& g, float cx, float cy, float size,
               const Gdiplus::Color& color, float stroke = 2.0f) {
    Gdiplus::Pen pen(color, stroke);
    pen.SetStartCap(Gdiplus::LineCapRound);
    pen.SetEndCap(Gdiplus::LineCapRound);
    pen.SetLineJoin(Gdiplus::LineJoinRound);
    Gdiplus::PointF pts[3] = {{cx - size * 0.52f, cy + size * 0.02f},
                              {cx - size * 0.10f, cy + size * 0.42f},
                              {cx + size * 0.56f, cy - size * 0.40f}};
    g.DrawLines(&pen, pts, 3);
}

// 彩色圆角小徽章 + 单字图标
void drawBadge(Gdiplus::Graphics& g, float x, float y, float size,
               const Gdiplus::Color& bg, const Gdiplus::Color& fg,
               const wchar_t* glyph) {
    fillRoundRect(g, x, y, size, size, size * 0.30f, bg);
    drawText(g, glyph, x + size * 0.5f, y + size * 0.5f, size * 0.46f, fg, true, 1,
             true);
}

// 右侧小胶囊
void drawPill(Gdiplus::Graphics& g, float rightX, float cy, const std::wstring& s,
              const Gdiplus::Color& bg, const Gdiplus::Color& fg,
              float fontSize = 11.0f, bool bold = false) {
    const Gdiplus::SizeF sz = measureText(g, s, fontSize, bold);
    const float h = 22.0f;
    const float w = std::max(34.0f, sz.Width + 14.0f);
    fillRoundRect(g, rightX - w, cy - h * 0.5f, w, h, h * 0.5f, bg);
    drawText(g, s, rightX - w * 0.5f, cy, fontSize, fg, bold, 1, true);
}

// 开关
void drawToggle(Gdiplus::Graphics& g, float rightX, float cy, bool on) {
    const float w = 42.0f, h = 24.0f;
    const float x = rightX - w, y = cy - h * 0.5f;
    if (on) {
        Gdiplus::LinearGradientBrush grad(
            Gdiplus::PointF(x, y), Gdiplus::PointF(x + w, y),
            rgba(255, 86, 196, 150), rgba(255, 60, 178, 118));
        Gdiplus::GraphicsPath p;
        addRoundRect(p, x, y, w, h, h * 0.5f);
        g.FillPath(&grad, &p);
    } else {
        fillRoundRect(g, x, y, w, h, h * 0.5f, rgba(255, 220, 229, 242));
    }
    const float kx = on ? x + w - 12.0f : x + 12.0f;
    Gdiplus::SolidBrush knob(rgba(255, 255, 255, 255));
    g.FillEllipse(&knob, kx - 9.0f, cy - 9.0f, 18.0f, 18.0f);
}

void drawSoftShadow(Gdiplus::Graphics& g, float x, float y, float w, float h,
                    float r) {
    for (int i = 7; i >= 1; --i) {
        const float inflate = static_cast<float>(i) * 1.8f;
        const BYTE a = static_cast<BYTE>(7 + i);  // 越外层越淡
        fillRoundRect(g, x - inflate, y - inflate + 4.0f, w + inflate * 2.0f,
                      h + inflate * 2.0f, r + inflate, rgba(a, 28, 42, 82));
    }
}

std::wstring formatSeconds(int sec) {
    if (sec < 0) sec = 0;
    wchar_t buf[32]{};
    std::swprintf(buf, 32, L"%d:%02d", sec / 60, sec % 60);
    return buf;
}

std::wstring formatMinutes(int sec) {
    if (sec < 0) sec = 0;
    const int m = (sec + 59) / 60;
    wchar_t buf[32]{};
    std::swprintf(buf, 32, L"%d", m);
    return buf;
}

// ---- 各页高度计算（不含头部的 footer 等统一在这里算） ----
float contentHeight(const PanelModel& m) {
    switch (m.view) {
        case PanelView::Home:
            return 8.0f + 4.0f * 58.0f + 3.0f * 6.0f + 10.0f + kFooterH;
        case PanelView::Tasks: {
            const size_t n = std::min<size_t>(m.tasks.size(), 6);
            const float rowsH =
                n == 0 ? 40.0f
                       : static_cast<float>(n) * 42.0f +
                             static_cast<float>(n - 1) * 5.0f;
            return 8.0f + rowsH + 10.0f + 40.0f + 10.0f + kFooterH;
        }
        case PanelView::Reminders:
            // 8 顶边距 + 三行开关 174 + 8 + 标签 22 + 快捷按钮 42 + 状态行 30 + 底栏
            return 8.0f + 174.0f + 8.0f + 22.0f + 42.0f + 30.0f + kFooterH;
        case PanelView::Word:
            return 8.0f + 158.0f + 12.0f + 42.0f + 12.0f + kFooterH;
    }
    return 300.0f;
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

// ---- 头部 ----
void drawHeader(Gdiplus::Graphics& g, const PanelModel& m, float cardX, float cardY,
                float cardW) {
    const float midY = cardY + kHeaderH * 0.5f;

    if (m.view == PanelView::Home) {
        // 头像
        const float cx = cardX + 42.0f;
        const float cy = midY + 1.0f;
        constexpr float r = 24.0f;
        Gdiplus::SolidBrush shadow(rgba(40, 30, 50, 100));
        g.FillEllipse(&shadow, cx - r - 1.0f, cy - r + 1.5f, (r + 1) * 2,
                      (r + 1) * 2);
        if (m.avatar != nullptr) {
            Gdiplus::GraphicsPath clip;
            clip.AddEllipse(cx - r, cy - r, r * 2.0f, r * 2.0f);
            const Gdiplus::GraphicsState st = g.Save();
            g.SetClip(&clip);
            g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
            g.DrawImage(m.avatar, cx - r, cy - r, r * 2.0f, r * 2.0f);
            g.Restore(st);
        } else {
            Gdiplus::LinearGradientBrush grad(
                Gdiplus::PointF(cx - r, cy - r), Gdiplus::PointF(cx + r, cy + r),
                rgba(255, 170, 200, 240), rgba(255, 150, 190, 255));
            g.FillEllipse(&grad, cx - r, cy - r, r * 2.0f, r * 2.0f);
            drawText(g, L"助", cx, cy, 20.0f, rgba(255, 255, 255, 255), true, 1, true);
        }
        Gdiplus::Pen ring(rgba(255, 255, 255, 255), 3.0f);
        g.DrawEllipse(&ring, cx - r, cy - r, r * 2.0f, r * 2.0f);

        drawText(g, m.greeting, cardX + 78.0f, midY - 21.0f, 16.0f, kInk, true, 0,
                 true);
        drawText(g, m.dateLine, cardX + 78.0f, midY + 3.0f, 11.5f, kInkSub, false,
                 0, true);

        // 右上角「助手在线」小胶囊
        const float px = cardX + cardW - 14.0f;
        const float py = midY - 6.0f;
        const Gdiplus::SizeF sz = measureText(g, L"助手在线", 10.5f);
        const float pw = sz.Width + 26.0f;
        fillRoundRect(g, px - pw, py - 11.0f, pw, 22.0f, 11.0f,
                      rgba(210, 255, 255, 255));
        Gdiplus::SolidBrush dot(rgba(255, 82, 196, 128));
        g.FillEllipse(&dot, px - pw + 9.0f, py - 4.0f, 8.0f, 8.0f);
        drawText(g, L"助手在线", px - pw + 21.0f, py, 10.5f, rgba(255, 86, 138, 122),
                 false, 0, true);
    } else {
        // 返回按钮
        const float bx = cardX + 14.0f;
        const float by = midY - 16.0f;
        fillRoundRect(g, bx, by, 32.0f, 32.0f, 16.0f, rgba(215, 255, 255, 255));
        strokeRoundRect(g, bx, by, 32.0f, 32.0f, 16.0f, rgba(255, 227, 234, 247));
        drawChevron(g, bx + 16.0f, by + 16.0f, -1.0f, rgba(255, 74, 107, 214), 0.95f);

        const wchar_t* title = L"";
        const wchar_t* sub = L"";
        switch (m.view) {
            case PanelView::Tasks:
                title = L"今日任务";
                sub = L"把今天要做的事一件件划掉";
                break;
            case PanelView::Reminders:
                title = L"提醒与专注";
                sub = L"照顾好自己的节奏";
                break;
            case PanelView::Word:
                title = L"每日一词";
                sub = L"每天多认识一个词";
                break;
            default:
                break;
        }
        drawText(g, title, cardX + 58.0f, midY - 18.0f, 16.5f, kInk, true, 0, true);
        drawText(g, sub, cardX + 58.0f, midY + 7.0f, 11.5f, kInkSub, false, 0, true);

        // 右上角状态胶囊
        const float px = cardX + cardW - 14.0f;
        if (m.view == PanelView::Tasks) {
            wchar_t buf[32]{};
            int done = 0;
            for (bool d : m.taskDone) done += d ? 1 : 0;
            std::swprintf(buf, 32, L"%d/%d", done, static_cast<int>(m.tasks.size()));
            const bool all = !m.tasks.empty() && done == static_cast<int>(m.tasks.size());
            drawPill(g, px, midY, buf,
                     all ? rgba(255, 226, 248, 235) : rgba(255, 233, 241, 255),
                     all ? rgba(255, 30, 150, 108) : rgba(255, 61, 123, 247), 11.0f,
                     true);
        } else if (m.view == PanelView::Reminders) {
            if (m.focusOn) {
                drawPill(g, px, midY, L"专注中", rgba(255, 241, 236, 255),
                         rgba(255, 217, 119, 43), 11.0f, true);
            }
        } else if (m.view == PanelView::Word) {
            wchar_t buf[48]{};
            std::swprintf(buf, 48, L"已记 %d/%d", m.knownCount, m.wordTotal);
            drawPill(g, px, midY, buf, rgba(255, 255, 233, 243),
                     rgba(255, 219, 74, 139), 10.5f, true);
        }
    }
}

// ---- 通用列表行（Home / Reminders 共用） ----
void drawListRow(Gdiplus::Graphics& g, const PanelModel& m, int id, float x,
                 float y, float w, float h, const wchar_t* glyph,
                 const Gdiplus::Color& soft, const Gdiplus::Color& dark,
                 const std::wstring& title, const std::wstring& sub,
                 std::vector<PanelHit>& hits) {
    if (m.hoverId == id) {
        fillRoundRect(g, x, y, w, h, 13.0f, kHover);
    }
    drawBadge(g, x + 10.0f, y + (h - 38.0f) * 0.5f, 38.0f, soft, dark, glyph);
    drawText(g, title, x + 60.0f, y + h * 0.5f - 10.0f, 13.5f, kInk, true, 0, true);
    drawText(g, sub, x + 60.0f, y + h * 0.5f + 11.0f, 11.0f, kInkSub, false, 0, true);
    pushHit(hits, id, x, y, w, h);
}

void drawHome(Gdiplus::Graphics& g, const PanelModel& m, float cardX, float cardY,
              float cardH, std::vector<PanelHit>& hits) {
    const float rowX = cardX + kInnerPad;
    const float rowW = kCardW - kInnerPad * 2.0f;
    float y = cardY + kHeaderH + 8.0f;

    // 微信聊天
    drawListRow(g, m, kPanelWeChat, rowX, y, rowW, 58.0f, L"聊",
                rgba(255, 228, 247, 238), rgba(255, 25, 163, 93), L"微信聊天",
                L"一键打开微信，和朋友聊两句", hits);
    drawChevron(g, rowX + rowW - 20.0f, y + 29.0f, 1.0f, kInkFaint, 1.0f);
    y += 64.0f;

    // 今日任务
    {
        int done = 0;
        for (bool d : m.taskDone) done += d ? 1 : 0;
        const int total = static_cast<int>(m.tasks.size());
        if (m.hoverId == kPanelTasks) {
            fillRoundRect(g, rowX, y, rowW, 58.0f, 13.0f, kHover);
        }
        drawBadge(g, rowX + 10.0f, y + 10.0f, 38.0f, rgba(255, 232, 241, 255),
                  rgba(255, 62, 124, 246), L"任");
        drawText(g, L"今日任务", rowX + 60.0f, y + 19.0f, 13.5f, kInk, true, 0, true);
        drawText(g, L"把今天要做的事一件件划掉", rowX + 60.0f, y + 40.0f, 11.0f,
                 kInkSub, false, 0, true);
        if (total > 0 && done == total) {
            drawPill(g, rowX + rowW - 12.0f, y + 29.0f, L"全部完成",
                     rgba(255, 224, 247, 236), rgba(255, 26, 152, 108), 11.0f, true);
        } else if (total > 0) {
            wchar_t buf[24]{};
            std::swprintf(buf, 24, L"%d/%d", done, total);
            drawPill(g, rowX + rowW - 12.0f, y + 29.0f, buf, rgba(255, 234, 242, 255),
                     rgba(255, 62, 124, 246), 11.0f, true);
        } else {
            drawChevron(g, rowX + rowW - 20.0f, y + 29.0f, 1.0f, kInkFaint, 1.0f);
        }
        pushHit(hits, kPanelTasks, rowX, y, rowW, 58.0f);
    }
    y += 64.0f;

    // 提醒与专注
    {
        if (m.hoverId == kPanelReminders) {
            fillRoundRect(g, rowX, y, rowW, 58.0f, 13.0f, kHover);
        }
        drawBadge(g, rowX + 10.0f, y + 10.0f, 38.0f, rgba(255, 242, 226, 255),
                  rgba(255, 222, 141, 34), L"醒");
        drawText(g, L"提醒与专注", rowX + 60.0f, y + 19.0f, 13.5f, kInk, true, 0,
                 true);
        drawText(g, L"喝水、久坐提醒与 25 分钟专注计时", rowX + 60.0f, y + 40.0f, 11.0f,
                 kInkSub, false, 0, true);
        if (m.focusOn) {
            drawPill(g, rowX + rowW - 12.0f, y + 29.0f, L"专注中",
                     rgba(255, 241, 232, 255), rgba(255, 214, 118, 42), 11.0f, true);
        } else {
            drawChevron(g, rowX + rowW - 20.0f, y + 29.0f, 1.0f, kInkFaint, 1.0f);
        }
        pushHit(hits, kPanelReminders, rowX, y, rowW, 58.0f);
    }
    y += 64.0f;

    // 每日一词
    {
        if (m.hoverId == kPanelWord) {
            fillRoundRect(g, rowX, y, rowW, 58.0f, 13.0f, kHover);
        }
        drawBadge(g, rowX + 10.0f, y + 10.0f, 38.0f, rgba(255, 236, 244, 255),
                  rgba(255, 209, 70, 150), L"词");
        drawText(g, L"每日一词", rowX + 60.0f, y + 19.0f, 13.5f, kInk, true, 0, true);
        drawText(g, L"每天花 10 秒记一个英文单词", rowX + 60.0f, y + 40.0f, 11.0f,
                 kInkSub, false, 0, true);
        if (m.knownCount > 0) {
            wchar_t buf[32]{};
            std::swprintf(buf, 32, L"已记 %d", m.knownCount);
            drawPill(g, rowX + rowW - 12.0f, y + 29.0f, buf,
                     rgba(255, 255, 238, 244), rgba(255, 211, 72, 147), 11.0f, true);
        } else {
            drawChevron(g, rowX + rowW - 20.0f, y + 29.0f, 1.0f, kInkFaint, 1.0f);
        }
        pushHit(hits, kPanelWord, rowX, y, rowW, 58.0f);
    }

    drawText(g, L"点击空白处收起 · 右键桌宠可以告别", cardX + kCardW * 0.5f,
             cardY + cardH - kFooterH * 0.55f, 10.5f, kInkFaint, false, 1, true);
}

void drawTasks(Gdiplus::Graphics& g, const PanelModel& m, float cardX, float cardY,
               float cardH, std::vector<PanelHit>& hits) {
    const float rowX = cardX + kInnerPad;
    const float rowW = kCardW - kInnerPad * 2.0f;
    float y = cardY + kHeaderH + 8.0f;

    const size_t n = std::min<size_t>(m.tasks.size(), 6);
    if (n == 0) {
        drawText(g, L"还没有任务，点下面按钮写一份今天的清单吧～", cardX + kCardW * 0.5f,
                 y + 22.0f, 12.0f, kInkSub, false, 1, true);
        y += 40.0f + 10.0f;
    } else {
        for (size_t i = 0; i < n; ++i) {
            const bool done = i < m.taskDone.size() && m.taskDone[i];
            const int id = kPanelTaskRowBase + static_cast<int>(i);
            if (m.hoverId == id) {
                fillRoundRect(g, rowX, y, rowW, 42.0f, 12.0f, kHover);
            }
            const float ccx = rowX + 24.0f;
            const float ccy = y + 21.0f;
            constexpr float r = 9.5f;
            if (done) {
                Gdiplus::LinearGradientBrush grad(
                    Gdiplus::PointF(ccx - r, ccy - r), Gdiplus::PointF(ccx + r, ccy + r),
                    rgba(255, 108, 162, 255), rgba(255, 135, 123, 255));
                g.FillEllipse(&grad, ccx - r, ccy - r, r * 2.0f, r * 2.0f);
                drawCheck(g, ccx, ccy, 10.0f, rgba(255, 255, 255, 255), 1.9f);
            } else {
                Gdiplus::SolidBrush white(rgba(255, 255, 255, 255));
                g.FillEllipse(&white, ccx - r, ccy - r, r * 2.0f, r * 2.0f);
                Gdiplus::Pen pen(rgba(255, 188, 202, 226), 1.5f);
                g.DrawEllipse(&pen, ccx - r, ccy - r, r * 2.0f, r * 2.0f);
            }

            const std::wstring& text = m.tasks[i];
            if (done) {
                drawText(g, text, rowX + 46.0f, ccy, 13.0f, kInkFaint, false, 0, true);
                const Gdiplus::SizeF sz = measureText(g, text, 13.0f);
                Gdiplus::Pen strike(kInkFaint, 1.2f);
                g.DrawLine(&strike, rowX + 46.0f,
                           ccy + 1.0f, rowX + 46.0f + sz.Width, ccy + 1.0f);
            } else {
                drawText(g, text, rowX + 46.0f, ccy, 13.0f, kInk, false, 0, true);
            }
            pushHit(hits, id, rowX, y, rowW, 42.0f);
            y += 42.0f + (i + 1 < n ? 5.0f : 0.0f);
        }
        y += 10.0f;
    }

    // 编辑任务清单按钮
    if (m.hoverId == kPanelEditTasks) {
        fillRoundRect(g, rowX, y, rowW, 40.0f, 12.0f, rgba(255, 236, 244, 255));
    } else {
        fillRoundRect(g, rowX, y, rowW, 40.0f, 12.0f, rgba(255, 246, 249, 255));
    }
    strokeRoundRect(g, rowX, y, rowW, 40.0f, 12.0f, rgba(255, 220, 230, 247));
    drawText(g, L"编辑任务清单（用记事本打开）", cardX + kCardW * 0.5f, y + 20.0f,
             12.0f, kAccent, true, 1, true);
    pushHit(hits, kPanelEditTasks, rowX, y, rowW, 40.0f);

    drawText(g, L"点圆圈打勾 · 改完保存后重新打开即可同步", cardX + kCardW * 0.5f,
             cardY + cardH - kFooterH * 0.55f, 10.5f, kInkFaint, false, 1, true);
}

void drawReminders(Gdiplus::Graphics& g, const PanelModel& m, float cardX,
                   float cardY, float cardH, std::vector<PanelHit>& hits) {
    const float rowX = cardX + kInnerPad;
    const float rowW = kCardW - kInnerPad * 2.0f;
    float y = cardY + kHeaderH + 8.0f;

    // 喝水提醒
    drawListRow(g, m, kPanelWater, rowX, y, rowW, 54.0f, L"喝",
                rgba(255, 228, 247, 251), rgba(255, 28, 153, 187), L"喝水提醒",
                L"每 45 分钟提醒喝口水", hits);
    drawToggle(g, rowX + rowW - 14.0f, y + 27.0f, m.waterOn);
    y += 60.0f;

    // 久坐提醒
    drawListRow(g, m, kPanelSit, rowX, y, rowW, 54.0f, L"动",
                rgba(255, 255, 241, 228), rgba(255, 217, 123, 43), L"久坐提醒",
                L"每 60 分钟起来活动一下", hits);
    drawToggle(g, rowX + rowW - 14.0f, y + 27.0f, m.sitOn);
    y += 60.0f;

    // 专注计时
    {
        std::wstring title = m.focusOn ? L"专注计时进行中" : L"专注计时 25 分钟";
        std::wstring sub = m.focusOn
                               ? (L"剩 " + formatSeconds(m.focusRemainSec) +
                                  L" · 点击可提前结束")
                               : L"开始后我会安静陪你专注";
        drawListRow(g, m, kPanelFocus, rowX, y, rowW, 54.0f, L"专",
                    rgba(255, 240, 234, 255), rgba(255, 120, 88, 222), title, sub, hits);
        if (m.focusOn) {
            drawPill(g, rowX + rowW - 12.0f, y + 27.0f, L"停止",
                     rgba(255, 233, 238, 255), rgba(255, 217, 83, 111), 11.5f, true);
        } else {
            drawPill(g, rowX + rowW - 12.0f, y + 27.0f, L"开始",
                     rgba(255, 234, 242, 255), rgba(255, 61, 123, 247), 11.5f, true);
        }
    }
    y += 54.0f + 8.0f;

    drawText(g, L"临时提醒", rowX + 8.0f, y + 11.0f, 11.5f, kInkSub, true, 0, true);
    y += 22.0f;

    // 5 / 15 / 30 分钟快捷按钮
    const float gap = 8.0f;
    const float bw = (rowW - gap * 2.0f) / 3.0f;
    const wchar_t* labels[3] = {L"5 分钟后", L"15 分钟后", L"30 分钟后"};
    const int ids[3] = {kPanelQuick5, kPanelQuick15, kPanelQuick30};
    for (int i = 0; i < 3; ++i) {
        const float bx = rowX + static_cast<float>(i) * (bw + gap);
        const bool hov = m.hoverId == ids[i];
        fillRoundRect(g, bx, y, bw, 40.0f, 13.0f,
                      hov ? rgba(255, 236, 244, 255) : rgba(255, 246, 249, 255));
        strokeRoundRect(g, bx, y, bw, 40.0f, 13.0f, rgba(255, 220, 230, 247));
        drawText(g, labels[i], bx + bw * 0.5f, y + 20.0f, 12.0f,
                 hov ? kAccent : rgba(255, 74, 90, 133), true, 1, true);
        pushHit(hits, ids[i], bx, y, bw, 40.0f);
    }
    y += 40.0f + 4.0f;

    if (m.quickRemainSec > 0) {
        drawText(g, L"已设置临时提醒 · 剩 " + formatSeconds(m.quickRemainSec),
                 rowX + 8.0f, y + 12.0f, 11.5f, rgba(255, 201, 130, 30), false, 0, true);
    } else {
        drawText(g, L"点一下，到点我会用气泡和爱心提醒你", rowX + 8.0f, y + 12.0f,
                 11.5f, kInkFaint, false, 0, true);
    }

    drawText(g, L"专注计时用于番茄工作法 · 随时可以停止", cardX + kCardW * 0.5f,
             cardY + cardH - kFooterH * 0.55f, 10.5f, kInkFaint, false, 1, true);
}

void drawWord(Gdiplus::Graphics& g, const PanelModel& m, float cardX, float cardY,
              float cardH, std::vector<PanelHit>& hits) {
    const float innerX = cardX + 12.0f;
    const float innerW = kCardW - 24.0f;
    const float cardTop = cardY + kHeaderH + 8.0f;
    const float cardHt = 158.0f;

    // 单词卡片
    fillRoundRect(g, innerX, cardTop, innerW, cardHt, 16.0f,
                  rgba(255, 247, 250, 255));
    strokeRoundRect(g, innerX, cardTop, innerW, cardHt, 16.0f, rgba(255, 231, 239, 251));
    // 左上角小装饰
    fillRoundRect(g, innerX + 12.0f, cardTop + 12.0f, 6.0f, 6.0f, 3.0f,
                  rgba(255, 255, 158, 196));
    fillRoundRect(g, innerX + innerW - 18.0f, cardTop + cardHt - 18.0f, 6.0f, 6.0f, 3.0f,
                  rgba(255, 160, 200, 255));

    const float cx = cardX + kCardW * 0.5f;
    drawText(g, m.word, cx, cardTop + 46.0f, 30.0f, kInk, true, 1, true);
    drawText(g, m.phonetic, cx, cardTop + 78.0f, 12.5f, kInkSub, false, 1, true);
    drawText(g, m.meaning, cx, cardTop + 106.0f, 13.5f, rgba(255, 61, 76, 115), true,
             1, true);
    drawText(g, m.example, cx, cardTop + 132.0f, 11.5f, kInkFaint, false, 1, true);

    // 两个按钮
    const float by = cardTop + cardHt + 12.0f;
    const float gap = 10.0f;
    const float bw = (innerW - gap) * 0.5f;
    const float bh = 42.0f;

    const bool hovNext = m.hoverId == kPanelWordNext;
    fillRoundRect(g, innerX, by, bw, bh, 21.0f,
                  hovNext ? rgba(255, 236, 244, 255) : rgba(255, 246, 249, 255));
    strokeRoundRect(g, innerX, by, bw, bh, 21.0f, rgba(255, 218, 229, 247));
    drawText(g, L"换一个", innerX + bw * 0.5f, by + bh * 0.5f, 13.0f,
             hovNext ? kAccent : rgba(255, 74, 90, 133), true, 1, true);
    pushHit(hits, kPanelWordNext, innerX, by, bw, bh);

    const float bx2 = innerX + bw + gap;
    Gdiplus::LinearGradientBrush grad(
        Gdiplus::PointF(bx2, by), Gdiplus::PointF(bx2 + bw, by + bh),
        rgba(255, 100, 160, 255), rgba(255, 132, 128, 255));
    Gdiplus::GraphicsPath bp;
    addRoundRect(bp, bx2, by, bw, bh, bh * 0.5f);
    g.FillPath(&grad, &bp);
    drawCheck(g, bx2 + 34.0f, by + bh * 0.5f, 11.0f, rgba(255, 255, 255, 255), 2.0f);
    drawText(g, L"我记住了", bx2 + bw * 0.5f + 8.0f, by + bh * 0.5f, 13.5f,
             rgba(255, 255, 255, 255), true, 1, true);
    pushHit(hits, kPanelWordKnown, bx2, by, bw, bh);

    drawText(g, L"不认识的词多看两遍就记住啦", cardX + kCardW * 0.5f,
             cardY + cardH - kFooterH * 0.55f, 10.5f, kInkFaint, false, 1, true);
}

}  // namespace

void renderQuickPanel(Gdiplus::Graphics& g, int& outWidth, int& outHeight,
                      const PanelModel& m, std::vector<PanelHit>& outHits) {
    outHits.clear();
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    g.SetTextRenderingHint(Gdiplus::TextRenderingHintAntiAlias);
    g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality);

    const float cardX = kPad;
    const float cardY = kPad;
    const float cardH = kHeaderH + contentHeight(m);
    outWidth = static_cast<int>(std::lround(kCardW + kPad * 2.0f));
    outHeight = static_cast<int>(std::lround(cardH + kPad * 2.0f));

    // 卡片投影
    drawSoftShadow(g, cardX, cardY, kCardW, cardH, kCardR);

    // 白色圆角卡片
    Gdiplus::GraphicsPath cardPath;
    addRoundRect(cardPath, cardX, cardY, kCardW, cardH, kCardR);
    Gdiplus::SolidBrush cardBg(rgba(252, 255, 255, 255));
    g.FillPath(&cardBg, &cardPath);

    // 暖色渐变头部（裁在卡片圆角内）
    {
        const Gdiplus::GraphicsState st = g.Save();
        g.SetClip(&cardPath);
        Gdiplus::LinearGradientBrush headerGrad(
            Gdiplus::PointF(cardX, cardY), Gdiplus::PointF(cardX + kCardW, cardY),
            rgba(255, 233, 243, 255), rgba(255, 255, 236, 246));
        g.FillRectangle(&headerGrad, cardX, cardY, kCardW, kHeaderH);
        // 头部两枚柔光装饰圆
        Gdiplus::SolidBrush deco(rgba(64, 255, 255, 255));
        g.FillEllipse(&deco, cardX + kCardW - 92.0f, cardY - 46.0f, 130.0f, 130.0f);
        g.FillEllipse(&deco, cardX + kCardW - 36.0f, cardY + 18.0f, 70.0f, 70.0f);
        g.Restore(st);
    }
    Gdiplus::Pen cardBorder(kLine, 1.0f);
    g.DrawPath(&cardBorder, &cardPath);

    drawHeader(g, m, cardX, cardY, kCardW);

    switch (m.view) {
        case PanelView::Home:
            drawHome(g, m, cardX, cardY, cardH, outHits);
            break;
        case PanelView::Tasks:
            drawTasks(g, m, cardX, cardY, cardH, outHits);
            break;
        case PanelView::Reminders:
            drawReminders(g, m, cardX, cardY, cardH, outHits);
            break;
        case PanelView::Word:
            drawWord(g, m, cardX, cardY, cardH, outHits);
            break;
    }

    if (m.view != PanelView::Home) {
        pushHit(outHits, kPanelBack, cardX + 12.0f, cardY + 19.0f, 36.0f, 36.0f);
    }
}

}  // namespace pet
