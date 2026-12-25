// stdafx.h - 公共头文件：Win32、GDI+ 库以及全局常量定义
#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <queue>
#include <random>
#include <string>
#include <vector>

#pragma comment(lib, "gdiplus.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "winmm.lib")

namespace tb {

// ---- 窗口与战场尺寸 ----
constexpr int FIELD_W = 960;              // 战场宽度（像素）
constexpr int FIELD_H = 720;              // 战场高度（像素）
constexpr int HUD_H   = 64;               // 顶部信息栏高度
constexpr int WINDOW_W = 960;
constexpr int WINDOW_H = HUD_H + FIELD_H; // 784

// ---- 地图网格 ----
constexpr int TILE     = 40;
constexpr int MAP_COLS = FIELD_W / TILE;  // 24
constexpr int MAP_ROWS = FIELD_H / TILE;  // 18

// ---- 常用数学常量与工具 ----
constexpr float kPi = 3.14159265358979323846f;
inline float Deg2Rad(float d) { return d * kPi / 180.0f; }
inline float Rad2Deg(float r) { return r * 180.0f / kPi; }
inline float ClampF(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
inline float NormalizeAngle(float a) {
    while (a >  kPi) a -= 2.0f * kPi;
    while (a < -kPi) a += 2.0f * kPi;
    return a;
}

// 世界坐标（以整个客户区左上角为原点；战场区域从 y = HUD_H 开始）
inline float FieldTop() { return static_cast<float>(HUD_H); }

} // namespace tb
