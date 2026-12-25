# -*- coding: utf-8 -*-
"""
课程设计报告生成脚本：在模板（封面 + 评语表）基础上生成完整报告 docx，并调用 Word 导出 PDF。
运行：python tools/gen_report.py
输入：docs/figures/*.png、docs/_template.docx
输出：docs/课程设计报告.docx、docs/课程设计报告.pdf
"""
import os
import re
import subprocess
import sys

import docx
from docx import Document
from docx.enum.table import WD_TABLE_ALIGNMENT, WD_ALIGN_VERTICAL
from docx.enum.text import WD_ALIGN_PARAGRAPH, WD_LINE_SPACING, WD_BREAK
from docx.oxml import OxmlElement
from docx.oxml.ns import qn
from docx.shared import Pt, Cm, RGBColor

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DOCS = os.path.join(ROOT, "docs")
FIG = os.path.join(DOCS, "figures")
TPL = os.path.join(DOCS, "_template.docx")
OUT_DOCX = os.path.join(DOCS, "课程设计报告.docx")
OUT_PDF = os.path.join(DOCS, "课程设计报告.pdf")

SONG = "宋体"
HEI = "黑体"
BODY_PT = 12        # 小四
H1_PT = 14          # 四号
TITLE_PT = 16       # 三号
SMALL_PT = 10.5     # 五号

doc = None


# ----------------------------------------------------------------------------
# 基础排版工具
# ----------------------------------------------------------------------------
def set_run(run, font=SONG, size=BODY_PT, bold=False, italic=False, color=None):
    run.font.name = font
    run.font.size = Pt(size)
    run.font.bold = bold
    run.font.italic = italic
    if color:
        run.font.color.rgb = RGBColor(*color)
    rpr = run._element.get_or_add_rPr()
    rfonts = rpr.find(qn("w:rFonts"))
    if rfonts is None:
        rfonts = OxmlElement("w:rFonts")
        rpr.insert(0, rfonts)
    rfonts.set(qn("w:ascii"), font)
    rfonts.set(qn("w:hAnsi"), font)
    rfonts.set(qn("w:eastAsia"), font)
    rfonts.set(qn("w:cs"), font)


def fmt_para(p, align=WD_ALIGN_PARAGRAPH.JUSTIFY, line_pt=20.0, first_indent_pt=None, before=0.0, after=0.0,
             keep_next=False):
    pf = p.paragraph_format
    pf.alignment = align
    pf.line_spacing_rule = WD_LINE_SPACING.EXACTLY
    pf.line_spacing = Pt(line_pt)
    pf.space_before = Pt(before)
    pf.space_after = Pt(after)
    if first_indent_pt is not None:
        pf.first_line_indent = Pt(first_indent_pt)
    else:
        pf.first_line_indent = Pt(0)
    if keep_next:
        pf.keep_with_next = True
    return p


def body(text):
    """正文段落：宋体小四，首行缩进 2 字符，行距固定 20 磅，两端对齐"""
    p = doc.add_paragraph()
    fmt_para(p, WD_ALIGN_PARAGRAPH.JUSTIFY, 20.0, BODY_PT * 2.0)
    r = p.add_run(text)
    set_run(r, SONG, BODY_PT, bold=False)
    return p


def body_rich(parts):
    """正文段落，parts 为 [(text, bold), ...]"""
    p = doc.add_paragraph()
    fmt_para(p, WD_ALIGN_PARAGRAPH.JUSTIFY, 20.0, BODY_PT * 2.0)
    for text, bold in parts:
        r = p.add_run(text)
        set_run(r, SONG, BODY_PT, bold=bold)
    return p


def heading1(text):
    """一、二、三… 级标题：宋体四号加粗"""
    p = doc.add_paragraph()
    fmt_para(p, WD_ALIGN_PARAGRAPH.LEFT, 24.0, None, before=6, after=2, keep_next=True)
    r = p.add_run(text)
    set_run(r, SONG, H1_PT, bold=True)
    return p


def heading2(text):
    """3.1 3.2 … 级标题：宋体小四加粗"""
    p = doc.add_paragraph()
    fmt_para(p, WD_ALIGN_PARAGRAPH.LEFT, 20.0, None, before=3, after=0, keep_next=True)
    r = p.add_run(text)
    set_run(r, SONG, BODY_PT, bold=True)
    return p


def heading3(text):
    p = doc.add_paragraph()
    fmt_para(p, WD_ALIGN_PARAGRAPH.LEFT, 20.0, BODY_PT * 2.0, before=0, after=0, keep_next=True)
    r = p.add_run(text)
    set_run(r, SONG, BODY_PT, bold=True)


def code_block(code_lines, width_pt=0):
    """等宽字体代码块（宋体/Consolas，单倍行距，浅灰底纹），用于展示关键代码片段"""
    p = doc.add_paragraph()
    pf = p.paragraph_format
    pf.alignment = WD_ALIGN_PARAGRAPH.LEFT
    pf.line_spacing_rule = WD_LINE_SPACING.EXACTLY
    pf.line_spacing = Pt(13.5)
    pf.space_before = Pt(3)
    pf.space_after = Pt(3)
    pf.left_indent = Cm(0.6)
    # 底纹
    pPr = p._p.get_or_add_pPr()
    shd = OxmlElement("w:shd")
    shd.set(qn("w:val"), "clear")
    shd.set(qn("w:color"), "auto")
    shd.set(qn("w:fill"), "F2F5F9")
    pPr.append(shd)
    # 边框
    pbdr = OxmlElement("w:pBdr")
    for side in ("top", "left", "bottom", "right"):
        el = OxmlElement(f"w:{side}")
        el.set(qn("w:val"), "single")
        el.set(qn("w:sz"), "4")
        el.set(qn("w:space"), "4")
        el.set(qn("w:color"), "B8C4D6")
        pbdr.append(el)
    pPr.append(pbdr)
    for i, line in enumerate(code_lines):
        r = p.add_run(line)
        set_run(r, "Consolas", 9.0, bold=False)
        rpr = r._element.get_or_add_rPr()
        rfonts = rpr.find(qn("w:rFonts"))
        rfonts.set(qn("w:eastAsia"), SONG)
        if i != len(code_lines) - 1:
            r.add_break()
    return p


def caption(text, before=0.0, after=6.0, keep_next=False):
    p = doc.add_paragraph()
    fmt_para(p, WD_ALIGN_PARAGRAPH.CENTER, 18.0, None, before=before, after=after, keep_next=keep_next)
    r = p.add_run(text)
    set_run(r, SONG, SMALL_PT, bold=True)
    return p


def figure(img_name, cap, why_text=None, how_text=None, width_cm=14.6):
    if why_text:
        body(why_text)
    p = doc.add_paragraph()
    # 注意：含内嵌图片的段落不能用“固定值”行距，否则图片会被裁切成一条细缝；应使用单倍行距
    pf = p.paragraph_format
    pf.alignment = WD_ALIGN_PARAGRAPH.CENTER
    pf.space_before = Pt(4)
    pf.space_after = Pt(0)
    pf.first_line_indent = Pt(0)
    pf.line_spacing_rule = WD_LINE_SPACING.SINGLE
    pf.line_spacing = 1.0
    pf.keep_with_next = True
    r = p.add_run()
    r.add_picture(os.path.join(FIG, img_name), width=Cm(width_cm))
    caption(cap, before=0, after=3)
    if how_text:
        body(how_text)


def set_cell_borders(cell):
    tcPr = cell._tc.get_or_add_tcPr()
    borders = OxmlElement("w:tcBorders")
    for side in ("top", "left", "bottom", "right"):
        el = OxmlElement(f"w:{side}")
        el.set(qn("w:val"), "single")
        el.set(qn("w:sz"), "6")
        el.set(qn("w:space"), "0")
        el.set(qn("w:color"), "404040")
        borders.append(el)
    tcPr.append(borders)


def shade_cell(cell, fill="DCE6F1"):
    tcPr = cell._tc.get_or_add_tcPr()
    shd = OxmlElement("w:shd")
    shd.set(qn("w:val"), "clear")
    shd.set(qn("w:color"), "auto")
    shd.set(qn("w:fill"), fill)
    tcPr.append(shd)


def table(cap, headers, rows, col_widths=None, font_size=SMALL_PT, first_col_left=False, header_fill="DCE6F1",
          center_cols=None, why_text=None, how_text=None):
    if why_text:
        body(why_text)
    caption(cap, before=4, after=2, keep_next=True)
    t = doc.add_table(rows=1 + len(rows), cols=len(headers))
    t.alignment = WD_TABLE_ALIGNMENT.CENTER
    t.autofit = False
    all_rows = [headers] + rows
    for ri, row in enumerate(all_rows):
        tr = t.rows[ri]
        trPr = tr._tr.get_or_add_trPr()
        cs = OxmlElement("w:cantSplit")          # 禁止同一行跨页拆分
        cs.set(qn("w:val"), "true")
        trPr.append(cs)
        # 表头重复
        if ri == 0:
            th = OxmlElement("w:tblHeader")
            th.set(qn("w:val"), "true")
            trPr.append(th)
        for ci, val in enumerate(row):
            cell = tr.cells[ci]
            cell.vertical_alignment = WD_ALIGN_VERTICAL.CENTER
            set_cell_borders(cell)
            if ri == 0:
                shade_cell(cell, header_fill)
            p = cell.paragraphs[0]
            left = first_col_left and ci == 0 and ri > 0
            align = WD_ALIGN_PARAGRAPH.LEFT if left else WD_ALIGN_PARAGRAPH.CENTER
            fmt_para(p, align, 14.0, None, before=1.5, after=1.5)
            r = p.add_run(str(val))
            set_run(r, SONG, font_size, bold=(ri == 0))
            if col_widths:
                cell.width = Cm(col_widths[ci])
    # 表格后空一行小间距
    sp = doc.add_paragraph()
    fmt_para(sp, WD_ALIGN_PARAGRAPH.LEFT, 8.0, None, before=0, after=0)
    if how_text:
        body(how_text)
    return t


def raw_text(text, size=BODY_PT, bold=False, align=WD_ALIGN_PARAGRAPH.JUSTIFY, line_pt=20.0, before=0.0, after=0.0):
    p = doc.add_paragraph()
    fmt_para(p, align, line_pt, None, before=before, after=after)
    r = p.add_run(text)
    set_run(r, SONG, size, bold=bold)
    return p


# ----------------------------------------------------------------------------
# 1. 处理模板：填空封面题目，删除说明文字与正文占位，保留封面与评语表
# ----------------------------------------------------------------------------
def prepare_template():
    d = Document(TPL)
    body_el = d.element.body
    children = list(body_el)
    # 找出需要保留的 body 子元素：封面段落（到 page break 所在段落之前）+ 教师评语表
    keep = []
    for ch in children:
        tag = ch.tag.split("}")[-1]
        if tag == "tbl":
            keep.append(ch)
            continue
        if tag == "p":
            txt = "".join(ch.itertext()).strip()
            # 占位说明段落（“（另起页）”之后的内容）全部删除
            if any(k in txt for k in ("（另起页）", "课题名称", "（题目格式", "一、选题背景", "说明本课题", "（正文格式",
                                      "二、方案论证", "说明设计原理", "三、过程论述", "重点说明设计如何实现", "要求：每个图",
                                      "四、结果分析", "对研究过程中", "五、课程设计总结", "总结可以包括", "课程设计报告格式说明",
                                      "请大体参照", "所有的图须有", "所有的表格须有", "所有公式编号", "图纸要求", "（1）理工类",
                                      "（2）艺术类", "（参考文献范例）", "参考文献", "（参考文献标题", "（正文为五号",
                                      "1. 参考文献的著录", "2. 所引参考文献", "*引用于", "如：", "［", "*引用", "编辑完后需将全文绿色说明文字删除", "封面纸推荐", "包括：重点说明", "重点说明设计是如何实现的")):
                continue
            keep.append(ch)
    # 删除除 sectPr 外的全部子元素，再按顺序把 keep 重新放回
    sectPr = body_el.find(qn("w:sectPr"))
    for ch in children:
        if ch is sectPr:
            continue
        body_el.remove(ch)
    for ch in keep:
        if sectPr is not None:
            sectPr.addprevious(ch)
        else:
            body_el.append(ch)

    # 处理封面文字：标题段落
    for p in d.paragraphs:
        t = p.text.strip()
        if t.startswith("题目："):
            # 清空原有 run，写入真实题目（黑体 二号 加粗 居中）
            for r in list(p.runs):
                r._element.getparent().remove(r._element)
            p.alignment = WD_ALIGN_PARAGRAPH.CENTER
            p.paragraph_format.first_line_indent = Pt(0)
            r1 = p.add_run("题目：")
            set_run(r1, HEI, 22, bold=True)
            r2 = p.add_run("单机版坦克大战游戏设计与实现")
            set_run(r2, HEI, 22, bold=True)
    # 删除封面上空白的绿色提示段（已按关键词过滤），处理"专业/姓名/学号/指导教师"为可填写的下划线空白
    for p in d.paragraphs:
        t = p.text.strip()
        if t.startswith("专  业"):
            fill_blank(p, "专  业")
        elif t.startswith("学生姓名"):
            fill_blank(p, "学生姓名")
        elif t.startswith("学生学号"):
            fill_blank(p, "学生学号")
        elif t.startswith("指导教师"):
            fill_blank(p, "指导教师")
    return d


def fill_blank(p, label):
    """把封面字段设为“标签 + 下划线空白”，若模板自带内容则保留标签与已有内容"""
    cur = p.text.strip()
    if len(cur) > len(label) + 3:
        return  # 模板已填写了内容（如学院），保持不动
    for r in list(p.runs):
        r._element.getparent().remove(r._element)
    r1 = p.add_run(label + "        ")
    set_run(r1, SONG, 15, bold=True)
    r2 = p.add_run(" " * 22)
    set_run(r2, SONG, 15, bold=True)
    r2.font.underline = True
    return p


# ----------------------------------------------------------------------------
# 2. 报告正文
# ----------------------------------------------------------------------------
def build_content():
    # ---- 课题名称 ----
    p = doc.add_paragraph()
    fmt_para(p, WD_ALIGN_PARAGRAPH.CENTER, 28.0, None, before=0, after=0)
    p.add_run("")
    p2 = doc.add_paragraph()
    fmt_para(p2, WD_ALIGN_PARAGRAPH.CENTER, 30.0, None, before=0, after=0)
    r = p2.add_run("单机版坦克大战游戏设计与实现")
    set_run(r, SONG, TITLE_PT, bold=True)
    p3 = doc.add_paragraph()
    fmt_para(p3, WD_ALIGN_PARAGRAPH.CENTER, 14.0, None, before=0, after=2)

    # ======================= 一、选题背景 =======================
    heading1("一、选题背景")
    body("坦克大战是一类经典而有趣的二维对抗游戏：在一个由墙体构成的迷宫中，对战双方分别操控己方坦克，寻找时机攻击对方，直至一方坦克被击毁。本课题要求使用 C++ 语言，在 Windows 平台上基于 Win32 API 与 GDI/GDI+ 绘图库，设计并实现一个单机版坦克大战游戏。游戏包含动态游戏菜单、人机对战、双人对战、随机生成的小迷宫、自动寻路、寻找最短路径以及子弹反弹等功能。游戏中可以连续发射多颗子弹，子弹打到墙上会发生反弹，并且反弹后的子弹还能打爆自己的坦克，因此玩家必须谨慎选择射击角度。课题还要求综合运用结构体、泛型（模板）、GDI 绘图、碰撞检测算法（圆与旋转矩形、圆与圆）、最短路径算法、自动寻路算法、键盘消息处理以及 GDI+ 绘图库等关键技术，并利用碰撞检测实现“子弹相撞抵消”等效果。")
    body("本课题应解决的主要问题可以归纳为以下几个方面：")
    body("（1）基于 Win32 消息机制搭建窗口程序：正确初始化 GDI+ 绘图库，处理键盘按下/抬起、鼠标移动与左键点击等消息，实现动态菜单与稳定的游戏帧循环；")
    body("（2）设计合理的游戏对象模型：使用结构体描述向量、线段、移动点、粒子等轻量数据，使用类描述坦克、子弹、墙体、地图、电脑 AI，并利用类模板实现通用的数据结构（如最小堆）；")
    body("（3）实现可靠的碰撞检测与反弹：包括子弹运动线段与墙体边线的扫掠求交、圆与旋转矩形的相交判断、圆与圆的相交判断、子弹与子弹的相撞抵消，以及基于法线的镜面反射计算；")
    body("（4）实现完整的玩法规则：子弹撞到钢墙反弹、反弹后的子弹可击中自己；砖墙两次命中才被摧毁（先出现裂纹、再消失）；每辆坦克最多同时发射 3 颗子弹并可连续射击；坦克被击中即被摧毁并播放爆炸动画；")
    body("（5）随机生成对称且全图连通的迷宫地图，并保证双方出生点合法、不互相堵死；")
    body("（6）在网格地图上实现最短路径搜索（A* 算法），并让电脑坦克能够自动寻路贴近玩家、判断视线、自动瞄准并连续开火；")
    body("（7）使用 GDI+ 实现双缓冲渲染：矢量图形（圆角面板、渐变、圆环）、贴图（可旋转的坦克、爆炸序列帧、墙体）、文字与 HUD、粒子火花、屏幕震动和帧率显示，并达到约 60 FPS 的流畅度；")
    body("（8）保证工程结构清晰、可维护，并使最终生成的可执行程序能够脱离资源目录独立运行，便于演示和现场答辩。")
    body("本设计的运行环境为 Windows 10/11（x64），开发工具为 Visual Studio 2022，开发语言为 C++（C++17 标准），图形接口为 Win32 GDI 与 GDI+（gdiplus.lib），PNG 贴图解码采用单头文件开源库 stb_image（直接内嵌于工程源码中），不依赖任何第三方运行时库。程序运行后显示一个固定大小（客户区 960×784 像素）的窗口：顶部 64 像素为信息栏（HUD），下方 960×720 像素为战场区域，战场按 40 像素一格划分为 24 列 × 18 行的网格。")
    body("本设计的指导思想是“自顶向下、分层模块化、状态机驱动、数据与渲染分离”。具体而言：将整个系统划分为游戏菜单、战斗逻辑、电脑 AI、支撑工具四大模块；使用有限状态机描述主菜单、两种模式的准备界面、对战界面和结算界面共 7 个游戏阶段，并用“成员函数指针数组”统一调度各阶段的初始化函数；坚持逻辑层不依赖窗口句柄，使核心代码既服务于主程序，也可以被无窗口的自测、压力测试与数据采集工具直接复用，从而保证测试数据全部由程序真实运行产生；在开发顺序上遵循“先正确、后优化，先最小可玩、再迭代完善”的原则，每完成一个功能点就通过自动化用例或截图进行验证。")

    # ======================= 二、方案论证 =======================
    heading1("二、方案论证(设计理念)")
    heading2("2.1 技术方案选择与论证")
    body("（1）图形界面与绘图库的选择。常见方案有 MFC、Qt、EasyX、SDL 以及 Win32 API + GDI/GDI+。MFC 与 Qt 封装层次高、体积大，与课程“使用 GDI/GDI+ 绘图、理解消息机制”的要求不符；EasyX 与 SDL 需要额外安装库。最终选择“纯 Win32 API + GDI+”：其一，GDI 与 GDI+ 是 Windows 原生提供的绘图接口，无需任何外部依赖；其二，通过键盘、鼠标消息可以深入理解事件驱动模型；其三，GDI+ 提供的抗锯齿（SmoothingModeAntiAlias）、旋转变换、线性渐变画刷、路径（GraphicsPath）以及文字排版能力，足以绘制出坦克、圆角面板、发光按钮和 HUD 等界面元素，用代码即可完成绝大多数视觉表现，资源文件的依赖降到最低。")
    body("（2）双缓冲渲染方案。若直接在 WM_PAINT 中把每一帧画到窗口设备上下文，会出现明显的闪烁，且每帧上百次的绘制调用会造成画面撕裂。本设计使用 CreateDIBSection 创建一块 960×784 的 32 位 DIB 内存位图作为后台缓冲区，再用其像素内存构造 Gdiplus::Bitmap（PixelFormat32bppPARGB），每帧让 Gdiplus::Graphics 先在后台位图上完成整幅画面的绘制，最后仅用一次 BitBlt 把后台位图拷贝到窗口 DC。与“用 GDI+ 的 DrawImage 直接输出到窗口 DC”相比，BitBlt 的开销小得多；而且绘图全部在内存中完成，窗口被遮挡或重绘时只要再从后台位图 BitBlt 一次即可恢复画面。")
    body("（3）主循环定帧方案。初版程序使用 SetTimer + WM_TIMER 驱动每帧逻辑与渲染，实测帧率仅约 39 FPS。分析发现 WM_TIMER 属于低优先级消息，在消息队列中容易被合并与延迟，且定时精度受系统时钟粒度影响。最终改为“PeekMessage 处理消息 + timeGetTime 定帧”的游戏主循环：每帧间隔 16 ms（约 60 FPS），消息队列为空时 Sleep(1) 让出 CPU，到达下一帧时刻立即调用 CGame::EnterFrame 完成逻辑更新与渲染。配合 timeBeginPeriod(1) 提高定时精度，实测稳定在 60~62 FPS。")
    body("（4）寻路算法方案。最短路径搜索的候选算法有广度优先搜索（BFS）、Dijkstra 算法和 A* 算法。BFS 只适用于无权图，会向四周“均匀扩散”，扩展节点多；Dijkstra 按累计代价扩展，没有方向引导；A* 在 Dijkstra 的基础上引入启发函数 h(n)（本设计取曼哈顿距离），以 f(n)=g(n)+h(n) 作为优先级，在保证找到最短路径的同时能明显减少扩展节点。考虑到坦克只做水平与垂直移动、战场为 24×18 网格，本设计采用四邻域 A* 算法；开放列表（open 表）用自行编写的类模板 CMinHeap<T>（二叉最小堆）实现，既保证了 O(log N) 的取最小与插入效率，也体现了泛型编程思想。")
    body("（5）碰撞检测方案。碰撞检测的对象与几何形状有三种组合：其一是“圆与（可旋转）矩形”，用于坦克与墙体（坦克近似为半径 17 像素的圆，墙体为 40×40 的可旋转矩形）以及队伍出生点合法性校验；其二是“圆与圆”，用于子弹与坦克、坦克与坦克、子弹与子弹；其三是“移动点与线段”，用于子弹与墙体四条边的扫掠求交。对于子弹撞墙，若只判断“子弹当前点是否落在墙体内”，高速子弹在一帧内位移约 8.6 像素，虽然小于墙厚 40 像素，但为避免任何情况下的穿透，本设计用本帧位移向量作为一条线段与墙的四条边做参数求交，取最早的碰撞点与碰撞时刻，再按入射方向关于边线法线做镜面反射。这样既精确又不会“穿墙”，同时可以自然地得到反射速度。")
    body("（6）资源管理与程序独立性。所有贴图（坦克、子弹、爆炸序列帧、钢墙、砖墙、地面、菜单背景和程序图标）均由 tools/gen_assets.py 脚本使用 Python + Pillow 程序化生成，风格统一、可重复生成，也避免了使用他人素材的版权问题。程序运行时优先从 exe 同级的 res 目录读取 PNG 文件，便于更换皮肤；若文件不存在，则自动回退到以 RCDATA 形式内嵌在 exe 中的同一份贴图。图像解码用 stb_image 得到 RGBA 像素后转换为预乘 alpha 的 BGRA 数据写入 Gdiplus::Bitmap。这样，最终生成的 exe 仅需单个文件即可在任何 Windows 10/11 电脑上运行。")

    heading2("2.2 功能要求与技术指标")
    table("表1 系统功能需求与实现要点",
          ["序号", "功能模块", "具体要求", "实现要点"],
          [
              ["1", "动态主菜单", "标题、动态粒子背景、两个模式按钮；鼠标悬停高亮、点击进入；键盘可选择确认", "RenderMenu / UpdateMenu；GDI+ 渐变画刷、圆角路径、文字阴影与发光"],
              ["2", "模式准备界面", "显示键位示意图（按下按键实时高亮）与游戏规则；按 M/Enter 或点击开始", "RenderModeMenu；DrawKeyCap 键帽绘制；按键状态联动"],
              ["3", "人机对战", "玩家一与电脑坦克对战；3 秒倒计时；实时 HUD 与帧率显示", "UpdateBattle；CBot 决策；DrawCountdown；RenderHud"],
              ["4", "双人对战", "同屏两名玩家各自操控一辆坦克对战", "玩家一 WASD + 鼠标；玩家二方向键 + Enter；独立的输入处理分支"],
              ["5", "自动寻路", "电脑坦克自动沿最短路径接近玩家，动态避让墙体与其他坦克", "A* 搜索 + 网格中心线跟随 + 卡死检测与重规划"],
              ["6", "最短路径", "在网格上寻找起点到终点的最短路径，并可在界面中可视化", "CPathFinder::FindPath（四邻域 A*，f=g+h）；F1 切换显示路径虚线"],
              ["7", "子弹连发", "每辆坦克可连续发射多颗子弹，最多同时 3 颗在场", "开火冷却 m_fireCooldown=0.38s；弹药上限 m_ammo=3"],
              ["8", "子弹反弹", "子弹撞到钢墙发生镜面反射，反弹后的子弹能击中发射者自己", "CWall::CheckHitEx（线段×4 边求交）；IsHit 反射公式；自伤规则"],
              ["9", "砖墙破坏", "砖墙受到两次命中后被摧毁（第一次出现裂纹）", "CWall::m_hp 由 2 降为 1 换裂纹贴图，降为 0 时标记销毁"],
              ["10", "子弹相撞", "两颗子弹相撞后同时消失", "UpdateBullets 中子弹两两做圆与圆相交检测"],
              ["11", "碰撞检测", "圆与旋转矩形、圆与圆、线段与线段、移动点与线段", "CWall::CircleHitEx；DistancePointToSegment；IntersectLineSegments；IsHit"],
              ["12", "GDI+ 绘图", "矢量图形与贴图混合绘制、文字、粒子、爆炸动画、帧率统计", "Gdiplus::Graphics；GraphicsPath；LinearGradientBrush；DrawImage；DrawString"],
              ["13", "键盘鼠标消息", "菜单悬停与点击；战斗中的移动、瞄准、开火；失焦释放按键", "WM_MOUSEMOVE / WM_LBUTTONDOWN / WM_LBUTTONUP / WM_KEYDOWN / WM_KEYUP"],
              ["14", "结算界面", "显示胜负结果、双方数据与电脑寻路统计，可重开或返回菜单", "RenderEnd；R/Enter 再来一局，Esc 返回主菜单"],
              ["15", "独立运行", "只拷贝 exe 即可运行（无需 res 目录）", "app.rc 将贴图以 RCDATA 内嵌；CResourceManager 文件优先、资源回退"],
          ],
          col_widths=[1.0, 2.2, 6.0, 6.4], first_col_left=False, font_size=9.5,
          how_text="表1 从功能角度梳理了本设计必须完成的 15 项需求：左侧为功能编号与名称，中间为具体要求，右侧给出对应的代码实现要点，后文“过程论述”将围绕这些要点逐一展开。")

    heading2("2.3 运行环境、性能与健壮性要求")
    body("运行环境：操作系统为 Windows 10/11（64 位）；处理器与内存无特殊要求；显示分辨率不低于 1024×768。开发环境：Visual Studio 2022（MSVC v143 工具集，Windows SDK 10.0.26100，C++17 标准，源文件以 UTF-8 保存并使用 /utf-8 选项编译），采用多线程静态运行库（/MT），生成的 exe 不依赖 VC 运行库 DLL。")
    body("性能要求：帧率稳定在 60 FPS 左右（每帧预算 16.6 ms），其中逻辑更新每帧不超过 1 ms，单次 A* 搜索不超过 0.1 ms；内存占用控制在数十 MB 以内。")
    body("安全性与数据完整性要求：所有数组与容器访问都必须先做边界检查（网格坐标、墙体下标、路径下标、子弹与坦克下标）；帧时间 dt 限幅为 0.05 s，防止程序卡顿后发生“隧穿”；随机地图生成后必须用广度优先搜索验证所有空格连通且出生点合法，最多重试 40 次，确保每一局都“有路可走”；窗口失去焦点时主动清空所有按键状态，避免“粘键”；资源文件缺失时自动回退到内嵌资源，再失败才输出错误信息；GDI+ 的启动/关闭与游戏对象的构造/析构顺序严格保证“对象先于 GDI+ 销毁”，避免退出时崩溃。")

    # ======================= 三、过程论述 =======================
    heading1("三、过程论述")
    heading2("3.1 开发环境与工程结构")
    body("整个工程按“源码 / 资源 / 工具 / 文档”四部分组织，各源文件职责单一、低耦合：与平台相关的代码集中在 main.cpp，与渲染相关的辅助函数集中在 UI.cpp，游戏规则集中在 Game.cpp、TankEntry.cpp、Bullet.cpp、Wall.cpp，寻路与 AI 集中在 PathFinder.h/.cpp 与 Bot.cpp，地图生成与墙体碰撞查询集中在 GameMap.cpp。为便于说明系统由哪些模块组成以及模块之间的关系，首先给出系统总体功能结构图（图1）。选择该图是因为它能在进入代码细节之前直观地展示系统的功能划分与层次关系；图的作用是把 15 项功能需求归类到四大模块中，明确每一部分在系统中的位置。")
    figure("fig01_structure.png", "图1 系统总体功能结构图",
           why_text=None,
           how_text="图1 中，顶层为“单机版坦克大战游戏系统”，向下分为四个模块：游戏菜单模块负责主菜单、模式选择、操作说明与结算界面；战斗逻辑模块负责坦克移动与转向、炮塔瞄准与连发、子弹运动与反弹、碰撞检测、砖墙破坏与爆炸；电脑 AI 模块负责 A* 最短路径搜索、自动寻路、视线检测与射击以及受击后的机动规避；支撑工具模块负责 GDI+ 双缓冲渲染、贴图资源管理、帧率与性能统计以及键盘鼠标消息。四个模块之间通过 CGame 类进行协调：菜单模块决定进入哪个战斗阶段，战斗逻辑模块驱动电脑 AI 与支撑工具模块，支撑工具模块为其他三个模块提供渲染、资源与输入服务。")
    table("表2 工程源文件清单与职责",
          ["文件", "主要类 / 函数", "职责说明"],
          [
              ["src/main.cpp", "wWinMain、WndProc、CreateMainWindow", "程序入口：初始化 GDI+、创建窗口、处理 Windows 消息、PeekMessage 定帧主循环"],
              ["src/Game.h/.cpp", "CGame、EGameType、CSpark", "游戏核心：7 个阶段的状态机、初始化函数指针数组、战斗更新、子弹更新、渲染调度与各界面绘制"],
              ["src/GameMap.h/.cpp", "CGameMap", "24×18 网格地图：随机对称地图生成、连通性校验、墙体最早碰撞查询、坦克撞墙判断、地图绘制"],
              ["src/Wall.h/.cpp", "CWall", "墙体：四角计算、移动点与线段碰撞（CheckHitEx）、圆与旋转矩形碰撞（CircleHitEx）、绘制"],
              ["src/TankEntry.h/.cpp", "CTankEntry", "坦克：移动、炮塔平滑转向、开火冷却与连发、受击与爆炸动画、坦克与炮口绘制"],
              ["src/Bullet.h/.cpp", "CBullet", "子弹：位移推进、拖尾记录、绘制、所属者与反弹次数统计"],
              ["src/GameEntry.h", "CGameEntry、CGameEntryMoveable", "游戏对象基类与可移动对象基类（面向对象抽象）"],
              ["src/Vec2.h", "CVector2D、CLine、CMovePoint、CGridPos", "向量、线段、移动点、网格坐标等结构体，以及相交、反射等几何算法（内联函数）"],
              ["src/PathFinder.h/.cpp", "CMinHeap<T>、CSearchNode、CPathFinder", "泛型二叉最小堆（类模板）与四邻域 A* 最短路径搜索"],
              ["src/Bot.h/.cpp", "CBot", "电脑坦克 AI：视线检测、A* 重规划、网格中心线跟随、瞄准与开火、防卡死"],
              ["src/ResourceManager.h/.cpp", "CResourceManager", "贴图资源管理：优先读取 res 目录文件，失败时读取 exe 内嵌资源；stb_image 解码"],
              ["src/UI.h/.cpp", "MakeFont、DrawTextAligned、DrawButton、DrawKeyCap 等", "GDI+ 界面绘制辅助：文字对齐、圆角面板、渐变按钮、键帽、HUD 背景"],
              ["src/stdafx.h、src/resource.h", "常量与资源 ID", "公共头文件、全局常量（窗口与网格尺寸）与资源编号"],
              ["app.rc", "图标与 RCDATA 资源", "将图标和 10 张 PNG 贴图编译进 exe"],
              ["res/*.png、res/app.ico", "11 个资源文件", "由 tools/gen_assets.py 生成的贴图与图标"],
              ["tools/*.py、tools/*.cpp", "gen_assets、gen_diagrams、gen_report、selftest、stress、analytics", "资源与插图生成脚本；无窗口截图、压力测试与实验数据采集工具"],
          ],
          col_widths=[3.6, 4.2, 7.8], first_col_left=True, font_size=9.0)

    heading2("3.2 程序总体流程与状态机设计")
    body("游戏从启动到退出的完整流程逻辑较为复杂，既有顺序执行的初始化步骤，又有循环执行的游戏帧，还有模式选择与结算后的分支跳转。为了在编码前理清控制流，绘制了程序主流程图（图2）。该图的作用是说明程序从开始运行、加载资源、进入菜单，到进入战斗主循环、判断胜负并进入结算的完整过程。")
    figure("fig02_main_flow.png", "图2 游戏程序主流程图", width_cm=13.2,
           how_text="如图2 所示：程序启动后依次完成“初始化 GDI+、申请 1ms 定时精度、创建窗口与后台 DIB 缓冲区”和“加载贴图资源”两步；随后进入主菜单，由鼠标和键盘事件更新悬停与选中项。当玩家选择模式后，先进入对应的准备界面（显示操作说明），确认后进入“初始化战斗”步骤：随机生成地图、创建坦克与电脑对象、重置统计数据并开始 3 秒倒计时。倒计时结束后进入游戏主循环——每一帧依次执行收集输入、电脑 AI 决策、更新坦克、碰撞修正、子弹更新（含反弹、命中与自伤判定）和双缓冲渲染；若未分出胜负则返回主循环执行下一帧；一旦一方坦克被击毁，则进入结算界面显示胜负与统计，此后按 R 或 Enter 可重新初始化战斗再来一局，按 Esc 则返回主菜单。")
    body("游戏共有 7 个阶段，与课题给出的阶段划分一致。为便于按阶段调用各自的初始化函数，在 CGame 类中声明了枚举 EGameType，并把 7 个初始化成员函数放入一个“成员函数指针数组”中，切换阶段时只需调用 SetStep，它会查表调用对应的初始化函数，代码结构清晰且易于扩展新阶段：")
    code_block([
        "enum EGameType {",
        "    EGameMenu = 0,        // 主菜单：选择对战模式",
        "    EGameOne2BotMenu,     // 人机大战：操作说明与准备",
        "    EGameOne2Bot,         // 人机大战：对战中",
        "    EGameOne2BotEnd,      // 人机大战：结算",
        "    EGameOne2OneMenu,     // 双人对战：操作说明与准备",
        "    EGameOne2One,         // 双人对战：对战中",
        "    EGameOne2OneEnd,      // 双人对战：结算",
        "    EGameTypeCount",
        "};",
        "bool (CGame::*m_initFunc[EGameTypeCount])() = {",
        "    &CGame::GameInitMenu,        &CGame::GameInitOne2BotMenu,",
        "    &CGame::GameInitOne2Bot,     &CGame::GameInitOne2BotEnd,",
        "    &CGame::GameInitOne2OneMenu, &CGame::GameInitOne2One,",
        "    &CGame::GameInitOne2OneEnd,",
        "};",
        "void CGame::SetStep(EGameType step) {",
        "    m_step = step;  m_stepTime = 0.0f;",
        "    if (m_initFunc[step]) (this->*m_initFunc[step])();  // 查表调用初始化函数",
        "}",
    ])
    body("为了直观地描述这 7 个阶段之间的转换关系，绘制了游戏状态转换图（图3）。使用状态图的原因是各阶段之间的跳转条件较多（键盘确认、一方被击毁、再来一局、返回主菜单等），用有向图比用文字更能清楚地表达触发条件与转换方向。")
    figure("fig04_state.png", "图3 游戏状态转换图", width_cm=14.6,
           how_text="图3 中，矩形框表示 7 个游戏阶段（上方绿色支路为人机大战，下方红色支路为双人对战，米黄色为结算状态，灰蓝色为主菜单）。有向边上的文字是状态转换的触发条件：在主菜单中点击或回车选择“人机大战”或“双人对战”进入各自的准备界面；在准备界面按 M 或 Enter 进入对战；在准备界面按 Esc 返回主菜单；对战中一方坦克被击毁后延迟约 0.85 秒（等待爆炸动画播放）进入结算界面；在结算界面按 R 或 Enter 直接重新开局（回到对战阶段），按 Esc 返回主菜单。所有状态切换都统一通过 CGame::SetStep 完成，不会出现状态数据未初始化的问题。")

    heading2("3.3 核心数据结构与类设计")
    body("本设计综合使用了结构体、类、继承与类模板。结构体用于描述“只有数据、没有行为”的轻量对象，如二维向量 CVector2D、线段 CLine、移动点 CMovePoint、网格坐标 CGridPos、粒子 CSpark；类用于描述具有状态和行为的游戏对象；继承用于抽象坦克与子弹的公共移动属性。主要类之间的关系如图4（UML 简化类图）所示，绘制该图的作用是把类的属性、方法与相互依赖关系集中呈现，作为编写代码与答辩讲解的“地图”。")
    figure("fig03_class.png", "图4 主要类关系图（UML 简化）", width_cm=15.4,
           how_text="图4 中，CGame 是核心类，持有地图 m_map（CGameMap）、坦克列表 m_tanks（CTankEntry*）、子弹列表 m_bullets（CBullet）以及电脑 AI 对象 m_botAI（CBot），并负责状态切换、输入分发与渲染调度。CGameEntry 是所有游戏对象的基类，CGameEntryMoveable 在其基础上增加了位置、速度与碰撞半径；CTankEntry（坦克）与 CBullet（子弹）都继承自 CGameEntryMoveable，因此可以统一用 Update 和 Draw 两个虚函数处理。CWall 表示一块墙体，负责粒子线段求交（CheckHitEx）与圆与旋转矩形相交（CircleHitEx）；CGameMap 由多块 CWall 组合而成（◆ 关系），对外提供地图生成与碰撞查询；CBot 内部包含一个 CPathFinder 寻路器，寻路器使用类模板 CMinHeap<T> 作为开放列表的最小堆；CResourceManager 以单例形式为所有绘制函数提供贴图。")
    table("表3 主要类与结构体说明",
          ["名称", "类型", "关键数据成员", "主要职责"],
          [
              ["CVector2D", "结构体", "x, y", "二维向量/点，提供加减、点乘、叉乘、旋转、归一化、求角度等运算"],
              ["CLine / CMovePoint", "结构体", "a, b / pos, vel, radius", "线段与移动点，用于子弹撞墙的线段扫掠求交"],
              ["CGridPos / CSearchNode", "结构体", "c, r / g, f", "网格坐标与 A* 搜索节点（重载 > 以适配最小堆比较器）"],
              ["CSpark", "结构体", "pos, vel, life, maxLife, size, color", "粒子（火花），用于炮口火焰、墙面碰撞火花、爆炸碎屑"],
              ["CGameEntry / CGameEntryMoveable", "基类", "m_alive / m_pos, m_vel, m_radius", "游戏对象与可移动对象的抽象基类"],
              ["CTankEntry", "类", "m_team, m_dead, m_ammo, m_fireCooldown, m_turretAngle, m_moveSpeed…", "坦克的移动、炮塔转动、连发、受击爆炸与绘制"],
              ["CBullet", "类", "m_ownerId, m_ownerTeam, m_bounces, m_age, m_step, m_trail[8]", "子弹的推进、拖尾、归属与反弹统计"],
              ["CWall", "类", "m_center, m_halfW, m_halfH, m_angle, m_type, m_hp", "墙体碰撞检测（线段求交、圆与旋转矩形）与贴图绘制"],
              ["CGameMap", "类", "m_walls, m_cellType[18][24]", "随机地图生成、连通性校验、最早碰撞墙查询、地图绘制"],
              ["CPathFinder / CMinHeap<T>", "类 / 类模板", "gScore, parent, closed / m_heap", "四邻域 A* 最短路径搜索；泛型二叉最小堆"],
              ["CBot", "类", "m_finder, m_path, m_pathIdx, m_repathTimer", "电脑坦克：视线检测、A* 重规划、路径跟随、瞄准射击、防卡死"],
              ["CResourceManager", "单例类", "m_images, m_baseDir", "贴图缓存、PNG 解码与文件/内嵌资源回退加载"],
              ["CGame", "核心类", "m_step, m_map, m_tanks, m_bullets, m_botAI, m_initFunc[]", "状态机、帧更新、输入事件、碰撞处理、全部界面渲染与统计"],
          ],
          col_widths=[3.2, 1.8, 4.9, 5.7], first_col_left=True, font_size=9.0)
    body("例如，二维向量与移动点这两个结构体把坐标、速度与半径组织在一起，配合运算符重载使碰撞与反射公式的书写接近数学表达式：")
    code_block([
        "struct CVector2D {",
        "    float x{0.0f}, y{0.0f};",
        "    CVector2D operator+(const CVector2D& o) const { return CVector2D(x + o.x, y + o.y); }",
        "    float Length() const { return std::sqrt(x * x + y * y); }",
        "    float Dot(const CVector2D& o) const { return x * o.x + y * o.y; }",
        "    float Cross(const CVector2D& o) const { return x * o.y - y * o.x; }",
        "    CVector2D Rotated(float rad) const {   // 旋转：用于圆与旋转矩形的局部坐标变换",
        "        float c = std::cos(rad), s = std::sin(rad);",
        "        return CVector2D(x * c - y * s, x * s + y * c);",
        "    }",
        "};",
        "struct CLine      { CVector2D a, b; };",
        "struct CMovePoint { CVector2D pos, vel; float radius{0.0f}; };",
        "struct CGridPos   { int c{-1}, r{-1}; bool operator==(const CGridPos& o) const { return c == o.c && r == o.r; } };",
    ])
    body("泛型编程主要体现在类模板 CMinHeap<T, Compare> 上。它是一个通用的二叉最小堆，不依赖于具体元素类型，只要元素类型支持比较（默认 std::greater<T>，A* 中使用的 CSearchNode 重载了 operator>），就可以作为优先队列使用。Push 时新元素上浮，Pop 时堆顶元素下沉，两个操作的时间复杂度均为 O(log N)。其核心代码如下：")
    code_block([
        "template <typename T, typename Compare = std::greater<T>>",
        "class CMinHeap {",
        "public:",
        "    void Push(const T& item) {",
        "        m_heap.push_back(item);",
        "        int i = static_cast<int>(m_heap.size()) - 1;",
        "        while (i > 0) {",
        "            int parent = (i - 1) / 2;",
        "            if (!Compare()(m_heap[parent], m_heap[i])) break;   // 父节点优先于子节点则停止",
        "            std::swap(m_heap[i], m_heap[parent]);",
        "            i = parent;",
        "        }",
        "    }",
        "    T Pop() {",
        "        T top = m_heap[0];",
        "        m_heap[0] = m_heap.back();  m_heap.pop_back();",
        "        int i = 0, n = static_cast<int>(m_heap.size());",
        "        while (true) {",
        "            int l = i * 2 + 1, r = i * 2 + 2, best = i;",
        "            if (l < n && Compare()(m_heap[best], m_heap[l])) best = l;",
        "            if (r < n && Compare()(m_heap[best], m_heap[r])) best = r;",
        "            if (best == i) break;",
        "            std::swap(m_heap[i], m_heap[best]);",
        "            i = best;",
        "        }",
        "        return top;",
        "    }",
        "private:",
        "    std::vector<T> m_heap;",
        "};",
    ])

    heading2("3.4 窗口框架、消息处理与双缓冲渲染")
    body("程序入口 wWinMain 依次完成：GdiplusStartup 初始化 GDI+；timeBeginPeriod(1) 提高系统定时精度；创建并注册窗口类、创建固定大小的主窗口；然后进入“PeekMessage + 定帧”的主循环。窗口过程 WndProc 把鼠标与键盘消息转发给 CGame 的成员函数：WM_MOUSEMOVE 更新鼠标位置并判断是否位于战场内；WM_LBUTTONDOWN/UP 用于菜单按钮点击与开火；WM_KEYDOWN/KEYUP 维护 m_keyDown[256] 按键状态数组（菜单确认等“单次触发”动作在按键按下时处理，移动、瞄准、持续开火等“持续动作”在每帧读取数组状态）；WM_KILLFOCUS 时清空全部按键，防止切出窗口后“粘键”；WM_PAINT 只做一次 BitBlt，把后台缓冲区复制到窗口。")
    body("为了说明一帧画面是如何从游戏数据变成屏幕像素的，给出双缓冲渲染管线示意图（图5）。使用该图是因为“闪烁”和“帧率不足”是图形程序最常见的问题，而清晰的数据流图有助于定位性能瓶颈发生在“绘制”还是“呈现”阶段。")
    figure("fig09_render.png", "图5 双缓冲渲染管线示意图", width_cm=14.6,
           how_text="图5 中，第一步是游戏逻辑数据（地图、坦克、子弹、粒子等），第二步由 Gdiplus::Graphics 把矢量图形、贴图与文字绘制到后台 DIB 位图上，第三步后台 DIB 缓冲区保存完整的一帧（32 位预乘 alpha），第四步用一次 BitBlt 把后台位图拷贝到窗口 DC 并显示。由于所有绘制都在内存中完成，屏幕上永远不会出现“画了一半”的画面，从机制上消除了闪烁和撕裂。对应的后台缓冲区创建代码如下：")
    code_block([
        "void CGame::EnsureBackBuffer() {",
        "    if (m_backBuffer) return;",
        "    HDC screen = GetDC(nullptr);",
        "    m_memDC = CreateCompatibleDC(screen);",
        "    BITMAPINFO bmi{};",
        "    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);",
        "    bmi.bmiHeader.biWidth = WINDOW_W;   bmi.bmiHeader.biHeight = -WINDOW_H;  // 自顶向下",
        "    bmi.bmiHeader.biPlanes = 1;         bmi.bmiHeader.biBitCount = 32;",
        "    bmi.bmiHeader.biCompression = BI_RGB;",
        "    m_dib = CreateDIBSection(screen, &bmi, DIB_RGB_COLORS, &m_dibBits, nullptr, 0);",
        "    ReleaseDC(nullptr, screen);",
        "    m_oldBmp = static_cast<HBITMAP>(SelectObject(m_memDC, m_dib));",
        "    // 用 DIB 的像素内存直接构造 GDI+ 位图：GDI+ 渲染的结果天然就是位图内容",
        "    m_backBuffer = std::make_unique<Gdiplus::Bitmap>(WINDOW_W, WINDOW_H, WINDOW_W * 4,",
        "                                                     PixelFormat32bppPARGB, static_cast<BYTE*>(m_dibBits));",
        "}",
        "// 每帧：先渲染到后台位图，再一次 BitBlt 到窗口",
        "Gdiplus::Graphics gh(m_backBuffer.get());",
        "gh.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);",
        "RenderTo(gh);",
        "BitBlt(hdc, 0, 0, WINDOW_W, WINDOW_H, m_memDC, 0, 0, SRCCOPY);",
    ])

    heading2("3.5 随机迷宫地图生成")
    body("地图为 24 列 × 18 行的网格，每格 40 像素。生成时使用 std::mt19937 随机数引擎并以随机种子初始化，步骤如下：① 四周一圈为钢墙，防止坦克与子弹越界；② 在左下角和右上角对称地各建一座 3×3 的“堡垒”，四角为砖墙、中心为空地作为出生点；③ 在地图中央放置钢墙与砖墙构成的对称核心工事，为双方提供掩体；④ 在左半区按一定概率随机放置墙段（孤立墙概率 20%，与已有墙相邻时概率提高至 42%，其中 16% 为钢墙、其余为砖墙），并通过 AddWallSym 自动在右半区镜像，保证地图左右对称、对双方公平；⑤ 用广度优先搜索做连通性校验：从玩家一出生格出发必须能到达所有空格，同时检查 6 个候选出生格（堡垒中心及其四个开口）均为空格。若校验失败则用下一个随机数重新生成，最多尝试 40 次。图6 为种子 20261224 生成的地图在对战中的实际截图。")
    figure("shot_bot_path.png", "图6 随机生成的地图与电脑寻路效果（F1 开启路径显示）", width_cm=14.0,
           how_text="图6 中，银色方砖为不可摧毁的钢墙（子弹撞上会反弹），红褐色砖墙为可摧毁墙体（两次命中后消失），蓝色坦克位于左下角堡垒（玩家一出生点），红色坦克为电脑坦克，黄色虚线及其上的圆点就是 A* 算法给出的当前最短路径，从电脑坦克所在格连续延伸到玩家所在位置；画面左上角显示对战用时、实时帧率以及双方射击/击杀统计，右上角显示“F1 路径:开”。可以看到路径紧贴可通行格的中心，绕过砖墙与钢墙向玩家推进。")

    heading2("3.6 坦克运动控制与炮塔瞄准")
    body("两类对战模式的按键约定如表4 所示。键盘状态通过 WM_KEYDOWN / WM_KEYUP 维护在 m_keyDown[256] 数组中。")
    table("表4 按键操作说明",
          ["场景", "角色", "移动", "瞄准", "开火", "其他"],
          [
              ["主菜单 / 准备界面", "通用", "↑↓ 或 W S 切换选项", "鼠标悬停自动选中", "Enter / M / 空格 确认；鼠标左键点击按钮", "Esc 返回上级界面"],
              ["人机大战", "玩家一（蓝方）", "W A S D", "鼠标移动瞄准（准星显示）", "按住鼠标左键 或 空格（可连发）", "F1 切换寻路显示；Esc 返回主菜单"],
              ["人机大战", "电脑（红方）", "A* 自动寻路 / 机动", "自动瞄准玩家", "对准后自动连发", "—"],
              ["双人对战", "玩家一（蓝方）", "W A S D", "鼠标移动瞄准", "按住鼠标左键 或 空格", "Esc 返回主菜单"],
              ["双人对战", "玩家二（黄方）", "↑ ↓ ← →", "炮塔自动朝向移动方向", "Enter / 右 Shift / 小键盘 0", "Esc 返回主菜单"],
              ["结算界面", "通用", "—", "—", "Enter / R 再来一局", "Esc 返回主菜单"],
          ],
          col_widths=[2.6, 2.3, 2.8, 2.9, 3.2, 2.2], font_size=9.0)
    body("坦克每帧的更新分为三部分：第一是移动，把输入方向归一化后乘以移动速度（玩家 155 像素/秒）和帧时间 dt 得到位移，并让车体朝向即时对准移动方向；第二是炮塔转向，玩家的瞄准角由鼠标位置（玩家一）或移动方向（玩家二）给出，炮塔以 5.5 rad/s 的角速度平滑转向目标角，角度差先归一化到 (−π, π] 区间再按每帧最大转角逼近，避免“绕远路”；第三是开火，当有开火请求且冷却结束时在炮口位置生成一颗新子弹，并把冷却重置为 0.38 秒。炮口位置为坦克中心沿炮塔方向向外 28 像素处：")
    code_block([
        "CVector2D CTankEntry::MuzzlePos() const {",
        "    return m_pos + CVector2D(std::cos(m_turretAngle), std::sin(m_turretAngle)) * 28.0f;",
        "}",
        "// 每帧：炮塔平滑转向（角度归一化 + 限幅步进）",
        "float delta = NormalizeAngle(m_targetTurretAngle - m_turretAngle);",
        "float maxStep = m_turretSpeed * dt;",
        "if (std::fabs(delta) <= maxStep) m_turretAngle = m_targetTurretAngle;",
        "else m_turretAngle = NormalizeAngle(m_turretAngle + (delta > 0 ? maxStep : -maxStep));",
        "// 开火冷却与连续发射",
        "if (m_wantFire && m_fireCooldown <= 0.0f) { m_pendingBullets.push_back(MuzzlePos()); m_fireCooldown = m_fireInterval; }",
    ])
    body("在坦克更新之后统一做碰撞修正（ResolveTankMotions）：先对所有存活坦克调用 CGameMap::IsHitTheWall 判断新位置是否与任一墙体相交（圆与旋转矩形），若相交则退回本帧的旧位置；再对每一对坦克做圆与圆相交检测（半径之和为 34 像素），若重叠，则优先把“移动中的一方”沿两车连线方向退回到刚好不重叠的位置并再次校验是否撞墙，双方都移动时各退一半重叠量。此外，在 CollectBullets 中统计发射者当前在场子弹数，若已达到弹药上限 3 颗，则忽略本次发射请求，从而实现“可连续发射但最多同时 3 颗在场”的规则。若炮口恰好顶在墙内，则把子弹起点改为车体前方，避免子弹生成在墙体内部。")

    heading2("3.7 子弹系统与碰撞检测、反弹算法")
    body("子弹系统的处理顺序是：先做“子弹两两相撞”检测，再逐颗推进并依次与墙体、坦克求交。整个处理流程如图7 所示，绘制该流程图的作用是把“墙体类型分支（砖墙吸收 / 钢墙反射）”“坦克命中”“继续飞行 / 销毁”等多种结果理清，保证每种情况都被正确处理。")
    figure("fig05_bullet_flow.png", "图7 子弹碰撞与反弹处理流程图", width_cm=14.2,
           how_text="图7 中，每颗存活的子弹先按“速度 × dt”计算本帧位移向量 m_step，并由 Advance 记录拖尾、推进位置；若越界、寿命（12 秒）耗尽或反弹次数超过 12 次，则标记为死亡（在帧末统一从容器中移除）。接着调用 CWall::CheckHitEx 检测本帧位移线段是否与墙体四条边相交：若命中砖墙，则砖墙耐久减 1（满耐久 2 时切换为裂纹贴图，降为 0 时摧毁并产生碎屑粒子），子弹被吸收；若命中钢墙，则按反射公式更新速度、反弹次数加 1，并沿法线方向推离墙面 0.6 像素后继续参与后续检测。若子弹未撞墙，则进一步检测是否与坦克圆相交：命中则调用 TakeHit 使坦克进入爆炸动画并累计击杀数，子弹销毁；否则子弹继续飞行。图左侧虚线框说明：在逐颗处理之前，所有子弹两两之间先做一次圆与圆检测，相交的两颗子弹同时销毁。")
    body("碰撞检测与反射的几何原理如图8 所示。该图的作用是把三类最核心的几何判定——圆与旋转矩形、圆与圆、镜面反射——用图形和公式表示出来，便于理解代码中的公式与变量含义。")
    figure("fig08_collision.png", "图8 碰撞检测与反射原理示意图", width_cm=15.2,
           how_text="图8（a）为圆与旋转矩形的相交判定：把圆心 C 与矩形中心的相对向量旋转 −θ（θ 为矩形旋转角），在矩形局部坐标系中把圆心钳位到矩形范围得到最近点 Q；若 |C−Q| ≤ R + r（R 为矩形半径参数，r 为圆半径）则相交，且 (C−Q) 归一化后即为推出方向，穿透深度为 R + r − |C−Q|。若圆心落在矩形内部，则沿穿透最浅的轴推出。图8（b）为圆与圆相交：两圆心距离 d ≤ R1 + R2 即相交，用于子弹与坦克、坦克与坦克、子弹与子弹。图8（c）为镜面反射：设墙面单位法线为 n，入射速度为 v，则反射速度为 v' = v − 2(v·n)n，反射前后速度大小不变。")
    body("子弹撞墙的判定函数 IsHit 把“本帧位移向量”当作一条线段，与墙体的每一条边做参数求交，取时间参数 t∈[0,1] 最小的一次碰撞作为最早碰撞，再根据该边的方向求法线并计算反射后的位移向量。核心实现如下：")
    code_block([
        "inline bool IsHit(const CMovePoint& Ray, const CLine& line, CVector2D& newSpeed,",
        "                  CVector2D& crossPoint, float* pHitDelay = nullptr) {",
        "    CVector2D seg = line.b - line.a;",
        "    float denom = Ray.vel.Cross(seg);",
        "    if (std::fabs(denom) < 1e-6f) return false;                 // 平行或共线：不相交",
        "    float t = (line.a - Ray.pos).Cross(seg) / denom;           // 沿本帧位移的碰撞时刻比例",
        "    float u = (line.a - Ray.pos).Cross(Ray.vel) / denom;       // 沿墙边的位置比例",
        "    if (t < 0.0f || t > 1.0f || u < 0.0f || u > 1.0f) return false;",
        "    crossPoint = Ray.pos + Ray.vel * t;",
        "    CVector2D n = seg.Normalized().Perp();                     // 墙体边线法线",
        "    newSpeed = Ray.vel - n * (2.0f * Ray.vel.Dot(n));          // 反射公式 v' = v - 2(v·n)n",
        "    if (pHitDelay) *pHitDelay = t;",
        "    return true;",
        "}",
    ])
    body("CWall::CheckHitEx 对墙体的四条边分别调用 IsHit，并保留 t 最小（即最早碰撞）的碰撞点、反射速度与延迟比例。CGameMap::GetHitWallInfo 再在全部存活墙体中选出最早的一块墙，从而把“子弹先撞到哪块墙的哪条边”唯一确定下来。除墙体自身外，本设计还实现了圆与旋转矩形的通用判定 CWall::CircleHitEx，它既用于坦克移动时与墙体的碰撞判断（IsWillHit），也用于单独测试旋转任意角度的矩形与圆相交的正确性。")
    body("子弹的各类规则汇总如下：① 子弹未反弹前不会击中发射者本人，但反弹过一次及以上后即可击中自己（图7 与 3.8 节均涉及）；② 砖墙初始耐久为 2，第一次命中变为裂纹状态（贴图换成带裂纹的砖墙），第二次命中被摧毁，墙体标记为不存活；③ 子弹与子弹相撞时双方同时消失并产生火花；④ 子弹命中坦克时，除坦克进入 0.75 秒的 8 帧爆炸动画外，还会产生 36 个橙色碎屑粒子和 16 个白黄色亮粒子，并触发 0.35 秒的屏幕震动（玩家一被击中时还有红色闪光）；⑤ 子弹速度 520 像素/秒，半径 5 像素，寿命 12 秒，最多反弹 12 次。")

    heading2("3.8 A* 最短路径算法与自动寻路")
    body("A* 算法是电脑坦克“自动寻路”和“寻找最短路径”功能的核心。其搜索流程如图9 所示，使用该图是为了说明开放列表、关闭列表、g 值与启发函数之间的迭代关系以及路径回溯过程。")
    figure("fig06_astar_flow.png", "图9 A* 最短路径算法流程图", width_cm=13.2,
           how_text="图9 中，算法输入为起点、终点与阻挡网格 block；初始化时 g[start]=0、f[start]=h(start)，把起点压入最小堆 open；循环中每次弹出 f 值最小的节点 cur，若其已在关闭列表则跳过，否则加入关闭列表并判断是否到达终点；若未到达，则遍历其上、下、左、右四个邻格 n，跳过越界与阻挡格，计算新的累计代价 g' = g[cur] + 1，若 g' 小于 g[n]，则更新 g[n]、parent[n] 与 f[n] = g' + h(n) 并把 n 压入 open；当 open 为空仍未到达终点时说明无路径。到达终点后沿 parent 数组从终点回溯到起点并反转，即得到最短路径。对于本设计的四邻域网格，启发函数取曼哈顿距离 h(n) = |c − goal.c| + |r − goal.r|，它满足可采纳性与一致性，因此 A* 找到的路径一定是最短路径。")
    body("算法中的“阻挡网格”由 CBot::ReplanPath 构造：所有存活墙体所在格标记为阻挡，其他存活坦克所在格也标记为阻挡（起点格强制清空，目标坦克所在格不视为阻挡，若目标格被其他坦克占据则改选其相邻空格作为目标）。搜索得到路径后，坦克按照“网格中心线”的策略跟随：若下一路径格与当前格在同一行，则先沿纵向对齐到当前格中心线（容差 2.6 像素，大于坦克单帧最大位移 155/60≈2.58 像素，避免在中心线两侧来回越过产生振荡），再沿水平方向驶向下一格中心；若下一路径格在同一列，则先对齐横向中心线再纵向行驶。这样坦克的行驶轨迹始终位于走廊中央，半径 17 像素的圆形车体不会擦碰两侧墙体。")
    body("为了避免不必要的搜索和路径“摇摆”，重新规划路径的时机经过专门设计：仅当当前路径为空、当前路径已经走完、或者目标坦克所在的网格发生变化时才立即重新规划，另外每 3 秒做一次兜底重规划；当电脑坦克与目标之间有视线时，则直接进入战斗机动，不再使用 A* 路径也无需规划。若坦克在 0.5 秒内位移小于 1 像素（被其他坦克或墙体卡住），则清空路径、立即重规划，并尝试沿垂直方向绕行一步。此外，按 F1 键可以切换是否在战场中绘制当前的 A* 路径（黄色虚线，见图6）。")

    heading2("3.9 电脑坦克 AI 决策")
    body("电脑坦克的 AI 决策流程如图10 所示。使用该图的作用是说明“无视线时依靠 A* 寻路接近、有视线时转入战斗机动并自动瞄准射击”这一两段式策略，以及每一步的判断条件和输出。")
    figure("fig07_ai_flow.png", "图10 电脑坦克 AI 决策流程图", width_cm=14.0,
           how_text="图10 中，AI 每帧执行一次：首先在存活敌方坦克中选择距离最近者作为目标并计算方向角与距离；然后调用 HasLineOfSight 做视线检测（把电脑与目标的连线线段与所有存活墙体的四条边做线段相交测试，任意一条边与之相交即认为无视线）。若无视线，则进入 A* 自动寻路分支：在阻挡网格上搜索到目标的最短路径并按格中心线跟随路径点；若有视线，则进入战斗机动分支：把炮塔转向目标，距离过近（小于 150 像素）时后撤、过远（大于 360 像素）时靠近、距离适中时横向机动（每 1.1~2.0 秒随机换向，若前方被墙挡住则立即反向）；无论处于哪个分支，最后都做防卡死检测并输出移动方向与开火请求。")
    body("瞄准与开火方面：AI 每帧把炮塔目标角设为指向玩家的方向角；当有视线、炮塔当前朝向与目标方向之差小于 0.14 rad 且距离小于 760 像素时，持续发出开火请求，由坦克自身的开火冷却（0.38 秒）和弹药上限（最多 3 颗）控制连发节奏，因此电脑坦克在发现玩家后会“先对准、再连发”。当玩家移动离开视线范围时，AI 立即重新规划路径绕路接近。这一策略使得人机对战既有压力又留有余地：玩家可以利用墙体遮挡、借助子弹反弹攻击，或者通过快速移动躲开电脑的直线射击。")

    heading2("3.10 GDI+ 界面绘制与动态效果")
    body("界面绘制全部基于 GDI+。程序在启动时调用 GdiplusStartup 并进行全局初始化，字体统一使用“Microsoft YaHei”（微软雅黑），开启抗锯齿（SmoothingModeAntiAlias）与文字抗锯齿（TextRenderingHintAntiAlias）。常用绘制辅助封装在 UI.h/UI.cpp 中，包括：字幕阴影与对齐绘制 DrawTextAligned（DrawString + StringFormat 实现水平/垂直对齐与省略号截断）、圆角矩形路径 AddRoundRect（GraphicsPath 的四段圆弧）、渐变面板 DrawPanel 与发光效果 DrawPanelGlow（LinearGradientBrush 填充 + Pen 描边）、按钮 DrawButton（默认/悬停/按下三态，悬停时外发光）、键帽 DrawKeyCap（按键按下时高亮变色）以及 HUD 背景 DrawHudBackground 等。")
    body("动态效果方面：主菜单使用 960×784 的深蓝色雷达风格背景图，叠加若干缓慢上浮的发光粒子，标题“坦克大战”用青色阴影 + 白色文字叠加出立体效果，两个模式按钮分别使用蓝色与红色主题，鼠标悬停或键盘选中时出现外发光并高亮边框；准备界面中显示 WASD 与方向键的键帽示意图以及鼠标示意图，玩家实际按下某个键时对应键帽会实时高亮，增强交互反馈；战斗中顶部 HUD 显示对战模式、用时、帧率、双方坦克头像、射击次数与击杀数、F1 路径状态与 Esc 提示；战场中还有鼠标准星、倒计时大数字“3、2、1”与“开战！”提示、爆炸序列帧动画（8 帧 80×80 序列图，按 0.75 秒进度取帧）、火花粒子（受阻力衰减并按剩余寿命淡出）、屏幕震动以及玩家一被击中时的红色闪光。所有文字、图形与贴图都画在同一块后台位图上，保证了层次与顺序的一致。")

    heading2("3.11 自动化测试与数据采集工具")
    body("为了让测试与报告中的截图、数据都来自程序的真实运行，而不是手工拼凑，本工程不仅实现了游戏主程序，还基于同一份核心代码（不创建窗口，直接调用 CGame 的初始化、输入与帧更新接口）编写了三个控制台工具：")
    body("（1）TankBattleSelfTest：截图与流程自测工具。它从主菜单开始，依次模拟鼠标悬停、按键进入准备界面、开始对战、玩家移动与开火等操作，在关键节点调用 CGame::SaveSnapshot 把后台位图保存为 PNG（通过 GDI+ 的 PNG 编码器），用于生成报告中的界面截图（图6、图11~图17），同时输出各阶段名称与对战是否正常结束，用于回归验证。")
    body("（2）TankBattleStress：帧循环压力测试工具。连续以 16 ms 步长推进数千帧，遇到结算界面自动按 R 重开，统计平均逻辑耗时与帧率，并设置看门狗线程：若超过 4 秒没有推进则输出卡死提示并退出，用于排查死循环或性能退化。实测连续推进 4000 帧（包含两局完整的人机对战）无崩溃、无卡死。")
    body("（3）TankBattleAnalytics：实验数据采集工具。它生成 10 张不同种子的随机地图，对每张地图同时运行 A* 与独立的 BFS 最短路径并记录路径长度、扩展/访问节点数、耗时（QueryPerformanceCounter 高精度计时，各重复 300 次取平均）；对几何与碰撞算法执行 6 项单元测试；并运行 600 帧人机大战采样帧总耗时与逻辑耗时。这些数据直接用于第四章“结果分析”的各表格。")

    # ======================= 四、结果分析 =======================
    heading1("四、结果分析")
    heading2("4.1 功能测试结果")
    body("按照表1 的需求与表4 的按键约定，在主程序（TankBattle.exe）及自测工具上逐项进行了功能测试，测试用例与结果如表5 所示。所有 17 项用例均达到预期。")
    table("表5 功能测试用例与测试结果",
          ["编号", "测试项", "操作 / 输入", "预期结果", "实际结果"],
          [
              ["T01", "主菜单动态显示与悬停", "运行程序，鼠标在“人机大战”和“双人对战”按钮间移动", "背景粒子运动，悬停按钮高亮发光", "通过（图11）"],
              ["T02", "菜单进入模式", "鼠标左键点击“人机大战”或在按钮上按 M / Enter", "进入人机大战准备界面", "通过（图12）"],
              ["T03", "准备界面键位提示", "在准备界面按下 W、A、S、D、方向键、Enter", "对应键帽实时高亮", "通过"],
              ["T04", "人机大战开始", "按 M / Enter 或点击“开始战斗”", "显示 3、2、1 倒计时，结束后出现“开战！”", "通过"],
              ["T05", "电脑自动寻路", "玩家一保持静止，观察电脑坦克", "电脑坦克沿 A* 路径绕过墙体接近玩家", "通过（图13，约 9 秒内命中玩家）"],
              ["T06", "电脑视线射击", "电脑进入与玩家的直线视线范围", "炮塔自动转向玩家并对准后连发", "通过"],
              ["T07", "玩家移动、瞄准与连发", "WASD 移动，鼠标瞄准，按住空格 / 左键", "坦克移动，炮口与准星跟随鼠标，最多 3 颗子弹在场", "通过（图14）"],
              ["T08", "子弹撞钢墙反弹", "瞄准钢墙射击（配合单元测试）", "子弹沿镜面反射方向继续飞行，速度大小不变，不穿墙", "通过"],
              ["T09", "反弹子弹自伤", "向近处钢墙斜射，使反弹子弹飞回自身", "未反弹子弹不伤自己；反弹后的子弹可击毁发射者", "通过"],
              ["T10", "砖墙耐久与摧毁", "对同一块砖墙连续命中 2 次", "第一次变为裂纹贴图，第二次砖墙消失", "通过（图14 左下角可见裂纹）"],
              ["T11", "子弹相撞抵消", "双人对战中双方对射使子弹相遇", "两颗子弹同时消失并产生火花", "通过"],
              ["T12", "双人对战", "选择“双人对战”，玩家一 WASD + 鼠标，玩家二方向键 + Enter", "双方独立操控，先击中对方者获胜", "通过（图16、图17）"],
              ["T13", "结算界面", "一方坦克被击毁后等待爆炸结束", "显示胜负标题、双方射击/击杀/承受命中及电脑寻路统计", "通过（图15）"],
              ["T14", "再来一局 / 返回菜单", "结算界面按 R / Enter 或 Esc；按钮点击", "重新初始化新地图开局，或返回主菜单", "通过"],
              ["T15", "失焦释放按键", "按住 W 时切换到其他窗口再切回", "切回后坦克不再继续移动", "通过"],
              ["T16", "独立运行", "仅把 TankBattle.exe 复制到空目录运行", "贴图从内嵌资源加载，界面与功能正常", "通过"],
              ["T17", "压力测试", "连续推进 4000 帧（含两局完整对战）", "无崩溃、无越界访问、帧循环稳定", "通过"],
          ],
          col_widths=[1.1, 2.7, 4.0, 5.0, 2.8], first_col_left=False, font_size=8.8)
    body("下面给出主要界面的实际运行截图（均由程序自身在运行过程中把后台位图保存为 PNG 得到）。图11 为主菜单界面：上方是标题与副标题，两侧配有蓝、红两辆坦克装饰；中间两个大按钮分别对应“人机大战”和“双人对战”，当前鼠标悬停的按钮出现亮蓝色发光边框，左侧有对手坦克图标，下方有模式说明文字，底部显示键盘操作提示。")
    figure("shot_menu.png", "图11 主菜单界面", width_cm=11.8)
    body("图12 为人机大战准备界面：展示玩家一的操作方式（WASD 键帽布局、鼠标左键开火示意、鼠标瞄准说明）、电脑对手的行为描述以及 5 条游戏规则，底部为绿色“开始战斗”按钮。点击按钮或按 M / Enter 即进入战斗。")
    figure("shot_bot_menu.png", "图12 人机大战准备界面", width_cm=11.8)
    body("图13 为人机大战对战界面：左上角 HUD 显示模式、用时、帧率（62 FPS），以及蓝方“玩家一”与红方“电脑”的射击与击杀统计；战场中电脑坦克已经离开出生点，沿黄色虚线所示的 A* 最短路径向玩家一推进。")
    figure("shot_bot_path.png", "图13 人机大战：电脑坦克沿 A* 路径自动寻路", width_cm=11.8)
    body("图14 为对战进行中的画面：玩家一用鼠标瞄准画面上方并连续射出两颗可见子弹（带拖尾的发光弹丸），左下角一块砖墙已被打裂（颜色变暗并出现裂纹），电脑坦克已移动到画面中部偏上位置继续寻路。")
    figure("shot_bot_battle.png", "图14 人机大战：连发子弹、子弹拖尾与砖墙裂纹", width_cm=11.8)
    body("图15 为结算界面：半透明遮罩叠加在冻结的战场画面之上，面板顶部以红色大字显示“失败！”，下方给出胜者（电脑）坦克图标、双方射击次数/击毁敌方/承受命中/对局用时的对比表格、全局统计（总发射、总命中、反弹、爆炸次数）以及电脑寻路统计（重新规划次数、最近路径格数、扩展节点数），底部是“再来一局 (R)”与“返回主菜单”两个按钮。")
    figure("shot_bot_end.png", "图15 人机大战结算界面（含统计数据）", width_cm=11.8)
    body("图16 与图17 为双人对战模式的准备界面与对战画面：准备界面同时给出玩家一（WASD + 鼠标 + 空格/左键）和玩家二（方向键 + 炮塔随移动方向 + Enter 开火）两套键位示意，当前按下的方向键与 Enter 键在键帽上实时高亮；对战中两名玩家各自独立移动和射击，HUD 中间显示“双人对战”，两侧分别为蓝方玩家一与黄方玩家二。")
    figure("shot_pvp_menu.png", "图16 双人对战准备界面", width_cm=11.8)
    figure("shot_pvp_battle.png", "图17 双人对战界面", width_cm=11.8)

    heading2("4.2 核心算法单元测试")
    body("为验证几何与碰撞算法的正确性，TankBattleAnalytics 对反射、相交、圆与旋转矩形碰撞以及砖墙耐久等核心算法执行了 6 项单元测试，结果如表6 所示。测试全部通过，说明公式实现与理论预期一致。")
    table("表6 几何 / 碰撞 / 反射算法单元测试结果",
          ["序号", "测试项", "输入与判定条件", "预期 / 实际", "结论"],
          [
              ["1", "子弹撞垂直墙面反射", "入射速度 (30, 12) cm/frame 撞向垂直墙 x=200", "反射 (-30, 12)，碰撞点 x=200", "通过"],
              ["2", "子弹撞水平墙面反射", "入射速度 (20, -40) 自下而上撞向水平墙 y=300", "反射 (20, 40)", "通过"],
              ["3", "子弹撞 45° 斜墙反射", "入射 (40, 0) 撞向方向为 (1, -1) 的斜墙", "反射 (0, -40)", "通过"],
              ["4", "圆与旋转矩形碰撞", "旋转 30° 的 44×34 矩形，圆心分别位于中心、边缘 (24, 3) 与远处 (40, 40)", "命中 / 命中 / 不命中", "通过"],
              ["5", "线段相交检测（视线基础）", "线段 (0,0)-(100,100) 与 (0,100)-(100,0)", "相交，交点 (50, 50)，t = 0.5", "通过"],
              ["6", "砖墙耐久（裂纹 → 摧毁）", "砖墙初始 HP=2，连续受击两次", "HP=1 时裂纹仍存活；HP=0 时被摧毁", "通过"],
          ],
          col_widths=[1.0, 3.0, 5.2, 4.2, 1.6], first_col_left=False, font_size=9.0,
          why_text="表6 列出了 6 项单元测试的输入、预期与实际结果：",
          how_text="从表6 可以看到，三种墙面方向的反射测试结果均与公式 v' = v − 2(v·n)n 一致；圆与旋转矩形在自身中心、靠近边缘与远处三种位置下的判定均正确；线段相交与砖墙两次命中的状态转换也符合设计。")
    body("此外，自测工具还检查了子弹自伤规则：未反弹的子弹不会命中发射者（自测中玩家贴近炮口射击自身位置无伤），而子弹经钢墙反弹一次后飞回即可将发射者击毁，符合课题“反弹的子弹还能打爆自己的坦克”的要求。")

    heading2("4.3 A* 与 BFS 最短路径对比分析")
    body("为了定量评估 A* 算法的正确性与效率，采集工具对 10 张不同种子的随机地图分别用 A* 算法和作为对照的广度优先搜索（BFS）计算从玩家一出生格 (3, 15) 到电脑出生格 (20, 2)（若被占则取其邻近空格）的最短路径，统计路径格数、扩展/访问节点数以及单次搜索平均耗时（每张地图重复 300 次取平均），结果如表7 所示。")
    a_rows = [
        ["1", "174", "258", "是", "31", "31", "104", "251", "5.2", "2.6"],
        ["2", "184", "248", "是", "37", "37", "224", "247", "5.3", "2.9"],
        ["3", "168", "264", "是", "33", "33", "176", "256", "5.7", "4.7"],
        ["4", "172", "260", "是", "31", "31", "113", "254", "4.5", "4.6"],
        ["5", "172", "260", "是", "31", "31", "112", "254", "6.0", "4.6"],
        ["6", "184", "248", "是", "31", "31", "81", "207", "3.7", "2.9"],
        ["7", "200", "232", "是", "37", "37", "167", "231", "5.0", "2.9"],
        ["8", "174", "258", "是", "35", "35", "186", "255", "6.3", "3.4"],
        ["9", "154", "278", "是", "31", "31", "120", "272", "5.7", "3.6"],
        ["10", "180", "252", "是", "37", "37", "229", "251", "7.9", "3.1"],
        ["平均", "176.2", "255.8", "10/10", "33.4", "33.4", "151.2", "247.8", "5.5", "3.5"],
    ]
    table("表7 10 张随机地图的 A* 与 BFS 最短路径对比结果",
          ["地图", "墙体数", "空格数", "全图连通", "BFS 路径格数", "A* 路径格数", "A* 扩展节点", "BFS 访问节点", "A* 耗时 /μs", "BFS 耗时 /μs"],
          a_rows,
          col_widths=[1.2, 1.4, 1.3, 1.5, 1.7, 1.7, 1.7, 1.7, 1.7, 1.7], font_size=8.6,
          why_text="表7 中“墙体数”为地图中钢墙与砖墙的总块数，“空格数”为可通行格数量；“全图连通”表示从玩家一出生格出发做广度优先遍历能否到达所有空格；“路径格数”包含起点与终点格。",
          how_text="由表7 可以得出三点结论：① 10 张随机地图全部满足“全图连通”，说明地图生成算法（含连通性校验与 40 次重试机制）可靠，玩家与电脑之间一定存在通路；② 在全部 10 张地图上，A* 得到的路径格数与 BFS 最短路径完全一致（10/10），路径长度在 31~37 格之间，验证了 A* 在曼哈顿启发式下的最优性；③ A* 平均只扩展 151.2 个节点，而 BFS 平均访问 247.8 个节点，节点访问量减少约 39.0%（其中地图 6 由 207 降为 81，减少 60.9%），说明启发函数 h(n) 有效地把搜索引导向目标方向。A* 单次耗时平均 5.5 μs，比 BFS 的 3.5 μs 略高，原因是 A* 的开放列表需要维护二叉堆（每次插入/弹出 O(log N)）并计算 f 值，但两者都处于微秒级，相对于 16.6 ms 的帧预算完全可以忽略（不足 0.04%），电脑坦克每隔数百毫秒甚至数秒才重新规划一次路径，对整体性能没有可测量的影响。")

    heading2("4.4 运行性能分析与优化")
    body("程序在性能上经历了一个“发现问题—定位问题—优化验证”的过程。初版完成后，压力测试每推进 100 帧需要约 2.3 秒，折算单帧约 23 ms（约 43 帧/秒），真实窗口中的 HUD 显示仅 28~39 FPS，无法达到 60 FPS 的目标。由于程序看起来“卡住不动”，最初曾误判为死循环；通过在帧循环中输出进度时间戳并加入看门狗线程，确认程序并未卡死，而是渲染阶段耗时过长。进一步逐段计时定位到瓶颈在 GDI+ 的图片绘制：一是全局使用了高质量双三次插值（InterpolationModeHighQualityBicubic），二是每块墙体每次绘制都现场创建 ImageAttributes 对象并设置平铺模式，而一幅战场画面中约有 150~200 块墙体；三是把后台位图通过 GDI+ 的 DrawImage 输出到窗口 DC 的开销也较大。")
    body("针对以上三点，采取了三项优化：① 贴图与地面均按 1:1 像素尺寸绘制，全局插值模式改为最近邻（NearestNeighbor），仅在需要缩放或旋转的坦克、菜单图标绘制处临时切换为双线性/高质量双线性插值；② 墙体绘制直接使用整数坐标的 DrawImage 重载，去掉每帧重复创建的 ImageAttributes；③ 呈现方式由“GDI+ DrawImage 到窗口 DC”改为“BitBlt 拷贝 DIB 后台位图”，并将主循环由 WM_TIMER 改为 PeekMessage 定帧循环。优化后的实测帧耗时如表8 所示，优化前后的对比如表9 所示。")
    table("表8 人机大战运行性能采样（种子 20261224，连续 600 帧）",
          ["采样帧数", "平均帧总耗时 /ms", "平均逻辑耗时 /ms", "折算理论上限 /FPS", "定时循环实测 /FPS"],
          [["600", "4.55", "0.013", "约 220", "60 ~ 62"]],
          col_widths=[2.2, 3.0, 3.0, 3.2, 3.2], font_size=9.5,
          why_text="表8 为优化后采集工具对 600 帧人机大战的计时结果（帧总耗时包含逻辑更新与整幅画面的 GDI+ 渲染，不含主循环的等待时间）：",
          how_text="由表8 可知，平均每帧总耗时 4.55 ms，其中逻辑更新（输入处理、AI 决策与 A* 搜索、坦克与子弹更新、碰撞检测等）仅占 0.013 ms（约 0.3%），其余 99.7% 为 GDI+ 渲染与呈现；按帧总耗时折算程序的理论渲染能力可达约 220 FPS，在 16 ms 的定帧主循环下稳定运行于 60~62 FPS，HUD 中显示的实时帧率也与之一致（见图6、图13 等截图左上角）。")
    table("表9 渲染管线优化前后性能对比",
          ["阶段", "主要做法", "单帧耗时", "窗口实测 FPS"],
          [
              ["优化前", "HighQualityBicubic 插值 + 每块墙创建 ImageAttributes + GDI+ DrawImage 输出到窗口 DC + WM_TIMER 驱动", "约 23 ms", "约 28 ~ 39"],
              ["优化后", "1:1 像素最近邻绘制 + 去掉 ImageAttributes + DIB 后台位图 BitBlt 呈现 + PeekMessage 定帧主循环", "4.55 ms", "60 ~ 62"],
          ],
          col_widths=[1.8, 8.2, 2.2, 2.4], font_size=9.2, first_col_left=True,
          why_text="表9 汇总了渲染与主循环优化前后的关键指标：",
          how_text="从表9 可以看出，优化后单帧耗时由约 23 ms 降至 4.55 ms，下降约 80%，窗口实测帧率由 28~39 FPS 提升到 60~62 FPS，达到了 60 FPS 的设计目标。此外，在 4000 帧压力测试（包含两局完整对战、多次爆炸与粒子效果）中程序运行稳定，没有出现内存增长或帧率下降。")

    heading2("4.5 结果分析小结")
    body("综合功能测试、单元测试与性能测试结果可以得出：本程序完整实现了课题要求的动态菜单、人机对战、双人对战、随机迷宫、自动寻路、最短路径、子弹连发、子弹反弹与自伤、砖墙破坏、子弹相撞等功能；碰撞检测采用圆与旋转矩形、圆与圆以及线段扫掠求交相结合的方案，6 项单元测试全部通过；A* 算法在 10 张随机地图上均得到与 BFS 一致的最短路径，扩展节点减少约 39%；程序在约 4.55 ms/帧的开销下稳定运行于 60~62 FPS，并且单个 exe 即可脱离资源目录独立运行，满足交付与现场答辩的要求。")

    # ======================= 五、课程设计总结 =======================
    heading1("五、课程设计总结")
    body("本次课程设计以“单机版坦克大战游戏设计与实现”为题，使用 C++ 与 Win32/GDI+ 从零完成了一个功能完整、可独立运行的二维游戏。回顾整个过程，收获主要体现在以下几个方面：")
    body("（1）对 C++ 语言特性的综合运用更加熟练。结构体（CVector2D、CLine、CMovePoint、CSpark、CGridPos）让数据的组织更清晰，运算符重载让向量运算接近数学公式；继承与虚函数（CGameEntry → CGameEntryMoveable → CTankEntry / CBullet）实现了多态更新与绘制；类模板 CMinHeap<T> 把“二叉最小堆”从具体业务中抽象出来，可以复用于任何需要优先队列的算法；枚举加成员函数指针数组（m_initFunc）则是一种简洁而高效的状态分派方式。")
    body("（2）掌握了 Win32 窗口程序与 GDI+ 绘图的基本方法。理解了窗口注册、消息循环、键盘与鼠标消息、客户区坐标、设备上下文等概念；学会了 GDI+ 的 Graphics、GraphicsPath、LinearGradientBrush、Font/DrawString、旋转与平移变换以及后端位图渲染；理解了双缓冲（DIB 位图 + 一次 BitBlt）消除闪烁的原理，也通过实测体会到绘制调用方式对帧率的巨大影响。")
    body("（3）把几何与算法知识真正用到了程序里。圆与旋转矩形的相交（局部坐标变换 + 钳位最近点）、圆与圆的相交、移动点与线段的参数求交、镜面反射公式、四邻域 A* 最短路径与启发函数，这些在课本上是公式，在项目中变成了可以运行、可以测试、可以看到效果的代码。尤其是通过编写独立的 BFS 对照程序来验证 A* 的最优性，让我体会到“用实验验证算法”的重要性。")
    body("（4）提升了调试与解决复杂问题的能力。开发中遇到的典型问题及解决过程如下：")
    body("① 贴图加载失败：程序刚运行时所有图片都显示为占位图形。排查后发现资源目录是相对于当前工作目录而不是 exe 所在目录解析的，且 MSVC 下 std::ifstream 构造需要传入宽字符指针重载。改为以可执行文件所在目录推导 res 路径，并增加“res 目录优先、内嵌 RCDATA 资源回退”的机制后，exe 即使单独拷贝到空目录也能正常运行。")
    body("② 退出时崩溃：自测工具每次保存完截图后退出时发生段错误。分析发现局部变量 CGame 的析构晚于 GdiplusShutdown，导致在 GDI+ 已关闭后再析构 Gdiplus::Bitmap。调整为“先析构游戏对象（及资源单例故意常驻），再关闭 GDI+”，并把主窗口入口改为在 wWinMain 中 new/delete 游戏对象，问题彻底解决。")
    body("③ “假死”其实是渲染太慢：压力测试长时间没有输出，最初以为是某个循环没有退出；加入看门狗和帧计时后发现每帧耗时高达 23 ms。通过逐项排查（插值模式、ImageAttributes、输出到窗口 DC 的方式、WM_TIMER 驱动），最终将帧耗时降到 4.55 ms、窗口帧率提升到 62 FPS，这段经历让我认识到“性能问题要靠测量而不是猜测”。")
    body("④ A* 路径绕远路：电脑坦克一开始总是绕远路且来回徘徊。仔细检查发现二叉最小堆的比较方向写反，实际变成了最大堆，导致 A* 弹出的是 f 值最大的节点。修正比较方向后，A* 在全部 10 张地图上都得到了与 BFS 相同的最短路径；随后又解决了“目标静止时反复重规划导致路径摇摆”和“对齐阈值小于单帧位移导致在中心线两侧振荡”这两个 AI 行驶问题，使电脑坦克能够平稳地沿走廊中心线接近玩家。")
    body("⑤ 菜单文字排版的细节问题：准备界面刚完成时标题文字被截断、规则文本与开始按钮重叠。通过逐项测量文字宽度、调整面板尺寸与字号、拆分过长文本，最终使各界面布局整齐、无重叠与截断。")
    body("（5）不足与改进方向。目前游戏为单机版，电脑坦克只有一种难度，且没有音效；地图为对称迷宫式随机生成，地形种类还比较单一；碰撞方面坦克与子弹均用圆形近似，尚未实现坦克车体被墙体“卡角”时的滑动推出。后续可以加入：多档 AI 难度（调整瞄准误差、反应时间与移动速度）、道具系统（加速、护盾、穿甲弹）、可破坏地形与水域、音效与背景音乐（使用 PlaySound 或 XAudio2）、地图编辑器，以及基于 Winsock 的双人联机对战等。")
    body("总之，这次课程设计让我完整经历了“需求分析—方案设计—编码实现—测试验证—性能优化—文档总结”的软件开发全过程，不仅巩固了 C++ 语法与算法基础，更培养了模块化设计、工程组织和用实验数据说话的习惯，这些收获对今后的学习和工作都大有裨益。")

    # ======================= 参考文献 =======================
    p = doc.add_paragraph()
    fmt_para(p, WD_ALIGN_PARAGRAPH.CENTER, 24.0, None, before=12, after=0)
    r = p.add_run("参考文献")
    set_run(r, SONG, TITLE_PT, bold=True)
    p = doc.add_paragraph()
    fmt_para(p, WD_ALIGN_PARAGRAPH.CENTER, 14.0, None, before=0, after=2)
    refs = [
        "[1] Bjarne Stroustrup. C++程序设计原理与实践（第2版）[M]. 王刚, 等译. 北京: 机械工业出版社, 2019: 411-486.",
        "[2] Stanley B. Lippman, Josée Lajoie, Barbara E. Moo. C++ Primer（第5版）[M]. 王刚, 杨巨峰, 译. 北京: 电子工业出版社, 2013: 609-668.",
        "[3] Charles Petzold. Windows程序设计（第5版）[M]. 方敏, 张胜, 梁路平, 等译. 北京: 清华大学出版社, 2010: 43-96.",
        "[4] Microsoft. GDI+ Programming Guide[EB/OL]. https://learn.microsoft.com/windows/win32/gdiplus/-gdiplus-gdi-start, 2024-11-20.",
        "[5] Microsoft. Window Classes and the Message Loop[EB/OL]. https://learn.microsoft.com/windows/win32/winmsg/window-classes, 2024-11-20.",
        "[6] Hart P E, Nilsson N J, Raphael B. A Formal Basis for the Heuristic Determination of Minimum Cost Paths[J]. IEEE Transactions on Systems Science and Cybernetics, 1968, 4(2): 100-107.",
        "[7] Red Blob Games. Introduction to the A* Algorithm[EB/OL]. https://www.redblobgames.com/pathfinding/a-star/introduction.html, 2024-11-20.",
        "[8] Christer Ericson. Real-Time Collision Detection[M]. San Francisco: Morgan Kaufmann, 2005: 129-152.",
        "[9] David M. Bourg, Glenn Seemann. AI for Game Developers[M]. Sebastopol: O'Reilly Media, 2004: 83-112.",
        "[10] Sean Barrett. stb_image: single-header image loader library[EB/OL]. https://github.com/nothings/stb, 2024-11-20.",
    ]
    for ref in refs:
        p = doc.add_paragraph()
        fmt_para(p, WD_ALIGN_PARAGRAPH.LEFT, 20.0, None, before=0, after=0)
        r = p.add_run(ref)
        set_run(r, SONG, SMALL_PT, bold=False)


def main():
    global doc
    doc = prepare_template()
    build_content()
    doc.save(OUT_DOCX)
    print("saved", OUT_DOCX)

    # 用 Word COM 导出 PDF
    ps = (
        '$w = New-Object -ComObject Word.Application; $w.Visible=$false; '
        f'$d = $w.Documents.Open("{OUT_DOCX}", $false, $true); '
        f'$d.ExportAsFixedFormat("{OUT_PDF}", 17); '
        '$d.Close($false); $w.Quit()'
    )
    r = subprocess.run(["powershell", "-NoProfile", "-Command", ps], capture_output=True, text=True)
    print("word export rc =", r.returncode, r.stderr.strip()[:200])
    print("pdf exists:", os.path.exists(OUT_PDF), os.path.getsize(OUT_PDF) if os.path.exists(OUT_PDF) else 0)


if __name__ == "__main__":
    main()
