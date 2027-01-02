// 开发辅助工具：把助手面板的五个页面离屏渲染成 PNG（用于检查 UI 与生成文档图）。
// 用法: panel_preview <assets_dir> <out_dir>
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <gdiplus.h>

#include <cstdio>
#include <memory>
#include <string>
#include <vector>

#include "QuickPanelUi.h"
#include "UiScale.h"

namespace {

int getPngEncoderClsid(CLSID* clsid) {
    UINT num = 0, size = 0;
    Gdiplus::GetImageEncodersSize(&num, &size);
    if (size == 0) return -1;
    std::vector<BYTE> buf(size);
    auto* codecs = reinterpret_cast<Gdiplus::ImageCodecInfo*>(buf.data());
    Gdiplus::GetImageEncoders(num, size, codecs);
    for (UINT i = 0; i < num; ++i) {
        if (wcscmp(codecs[i].MimeType, L"image/png") == 0) {
            *clsid = codecs[i].Clsid;
            return static_cast<int>(i);
        }
    }
    return -1;
}

bool savePng(Gdiplus::Bitmap& bmp, const std::wstring& path) {
    CLSID clsid{};
    if (getPngEncoderClsid(&clsid) < 0) return false;
    return bmp.Save(path.c_str(), &clsid, nullptr) == Gdiplus::Ok;
}

pet::PanelModel baseModel(Gdiplus::Bitmap* avatar) {
    pet::PanelModel m;
    m.avatar = avatar;
    m.greeting = L"下午好";
    m.dateLine = L"12月30日 周三";
    m.clock = L"20:21";
    m.tasks = {
        {L"喝够 8 杯水", true, pet::kTaskActionWater, true, -1},
        {L"专注工作 2 小时", false, pet::kTaskActionFocus, true, -1},
        {L"背 10 个英文单词", false, pet::kTaskActionWord, false, -1},
        {L"回复微信消息", true, pet::kTaskActionWeChat, false, -1},
        {L"17:30 提交周报", false, pet::kTaskActionNone, false, 17 * 60 + 30},
        {L"23:00 前上床休息", false, pet::kTaskActionSleep, true, -1},
        {L"整理桌面与下载文件夹", false, pet::kTaskActionNone, false, -1},
        {L"读 20 页书", false, pet::kTaskActionNone, false, -1},
        {L"拉伸 10 分钟", false, pet::kTaskActionBreak, true, -1},
    };
    m.waterOn = true;
    m.sitOn = true;
    m.focusOn = false;
    m.focusRemainSec = 0;
    m.focusMinutes = 45;
    m.focusTotalSec = 45 * 60;
    m.waterMinutes = 45;
    m.sitMinutes = 60;
    m.chimeOn = true;
    m.quickRemainSec = 0;
    m.shortcuts = {{L"GitHub", L"https://github.com"}, {L"项目资料", L"D:////work"}};
    m.word = L"serendipity";
    m.phonetic = L"/ˌserənˈdɪpəti/";
    m.meaning = L"n. 意外发现珍奇事物的运气";
    m.example = L"Finding this cafe was pure serendipity.";
    m.knownCount = 5;
    m.wordTotal = 24;
    m.memPercent = 62;
    m.diskFreeGB = 128;
    m.diskTotalGB = 476;
    return m;
}

void renderAndSave(const pet::PanelModel& m, const std::wstring& path) {
    int w = 0, h = 0;
    std::vector<pet::PanelHit> hits;
    {
        Gdiplus::Bitmap probe(4, 4, PixelFormat32bppARGB);
        Gdiplus::Graphics pg(&probe);
        pet::renderQuickPanel(pg, w, h, m, hits);
    }
    Gdiplus::Bitmap bmp(w, h, PixelFormat32bppARGB);
    Gdiplus::Graphics g(&bmp);
    g.Clear(Gdiplus::Color(0, 0, 0, 0));
    pet::renderQuickPanel(g, w, h, m, hits);
    if (savePng(bmp, path)) {
        wprintf(L"saved %s (%dx%d, hits=%d)\n", path.c_str(), w, h,
                static_cast<int>(hits.size()));
    }
}

}  // namespace

int wmain(int argc, wchar_t** argv) {
    if (argc < 3) {
        wprintf(L"usage: panel_preview <assets_dir> <out_dir>\n");
        return 1;
    }
    // 与主程序一致：开启 DPI 感知并按系统 DPI 渲染（本机 150% 下输出 882px 宽的真实物理像素图）
    pet::enableDpiAwareness();
    pet::detectUiScale();
    Gdiplus::GdiplusStartupInput in;
    ULONG_PTR token = 0;
    Gdiplus::GdiplusStartup(&token, &in, nullptr);
    {
        std::wstring assets = argv[1];
        std::wstring out = argv[2];
        std::unique_ptr<Gdiplus::Bitmap> avatar;
        {
            std::unique_ptr<Gdiplus::Bitmap> src(
                new Gdiplus::Bitmap((assets + L"\\pet.png").c_str()));
            if (src->GetLastStatus() == Gdiplus::Ok) {
                avatar.reset(src->Clone(Gdiplus::Rect(48, 0, 304, 304),
                                        PixelFormat32bppARGB));
            }
        }

        pet::PanelModel m = baseModel(avatar.get());

        // 概览（悬停在一条任务的「去做」上）
        m.view = pet::PanelView::Overview;
        m.hoverId = pet::kPanelTaskGoBase + 1;
        renderAndSave(m, out + L"\\panel_overview.png");

        // 今日任务
        m.view = pet::PanelView::Tasks;
        m.hoverId = pet::kPanelTaskGoBase + 2;
        renderAndSave(m, out + L"\\panel_tasks.png");

        // 今日任务（滚到第 5 条，验证滚动条与滚动窗口）
        {
            pet::PanelModel t = m;
            t.view = pet::PanelView::Tasks;
            t.taskScroll = 4;
            renderAndSave(t, out + L"\\panel_tasks_scroll.png");
        }

        // 专注与提醒（45 分钟一轮进行中，悬停喝水间隔）
        m.view = pet::PanelView::Focus;
        m.focusOn = true;
        m.focusTotalSec = 45 * 60;
        m.focusRemainSec = 32 * 60 + 18;
        m.quickRemainSec = 12 * 60 + 30;
        m.hoverId = pet::kPanelWaterEvery;
        renderAndSave(m, out + L"\\panel_focus.png");

        // 每日一词
        m.view = pet::PanelView::Word;
        m.wordKnownNow = false;
        m.hoverId = pet::kPanelWordKnown;
        renderAndSave(m, out + L"\\panel_word.png");

        // 快捷工具（含 2 个自定义入口 + 添加入口，悬停删除按钮）
        m.view = pet::PanelView::Tools;
        m.focusOn = false;
        m.hoverId = pet::kPanelShortcutBase + 0;
        renderAndSave(m, out + L"\\panel_tools.png");

        // 窄卡（400 宽）验证紧凑布局不溢出
        {
            pet::PanelModel t = m;
            t.userCardW = 400.0f;
            t.userCardH = 560.0f;
            t.view = pet::PanelView::Focus;
            t.focusOn = false;
            t.hoverId = pet::kPanelNone;
            renderAndSave(t, out + L"\\panel_focus_compact.png");
        }
    }
    Gdiplus::GdiplusShutdown(token);
    return 0;
}
