// Bot.cpp - 电脑坦克 AI 实现
#include "Bot.h"

namespace tb {

void CBot::Reset() {
    m_path.clear();
    m_pathIdx = 0;
    m_goalCell = CGridPos{ -9, -9 };
    m_repathTimer = 0.0f;
    m_strafeTimer = 0.0f;
    m_strafeSign = 1.0f;
    m_burstTimer = 0.0f;
    m_stuckTimer = 0.0f;
    m_lastPos = CVector2D(0.0f, 0.0f);
    m_lastPathLen = 0;
    m_lastExpanded = 0;
    m_repathCount = 0;
}

// 视线检测：从 a 到 b 的线段是否没有穿过任何存活墙体
bool CBot::HasLineOfSight(const CGameMap& map, const CVector2D& a, const CVector2D& b) const {
    CLine seg{ a, b };
    for (const auto& w : map.Walls()) {
        if (!w.m_alive || w.m_type == CWall::WallNone) continue;
        CVector2D corners[4];
        w.GetCorners(corners);
        for (int i = 0; i < 4; ++i) {
            CLine edge{ corners[i], corners[(i + 1) % 4] };
            if (IntersectLineSegments(seg, edge)) return false;
        }
    }
    return true;
}

void CBot::ReplanPath(const CGameMap& map, const std::vector<CTankEntry*>& tanks, CTankEntry& self,
                      const CVector2D& targetPos, int targetId) {
    // 构造阻挡网格：1) 地图墙体所在格；2) 其他存活坦克所在格
    std::vector<std::vector<bool>> block(MAP_ROWS, std::vector<bool>(MAP_COLS, false));
    for (const auto& w : map.Walls()) {
        if (!w.m_alive || w.m_type == CWall::WallNone) continue;
        CGridPos g = map.WorldToGrid(w.m_center);
        if (g.c >= 0 && g.c < MAP_COLS && g.r >= 0 && g.r < MAP_ROWS) block[g.r][g.c] = true;
    }
    // 排除目标坦克自身（目标位置就是它所在的格子），其余存活坦克视为阻挡
    bool goalBlockedByMap = false;
    for (const auto* t : tanks) {
        if (!t || t->IsDead() || t->m_id == self.m_id || t->m_id == targetId) continue;
        CGridPos g = map.WorldToGrid(t->Position());
        if (g.c >= 0 && g.c < MAP_COLS && g.r >= 0 && g.r < MAP_ROWS) block[g.r][g.c] = true;
    }
    (void)goalBlockedByMap;
    CGridPos start = map.WorldToGrid(self.Position());
    CGridPos goal = map.WorldToGrid(targetPos);
    if (goal.c < 0 || goal.c >= MAP_COLS || goal.r < 0 || goal.r >= MAP_ROWS) {
        m_path.clear();
        return;
    }
    // 若起点格被自己占着导致 block 为 true（不会），或目标格被墙/其他坦克占据，则就近找相邻空格作为目标
    if (block[start.r][start.c]) block[start.r][start.c] = false;
    if (block[goal.r][goal.c]) {
        static const int dc[4] = { 0, 0, -1, 1 };
        static const int dr[4] = { -1, 1, 0, 0 };
        bool found = false;
        for (int k = 0; k < 4 && !found; ++k) {
            int nc = goal.c + dc[k], nr = goal.r + dr[k];
            if (nc > 0 && nc < MAP_COLS && nr > 0 && nr < MAP_ROWS && !block[nr][nc]) {
                goal = CGridPos{ nc, nr };
                found = true;
            }
        }
        if (!found) {
            m_path.clear();
            return;
        }
    }
    m_path = m_finder.FindPath(block, start, goal);
    m_lastExpanded = m_finder.ExpandedNodes();
    m_lastPathLen = static_cast<int>(m_path.size());
    ++m_repathCount;
    // 跳过已经在身后或脚下的路径点
    m_pathIdx = 0;
    while (m_pathIdx + 1 < m_path.size() && m_path[m_pathIdx] == start) ++m_pathIdx;
}

CVector2D CBot::SteerToWaypoint(const CGameMap& map, CTankEntry& self, const CVector2D& /*targetPos*/) {
    if (m_path.empty()) return CVector2D(0.0f, 0.0f);
    // 对齐容差需大于坦克单帧位移（155px/s ÷ 60fps ≈ 2.6px），否则会在中心线两侧来回越过产生振荡
    const float kAlignEps = 2.6f;

    // 当前所在格
    CGridPos cur = map.WorldToGrid(self.Position());
    CVector2D curCenter = map.GridToWorld(cur);
    // 跳过已经到达的路径点
    while (m_pathIdx < m_path.size() && m_path[m_pathIdx] == cur) ++m_pathIdx;
    if (m_pathIdx >= m_path.size()) return CVector2D(0.0f, 0.0f);

    CGridPos nxt = m_path[m_pathIdx];
    CVector2D nxtCenter = map.GridToWorld(nxt);

    // 坦克只能沿坐标轴移动：水平相邻格 -> 先对齐横向中心线再水平行驶；垂直相邻格同理。
    // 这样保证行驶轨迹始终位于走廊中心线上，圆形车体不会擦碰两侧墙体。
    if (nxt.r == cur.r) {
        float dy = curCenter.y - self.Position().y;
        if (std::fabs(dy) > kAlignEps) return CVector2D(0.0f, dy > 0.0f ? 1.0f : -1.0f);
        float dx = nxtCenter.x - self.Position().x;
        if (std::fabs(dx) < kAlignEps) return CVector2D(0.0f, 0.0f);
        return CVector2D(dx > 0.0f ? 1.0f : -1.0f, 0.0f);
    } else {
        float dx = curCenter.x - self.Position().x;
        if (std::fabs(dx) > kAlignEps) return CVector2D(dx > 0.0f ? 1.0f : -1.0f, 0.0f);
        float dy = nxtCenter.y - self.Position().y;
        if (std::fabs(dy) < kAlignEps) return CVector2D(0.0f, 0.0f);
        return CVector2D(0.0f, dy > 0.0f ? 1.0f : -1.0f);
    }
}

void CBot::Update(float dt, const CGameMap& map, const std::vector<CTankEntry*>& tanks, CTankEntry& self) {
    if (self.IsDead()) {
        self.SetMoveDir(CVector2D(0.0f, 0.0f));
        self.SetWantFire(false);
        return;
    }
    self.SetWantFire(false);

    // 1. 选择最近的敌方坦克作为目标
    CTankEntry* target = nullptr;
    float bestDist = 1e9f;
    for (auto* t : tanks) {
        if (!t || t->IsDead() || t->m_team == self.m_team) continue;
        float d = (t->Position() - self.Position()).Length();
        if (d < bestDist) {
            bestDist = d;
            target = t;
        }
    }
    if (!target) {
        self.SetMoveDir(CVector2D(0.0f, 0.0f));
        return;
    }

    CVector2D toTarget = target->Position() - self.Position();
    float dist = toTarget.Length();
    bool los = HasLineOfSight(map, self.Position(), target->Position());

    // 2. 瞄向目标（炮塔平滑转向目标角度）
    float aimAngle = toTarget.Angle();
    self.SetTurretAngle(aimAngle);
    float aimDelta = std::fabs(NormalizeAngle(aimAngle - self.TurretAngle()));

    // 3. 开火：有视线且炮塔对准后持续请求开火（发射节奏由坦克自身的开火冷却 m_fireInterval 控制）
    bool canFire = los && aimDelta < 0.14f && dist < 760.0f;
    self.SetWantFire(canFire);

    // 4. 移动决策
    CVector2D moveDir(0.0f, 0.0f);
    m_strafeTimer -= dt;
    if (los) {
        // 有视线：保持中距离，横向机动（每隔一段时间换向）
        if (m_strafeTimer <= 0.0f) {
            m_strafeTimer = 1.1f + static_cast<float>(rand() % 90) / 100.0f;
            m_strafeSign = (m_strafeSign > 0.0f) ? -1.0f : 1.0f;
        }
        CVector2D perp = toTarget.Normalized().Perp() * m_strafeSign;
        if (dist < 150.0f) {
            // 太近则后撤
            CVector2D back = -toTarget.Normalized();
            moveDir = (back + perp * 0.35f).Normalized();
        } else if (dist > 360.0f) {
            // 太远则靠近
            moveDir = (toTarget.Normalized() + perp * 0.4f).Normalized();
        } else {
            moveDir = perp;
        }
        // 若横向被墙挡住，则换向
        CVector2D probe = self.Position() + moveDir * (self.m_moveSpeed * 0.09f);
        if (map.IsHitTheWall(self, probe)) {
            m_strafeSign = -m_strafeSign;
            moveDir = toTarget.Normalized().Perp() * m_strafeSign;
        }
        m_path.clear();
        m_repathTimer = 0.0f;
    } else {
        // 无视线：用 A* 自动寻路接近目标。
        // 仅在路径为空 / 已走完 / 目标所在格发生变化时重新规划，
        // 避免目标静止时反复规划导致路径来回摇摆。
        m_repathTimer -= dt;
        CGridPos targetCell = map.WorldToGrid(target->Position());
        bool needReplan = m_path.empty() || m_pathIdx >= m_path.size() || targetCell != m_goalCell;
        if (needReplan || m_repathTimer <= 0.0f) {
            ReplanPath(map, tanks, self, target->Position(), target->m_id);
            m_goalCell = targetCell;
            m_repathTimer = 3.0f;
        }
        moveDir = SteerToWaypoint(map, self, target->Position());
        if (moveDir.LengthSq() > 1e-4f) moveDir = moveDir.Normalized();
    }

    // 5. 防卡死：若位置长时间没有明显变化，触发重新寻路并随机扰动方向
    if ((self.Position() - m_lastPos).Length() < 1.0f) {
        m_stuckTimer += dt;
        if (m_stuckTimer > 0.5f) {
            m_stuckTimer = 0.0f;
            m_path.clear();
            m_goalCell = CGridPos{ -9, -9 };
            // 卡住时尝试垂直方向绕行一步
            if (moveDir.LengthSq() > 1e-4f) {
                moveDir = (m_stuckFlip = !m_stuckFlip) ? CVector2D(-moveDir.y, moveDir.x) : CVector2D(moveDir.y, -moveDir.x);
            }
        }
    } else {
        m_lastPos = self.Position();
        m_stuckTimer = 0.0f;
    }

    self.SetMoveDir(moveDir);
}

} // namespace tb
