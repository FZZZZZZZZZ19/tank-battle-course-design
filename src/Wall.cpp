// Wall.cpp - 墙体碰撞检测与绘制
#include "Wall.h"
#include "Bullet.h"
#include "TankEntry.h"
#include "ResourceManager.h"

namespace tb {

CWall::CWall(const CVector2D& center, float halfW, float halfH, EWallType type, float angle)
    : m_center(center), m_halfW(halfW), m_halfH(halfH), m_angle(angle), m_type(type) {
    m_hp = (type == WallBrick) ? 2 : 1;
    m_alive = (type != WallNone);
}

void CWall::GetCorners(CVector2D corners[4]) const {
    CVector2D hw(m_halfW, 0.0f), hh(0.0f, m_halfH);
    CVector2D ax = hw.Rotated(m_angle);
    CVector2D ay = hh.Rotated(m_angle);
    corners[0] = m_center - ax - ay;
    corners[1] = m_center + ax - ay;
    corners[2] = m_center + ax + ay;
    corners[3] = m_center - ax + ay;
}

// 圆与（可旋转）矩形碰撞检测：
// 将圆心变换到矩形局部坐标系，求矩形上离圆心最近的点，再比较距离与半径。
// 若圆心已在矩形内部，则沿穿透最浅的轴推出。
bool CWall::CircleHitEx(const CVector2D& c, float r, CVector2D* pNormal, float* pDepth) const {
    if (!m_alive || m_type == WallNone) return false;
    CVector2D d = c - m_center;
    // 旋转 -angle，把矩形转正
    CVector2D local = d.Rotated(-m_angle);
    float qx = ClampF(local.x, -m_halfW, m_halfW);
    float qy = ClampF(local.y, -m_halfH, m_halfH);
    CVector2D diff = local - CVector2D(qx, qy);
    float distSq = diff.LengthSq();
    if (distSq > r * r) return false;

    float dist = std::sqrt(distSq);
    CVector2D localNormal;
    float depth = 0.0f;
    if (dist > 1e-5f) {
        localNormal = diff / dist;
        depth = r - dist;
    } else {
        // 圆心在矩形内部：沿穿透最小的方向推出
        float px = (m_halfW - std::fabs(local.x)) + r;
        float py = (m_halfH - std::fabs(local.y)) + r;
        if (px < py) {
            localNormal = CVector2D(local.x >= 0.0f ? 1.0f : -1.0f, 0.0f);
            depth = px;
        } else {
            localNormal = CVector2D(0.0f, local.y >= 0.0f ? 1.0f : -1.0f);
            depth = py;
        }
    }
    if (pNormal) *pNormal = localNormal.Rotated(m_angle);
    if (pDepth) *pDepth = depth;
    return true;
}

// 判断子弹本步位移是否与本墙的某一条边碰撞，取最早碰撞的那条边
bool CWall::CheckHitEx(const CBullet& blt, CVector2D* ptHit, CVector2D* newVel, float* pDelay) const {
    if (!m_alive || m_type == WallNone) return false;
    CVector2D corners[4];
    GetCorners(corners);

    bool hit = false;
    float bestT = 2.0f;
    CVector2D bestPt, bestVel;
    CMovePoint ray{ blt.m_pos, blt.m_step, blt.m_radius };
    for (int i = 0; i < 4; ++i) {
        CLine edge{ corners[i], corners[(i + 1) % 4] };
        CVector2D pt, vel;
        float t = 0.0f;
        if (IsHit(ray, edge, vel, pt, &t)) {
            if (t < bestT) {
                bestT = t;
                bestPt = pt;
                bestVel = vel;
                hit = true;
            }
        }
    }
    if (!hit) return false;
    if (ptHit) *ptHit = bestPt;
    if (newVel) *newVel = bestVel;
    if (pDelay) *pDelay = bestT;
    return true;
}

bool CWall::CheckHit(const CBullet& blt, CVector2D* ptHit, CVector2D* newVel, float* pDelay) const {
    return CheckHitEx(blt, ptHit, newVel, pDelay);
}

bool CWall::IsWillHit(const CTankEntry& tank, const CVector2D& nextPos) const {
    return CircleHit(nextPos, tank.m_radius);
}

void CWall::Draw(Gdiplus::Graphics& gh) const {
    if (!m_alive || m_type == WallNone) return;
    const wchar_t* name = L"wall_steel.png";
    if (m_type == WallBrick) name = (m_hp <= 1) ? L"wall_brick_cracked.png" : L"wall_brick.png";
    Gdiplus::Bitmap* bmp = CResourceManager::Instance().Get(name);
    if (!bmp) return;
    // 墙体以中心为原点绘制 40x40 贴图（地图墙体角度为 0，1:1 像素绘制，速度快）
    Gdiplus::REAL x = m_center.x - m_halfW;
    Gdiplus::REAL y = m_center.y - m_halfH;
    Gdiplus::REAL w = m_halfW * 2.0f;
    Gdiplus::REAL h = m_halfH * 2.0f;
    if (m_angle == 0.0f) {
        gh.DrawImage(bmp, static_cast<INT>(x + 0.5f), static_cast<INT>(y + 0.5f), static_cast<INT>(w), static_cast<INT>(h));
    } else {
        Gdiplus::GraphicsState st = gh.Save();
        gh.SetInterpolationMode(Gdiplus::InterpolationModeBilinear);
        gh.TranslateTransform(m_center.x, m_center.y);
        gh.RotateTransform(Rad2Deg(m_angle));
        gh.DrawImage(bmp, Gdiplus::RectF(-w * 0.5f, -h * 0.5f, w, h));
        gh.Restore(st);
    }
}

} // namespace tb
