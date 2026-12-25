// Vec2.h - 二维向量、线段、移动点等结构体，以及相交/反射等几何算法
#pragma once
#include "stdafx.h"

namespace tb {

// 二维向量 / 点（结构体：把 x、y 两个坐标组合成一个整体）
struct CVector2D {
    float x{ 0.0f };
    float y{ 0.0f };

    CVector2D() = default;
    CVector2D(float ix, float iy) : x(ix), y(iy) {}

    CVector2D operator+(const CVector2D& o) const { return CVector2D(x + o.x, y + o.y); }
    CVector2D operator-(const CVector2D& o) const { return CVector2D(x - o.x, y - o.y); }
    CVector2D operator*(float s) const { return CVector2D(x * s, y * s); }
    CVector2D operator/(float s) const { return CVector2D(x / s, y / s); }
    CVector2D& operator+=(const CVector2D& o) { x += o.x; y += o.y; return *this; }
    CVector2D& operator-=(const CVector2D& o) { x -= o.x; y -= o.y; return *this; }
    CVector2D operator-() const { return CVector2D(-x, -y); }

    float Length() const { return std::sqrt(x * x + y * y); }
    float LengthSq() const { return x * x + y * y; }
    CVector2D Normalized() const {
        float len = Length();
        return len > 1e-6f ? CVector2D(x / len, y / len) : CVector2D(0.0f, 0.0f);
    }
    // 逆时针旋转（屏幕坐标系 y 向下时表现为顺时针）
    CVector2D Rotated(float rad) const {
        float c = std::cos(rad), s = std::sin(rad);
        return CVector2D(x * c - y * s, x * s + y * c);
    }
    CVector2D Perp() const { return CVector2D(-y, x); } // 左法线
    float Dot(const CVector2D& o) const { return x * o.x + y * o.y; }
    float Cross(const CVector2D& o) const { return x * o.y - y * o.x; }
    float Angle() const { return std::atan2(y, x); }
};

inline CVector2D operator*(float s, const CVector2D& v) { return CVector2D(v.x * s, v.y * s); }

// 网格坐标（用于寻路）
struct CGridPos {
    int c{ -1 };
    int r{ -1 };
    bool operator==(const CGridPos& o) const { return c == o.c && r == o.r; }
    bool operator!=(const CGridPos& o) const { return !(*this == o); }
};

// 线段
struct CLine {
    CVector2D a, b;
    CVector2D Dir() const { return b - a; }
};

// 移动点（可视为一个运动的圆/射线：位置 + 本步位移 + 半径）
struct CMovePoint {
    CVector2D pos;
    CVector2D vel;
    float radius{ 0.0f };
};

// 计算三角形 (a, b, c) 的有向面积的两倍
inline float signed2DTriArea(const CVector2D& a, const CVector2D& b, const CVector2D& c) {
    return (a.x - c.x) * (b.y - c.y) - (a.y - c.y) * (b.x - c.x);
}

// 判断两条直线（由 a-b、c-d 确定）是否相交，若相交返回交点位置
inline bool intersectionPoint(const CVector2D& a, const CVector2D& b, const CVector2D& c, const CVector2D& d,
                              CVector2D* pCrossPoint = nullptr) {
    CVector2D r = b - a, s = d - c;
    float denom = r.Cross(s);
    if (std::fabs(denom) < 1e-6f) return false;
    float t = (c - a).Cross(s) / denom;
    float u = (c - a).Cross(r) / denom;
    if (t < 0.0f || t > 1.0f || u < 0.0f || u > 1.0f) return false;
    if (pCrossPoint) *pCrossPoint = a + r * t;
    return true;
}

// 计算两个匀速运动点 p1+t*v1 与 p2+t*v2 的相交时间 t（直线意义下），相交返回 true
inline bool intersectionTime(const CVector2D& p1, const CVector2D& v1, const CVector2D& p2, const CVector2D& v2,
                             float* pt = nullptr) {
    float denom = v1.Cross(v2);
    if (std::fabs(denom) < 1e-6f) return false;
    float t = (p2 - p1).Cross(v2) / denom;
    if (pt) *pt = t;
    return true;
}

// 计算两条线段 a-b 与 c-d 的交点参数 t（沿 a→b，t∈[0,1]），相交返回 true
inline bool intersection(const CVector2D& a, const CVector2D& b, const CVector2D& c, const CVector2D& d,
                         float* pt = nullptr) {
    CVector2D r = b - a, s = d - c;
    float denom = r.Cross(s);
    if (std::fabs(denom) < 1e-6f) return false;
    float t = (c - a).Cross(s) / denom;
    float u = (c - a).Cross(r) / denom;
    if (t < 0.0f || t > 1.0f || u < 0.0f || u > 1.0f) return false;
    if (pt) *pt = t;
    return true;
}

// 判断两条线段是否相交；如果相交，返回交点位置以及沿 la 的相交比例
inline bool IntersectLineSegments(const CLine& la, const CLine& lb, CVector2D* pIntersectionPoint = nullptr,
                                  float* pIntersectionTime = nullptr) {
    CVector2D r = la.b - la.a, s = lb.b - lb.a;
    float denom = r.Cross(s);
    if (std::fabs(denom) < 1e-6f) return false;
    float t = (lb.a - la.a).Cross(s) / denom;
    float u = (lb.a - la.a).Cross(r) / denom;
    if (t < 0.0f || t > 1.0f || u < 0.0f || u > 1.0f) return false;
    if (pIntersectionPoint) *pIntersectionPoint = la.a + r * t;
    if (pIntersectionTime) *pIntersectionTime = t;
    return true;
}

// 判断移动点 Ray（本步位移 Ray.vel）是否与线段 line 碰撞：
// 碰撞时返回反射后的速度 newSpeed、碰撞点 crossPoint 以及碰撞发生的比例 pHitDelay ∈ [0,1]
inline bool IsHit(const CMovePoint& Ray, const CLine& line, CVector2D& newSpeed, CVector2D& crossPoint,
                  float* pHitDelay = nullptr) {
    CVector2D seg = line.b - line.a;
    float denom = Ray.vel.Cross(seg);
    if (std::fabs(denom) < 1e-6f) return false;
    float t = (line.a - Ray.pos).Cross(seg) / denom;
    float u = (line.a - Ray.pos).Cross(Ray.vel) / denom;
    if (t < 0.0f || t > 1.0f || u < 0.0f || u > 1.0f) return false;
    crossPoint = Ray.pos + Ray.vel * t;
    CVector2D n = seg.Normalized().Perp();              // 线段法线
    newSpeed = Ray.vel - n * (2.0f * Ray.vel.Dot(n));   // 反射公式 v' = v - 2(v·n)n
    if (pHitDelay) *pHitDelay = t;
    return true;
}

// 点到线段的最近距离（用于圆与线段碰撞）
inline float DistancePointToSegment(const CVector2D& p, const CVector2D& a, const CVector2D& b) {
    CVector2D ab = b - a;
    float len2 = ab.LengthSq();
    if (len2 < 1e-8f) return (p - a).Length();
    float t = ClampF((p - a).Dot(ab) / len2, 0.0f, 1.0f);
    CVector2D proj = a + ab * t;
    return (p - proj).Length();
}

} // namespace tb
