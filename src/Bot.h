// Bot.h - 电脑坦克 AI：基于 A* 最短路径的自动寻路 + 视线检测 + 自动瞄准射击
#pragma once
#include "GameMap.h"
#include "TankEntry.h"

namespace tb {

class CBot {
public:
    void Reset();

    // 每帧驱动电脑坦克：寻路、移动、瞄准、开火
    void Update(float dt, const CGameMap& map, const std::vector<CTankEntry*>& tanks, CTankEntry& self);

    // 寻路调试信息（用于界面显示与报告统计）
    bool HasPath() const { return !m_path.empty(); }
    int PathLength() const { return m_path.empty() ? m_lastPathLen : static_cast<int>(m_path.size()); }
    int LastExpandedNodes() const { return m_lastExpanded; }
    int RepathCount() const { return m_repathCount; }
    const std::vector<CGridPos>& Path() const { return m_path; }

    bool m_showPath{ false };   // 是否绘制寻路路径（调试/演示用）

private:
    bool HasLineOfSight(const CGameMap& map, const CVector2D& a, const CVector2D& b) const;
    void ReplanPath(const CGameMap& map, const std::vector<CTankEntry*>& tanks, CTankEntry& self,
                    const CVector2D& targetPos, int targetId);
    CVector2D SteerToWaypoint(const CGameMap& map, CTankEntry& self, const CVector2D& targetPos);

    CPathFinder m_finder{ MAP_COLS, MAP_ROWS };
    std::vector<CGridPos> m_path;
    CGridPos m_goalCell{ -9, -9 };
    size_t m_pathIdx{ 0 };
    float m_repathTimer{ 0.0f };
    float m_strafeTimer{ 0.0f };
    float m_strafeSign{ 1.0f };
    float m_burstTimer{ 0.0f };
    float m_stuckTimer{ 0.0f };
    CVector2D m_lastPos;
    bool m_stuckFlip{ false };
    int m_lastPathLen{ 0 };
    int m_lastExpanded{ 0 };
    int m_repathCount{ 0 };
};

} // namespace tb
