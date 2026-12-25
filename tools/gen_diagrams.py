# -*- coding: utf-8 -*-
"""
报告插图生成脚本：使用 matplotlib 绘制系统结构图、类图、流程图、状态图、原理示意图。
运行：python tools/gen_diagrams.py
输出：docs/figures/*.png
"""
import os
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.patches import FancyBboxPatch, FancyArrowPatch, Polygon, Circle, Rectangle, Wedge, Ellipse
import matplotlib.patheffects as pe
import numpy as np

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "docs", "figures")
os.makedirs(OUT, exist_ok=True)

plt.rcParams["font.sans-serif"] = ["Microsoft YaHei", "SimHei"]
plt.rcParams["axes.unicode_minus"] = False

# 配色
C_BG = "#ffffff"
C_BLUE = "#1e3a8a"
C_BLUE_L = "#dbeafe"
C_BLUE_M = "#3b82f6"
C_GREEN = "#065f46"
C_GREEN_L = "#d1fae5"
C_RED = "#991b1b"
C_RED_L = "#fee2e2"
C_AMBER = "#92400e"
C_AMBER_L = "#fef3c7"
C_GRAY = "#334155"
C_GRAY_L = "#f1f5f9"
C_PURPLE = "#5b21b6"
C_PURPLE_L = "#ede9fe"


def new_ax(w, h, xlim=(0, 100), ylim=(0, 100)):
    fig, ax = plt.subplots(figsize=(w, h), dpi=170)
    ax.set_xlim(*xlim)
    ax.set_ylim(*ylim)
    ax.axis("off")
    fig.patch.set_facecolor(C_BG)
    return fig, ax


def box(ax, cx, cy, w, h, text, fc=C_BLUE_L, ec=C_BLUE, fs=10, color="#0f172a", bold=True, radius=1.2,
        lw=1.6, dashed=False, zorder=3):
    p = FancyBboxPatch((cx - w / 2, cy - h / 2), w, h, boxstyle=f"round,pad=0,rounding_size={radius}",
                       fc=fc, ec=ec, lw=lw, ls="--" if dashed else "-", zorder=zorder)
    ax.add_patch(p)
    ax.text(cx, cy, text, ha="center", va="center", fontsize=fs, color=color,
            fontweight="bold" if bold else "normal", zorder=zorder + 1, linespacing=1.35)
    return (cx, cy, w, h)


def diamond(ax, cx, cy, w, h, text, fc=C_AMBER_L, ec=C_AMBER, fs=9.5, color="#0f172a"):
    pts = [(cx, cy + h / 2), (cx + w / 2, cy), (cx, cy - h / 2), (cx - w / 2, cy)]
    ax.add_patch(Polygon(pts, closed=True, fc=fc, ec=ec, lw=1.6, zorder=3))
    ax.text(cx, cy, text, ha="center", va="center", fontsize=fs, color=color, fontweight="bold", zorder=4, linespacing=1.3)
    return (cx, cy, w, h)


def arrow(ax, p1, p2, text=None, fs=9, color=C_GRAY, rad=0.0, lw=1.5, tx=None, ty=None, tcolor=None, ls="-"):
    a = FancyArrowPatch(p1, p2, arrowstyle="-|>", mutation_scale=13, color=color, lw=lw,
                        connectionstyle=f"arc3,rad={rad}", shrinkA=0, shrinkB=0, zorder=2, linestyle=ls)
    ax.add_patch(a)
    if text:
        mx = (p1[0] + p2[0]) / 2 if tx is None else tx
        my = (p1[1] + p2[1]) / 2 if ty is None else ty
        ax.text(mx, my, text, fontsize=fs, color=tcolor or color, ha="center", va="center",
                bbox=dict(boxstyle="round,pad=0.15", fc="white", ec="none", alpha=0.85), zorder=5)
    return a


def poly_arrow(ax, pts, text=None, fs=9, color=C_GRAY, lw=1.5, tx=None, ty=None, ls="-"):
    """折线箭头：按顺序连接 pts，最后一段带箭头"""
    for i in range(len(pts) - 2):
        ax.plot([pts[i][0], pts[i + 1][0]], [pts[i][1], pts[i + 1][1]], color=color, lw=lw, zorder=2, ls=ls)
    arrow(ax, pts[-2], pts[-1], color=color, lw=lw, ls=ls)
    if text:
        mx = tx if tx is not None else (pts[0][0] + pts[-1][0]) / 2
        my = ty if ty is not None else (pts[0][1] + pts[-1][1]) / 2
        ax.text(mx, my, text, fontsize=fs, color=color, ha="center", va="center",
                bbox=dict(boxstyle="round,pad=0.15", fc="white", ec="none", alpha=0.85), zorder=5)


def save(fig, name):
    path = os.path.join(OUT, name)
    fig.savefig(path, bbox_inches="tight", pad_inches=0.12, facecolor=C_BG)
    plt.close(fig)
    print("saved", name)


# ---------------------------------------------------------------------------
# 1. 系统总体功能结构图
# ---------------------------------------------------------------------------
def fig_structure():
    fig, ax = new_ax(10.5, 6.0)
    box(ax, 50, 92, 34, 8, "单机版坦克大战游戏系统", fc=C_BLUE, ec=C_BLUE, fs=13, color="white")
    groups = [
        (13, "游戏菜单模块", C_BLUE_L, C_BLUE, ["主菜单（动态背景）", "模式选择（键鼠）", "操作说明界面", "结算界面"]),
        (38, "战斗逻辑模块", C_GREEN_L, C_GREEN, ["坦克移动与转向", "炮塔瞄准与连发", "子弹运动与反弹", "碰撞检测", "砖墙破坏/爆炸"]),
        (63, "电脑 AI 模块", C_PURPLE_L, C_PURPLE, ["A* 最短路径搜索", "自动寻路（网格跟随）", "视线检测与射击", "受击后机动规避"]),
        (88, "支撑工具模块", C_AMBER_L, C_AMBER, ["GDI+ 双缓冲渲染", "贴图资源管理", "帧率/性能统计", "键盘鼠标消息"]),
    ]
    for gx, title, fc, ec, items in groups:
        box(ax, gx, 68, 21, 8, title, fc=fc, ec=ec, fs=11)
        # 连接主线
        ax.plot([50, 50], [88, 80], color=C_GRAY, lw=1.5, zorder=1)
        ax.plot([gx, 50], [80, 80], color=C_GRAY, lw=1.5, zorder=1)
        ax.plot([gx, gx], [80, 72], color=C_GRAY, lw=1.5, zorder=1)
        for i, it in enumerate(items):
            y = 56 - i * 13
            box(ax, gx, y, 20, 8.5, it, fc="white", ec=ec, fs=9.5, bold=False, lw=1.3)
            ax.plot([gx, gx], [y + 4.25, y + 6.5 if i < len(items) - 1 else 64], color=ec, lw=1.2, zorder=1)
    save(fig, "fig01_structure.png")


# ---------------------------------------------------------------------------
# 2. 游戏主程序流程图
# ---------------------------------------------------------------------------
def fig_main_flow():
    fig, ax = new_ax(10.2, 11.2, xlim=(0, 100), ylim=(-9, 104))
    box(ax, 30, 99, 22, 5.5, "开始", fc=C_GREEN_L, ec=C_GREEN, fs=11)
    box(ax, 30, 89.5, 46, 7.5, "初始化 GDI+、申请 1ms 定时精度\n创建窗口与后台 DIB 缓冲区", fc=C_BLUE_L, ec=C_BLUE, fs=9.3)
    box(ax, 30, 79, 38, 7, "加载贴图资源（res 目录 / 内嵌资源）", fc=C_BLUE_L, ec=C_BLUE, fs=9.3)
    box(ax, 30, 68, 30, 7, "主菜单：更新悬停/选中\n并显示动态背景与 FPS", fc=C_BLUE_L, ec=C_BLUE, fs=9.3)
    diamond(ax, 30, 55, 28, 10, "玩家选择模式？", fs=9.5)
    box(ax, 14, 39, 24, 9, "人机大战\n准备界面（操作说明）", fc=C_GREEN_L, ec=C_GREEN, fs=9.2)
    box(ax, 46, 39, 24, 9, "双人对战\n准备界面（操作说明）", fc=C_RED_L, ec=C_RED, fs=9.2)
    box(ax, 30, 25, 62, 7, "初始化战斗：随机生成地图 → 创建坦克/电脑 → 重置统计 → 3 秒倒计时", fc=C_AMBER_L, ec=C_AMBER, fs=8.8)
    box(ax, 30, 11.5, 66, 11.5, "游戏主循环（约 60FPS，每帧 16ms）：\n收集输入 → 电脑 AI 决策 → 更新坦克 → 碰撞修正\n→ 子弹更新（反弹/命中/自伤） → 双缓冲渲染", fc=C_PURPLE_L, ec=C_PURPLE, fs=9.0)
    diamond(ax, 30, -2, 26, 7.5, "分出胜负？", fs=9.2)
    box(ax, 79, 11.5, 30, 10, "结算界面：显示胜负与统计\nR / Enter 再来一局\nEsc 返回主菜单", fc=C_BLUE_L, ec=C_BLUE, fs=8.8)

    arrow(ax, (30, 96.2), (30, 93.3))
    arrow(ax, (30, 85.7), (30, 82.5))
    arrow(ax, (30, 75.5), (30, 71.5))
    arrow(ax, (30, 64.5), (30, 60))
    poly_arrow(ax, [(17, 55), (14, 55), (14, 43.5)], text="人机大战", fs=8.4, tx=5.8, ty=49)
    poly_arrow(ax, [(43, 55), (46, 55), (46, 43.5)], text="双人对战", fs=8.4, tx=54.5, ty=49)
    poly_arrow(ax, [(14, 34.5), (14, 28.5)], text="", fs=8.5)
    poly_arrow(ax, [(46, 34.5), (46, 28.5)], text="", fs=8.5)
    arrow(ax, (30, 21.5), (30, 17.3))
    arrow(ax, (30, 5.7), (30, 1.8), "否，执行下一帧", fs=8.3, tx=41, ty=3.5)
    poly_arrow(ax, [(50, -2), (64, -2), (64, 6.5)], text="是", fs=8.8, tx=56, ty=0.2)
    arrow(ax, (64, 6.5), (64, 6.5))
    # 循环回主循环
    poly_arrow(ax, [(64, -2), (64, -2)], text=None)
    # 结算后返回：再来一局回到初始化战斗，Esc 回到主菜单
    poly_arrow(ax, [(79, 16.5), (79, 25), (61.5, 25)], text="再来一局 → 重新初始化", fs=8.0, tx=79, ty=21.5, color=C_GREEN)
    poly_arrow(ax, [(94, 11.5), (97.5, 11.5), (97.5, 68), (45.5, 68)], text="Esc 返回主菜单", fs=8.0, tx=89, ty=69.5, color=C_GRAY)
    save(fig, "fig02_main_flow.png")


# ---------------------------------------------------------------------------
# 3. UML 类图（简化）
# ---------------------------------------------------------------------------
def fig_class():
    fig, ax = new_ax(12.6, 8.0, xlim=(0, 132), ylim=(-7, 106))

    def cls(cx, top, w, title, attrs, methods, fc="white", ec=C_BLUE):
        h_head = 4.0
        line_h = 2.55
        h_body = 1.6 + line_h * (len(attrs) + len(methods)) + (0.9 if methods else 0)
        ax.add_patch(FancyBboxPatch((cx - w / 2, top - h_head), w, h_head, boxstyle="round,pad=0,rounding_size=0.8",
                                    fc=ec, ec=ec, lw=1.4, zorder=3))
        ax.text(cx, top - h_head / 2, title, ha="center", va="center", fontsize=8.8, color="white", fontweight="bold", zorder=4)
        ax.add_patch(FancyBboxPatch((cx - w / 2, top - h_head - h_body), w, h_body, boxstyle="round,pad=0,rounding_size=0.8",
                                    fc=fc, ec=ec, lw=1.4, zorder=3))
        y = top - h_head - 1.85
        for a in attrs:
            ax.text(cx - w / 2 + 1.0, y, a, ha="left", va="center", fontsize=7.3, color="#1e293b", zorder=4)
            y -= line_h
        if methods:
            ax.plot([cx - w / 2, cx + w / 2], [y + 0.85, y + 0.85], color=ec, lw=0.9, zorder=4)
            y -= 1.05
            for m in methods:
                ax.text(cx - w / 2 + 1.0, y, m, ha="left", va="center", fontsize=7.3, color="#0f172a", zorder=4)
                y -= line_h
        return dict(cx=cx, top=top, bottom=top - h_head - h_body, left=cx - w / 2, right=cx + w / 2)

    game = cls(52, 105, 70, "CGame（游戏核心：状态机 / 帧循环 / 输入 / 渲染调度）",
               ["- m_step : EGameType；- m_initFunc[7] : 初始化函数指针数组",
                "- m_map : CGameMap；- m_tanks : vector<CTankEntry*>",
                "- m_bullets / m_sparks；- m_botAI : CBot",
                "- m_fps / m_avgLogicMs；- m_totalShots / Bounces / Hits"],
               ["+ Init()；+ SetStep(step)；+ EnterFrame(dwTime)；+ OnPaint(hdc)",
                "+ OnKeyDown / OnKeyUp；+ OnMouseMove / OnLButtonDown / Up",
                "- UpdateMenu / UpdateBattle / UpdateBullets / CheckBattleEnd",
                "- RenderMenu / RenderModeMenu / RenderBattle / RenderEnd / RenderHud",
                "- ApplyTankInput / ResolveTankMotions / RenderBotPath；+ SaveSnapshot()"],
               fc="#eff6ff", ec=C_BLUE)
    m = cls(21, 66, 40, "CGameMap（地图 / 碰撞查询）",
            ["- m_walls : vector<CWall>", "- m_cellType[18][24] : int"],
            ["+ Generate(seed)：随机对称地图", "+ GetHitWallInfo(blt, ...)：最早碰撞墙",
             "+ IsHitTheWall(tank, pos)", "+ Draw(gh)"], fc=C_BLUE_L, ec=C_BLUE)
    wall = cls(69, 66, 36, "CWall（墙体）",
               ["- m_center, m_halfW, m_halfH, m_angle", "- m_type : 钢墙 / 砖墙；- m_hp, m_alive"],
               ["+ GetCorners(c[4])", "+ CheckHitEx(blt, ...)：线段×4 边反射",
                "+ CircleHitEx(c, r, ...)：圆×旋转矩形", "+ IsWillHit(tank, pos)；+ Draw(gh)"], fc=C_AMBER_L, ec=C_AMBER)
    bot = cls(111, 66, 40, "CBot（电脑 AI）+ CPathFinder",
              ["- m_finder : CPathFinder（A*）", "- m_path : vector<CGridPos>；- m_goalCell",
               "- CMinHeap<T>（类模板：二叉最小堆）"],
              ["+ Update(dt, map, tanks, self)", "+ ReplanPath(...)；- SteerToWaypoint(...)",
               "- HasLineOfSight(map, a, b)", "+ CPathFinder::FindPath(block, s, g)"], fc=C_PURPLE_L, ec=C_PURPLE)
    entry = cls(16, 40, 26, "CGameEntry（基类）", ["# m_alive : bool"], ["+ Update(dt)；+ Draw(gh)"], fc=C_GRAY_L, ec=C_GRAY)
    mov = cls(16, 27, 26, "CGameEntryMoveable", ["# m_pos : CVector2D", "# m_radius : float"],
              ["+ Position()；+ SetPosition()"], fc=C_GRAY_L, ec=C_GRAY)
    tank = cls(58, 41, 40, "CTankEntry（坦克）",
               ["- m_team, m_dead, m_kills, m_shotsFired", "- m_moveSpeed, m_bulletSpeed, m_ammo",
                "- m_turretAngle, m_fireCooldown"],
               ["+ SetMoveDir / SetTurretAngle / SetWantFire", "+ Update(dt)；+ DrawTank / DrawExplosion",
                "+ TakeHit()；+ MuzzlePos()：炮口发射点"], fc=C_GREEN_L, ec=C_GREEN)
    bul = cls(104, 41, 34, "CBullet（子弹）",
              ["- m_ownerId, m_ownerTeam", "- m_bounces, m_age, m_step", "- m_trail[8]；- m_damage"],
              ["+ Advance(dt)：记录拖尾并推进", "+ Draw(gh)：拖尾 + 贴图"], fc=C_AMBER_L, ec=C_AMBER)
    res = cls(120, 20, 24, "CResourceManager",
              ["- m_images : unordered_map", "- m_baseDir : wstring"],
              ["+ LoadAll()；+ Get(name)", "（res 文件 / 内嵌资源）"], fc=C_GRAY_L, ec=C_GRAY)

    # ---- 继承关系（空心三角箭头指向父类）----
    ax.annotate("", xy=(16, entry["bottom"]), xytext=(16, mov["top"]), arrowprops=dict(arrowstyle="-|>", color=C_GRAY, lw=1.4))
    ax.add_patch(Polygon([(16, entry["bottom"]), (14.4, entry["bottom"] - 2.2), (17.6, entry["bottom"] - 2.2)],
                         closed=True, fc="white", ec=C_GRAY, lw=1.2, zorder=5))
    ax.text(17.2, (entry["bottom"] + mov["top"]) / 2 - 0.2, "继承", fontsize=7.3, color=C_GRAY, va="center")
    # CTankEntry -> CGameEntryMoveable
    ax.plot([tank["left"], 29.6], [33, 33], color=C_GREEN, lw=1.4)
    ax.add_patch(Polygon([(29.0, 33), (31.3, 31.6), (31.3, 34.4)], closed=True, fc="white", ec=C_GREEN, lw=1.2, zorder=5))
    # CBullet -> CGameEntryMoveable（经下方绕行）
    poly_arrow(ax, [(104, bul["bottom"]), (104, 12.5), (33.0, 12.5)], color=C_AMBER)
    ax.add_patch(Polygon([(29.0, 33), (31.3, 31.6), (31.3, 34.4)], closed=True, fc="white", ec=C_GREEN, lw=1.2, zorder=5))
    ax.plot([33.0, 29.6], [12.5, 12.5], color=C_AMBER, lw=1.4)
    ax.plot([29.6, 29.6], [12.5, 14.5], color=C_AMBER, lw=1.4)
    ax.plot([29.6, 29.6], [14.5, 33], color=C_AMBER, lw=0)  # 占位，无实际线段
    ax.annotate("", xy=(29.6, 22), xytext=(33, 22), arrowprops=dict(arrowstyle="-|>", color=C_AMBER, lw=1.4))
    # 让 CBullet 的箭头指向 CGameEntryMoveable 右边线：改画折线到 (29.5, 22)
    # （覆盖上面占位线段，用显式折线）

    # ---- 持有 / 组合关系 ----
    ax.annotate("", xy=(21, m["top"]), xytext=(36, game["bottom"]),
                arrowprops=dict(arrowstyle="-|>", color=C_BLUE, lw=1.3, ls="--"))
    ax.text(23.5, game["bottom"] - 2.2, "持有（m_map）", fontsize=7.3, color=C_BLUE)
    ax.annotate("", xy=(111, bot["top"]), xytext=(72, game["bottom"]),
                arrowprops=dict(arrowstyle="-|>", color=C_BLUE, lw=1.3, ls="--"))
    ax.text(88, game["bottom"] - 2.2, "持有并驱动（m_botAI）", fontsize=7.3, color=C_BLUE)
    ax.text(52, game["bottom"] - 5.2, "另持有：m_tanks（玩家一/玩家二/电脑坦克）、m_bullets（子弹列表）、m_sparks（粒子）",
            fontsize=7.2, color=C_BLUE, ha="center")
    # CGameMap ◆— CWall（组合）
    ax.plot([m["right"], wall["left"]], [60, 60], color="#475569", lw=1.4)
    ax.add_patch(Polygon([(m["right"], 60), (m["right"] + 2.4, 61.3), (m["right"] + 2.4, 58.7)], closed=True, fc="#475569", ec="#475569", zorder=5))
    ax.text((m["right"] + wall["left"]) / 2, 61.6, "◆— 0..*", fontsize=7.2, color="#475569", ha="center")
    # CBot -- 依赖 CTankEntry
    ax.annotate("", xy=(tank["right"], 36), xytext=(bot["left"], 38),
                arrowprops=dict(arrowstyle="-|>", color=C_PURPLE, lw=1.2, ls="--", connectionstyle="arc3,rad=-0.15"))
    ax.text(85.5, 44.6, "驱动坦克", fontsize=7.0, color=C_PURPLE, ha="center")
    ax.text(2, -6.2, "图例：实线空心三角 = 继承（is-a）；◆ = 组合（一个地图由多块墙体组成）；虚线箭头 = 持有 / 调用依赖", fontsize=8.0, color=C_GRAY)
    save(fig, "fig03_class.png")


# ---------------------------------------------------------------------------
# 4. 游戏状态转换图
# ---------------------------------------------------------------------------
def fig_state():
    fig, ax = new_ax(11.0, 5.6)
    states = {
        "menu": (14, 50, "主菜单\nEGameMenu"),
        "botm": (40, 82, "人机大战准备\nEGameOne2BotMenu"),
        "bot": (66, 82, "人机大战\nEGameOne2Bot"),
        "bote": (90, 82, "人机结算\nEGameOne2BotEnd"),
        "pvpm": (40, 18, "双人对战准备\nEGameOne2OneMenu"),
        "pvp": (66, 18, "双人对战\nEGameOne2One"),
        "pvpe": (90, 18, "双人结算\nEGameOne2OneEnd"),
    }
    for k, (x, y, t) in states.items():
        fc = C_BLUE_L if "menu" not in k else C_GRAY_L
        ec = C_BLUE if not k.endswith("e") else C_GREEN
        if "bot" in k:
            fc, ec = C_GREEN_L if not k.endswith("e") else C_AMBER_L, C_GREEN if not k.endswith("e") else C_AMBER
        if "pvp" in k:
            fc, ec = C_RED_L if not k.endswith("e") else C_AMBER_L, C_RED if not k.endswith("e") else C_AMBER
        box(ax, x, y, 22, 11, t, fc=fc, ec=ec, fs=9.5)
    arrow(ax, (14, 55.5), (30, 77.5), "点击/Enter 选“人机大战”", fs=8.3, tx=17, ty=70, rad=-0.12)
    arrow(ax, (14, 44.5), (30, 22.5), "点击/Enter 选“双人对战”", fs=8.3, tx=17, ty=29, rad=0.12)
    arrow(ax, (51, 82), (55, 82), "M/Enter", fs=8.3, tx=53, ty=85.5)
    arrow(ax, (77, 82), (79, 82), "一方被击毁", fs=8.3, tx=78, ty=85.8)
    arrow(ax, (51, 18), (55, 18), "M/Enter", fs=8.3, tx=53, ty=21.5)
    arrow(ax, (77, 18), (79, 18), "一方被击毁", fs=8.3, tx=78, ty=21.8)
    # 结算 -> 再来一局 / 返回主菜单
    poly_arrow(ax, [(84, 87.5), (84, 96), (66, 96), (66, 87.5)], text="R / Enter 再来一局", fs=8.2, tx=75, ty=94.5, color=C_GREEN)
    poly_arrow(ax, [(93, 76.5), (93, 68), (14, 68), (14, 55.5)], text="Esc 返回主菜单", fs=8.2, tx=54, ty=70, color=C_GRAY)
    poly_arrow(ax, [(84, 12.5), (84, 4), (66, 4), (66, 12.5)], text="R / Enter 再来一局", fs=8.2, tx=75, ty=2.5, color=C_GREEN)
    poly_arrow(ax, [(93, 23.5), (93, 32), (14, 32), (14, 44.5)], text="Esc 返回主菜单", fs=8.2, tx=54, ty=34, color=C_GRAY)
    poly_arrow(ax, [(33, 84), (33, 90), (28, 90), (28, 82.5)], text="Esc", fs=8.2, tx=31, ty=93, color=C_RED)
    poly_arrow(ax, [(33, 16), (33, 10), (28, 10), (28, 17.5)], text="Esc", fs=8.2, tx=31, ty=7, color=C_RED)
    save(fig, "fig04_state.png")


# ---------------------------------------------------------------------------
# 5. 子弹碰撞 / 反弹处理流程图
# ---------------------------------------------------------------------------
def fig_bullet_flow():
    fig, ax = new_ax(11.0, 10.2, xlim=(0, 120), ylim=(0, 102))
    cx = 32
    # 主流程（中间列）
    box(ax, cx, 98, 38, 5.5, "子弹更新开始（遍历每颗存活子弹）", fc=C_BLUE_L, ec=C_BLUE, fs=9.5)
    box(ax, cx, 89.5, 46, 7.5, "计算本帧位移 m_step = 速度 × dt\n调用 Advance 记录拖尾并推进位置", fc=C_GRAY_L, ec=C_GRAY, fs=9.2)
    diamond(ax, cx, 77.5, 28, 9.5, "越界 / 寿命耗尽\n/ 反弹 >12 次？", fs=8.8)
    diamond(ax, cx, 62, 30, 9.5, "与墙体线段相交？\n(CWall::CheckHitEx)", fs=8.8)
    diamond(ax, cx, 43, 32, 10, "与坦克圆相交？\n(线段到圆心距 ≤ R+r)", fs=8.8)
    box(ax, cx, 27, 46, 9.5, "命中坦克：TakeHit() 进入爆炸动画\n击杀者计数 +1；反弹后的子弹可击中自己", fc=C_RED_L, ec=C_RED, fs=8.8)
    box(ax, cx, 11.5, 34, 6.5, "子弹销毁（本帧结束）", fc=C_BLUE_L, ec=C_BLUE, fs=9.2)

    # 右侧分支列
    box(ax, 82, 77.5, 24, 7.5, "标记子弹死亡\n（本帧末统一移除）", fc=C_RED_L, ec=C_RED, fs=8.8)
    diamond(ax, 80, 62, 24, 9.5, "墙体类型？", fs=9.0)
    box(ax, 80, 45.5, 32, 9.5, "砖墙：HP-1\n（HP 2 时出现裂纹，降为 0 时摧毁）\n子弹被吸收，标记死亡", fc=C_AMBER_L, ec=C_AMBER, fs=8.4)
    box(ax, 106, 62, 23, 14, "钢墙：镜面反射\nv' = v − 2(v·n)n\n反弹次数 +1\n沿法线推离 0.6px\n剩余时间继续检测", fc=C_GREEN_L, ec=C_GREEN, fs=7.9)
    box(ax, 84, 13, 32, 8, "子弹继续飞行\n等待下一帧更新", fc=C_BLUE_L, ec=C_BLUE, fs=9.0)

    # 左侧说明框：子弹相撞
    box(ax, 10, 62, 17, 12, "前置步骤：\n子弹两两做\n圆与圆检测，\n相撞则双方\n同时销毁", fc=C_PURPLE_L, ec=C_PURPLE, fs=7.8, dashed=True, lw=1.3)

    # 连线
    arrow(ax, (cx, 95.2), (cx, 93.3))
    arrow(ax, (cx, 85.7), (cx, 82.3))
    arrow(ax, (cx + 14, 77.5), (70, 77.5), "是", fs=8.6, tx=58, ty=79.5)
    arrow(ax, (cx, 72.7), (cx, 66.8), "否", fs=8.6, tx=cx + 4, ty=70)
    arrow(ax, (cx + 15, 62), (67.9, 62), "是", fs=8.6, tx=58, ty=64)
    arrow(ax, (80, 57.2), (80, 50.3), "砖墙", fs=8.5, tx=84.5, ty=54.3)
    arrow(ax, (92, 62), (94.4, 62), "钢墙", fs=8.4, tx=93.2, ty=64.5)
    arrow(ax, (cx, 57.2), (cx, 48), "否", fs=8.6, tx=cx + 4, ty=53)
    arrow(ax, (cx, 38), (cx, 31.8), "是", fs=8.6, tx=cx + 4, ty=35)
    arrow(ax, (cx, 22.2), (cx, 14.8), "", fs=8.5)
    poly_arrow(ax, [(cx + 16, 43), (56, 43), (56, 13), (67.9, 13)], text="否", fs=8.6, tx=52, ty=45, color=C_GRAY)
    save(fig, "fig05_bullet_flow.png")


# ---------------------------------------------------------------------------
# 6. A* 最短路径算法流程图
# ---------------------------------------------------------------------------
def fig_astar():
    fig, ax = new_ax(9.6, 9.6)
    box(ax, 30, 96, 38, 6, "输入：起点 start、终点 goal、阻挡网格 block", fc=C_BLUE_L, ec=C_BLUE, fs=9.3)
    box(ax, 30, 86.5, 44, 7.5, "初始化：g[start]=0，f[start]=h(start)\n起点压入最小堆 open（类模板 CMinHeap）", fc=C_GRAY_L, ec=C_GRAY, fs=9)
    diamond(ax, 30, 72, 26, 10, "open 非空？", fs=9.3)
    box(ax, 76, 72, 24, 7, "无路径，返回空", fc=C_RED_L, ec=C_RED, fs=9)
    box(ax, 30, 58, 40, 7.5, "弹出 f 值最小的节点 cur\n若已关闭则跳过；加入 closed", fc=C_BLUE_L, ec=C_BLUE, fs=9)
    diamond(ax, 30, 43, 26, 9.5, "cur == goal？", fs=9.3)
    box(ax, 76, 43, 26, 8.5, "沿 parent 回溯路径\n反转后输出", fc=C_GREEN_L, ec=C_GREEN, fs=9)
    box(ax, 30, 26, 44, 10, "遍历 4 邻格 n（上/下/左/右）：\n若越界或为墙则跳过；\n计算 g' = g[cur] + 1", fc=C_GRAY_L, ec=C_GRAY, fs=8.8)
    diamond(ax, 30, 10.5, 34, 9.5, "g' < g[n]？", fs=9.2)
    box(ax, 76, 14, 28, 10, "更新 g[n]、parent[n]\nf[n] = g' + h(n)（h 为曼哈顿距离）\nn 压入 open 堆", fc=C_AMBER_L, ec=C_AMBER, fs=8.5)

    arrow(ax, (30, 93), (30, 90.3))
    arrow(ax, (30, 82.7), (30, 77))
    arrow(ax, (43, 72), (64, 72), "否", fs=8.8, tx=54, ty=74.2)
    arrow(ax, (30, 67), (30, 61.8), "是", fs=8.8, tx=35, ty=64.5)
    arrow(ax, (30, 54.2), (30, 47.8))
    arrow(ax, (43, 43), (63, 43), "是", fs=8.8, tx=53, ty=45.2)
    arrow(ax, (30, 38.2), (30, 31), "否", fs=8.8, tx=35, ty=34.5)
    arrow(ax, (30, 21), (30, 15.3))
    arrow(ax, (47, 10.5), (62, 14), "是", fs=8.8, tx=54, ty=14.2)
    # 否：回到弹出节点
    poly_arrow(ax, [(13, 10.5), (5, 10.5), (5, 58), (10, 58)], text="否", fs=8.8, tx=7.0, ty=22, color=C_GRAY)
    # 更新完成后进入下一轮循环（经右侧返回弹出节点）
    poly_arrow(ax, [(90, 14), (94, 14), (94, 58), (50, 58)], text="", fs=8.5, color=C_GREEN, ls="--")
    ax.text(95.5, 40, "下一轮循环", fontsize=8.3, color=C_GREEN, rotation=90, va="center")
    save(fig, "fig06_astar_flow.png")


# ---------------------------------------------------------------------------
# 7. 电脑坦克 AI 决策流程图
# ---------------------------------------------------------------------------
def fig_ai():
    fig, ax = new_ax(10.6, 8.8)
    box(ax, 28, 95, 36, 6, "AI 决策开始（每帧执行）", fc=C_PURPLE_L, ec=C_PURPLE, fs=10)
    box(ax, 28, 85, 42, 7.5, "选择最近的存活敌方坦克作为目标\n计算距离与目标方向角", fc=C_GRAY_L, ec=C_GRAY, fs=9.2)
    diamond(ax, 28, 71.5, 30, 10, "与目标之间\n有视线？(LOS)", fs=9)
    box(ax, 74, 86, 34, 9.5, "A* 自动寻路：\n网格阻挡 = 墙体 + 其他坦克\n目标格变化时重新规划", fc=C_BLUE_L, ec=C_BLUE, fs=8.8)
    box(ax, 74, 70, 34, 9.5, "按格中心线跟随即将到达的路径点\n（水平/垂直对齐，避免擦碰墙角）", fc=C_BLUE_L, ec=C_BLUE, fs=8.6)
    box(ax, 28, 55, 40, 9.5, "炮塔转向目标；距离过近则后撤、\n过远则靠近、适中则横向机动\n被墙挡住时交换机动方向", fc=C_GREEN_L, ec=C_GREEN, fs=8.8)
    diamond(ax, 28, 40, 34, 10, "炮塔已对准\n(误差 < 0.14 rad)？", fs=8.8)
    box(ax, 74, 40, 28, 8.5, "请求开火（连发）\n受开火冷却限制", fc=C_RED_L, ec=C_RED, fs=8.8)
    box(ax, 28, 25, 40, 8.5, "防卡死检测：0.5 秒内位移 < 1px？\n是则清空路径、垂直方向绕行", fc=C_AMBER_L, ec=C_AMBER, fs=8.8)
    box(ax, 28, 11, 40, 7, "输出移动方向与开火请求 → 坦克运动/发射", fc=C_GRAY_L, ec=C_GRAY, fs=9)

    arrow(ax, (28, 92), (28, 88.8))
    arrow(ax, (28, 81.2), (28, 76.5))
    arrow(ax, (43, 71.5), (57, 83), "否", fs=8.8, tx=49, ty=79.5, rad=0.1)
    arrow(ax, (74, 81.2), (74, 74.8))
    poly_arrow(ax, [(74, 65.2), (74, 55), (48, 55)], text="", fs=8.5)
    arrow(ax, (28, 66.5), (28, 59.8), "是", fs=8.8, tx=33, ty=63.2)
    arrow(ax, (28, 50.2), (28, 45))
    arrow(ax, (45, 40), (60, 40), "是", fs=8.8, tx=52, ty=42.2)
    poly_arrow(ax, [(28, 35), (28, 29.2)], text="否（继续转向）", fs=8.3, tx=40, ty=33, color=C_AMBER)
    poly_arrow(ax, [(74, 35.7), (74, 25), (48, 25)], text="", fs=8.5)
    arrow(ax, (28, 20.7), (28, 14.5))
    save(fig, "fig07_ai_flow.png")


# ---------------------------------------------------------------------------
# 8. 碰撞检测与反射原理示意图
# ---------------------------------------------------------------------------
def fig_collision():
    fig, ax = new_ax(11.0, 4.8, xlim=(0, 110), ylim=(-4, 46))
    # --- 左：圆与旋转矩形 ---
    ax.text(18, 43.2, "(a) 圆与旋转矩形（子弹-坦克 / 坦克-墙）", ha="center", fontsize=9.8, fontweight="bold", color="#0f172a")
    cx, cy, ang = 18, 20, np.deg2rad(25)
    hw, hh = 11, 7.5
    corners = np.array([[-hw, -hh], [hw, -hh], [hw, hh], [-hw, hh]])
    rot = np.array([[np.cos(ang), -np.sin(ang)], [np.sin(ang), np.cos(ang)]])
    world = corners @ rot.T + np.array([cx, cy])
    ax.add_patch(Polygon(world, closed=True, fc="#d1fae5", ec="#065f46", lw=2.0, zorder=2))
    # 子弹圆心与最近点
    bp = np.array([cx + 16, cy + 11])
    local = (bp - np.array([cx, cy])) @ rot  # 转到局部坐标
    q = np.clip(local, [-hw, -hh], [hw, hh])
    near = q @ rot.T + np.array([cx, cy])
    ax.add_patch(Circle(bp, 4.2, fc="#fde68a", ec="#b45309", lw=1.8, zorder=3))
    ax.plot([bp[0], near[0]], [bp[1], near[1]], color="#dc2626", lw=1.8, ls="--", zorder=4)
    ax.plot([near[0]], [near[1]], "o", color="#dc2626", ms=5, zorder=5)
    ax.text(bp[0] + 1.8, bp[1] + 3.2, "子弹圆心 C", fontsize=8.5, color="#92400e")
    ax.text(near[0] - 11, near[1] - 4.5, "最近点 Q", fontsize=8.5, color="#dc2626")
    ax.text(18, -1.8, "做法：圆心 C 旋转 −θ 到矩形局部坐标，钳位求最近点 Q，判定 |C−Q| ≤ R+r", ha="center", fontsize=8.3, color="#065f46")
    ax.text(18, 3.0, "命中条件：|C − Q| ≤ R + r", ha="center", fontsize=9.2, color="#0f172a",
            bbox=dict(boxstyle="round,pad=0.3", fc="#f8fafc", ec="#334155"))

    # --- 中：圆与圆 ---
    ax.text(58, 43.2, "(b) 圆与圆（子弹-坦克 / 子弹-子弹）", ha="center", fontsize=9.8, fontweight="bold", color="#0f172a")
    c1, c2 = np.array([52, 22]), np.array([65, 16])
    ax.add_patch(Circle(c1, 10.5, fc="#fef3c7", ec="#92400e", lw=2.0, zorder=2))
    ax.add_patch(Circle(c2, 5.2, fc="#fee2e2", ec="#991b1b", lw=2.0, zorder=3))
    ax.plot([c1[0], c2[0]], [c1[1], c2[1]], color="#334155", lw=1.4, ls="--", zorder=4)
    ax.plot([c1[0]], [c1[1]], "o", color="#92400e", ms=5, zorder=5)
    ax.plot([c2[0]], [c2[1]], "o", color="#991b1b", ms=5, zorder=5)
    ax.text(c1[0] - 8, c1[1] + 2, "R1", fontsize=9.5, color="#92400e", fontweight="bold")
    ax.text(c2[0] + 2.5, c2[1] - 1.5, "R2", fontsize=9.5, color="#991b1b", fontweight="bold")
    ax.text(57.0, 20.2, "d", fontsize=9.5, color="#334155", fontweight="bold")
    ax.text(58, 3.0, "命中条件：d ≤ R1 + R2", ha="center", fontsize=9.2,
            bbox=dict(boxstyle="round,pad=0.3", fc="#f8fafc", ec="#334155"))

    # --- 右：反射原理 ---
    ax.text(92, 43.2, "(c) 子弹反射（镜面反射）", ha="center", fontsize=9.8, fontweight="bold", color="#0f172a")
    ax.add_patch(Rectangle((97, 10), 7, 28, fc="#94a3b8", ec="#334155", lw=1.5, zorder=2))
    hit = np.array([97, 24])
    ax.annotate("", xy=hit, xytext=(hit[0] - 18, hit[1] - 9), arrowprops=dict(arrowstyle="-|>", color="#dc2626", lw=2.2))
    ax.annotate("", xy=(hit[0] - 18, hit[1] + 9), xytext=hit, arrowprops=dict(arrowstyle="-|>", color="#16a34a", lw=2.2))
    ax.plot([90, 104], [24, 24], color="#64748b", lw=1.1, ls=":")
    ax.annotate("", xy=(97, 24), xytext=(91, 24), arrowprops=dict(arrowstyle="-|>", color="#2563eb", lw=1.6))
    ax.text(92.5, 21.8, "n", fontsize=10, color="#2563eb", style="italic", fontweight="bold")
    ax.text(78, 4.2, "v' = v − 2(v·n)n", fontsize=10.2, color="#0f172a",
            bbox=dict(boxstyle="round,pad=0.35", fc="#eff6ff", ec="#1e3a8a"))
    ax.text(80.5, 13.5, "入射 v", fontsize=8.8, color="#dc2626")
    ax.text(80.0, 32.0, "反射 v'", fontsize=8.8, color="#16a34a")
    save(fig, "fig08_collision.png")


# ---------------------------------------------------------------------------
# 9. 渲染管线（双缓冲）示意图
# ---------------------------------------------------------------------------
def fig_render():
    fig, ax = new_ax(10.8, 3.6, xlim=(0, 104), ylim=(0, 44))
    steps = [
        (12, 21, "① 游戏逻辑数据\n地图 / 坦克 / 子弹 / 粒子\n（结构体 + 容器）", C_GREEN_L, C_GREEN),
        (40, 28, "② GDI+ 渲染到后台位图\nGraphics(DIB 位图)：AntiAlias\n矢量图形 + 旋转/缩放贴图 + 文字", C_BLUE_L, C_BLUE),
        (70, 24, "③ 后台 DIB 缓冲区\n960×784×32bit PARGB\n绘制完成后再统一呈现", C_PURPLE_L, C_PURPLE),
        (94, 16, "④ BitBlt 到窗口 DC\n屏幕显示 60FPS\n无闪烁", C_AMBER_L, C_AMBER),
    ]
    for i, (x, w, t, fc, ec) in enumerate(steps):
        box(ax, x, 26, w, 26, t, fc=fc, ec=ec, fs=8.9)
    arrow(ax, (12 + 10.5, 26), (40 - 14, 26))
    arrow(ax, (40 + 14, 26), (70 - 12, 26))
    arrow(ax, (70 + 12, 26), (94 - 8, 26))
    ax.text(52, 5.5, "每帧：先在后台上完整绘制整幅画面，再用一次 BitBlt 拷贝到窗口，避免画面撕裂与闪烁", ha="center", fontsize=9.2, color=C_GRAY)
    save(fig, "fig09_render.png")


if __name__ == "__main__":
    fig_structure()
    fig_main_flow()
    fig_class()
    fig_state()
    fig_bullet_flow()
    fig_astar()
    fig_ai()
    fig_collision()
    fig_render()
    print("all diagrams done ->", OUT)
