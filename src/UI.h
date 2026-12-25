// UI.h - 界面绘制辅助：GDI+ 文本、圆角按钮、菜单项、顶部信息栏
#pragma once
#include "stdafx.h"

namespace tb {

// 创建常用字体（调用方负责 delete）
Gdiplus::Font* MakeFont(float px, bool bold = false, const wchar_t* family = L"Microsoft YaHei");

// 测量文本宽高（像素）
Gdiplus::SizeF MeasureText(Gdiplus::Graphics& gh, const std::wstring& text, Gdiplus::Font* font);

// 在矩形内绘制文本；hAlign: 0=左,1=中,2=右；vAlign: 0=上,1=中,2=下
void DrawTextAligned(Gdiplus::Graphics& gh, const std::wstring& text, Gdiplus::Font* font, const Gdiplus::RectF& rc,
                     Gdiplus::Color color, int hAlign = 1, int vAlign = 1, bool shadow = true,
                     Gdiplus::Color shadowColor = Gdiplus::Color(160, 0, 0, 0), float shadowOffset = 2.0f);

// 圆角矩形路径
void AddRoundRect(Gdiplus::GraphicsPath& path, const Gdiplus::RectF& rc, float radius);

// 绘制圆角面板（渐变填充 + 边框 + 可选发光）
void DrawPanel(Gdiplus::Graphics& gh, const Gdiplus::RectF& rc, float radius, Gdiplus::Color top, Gdiplus::Color bottom,
               Gdiplus::Color border, float borderWidth = 2.0f);
void DrawPanelGlow(Gdiplus::Graphics& gh, const Gdiplus::RectF& rc, float radius, Gdiplus::Color glow);

// 绘制菜单按钮（悬停/按下/默认三态），返回是否被按下（在按钮内且 mouseDown）
bool DrawButton(Gdiplus::Graphics& gh, const Gdiplus::RectF& rc, const std::wstring& text, float fontSizePx, bool hovered,
                bool pressed, Gdiplus::Color cTop, Gdiplus::Color cBottom, Gdiplus::Color cBorder,
                Gdiplus::Color glow = Gdiplus::Color(255, 56, 189, 248), bool selected = false);

// 绘制按键提示小方块（例如 "W" "A" "S" "D"）
void DrawKeyCap(Gdiplus::Graphics& gh, float x, float y, float w, float h, const std::wstring& key, bool down);

// 绘制顶部 HUD 背景
void DrawHudBackground(Gdiplus::Graphics& gh);

// 从字符串构造 GDI+ 位图（用于把爆炸帧、坦克图缩放到 UI 中展示）
void DrawBitmapFit(Gdiplus::Graphics& gh, Gdiplus::Bitmap* bmp, const Gdiplus::RectF& rc, float rotationDeg = 0.0f);

} // namespace tb
