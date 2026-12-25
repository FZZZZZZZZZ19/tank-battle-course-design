// GameEntry.h - 游戏对象基类（普通对象 / 可移动对象）
#pragma once
#include "Vec2.h"

namespace tb {

// 所有游戏对象的基类
class CGameEntry {
public:
    virtual ~CGameEntry() = default;
    virtual void Update(float /*dt*/) {}
    virtual void Draw(Gdiplus::Graphics& /*gh*/) const {}

    bool IsAlive() const { return m_alive; }
    void SetAlive(bool alive) { m_alive = alive; }

protected:
    bool m_alive{ true };
};

// 可移动对象基类：拥有位置、速度、碰撞半径
class CGameEntryMoveable : public CGameEntry {
public:
    const CVector2D& Position() const { return m_pos; }
    void SetPosition(const CVector2D& p) { m_pos = p; }
    float Radius() const { return m_radius; }

    CVector2D m_pos;
    CVector2D m_vel;
    float m_radius{ 0.0f };
};

} // namespace tb
