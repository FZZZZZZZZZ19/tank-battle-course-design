// Bullet.h - 子弹类：直线飞行、撞墙反弹、命中坦克
#pragma once
#include "GameEntry.h"

namespace tb {

class CBullet : public CGameEntryMoveable {
public:
    CBullet() = default;
    CBullet(const CVector2D& pos, const CVector2D& vel, int ownerId, int ownerTeam);

    // 每帧更新：按 m_step 推进位置（碰撞与反弹由 CGameMap 统一处理）
    void Advance(float dt);

    void Draw(Gdiplus::Graphics& gh) const override;

    int OwnerId() const { return m_ownerId; }       // 发射者坦克编号（-1 表示无主）
    int OwnerTeam() const { return m_ownerTeam; }   // 发射者阵营
    int Bounces() const { return m_bounces; }       // 已反弹次数
    float Age() const { return m_age; }

    CVector2D m_step;           // 本帧位移向量 = 速度 * dt（用于线段碰撞检测）
    CVector2D m_trail[8];       // 拖尾位置记录
    int m_trailCount{ 0 };
    int m_bounces{ 0 };
    int m_ownerId{ -1 };
    int m_ownerTeam{ -1 };
    float m_damage{ 1.0f };     // 对墙体的伤害：1 点可把满耐久砖墙打成裂纹
    float m_age{ 0.0f };
    bool m_hitTank{ false };
};

} // namespace tb
