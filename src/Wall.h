// Wall.h - 墙体类：钢墙（子弹反弹）与砖墙（可被击碎）
#pragma once
#include "stdafx.h"
#include "Vec2.h"

namespace tb {

class CBullet;
class CTankEntry;

class CWall {
public:
    enum EWallType { WallNone = 0, WallSteel = 1, WallBrick = 2 };

    CWall() = default;
    CWall(const CVector2D& center, float halfW, float halfH, EWallType type, float angle = 0.0f);

    void GetCorners(CVector2D corners[4]) const;

    // 判断子弹本步运动是否与本墙碰撞；若是，返回碰撞点、反射后的速度与碰撞发生时间比例 [0,1]
    bool CheckHit(const CBullet& blt, CVector2D* ptHit = nullptr, CVector2D* newVel = nullptr,
                  float* pDelay = nullptr) const;
    bool CheckHitEx(const CBullet& blt, CVector2D* ptHit, CVector2D* newVel, float* pDelay = nullptr) const;

    // 判断坦克位于 nextPos 时是否与本墙（按圆处理）相交
    bool IsWillHit(const CTankEntry& tank, const CVector2D& nextPos) const;

    // 圆与（可旋转）矩形碰撞：相交返回 true，并可输出把圆推离矩形所需的法线与穿透深度
    bool CircleHit(const CVector2D& c, float r) const { return CircleHitEx(c, r, nullptr, nullptr); }
    bool CircleHitEx(const CVector2D& c, float r, CVector2D* pNormal, float* pDepth) const;

    void Draw(Gdiplus::Graphics& gh) const;

    CVector2D m_center;
    float m_halfW{ 20.0f };
    float m_halfH{ 20.0f };
    float m_angle{ 0.0f };
    EWallType m_type{ WallSteel };
    int m_hp{ 1 };          // 砖墙默认 2 点耐久：第一次被击中变为裂纹状态，第二次被摧毁
    bool m_alive{ true };
};

} // namespace tb
