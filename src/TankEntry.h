// TankEntry.h - 坦克类：移动、转动炮塔、发射子弹、被击中爆炸
#pragma once
#include "GameEntry.h"

namespace tb {

class CTankEntry : public CGameEntryMoveable {
public:
    enum EOwnerKind { OwnerPlayer1 = 0, OwnerPlayer2 = 1, OwnerBot = 2 };

    CTankEntry() = default;
    CTankEntry(int id, EOwnerKind kind, const std::wstring& name, const std::wstring& texName);

    // 设置初始位置与朝向（车体角度、炮塔角度，单位：弧度）
    void ResetPose(const CVector2D& pos, float bodyAngle, float turretAngle);

    // ---- 控制输入（由玩家键盘或 AI 写入）----
    void SetMoveDir(const CVector2D& dir) { m_moveDir = dir; }   // 移动方向向量（长度 0~1）
    void SetTurretAngle(float angle) { m_targetTurretAngle = angle; }  // 炮塔目标角度
    void SnapTurretAngle(float angle) { m_turretAngle = angle; m_targetTurretAngle = angle; }
    void SetWantFire(bool fire) { m_wantFire = fire; }           // 是否请求开火

    // ---- 每帧更新 ----
    void Update(float dt) override;
    void Draw(Gdiplus::Graphics& gh) const override;

    // 画正常坦克 / 画爆炸中的坦克
    void DrawTank(Gdiplus::Graphics& gh) const;
    void DrawExplosion(Gdiplus::Graphics& gh) const;

    // 被子弹击中：返回是否致死；致命时进入爆炸动画
    bool TakeHit(int attackerId);
    void Kill();

    // 炮口位置与炮管当前朝向
    CVector2D MuzzlePos() const;
    float TurretAngle() const { return m_turretAngle; }
    CVector2D MoveDir() const { return m_moveDir; }

    // 本帧产生的新子弹（由 CGame 取出后放入子弹列表）
    bool HasPendingFire() const { return !m_pendingBullets.empty(); }
    std::vector<CVector2D> TakePendingBullets();
    bool IsDead() const { return m_dead; }
    bool IsExploding() const { return m_dead && m_explodeTimer > 0.0f; }
    void ForceStopExplosion() { m_explodeTimer = 0.0f; }

    int m_id{ 0 };
    EOwnerKind m_kind{ OwnerPlayer1 };
    int m_team{ 0 };                       // 阵营：0=蓝方(玩家一)，1=红方(玩家二/电脑)
    std::wstring m_name;
    std::wstring m_texName;

    bool m_dead{ false };
    float m_explodeTimer{ 0.0f };
    int m_lastAttackerId{ -1 };

    // 统计
    int m_kills{ 0 };
    int m_shotsFired{ 0 };
    int m_hitsTaken{ 0 };

    // 速度参数（像素/秒）
    float m_moveSpeed{ 155.0f };
    float m_turretSpeed{ 5.5f };           // 炮塔角速度 rad/s
    float m_bulletSpeed{ 520.0f };
    float m_fireInterval{ 0.38f };         // 连续发射的最短间隔
    int m_ammo{ 3 };                       // 同时在场子弹上限

private:
    CVector2D m_moveDir;
    CVector2D m_actualMoveDir;
    float m_bodyAngle{ 0.0f };         // 车体朝向
    float m_turretAngle{ 0.0f };       // 炮塔当前朝向
    float m_targetTurretAngle{ 0.0f }; // 炮塔目标朝向
    bool m_wantFire{ false };
    float m_fireCooldown{ 0.0f };
    std::vector<CVector2D> m_pendingBullets;
    float m_animTime{ 0.0f };              // 移动音效/动画计时
};

} // namespace tb
