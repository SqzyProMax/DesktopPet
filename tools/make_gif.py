"""把 tools/preview_dump 生成的 RGBA 帧序列合成为 docs/preview.gif，并生成 docs/banner.png。

用法（在项目根目录）：
    python tools/make_gif.py build/preview.raw
依赖：Pillow（仅用于生成文档图片，不参与程序构建）
"""
from __future__ import annotations

import os
import sys

from PIL import Image, ImageDraw, ImageFilter, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
W, H = 340, 320   # 与 DesktopPet::kWidth / kHeight 保持一致
FONT_BOLD = r"C:\Windows\Fonts\msyhbd.ttc"
FONT_REG = r"C:\Windows\Fonts\msyh.ttc"


def gradient(size, top, bottom):
    img = Image.new("RGB", size)
    d = ImageDraw.Draw(img)
    w, h = size
    for y in range(h):
        t = y / max(1, h - 1)
        c = tuple(int(top[i] + (bottom[i] - top[i]) * t) for i in range(3))
        d.line([(0, y), (w, y)], fill=c)
    return img


def rounded_mask(size, radius):
    m = Image.new("L", size, 0)
    ImageDraw.Draw(m).rounded_rectangle([0, 0, size[0] - 1, size[1] - 1],
                                        radius=radius, fill=255)
    return m


def frame_on_backdrop(frame: Image.Image, scale: float = 1.12) -> Image.Image:
    """把透明宠物帧放到柔和的渐变圆角卡片背景上。"""
    cw, ch = round(W * scale), round(H * scale)
    bg = gradient((cw, ch), (226, 241, 255), (255, 226, 240)).convert("RGBA")
    # 柔和圆形高光
    gloss = Image.new("RGBA", (cw, ch), (0, 0, 0, 0))
    ImageDraw.Draw(gloss).ellipse([-cw * 0.3, -ch * 0.75, cw * 1.3, ch * 0.55],
                                  fill=(255, 255, 255, 90))
    bg.alpha_composite(gloss)
    pet = frame.resize((cw, ch), Image.LANCZOS)
    bg.alpha_composite(pet)
    out = Image.new("RGBA", (cw, ch), (0, 0, 0, 0))
    out.paste(bg, (0, 0), rounded_mask((cw, ch), 28))
    return out.convert("RGB")


def make_gif(raw_path: str):
    data = open(raw_path, "rb").read()
    frame_bytes = W * H * 4
    count = len(data) // frame_bytes
    frames = []
    for i in range(count):
        chunk = data[i * frame_bytes:(i + 1) * frame_bytes]
        rgba = Image.frombytes("RGBA", (W, H), chunk)
        frames.append(frame_on_backdrop(rgba).convert(
            "P", palette=Image.ADAPTIVE, colors=72))
    out = os.path.join(ROOT, "docs", "preview.gif")
    frames[0].save(out, save_all=True, append_images=frames[1:],
                   duration=30, loop=0, optimize=True, disposal=2)
    print(f"gif saved: {out} ({count} frames, {os.path.getsize(out) // 1024} KB)")


def make_banner():
    bw, bh = 1280, 480
    bg = gradient((bw, bh), (219, 238, 255), (255, 224, 238)).convert("RGBA")
    d = ImageDraw.Draw(bg)
    # 装饰圆
    for cx, cy, r, a in [(1080, 90, 170, 52), (120, 430, 200, 46),
                         (880, 420, 120, 40)]:
        layer = Image.new("RGBA", (bw, bh), (0, 0, 0, 0))
        ImageDraw.Draw(layer).ellipse([cx - r, cy - r, cx + r, cy + r],
                                      fill=(255, 255, 255, a))
        bg.alpha_composite(layer)

    title_font = ImageFont.truetype(FONT_BOLD, 58)
    sub_font = ImageFont.truetype(FONT_REG, 27)
    pill_font = ImageFont.truetype(FONT_REG, 21)
    small_font = ImageFont.truetype(FONT_REG, 21)

    d = ImageDraw.Draw(bg)
    d.text((72, 92), "蓝发小女仆 · 桌面效率助手", font=title_font, fill=(46, 62, 102))
    d.text((76, 180), "DesktopPet  ·  C++17 / Win32 原生  ·  零第三方依赖  ·  专业版面板",
           font=sub_font, fill=(86, 104, 150))

    pills = ["高 DPI 清晰", "多彩主题", "点击涟漪", "任务直达", "快捷工具"]
    x, y = 76, 244
    for p in pills:
        tw = d.textlength(p, font=pill_font)
        pw = int(tw) + 28
        if x + pw > 840:  # 别碰到右侧角色
            x, y = 76, y + 56
        layer = Image.new("RGBA", (bw, bh), (0, 0, 0, 0))
        ImageDraw.Draw(layer).rounded_rectangle(
            [x, y, x + pw, y + 44], radius=22, fill=(255, 255, 255, 205))
        bg.alpha_composite(layer)
        d = ImageDraw.Draw(bg)
        d.text((x + 14, y + 8), p, font=pill_font, fill=(64, 84, 132))
        x += pw + 12

    d.text((76, 412), "github.com/SqzyProMax/DesktopPet", font=small_font,
           fill=(120, 136, 172))

    # 右侧角色
    pet = Image.open(os.path.join(ROOT, "assets", "pet.png")).convert("RGBA")
    ph = 400
    pw = round(pet.width * ph / pet.height)
    pet = pet.resize((pw, ph), Image.LANCZOS)
    px, py = bw - pw - 84, bh - ph + 12
    shadow = Image.new("RGBA", (bw, bh), (0, 0, 0, 0))
    sh = Image.new("RGBA", (pw, ph), (56, 76, 130, 255))
    sh.putalpha(pet.split()[3].point(lambda v: int(v * 0.28)))
    shadow.alpha_composite(sh, (px + 8, py + 12))
    shadow = shadow.filter(ImageFilter.GaussianBlur(10))
    bg.alpha_composite(shadow)
    bg.alpha_composite(pet, (px, py))

    # 小图标角标
    icon = Image.open(os.path.join(ROOT, "resources", "app.ico")).convert("RGBA")
    icon = icon.resize((96, 96), Image.LANCZOS)
    bg.alpha_composite(icon, (bw - 150, 28))

    out = os.path.join(ROOT, "docs", "banner.png")
    bg.convert("RGB").save(out, optimize=True)
    print(f"banner saved: {out}")


if __name__ == "__main__":
    raw = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, "build", "preview.raw")
    make_gif(raw)
    make_banner()
