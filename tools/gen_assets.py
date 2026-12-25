# -*- coding: utf-8 -*-
"""
资源生成脚本：使用 Pillow 程序化生成游戏所需的全部 PNG 贴图与图标。
运行：python tools/gen_assets.py
输出：res/ 目录
"""
import math
import os
import random

from PIL import Image, ImageDraw, ImageFilter

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "res")
os.makedirs(OUT, exist_ok=True)


# ----------------------------------------------------------------------------
# 基础工具
# ----------------------------------------------------------------------------
def clamp(v, lo, hi):
    return lo if v < lo else (hi if v > hi else v)


def shade(c, f):
    """f>0 变亮，f<0 变暗"""
    r, g, b = c[:3]
    if f >= 0:
        r = int(r + (255 - r) * f)
        g = int(g + (255 - g) * f)
        b = int(b + (255 - b) * f)
    else:
        r = int(r * (1 + f))
        g = int(g * (1 + f))
        b = int(b * (1 + f))
    return (clamp(r, 0, 255), clamp(g, 0, 255), clamp(b, 0, 255))


def radial_glow(size, center, radius, color, alpha=255, power=2.0):
    """生成一个径向渐变发光图（RGBA）"""
    img = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    px = img.load()
    cx, cy = center
    for y in range(size):
        for x in range(size):
            d = math.hypot(x - cx, y - cy) / radius
            if d < 1.0:
                a = int(alpha * ((1.0 - d) ** power))
                px[x, y] = (color[0], color[1], color[2], clamp(a, 0, 255))
    return img


# ----------------------------------------------------------------------------
# 坦克贴图（俯视图，车头朝右 +x 方向，64x64）
# ----------------------------------------------------------------------------
def make_tank(path, base, dark, light, accent):
    S = 4
    W = 64
    img = Image.new("RGBA", (W * S, W * S), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)

    def sc(v):
        return int(round(v * S))

    def rr(x0, y0, x1, y1, r, fill=None, outline=None, width=1.2):
        d.rounded_rectangle(
            [sc(x0), sc(y0), sc(x1), sc(y1)],
            radius=sc(r),
            fill=fill,
            outline=outline,
            width=sc(width) if outline else 0,
        )

    outline_col = shade(dark, -0.35)

    # 1. 履带（上下两条）
    for ty in (7.5, 44.0):
        rr(5.5, ty, 57.5, ty + 12.5, 5.0, fill=(31, 36, 46, 255), outline=(12, 15, 20, 255), width=1.4)
        rr(7.5, ty + 1.6, 55.5, ty + 4.2, 1.3, fill=(70, 78, 94, 255))
        # 履带齿纹
        for x in range(11, 55, 5):
            d.line([sc(x), sc(ty + 4.5), sc(x), sc(ty + 11.0)], fill=(88, 97, 115, 255), width=sc(1.3))
        # 前后链轮
        for cx in (10.2, 53.0):
            d.ellipse(
                [sc(cx - 2.3), sc(ty + 2.0), sc(cx + 2.3), sc(ty + 7.4)],
                fill=(18, 21, 28, 255),
                outline=(96, 105, 124, 255),
                width=sc(0.8),
            )

    # 2. 车体
    rr(9.0, 16.0, 55.0, 48.0, 8.0, fill=base + (255,), outline=outline_col + (255,), width=1.6)
    # 车体高光 / 阴影
    rr(11.0, 17.5, 53.0, 29.0, 5.5, fill=light + (255,))
    rr(11.5, 36.0, 53.0, 46.5, 5.0, fill=dark + (255,))
    # 前装甲
    rr(46.0, 20.5, 54.5, 43.5, 3.0, fill=shade(base, 0.18) + (255,), outline=outline_col + (255,), width=1.0)
    # 车体装饰斜纹
    for i in range(3):
        x = 16 + i * 6.5
        d.line([sc(x), sc(33.0), sc(x + 5.0), sc(33.0)], fill=shade(dark, -0.15) + (255,), width=sc(1.6))

    # 3. 炮塔
    tcx, tcy, tr = 30.0, 32.0, 12.5
    d.ellipse([sc(tcx - tr), sc(tcy - tr), sc(tcx + tr), sc(tcy + tr)], fill=light + (255,), outline=outline_col + (255,), width=sc(1.5))
    d.ellipse([sc(tcx - tr + 2.2), sc(tcy - tr + 2.2), sc(tcx + tr - 2.2), sc(tcy + tr - 2.2)], fill=shade(base, 0.08) + (255,))
    # 炮塔高光
    d.ellipse([sc(tcx - 8.5), sc(tcy - 9.0), sc(tcx - 1.0), sc(tcy - 2.0)], fill=(255, 255, 255, 70))
    # 舱盖
    d.ellipse([sc(tcx - 4.2), sc(tcy - 4.2), sc(tcx + 4.2), sc(tcy + 4.2)], fill=shade(dark, 0.05) + (255,), outline=outline_col + (255,), width=sc(0.9))
    d.ellipse([sc(tcx - 1.6), sc(tcy - 1.6), sc(tcx + 1.6), sc(tcy + 1.6)], fill=accent + (255,))
    # 天线
    d.line([sc(24.0), sc(22.5), sc(17.5), sc(10.0)], fill=shade(light, 0.15) + (255,), width=sc(1.2))
    d.ellipse([sc(16.0), sc(8.2), sc(19.0), sc(11.2)], fill=accent + (255,))

    # 4. 炮管（从炮塔中心向右伸出）
    rr(33.0, 29.3, 59.5, 34.7, 1.8, fill=(206, 214, 228, 255), outline=(70, 80, 98, 255), width=1.0)
    rr(33.0, 29.6, 59.5, 31.4, 1.0, fill=(244, 247, 252, 255))
    # 炮口制退器
    rr(56.5, 27.0, 62.5, 37.0, 1.8, fill=(58, 66, 82, 255), outline=(18, 22, 30, 255), width=1.0)
    rr(58.3, 29.0, 60.8, 35.0, 0.8, fill=(14, 17, 23, 255))

    out = img.resize((W, W), Image.LANCZOS)
    out.save(path)


# ----------------------------------------------------------------------------
# 子弹贴图 20x20
# ----------------------------------------------------------------------------
def make_bullet(path):
    S = 4
    W = 20
    img = Image.new("RGBA", (W * S, W * S), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    c = W * S / 2.0
    layers = [
        (9.8, (255, 120, 40, 38)),
        (7.5, (255, 150, 50, 80)),
        (5.8, (255, 196, 80, 170)),
        (4.3, (255, 236, 150, 245)),
        (2.8, (255, 255, 240, 255)),
    ]
    for r, col in layers:
        rr = r * S
        d.ellipse([c - rr, c - rr, c + rr, c + rr], fill=col)
    out = img.resize((W, W), Image.LANCZOS)
    out.save(path)


# ----------------------------------------------------------------------------
# 爆炸序列帧（8 帧，每帧 80x80，横向拼成 640x80）
# ----------------------------------------------------------------------------
def make_explosion(path, frames=8, size=80):
    S = 2
    atlas = Image.new("RGBA", (frames * size * S, size * S), (0, 0, 0, 0))
    rnd = random.Random(20261224)
    rays = [(rnd.uniform(0, math.tau), rnd.uniform(0.55, 1.0)) for _ in range(18)]

    for i in range(frames):
        t = i / (frames - 1.0)
        tile = Image.new("RGBA", (size * S, size * S), (0, 0, 0, 0))
        d = ImageDraw.Draw(tile)
        c = size * S / 2.0
        # 烟雾层
        smoke_r = (10 + 26 * t) * S
        smoke_a = int(110 * (1.0 - t) + 25)
        d.ellipse([c - smoke_r, c - smoke_r, c + smoke_r, c + smoke_r], fill=(60, 62, 70, smoke_a))
        # 爆炸射线
        if t < 0.45:
            k = 1.0 - t / 0.45
            for ang, ln in rays:
                r0 = (7 + 16 * t) * S
                r1 = r0 + (10 + 10 * ln) * S * k
                x0, y0 = c + math.cos(ang) * r0, c + math.sin(ang) * r0
                x1, y1 = c + math.cos(ang) * r1, c + math.sin(ang) * r1
                d.line([x0, y0, x1, y1], fill=(255, 170, 60, int(210 * k)), width=int(2.4 * S * k + 1))
        # 火球分层
        fade = 1.0 if t < 0.5 else max(0.0, 1.0 - (t - 0.5) / 0.5)
        layers = [
            (9 + 31 * t, (220, 60, 30, int(190 * fade))),
            (7 + 26 * t, (255, 110, 30, int(225 * fade))),
            (5 + 19 * t, (255, 170, 50, int(235 * fade))),
            (3 + 12 * t, (255, 225, 110, int(245 * fade))),
            (1.5 + 6 * t * (0.9 - 0.5 * t), (255, 252, 232, int(255 * fade))),
        ]
        for r, col in layers:
            rr = r * S
            col = (col[0], col[1], col[2], clamp(col[3], 0, 255))
            d.ellipse([c - rr, c - rr, c + rr, c + rr], fill=col)
        if i == 0:
            tile = tile.filter(ImageFilter.GaussianBlur(1.2))
        tile = tile.resize((size, size), Image.LANCZOS)
        atlas.paste(tile, (i * size, 0))

    atlas = atlas.resize((frames * size, size), Image.LANCZOS)
    atlas.save(path)


# ----------------------------------------------------------------------------
# 墙体贴图 40x40
# ----------------------------------------------------------------------------
def make_wall_steel(path, size=40):
    S = 4
    W = size
    img = Image.new("RGBA", (W * S, W * S), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)

    def sc(v):
        return int(round(v * S))

    # 外框
    d.rectangle([0, 0, sc(W), sc(W)], fill=(43, 52, 70, 255))
    # 主体渐变（用多条横带模拟）
    for y in range(W):
        f = y / (W - 1.0)
        col = shade((124, 138, 162), 0.18 - 0.42 * f)
        d.rectangle([sc(2), sc(y), sc(W - 2), sc(y + 1)], fill=col + (255,))
    # 内凹面板
    d.rectangle([sc(7), sc(7), sc(W - 7), sc(W - 7)], fill=(86, 99, 122, 255), outline=(36, 44, 60, 255), width=sc(1.2))
    d.rectangle([sc(7), sc(7), sc(W - 7), sc(9)], fill=(52, 62, 82, 255))
    d.rectangle([sc(7), sc(7), sc(9), sc(W - 7)], fill=(52, 62, 82, 255))
    d.rectangle([sc(7), sc(W - 9), sc(W - 7), sc(W - 7)], fill=(158, 172, 194, 255))
    d.rectangle([sc(W - 9), sc(7), sc(W - 7), sc(W - 7)], fill=(158, 172, 194, 255))
    # 顶部高光
    d.line([sc(3), sc(3), sc(W - 3), sc(3)], fill=(196, 208, 226, 255), width=sc(1.4))
    d.line([sc(3), sc(3), sc(3), sc(W - 3)], fill=(180, 192, 212, 255), width=sc(1.2))
    d.line([sc(3), sc(W - 3), sc(W - 3), sc(W - 3)], fill=(24, 30, 42, 255), width=sc(1.6))
    # 铆钉
    for cx, cy in ((11.5, 11.5), (28.5, 11.5), (11.5, 28.5), (28.5, 28.5)):
        d.ellipse([sc(cx - 2.0), sc(cy - 2.0), sc(cx + 2.0), sc(cy + 2.0)], fill=(188, 200, 220, 255), outline=(28, 34, 46, 255), width=sc(0.9))
        d.ellipse([sc(cx - 0.9), sc(cy - 0.9), sc(cx + 0.5), sc(cy + 0.5)], fill=(236, 242, 250, 255))
    # 中央标记
    d.line([sc(14), sc(20), sc(20), sc(14)], fill=(58, 70, 92, 255), width=sc(1.5))
    d.line([sc(20), sc(26), sc(26), sc(20)], fill=(58, 70, 92, 255), width=sc(1.5))

    img.resize((W, W), Image.LANCZOS).save(path)


def make_wall_brick(path, size=40, cracked=False):
    S = 4
    W = size
    img = Image.new("RGBA", (W * S, W * S), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)

    def sc(v):
        return int(round(v * S))

    # 砖缝底色
    d.rectangle([0, 0, sc(W), sc(W)], fill=(52, 36, 30, 255))
    rnd = random.Random(7 if not cracked else 19)
    rows = 5
    bh = W / rows
    for r in range(rows):
        y0 = r * bh + 1.2
        y1 = (r + 1) * bh - 1.2
        offset = (r % 2) * 10.0 - 10.0
        x = offset
        while x < W:
            x0 = max(0.0, x + 1.0)
            x1 = min(float(W), x + 20.0 - 1.0)
            if x1 - x0 > 2.0:
                base = (176, 84, 40) if not cracked else (132, 62, 32)
                c = shade(base, rnd.uniform(-0.18, 0.16))
                d.rectangle([sc(x0), sc(y0), sc(x1), sc(y1)], fill=c + (255,))
                # 高光与阴影
                d.line([sc(x0), sc(y0 + 0.6), sc(x1), sc(y0 + 0.6)], fill=shade(c, 0.32) + (255,), width=sc(1.0))
                d.line([sc(x0), sc(y1 - 0.6), sc(x1), sc(y1 - 0.6)], fill=shade(c, -0.35) + (255,), width=sc(1.0))
            x += 20.0
    # 外边框
    d.rectangle([0, 0, sc(W - 0.5), sc(W - 0.5)], outline=(34, 24, 20, 255), width=sc(1.8))
    # 顶部亮边
    d.line([sc(1.5), sc(1.5), sc(W - 1.5), sc(1.5)], fill=(226, 150, 96, 160), width=sc(1.0))

    if cracked:
        # 裂纹
        crack_lines = [
            [(8, 4), (14, 14), (11, 22), (18, 30), (15, 36)],
            [(14, 14), (24, 17), (30, 12)],
            [(11, 22), (22, 25), (27, 34)],
            [(28, 6), (33, 14), (30, 20)],
        ]
        for line in crack_lines:
            pts = [(sc(x), sc(y)) for x, y in line]
            d.line(pts, fill=(24, 16, 12, 235), width=sc(1.7), joint="curve")
        # 受损黑斑
        d.ellipse([sc(26), sc(24), sc(38), sc(36)], fill=(20, 14, 12, 90))

    img.resize((W, W), Image.LANCZOS).save(path)


# ----------------------------------------------------------------------------
# 战场地面 960x720
# ----------------------------------------------------------------------------
def make_ground(path, w=960, h=720):
    rnd = random.Random(42)
    img = Image.new("RGBA", (w, h), (19, 26, 43, 255))
    d = ImageDraw.Draw(img)
    # 棋盘格微差
    for r in range(0, h, 40):
        for c in range(0, w, 40):
            if ((c // 40) + (r // 40)) % 2 == 0:
                d.rectangle([c, r, c + 40, r + 40], fill=(21, 29, 48, 255))
            else:
                d.rectangle([c, r, c + 40, r + 40], fill=(18, 25, 41, 255))
    # 网格线
    for x in range(0, w + 1, 40):
        d.line([x, 0, x, h], fill=(30, 41, 66, 255), width=1)
    for y in range(0, h + 1, 40):
        d.line([0, y, w, y], fill=(30, 41, 66, 255), width=1)
    # 油渍 / 弹坑装饰
    overlay = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    od = ImageDraw.Draw(overlay)
    for _ in range(26):
        cx, cy = rnd.randint(40, w - 40), rnd.randint(40, h - 40)
        rx, ry = rnd.randint(18, 54), rnd.randint(14, 40)
        od.ellipse([cx - rx, cy - ry, cx + rx, cy + ry], fill=(8, 12, 22, rnd.randint(14, 34)))
    overlay = overlay.filter(ImageFilter.GaussianBlur(10))
    img = Image.alpha_composite(img, overlay)

    # 四角暗角
    vig = Image.new("L", (w, h), 0)
    vd = ImageDraw.Draw(vig)
    vd.ellipse([-w * 0.18, -h * 0.18, w * 1.18, h * 1.18], fill=255)
    vig = vig.filter(ImageFilter.GaussianBlur(90))
    dark = Image.new("RGBA", (w, h), (4, 6, 14, 255))
    dark.putalpha(Image.eval(vig, lambda v: 255 - v))
    img = Image.alpha_composite(img, dark)
    img.convert("RGB").save(path)


# ----------------------------------------------------------------------------
# 主菜单背景 960x784
# ----------------------------------------------------------------------------
def make_menu_background(path, w=960, h=784):
    rnd = random.Random(2026)
    # 垂直渐变
    img = Image.new("RGBA", (w, h))
    px = img.load()
    top = (6, 10, 24)
    bot = (15, 28, 58)
    for y in range(h):
        f = y / (h - 1.0)
        f2 = f * f
        r = int(top[0] + (bot[0] - top[0]) * f2)
        g = int(top[1] + (bot[1] - top[1]) * f2)
        b = int(top[2] + (bot[2] - top[2]) * f2)
        for x in range(w):
            px[x, y] = (r, g, b, 255)

    # 光晕
    glow = radial_glow(900, (450, 450), 430, (38, 96, 200), 120, 2.2)
    img.alpha_composite(glow, (40, 60))
    glow2 = radial_glow(560, (280, 280), 260, (34, 170, 220), 80, 2.4)
    img.alpha_composite(glow2, (60, -60))

    # 雷达同心圆
    ov = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    od = ImageDraw.Draw(ov)
    cx, cy = w // 2, 470
    for r in (140, 240, 350, 470):
        od.ellipse([cx - r, cy - r, cx + r, cy + r], outline=(82, 148, 230, 30), width=2)
    od.line([cx - 520, cy, cx + 520, cy], fill=(82, 148, 230, 22), width=2)
    od.line([cx, cy - 420, cx, cy + 460], fill=(82, 148, 230, 22), width=2)

    # 透视网格（下半部分）
    horizon = 520
    for i in range(-12, 13):
        x_top = cx + i * 34
        x_bot = cx + i * 150
        od.line([x_top, horizon, x_bot, h + 40], fill=(74, 132, 214, 24), width=2)
    for k in range(1, 10):
        f = k / 9.0
        yy = horizon + int((h + 40 - horizon) * (f ** 1.8))
        od.line([0, yy, w, yy], fill=(74, 132, 214, 20), width=2)

    # 斜向光束
    beams = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    bd = ImageDraw.Draw(beams)
    for i in range(5):
        x0 = 600 + i * 70
        bd.polygon([(x0, 0), (x0 + 46, 0), (x0 - 260, h), (x0 - 330, h)], fill=(120, 180, 255, 10))
    beams = beams.filter(ImageFilter.GaussianBlur(14))
    ov = Image.alpha_composite(ov, beams)
    img = Image.alpha_composite(img, ov)

    # 星点
    stars = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    sd = ImageDraw.Draw(stars)
    for _ in range(90):
        x, y = rnd.randint(0, w - 1), rnd.randint(0, int(h * 0.72))
        a = rnd.randint(30, 120)
        s = rnd.choice([1, 1, 1, 2])
        sd.ellipse([x, y, x + s, y + s], fill=(180, 214, 255, a))
    img = Image.alpha_composite(img, stars)

    # 暗角
    vig = Image.new("L", (w, h), 0)
    vd = ImageDraw.Draw(vig)
    vd.ellipse([-w * 0.12, -h * 0.12, w * 1.12, h * 1.12], fill=255)
    vig = vig.filter(ImageFilter.GaussianBlur(100))
    dark = Image.new("RGBA", (w, h), (2, 4, 12, 255))
    dark.putalpha(Image.eval(vig, lambda v: int((255 - v) * 0.85)))
    img = Image.alpha_composite(img, dark)
    img.convert("RGB").save(path)


# ----------------------------------------------------------------------------
# 应用图标 app.ico
# ----------------------------------------------------------------------------
def make_icon(path):
    S = 2
    size = 256
    img = Image.new("RGBA", (size * S, size * S), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)

    def sc(v):
        return int(round(v * S))

    # 圆角底板
    d.rounded_rectangle([sc(8), sc(8), sc(size - 8), sc(size - 8)], radius=sc(46), fill=(13, 24, 48, 255), outline=(56, 189, 248, 255), width=sc(7))
    d.rounded_rectangle([sc(22), sc(22), sc(size - 22), sc(size - 22)], radius=sc(36), fill=(18, 34, 66, 255))
    # 内部光环
    d.ellipse([sc(44), sc(44), sc(size - 44), sc(size - 44)], outline=(56, 189, 248, 90), width=sc(4))

    # 放置坦克贴图（旋转为朝上）
    tank_path = os.path.join(OUT, "tank_player1.png")
    tank = Image.open(tank_path).convert("RGBA").rotate(90, expand=True)  # 朝上
    tank = tank.resize((sc(170), sc(170)), Image.LANCZOS)
    img.alpha_composite(tank, (sc(43), sc(40)))

    out = img.resize((size, size), Image.LANCZOS)
    out.save(path, format="ICO", sizes=[(256, 256), (64, 64), (48, 48), (32, 32), (16, 16)])


def main():
    print("generating assets ->", OUT)
    make_menu_background(os.path.join(OUT, "menu_background.png"))
    make_ground(os.path.join(OUT, "ground.png"))
    make_tank(os.path.join(OUT, "tank_player1.png"), (52, 211, 153), (12, 120, 84), (110, 231, 183), (255, 255, 255))
    make_tank(os.path.join(OUT, "tank_player2.png"), (251, 191, 36), (161, 98, 7), (253, 224, 130), (255, 255, 255))
    make_tank(os.path.join(OUT, "tank_bot.png"), (248, 113, 113), (153, 27, 27), (254, 160, 160), (255, 236, 236))
    make_bullet(os.path.join(OUT, "bullet.png"))
    make_explosion(os.path.join(OUT, "explosion.png"))
    make_wall_steel(os.path.join(OUT, "wall_steel.png"))
    make_wall_brick(os.path.join(OUT, "wall_brick.png"), cracked=False)
    make_wall_brick(os.path.join(OUT, "wall_brick_cracked.png"), cracked=True)
    make_icon(os.path.join(OUT, "app.ico"))
    print("done:", sorted(os.listdir(OUT)))


if __name__ == "__main__":
    main()
