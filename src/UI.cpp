// UI.cpp - 界面绘制辅助实现
#include "UI.h"

namespace tb {

Gdiplus::Font* MakeFont(float px, bool bold, const wchar_t* family) {
    return new Gdiplus::Font(family, px, bold ? Gdiplus::FontStyleBold : Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
}

Gdiplus::SizeF MeasureText(Gdiplus::Graphics& gh, const std::wstring& text, Gdiplus::Font* font) {
    Gdiplus::RectF layout(0.0f, 0.0f, 2000.0f, 200.0f);
    Gdiplus::RectF bound;
    Gdiplus::StringFormat fmt;
    fmt.SetAlignment(Gdiplus::StringAlignmentNear);
    fmt.SetLineAlignment(Gdiplus::StringAlignmentNear);
    gh.MeasureString(text.c_str(), static_cast<INT>(text.size()), font, layout, &fmt, &bound);
    return Gdiplus::SizeF(bound.Width, bound.Height);
}

void DrawTextAligned(Gdiplus::Graphics& gh, const std::wstring& text, Gdiplus::Font* font, const Gdiplus::RectF& rc,
                     Gdiplus::Color color, int hAlign, int vAlign, bool shadow, Gdiplus::Color shadowColor,
                     float shadowOffset) {
    Gdiplus::StringFormat fmt;
    fmt.SetAlignment(hAlign == 0 ? Gdiplus::StringAlignmentNear : (hAlign == 1 ? Gdiplus::StringAlignmentCenter : Gdiplus::StringAlignmentFar));
    fmt.SetLineAlignment(vAlign == 0 ? Gdiplus::StringAlignmentNear : (vAlign == 1 ? Gdiplus::StringAlignmentCenter : Gdiplus::StringAlignmentFar));
    fmt.SetTrimming(Gdiplus::StringTrimmingEllipsisCharacter);
    fmt.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap);
    if (shadow) {
        Gdiplus::RectF src = rc;
        src.Offset(shadowOffset, shadowOffset);
        Gdiplus::SolidBrush sb(shadowColor);
        gh.DrawString(text.c_str(), static_cast<INT>(text.size()), font, src, &fmt, &sb);
    }
    Gdiplus::SolidBrush br(color);
    gh.DrawString(text.c_str(), static_cast<INT>(text.size()), font, rc, &fmt, &br);
}

void AddRoundRect(Gdiplus::GraphicsPath& path, const Gdiplus::RectF& rc, float radius) {
    float d = radius * 2.0f;
    if (d > rc.Width) d = rc.Width;
    if (d > rc.Height) d = rc.Height;
    Gdiplus::RectF arc;
    // 左上
    arc = Gdiplus::RectF(rc.X, rc.Y, d, d);
    path.AddArc(arc, 180.0f, 90.0f);
    // 右上
    arc = Gdiplus::RectF(rc.X + rc.Width - d, rc.Y, d, d);
    path.AddArc(arc, 270.0f, 90.0f);
    // 右下
    arc = Gdiplus::RectF(rc.X + rc.Width - d, rc.Y + rc.Height - d, d, d);
    path.AddArc(arc, 0.0f, 90.0f);
    // 左下
    arc = Gdiplus::RectF(rc.X, rc.Y + rc.Height - d, d, d);
    path.AddArc(arc, 90.0f, 90.0f);
    path.CloseFigure();
}

void DrawPanel(Gdiplus::Graphics& gh, const Gdiplus::RectF& rc, float radius, Gdiplus::Color top, Gdiplus::Color bottom,
               Gdiplus::Color border, float borderWidth) {
    Gdiplus::GraphicsPath path;
    AddRoundRect(path, rc, radius);
    Gdiplus::LinearGradientBrush gb(Gdiplus::PointF(rc.X, rc.Y), Gdiplus::PointF(rc.X, rc.Y + rc.Height), top, bottom);
    gh.FillPath(&gb, &path);
    if (borderWidth > 0.0f && border.GetA() > 0) {
        Gdiplus::Pen pen(border, borderWidth);
        gh.DrawPath(&pen, &path);
    }
}

void DrawPanelGlow(Gdiplus::Graphics& gh, const Gdiplus::RectF& rc, float radius, Gdiplus::Color glow) {
    for (int i = 3; i >= 1; --i) {
        float grow = static_cast<float>(i) * 3.0f;
        Gdiplus::RectF r(rc.X - grow, rc.Y - grow, rc.Width + grow * 2.0f, rc.Height + grow * 2.0f);
        Gdiplus::GraphicsPath path;
        AddRoundRect(path, r, radius + grow);
        Gdiplus::Pen pen(Gdiplus::Color(static_cast<BYTE>(glow.GetA() / (i * 2)), glow.GetR(), glow.GetG(), glow.GetB()),
                         static_cast<float>(i) * 2.5f);
        gh.DrawPath(&pen, &path);
    }
}

bool DrawButton(Gdiplus::Graphics& gh, const Gdiplus::RectF& rc, const std::wstring& text, float fontSizePx, bool hovered,
                bool pressed, Gdiplus::Color cTop, Gdiplus::Color cBottom, Gdiplus::Color cBorder, Gdiplus::Color glow,
                bool selected) {
    Gdiplus::RectF r = rc;
    if (pressed) r.Offset(0.0f, 2.0f);
    if (hovered || selected) {
        DrawPanelGlow(gh, rc, 12.0f, Gdiplus::Color(140, glow.GetR(), glow.GetG(), glow.GetB()));
    }
    Gdiplus::Color t = hovered || selected ? Gdiplus::Color(255, std::min(255, static_cast<int>(cTop.GetR()) + 30),
                                                           std::min(255, static_cast<int>(cTop.GetG()) + 30),
                                                           std::min(255, static_cast<int>(cTop.GetB()) + 30))
                                           : cTop;
    Gdiplus::Color b = hovered || selected ? Gdiplus::Color(255, std::min(255, static_cast<int>(cBottom.GetR()) + 22),
                                                           std::min(255, static_cast<int>(cBottom.GetG()) + 22),
                                                           std::min(255, static_cast<int>(cBottom.GetB()) + 22))
                                           : cBottom;
    DrawPanel(gh, r, 12.0f, t, b, selected ? glow : cBorder, selected ? 2.6f : 1.8f);
    // 顶部高光线
    Gdiplus::Pen hl(Gdiplus::Color(70, 255, 255, 255), 1.2f);
    gh.DrawLine(&hl, r.X + 14.0f, r.Y + 3.0f, r.X + r.Width - 14.0f, r.Y + 3.0f);

    Gdiplus::Font* font = MakeFont(fontSizePx, true);
    DrawTextAligned(gh, text, font, r, Gdiplus::Color(255, 244, 248, 255), 1, 1, true,
                    Gdiplus::Color(170, 0, 0, 0), 1.5f);
    delete font;
    return pressed;
}

void DrawKeyCap(Gdiplus::Graphics& gh, float x, float y, float w, float h, const std::wstring& key, bool down) {
    Gdiplus::RectF rc(x, y + (down ? 2.0f : 0.0f), w, h);
    Gdiplus::Color top = down ? Gdiplus::Color(255, 56, 189, 248) : Gdiplus::Color(255, 52, 66, 92);
    Gdiplus::Color bot = down ? Gdiplus::Color(255, 14, 116, 174) : Gdiplus::Color(255, 28, 38, 58);
    DrawPanel(gh, rc, 6.0f, top, bot, down ? Gdiplus::Color(255, 186, 230, 253) : Gdiplus::Color(255, 96, 118, 152), 1.6f);
    // 键帽底部立体厚度
    if (!down) {
        Gdiplus::Pen thick(Gdiplus::Color(255, 16, 22, 36), 2.0f);
        gh.DrawLine(&thick, rc.X + 5.0f, rc.Y + rc.Height + 0.5f, rc.X + rc.Width - 5.0f, rc.Y + rc.Height + 0.5f);
    }
    float fs = h * 0.56f;
    Gdiplus::Font* f = MakeFont(fs, true);
    DrawTextAligned(gh, key, f, rc, down ? Gdiplus::Color(255, 8, 20, 36) : Gdiplus::Color(255, 226, 238, 255), 1, 1, !down,
                    Gdiplus::Color(120, 0, 0, 0), 1.0f);
    delete f;
}

void DrawHudBackground(Gdiplus::Graphics& gh) {
    Gdiplus::RectF rc(0.0f, 0.0f, static_cast<float>(WINDOW_W), static_cast<float>(HUD_H));
    Gdiplus::LinearGradientBrush gb(Gdiplus::PointF(0.0f, 0.0f), Gdiplus::PointF(0.0f, static_cast<float>(HUD_H)),
                                    Gdiplus::Color(255, 20, 32, 58), Gdiplus::Color(255, 11, 18, 34));
    gh.FillRectangle(&gb, rc);
    // 底部细亮线
    Gdiplus::Pen line(Gdiplus::Color(255, 56, 120, 190), 2.0f);
    gh.DrawLine(&line, 0.0f, static_cast<float>(HUD_H) - 1.0f, static_cast<float>(WINDOW_W), static_cast<float>(HUD_H) - 1.0f);
    Gdiplus::Pen line2(Gdiplus::Color(80, 120, 200, 255), 1.0f);
    gh.DrawLine(&line2, 0.0f, 0.0f, static_cast<float>(WINDOW_W), 0.0f);
}

void DrawBitmapFit(Gdiplus::Graphics& gh, Gdiplus::Bitmap* bmp, const Gdiplus::RectF& rc, float rotationDeg) {
    if (!bmp) return;
    Gdiplus::GraphicsState st = gh.Save();
    gh.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBilinear);
    gh.TranslateTransform(rc.X + rc.Width * 0.5f, rc.Y + rc.Height * 0.5f);
    gh.RotateTransform(rotationDeg);
    gh.DrawImage(bmp, Gdiplus::RectF(-rc.Width * 0.5f, -rc.Height * 0.5f, rc.Width, rc.Height));
    gh.Restore(st);
}

} // namespace tb
