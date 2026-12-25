// GameMap.cpp - 地图生成、碰撞查询与绘制
#include "GameMap.h"
#include "Bullet.h"
#include "TankEntry.h"
#include "ResourceManager.h"

namespace tb {

void CGameMap::Clear() {
    m_walls.clear();
    memset(m_cellType, 0, sizeof(m_cellType));
}

// 在网格 (c, r) 与它的左右镜像位置同时放墙（地图左右对称，保证公平）
void CGameMap::AddWallSym(int c, int r, CWall::EWallType type) {
    if (c < 0 || c >= MAP_COLS || r < 0 || r >= MAP_ROWS) return;
    if (m_cellType[r][c] != 0) return;
    CVector2D center((c + 0.5f) * TILE, (r + 0.5f) * TILE);
    m_walls.emplace_back(center, TILE * 0.5f, TILE * 0.5f, type);
    m_cellType[r][c] = static_cast<int>(type);

    int mc = MAP_COLS - 1 - c;
    if (mc != c && m_cellType[r][mc] == 0) {
        CVector2D mcenter((mc + 0.5f) * TILE, (r + 0.5f) * TILE);
        m_walls.emplace_back(mcenter, TILE * 0.5f, TILE * 0.5f, type);
        m_cellType[r][mc] = static_cast<int>(type);
    }
}

// 在 (c, r) 为中心建一个 3x3 的“堡垒/出生点”，四角放墙、中间留空
void CGameMap::BuildBastion(int c, int r, CWall::EWallType type) {
    static const int dc[4] = { -1, 1, -1, 1 };
    static const int dr[4] = { -1, -1, 1, 1 };
    for (int i = 0; i < 4; ++i) AddWallSym(c + dc[i], r + dr[i], type);
}

bool CGameMap::IsConnected(int sc, int sr) const {
    bool vis[MAP_ROWS][MAP_COLS]{};
    std::queue<CGridPos> qq;
    qq.push(CGridPos{ sc, sr });
    vis[sr][sc] = true;
    static const int dc[4] = { 0, 0, -1, 1 };
    static const int dr[4] = { -1, 1, 0, 0 };
    while (!qq.empty()) {
        CGridPos cur = qq.front();
        qq.pop();
        for (int k = 0; k < 4; ++k) {
            int nc = cur.c + dc[k], nr = cur.r + dr[k];
            if (nc < 0 || nc >= MAP_COLS || nr < 0 || nr >= MAP_ROWS) continue;
            if (vis[nr][nc] || m_cellType[nr][nc] != 0) continue;
            vis[nr][nc] = true;
            qq.push(CGridPos{ nc, nr });
        }
    }
    for (int r = 0; r < MAP_ROWS; ++r) {
        for (int c = 0; c < MAP_COLS; ++c) {
            if (m_cellType[r][c] == 0 && !vis[r][c]) return false;
        }
    }
    return true;
}

void CGameMap::Generate(unsigned int seed) {
    // 最多尝试若干次，确保生成的迷宫所有空地连通、出生点不被封死
    for (int attempt = 0; attempt < 40; ++attempt) {
        Clear();
        // 用 seed + attempt 构造独立随机数生成器
        std::mt19937 rng(seed + static_cast<unsigned int>(attempt) * 7919u);

        // ---- 1. 地图边框（钢墙围边，防止坦克与子弹越界）----
        for (int c = 0; c < MAP_COLS; ++c) {
            CVector2D top((c + 0.5f) * TILE, 0.5f * TILE);
            CVector2D bot((c + 0.5f) * TILE, (MAP_ROWS - 0.5f) * TILE);
            m_walls.emplace_back(top, TILE * 0.5f, TILE * 0.5f, CWall::WallSteel);
            m_walls.emplace_back(bot, TILE * 0.5f, TILE * 0.5f, CWall::WallSteel);
        }
        for (int r = 1; r < MAP_ROWS - 1; ++r) {
            CVector2D lft(0.5f * TILE, (r + 0.5f) * TILE);
            CVector2D rgt((MAP_COLS - 0.5f) * TILE, (r + 0.5f) * TILE);
            m_walls.emplace_back(lft, TILE * 0.5f, TILE * 0.5f, CWall::WallSteel);
            m_walls.emplace_back(rgt, TILE * 0.5f, TILE * 0.5f, CWall::WallSteel);
        }
        for (int r = 0; r < MAP_ROWS; ++r)
            for (int c = 0; c < MAP_COLS; ++c)
                m_cellType[r][c] = (r == 0 || r == MAP_ROWS - 1 || c == 0 || c == MAP_COLS - 1) ? 1 : 0;

        // ---- 2. 两座出生点堡垒（对称）----
        // 玩家一（蓝方）位于左侧 (c=3, r=MAP_ROWS-3) 附近，玩家二/电脑（红方）位于右侧镜像
        BuildBastion(3, MAP_ROWS - 3, CWall::WallBrick);
        BuildBastion(MAP_COLS - 4, 2, CWall::WallBrick);

        // ---- 3. 中央核心区（对称的砖石工事）----
        AddWallSym(MAP_COLS / 2 - 1, MAP_ROWS / 2 - 1, CWall::WallSteel);
        AddWallSym(MAP_COLS / 2 - 1, MAP_ROWS / 2, CWall::WallBrick);
        AddWallSym(MAP_COLS / 2 - 2, MAP_ROWS / 2 - 1, CWall::WallBrick);
        AddWallSym(MAP_COLS / 2 - 2, MAP_ROWS / 2, CWall::WallBrick);
        AddWallSym(MAP_COLS / 2 - 3, MAP_ROWS / 2 - 1, CWall::WallBrick);

        // ---- 4. 随机放置几组对称的砖墙/钢墙（留出通道）----
        // 行/列生成结构化的障碍，避免纯随机的噪声
        const int innerL = 2, innerR = MAP_COLS / 2 - 1;
        for (int r = 2; r < MAP_ROWS - 2; ++r) {
            for (int c = innerL; c <= innerR; ++c) {
                // 只放左侧半区，AddWallSym 自动镜像到右侧
                // 留出出生点堡垒周围（含中心格）的区域
                bool nearBastionL = (std::abs(c - 3) <= 1 && std::abs(r - (MAP_ROWS - 3)) <= 1);
                bool nearBastionR = (std::abs(c - 3) <= 1 && std::abs(r - 2) <= 1); // 镜像后对应 (MAP_COLS-4, 2)
                if (nearBastionL || nearBastionR) continue;
                // 中央核心区已单独处理
                if (r == MAP_ROWS / 2 - 1 || r == MAP_ROWS / 2) {
                    if (c >= MAP_COLS / 2 - 3 && c <= MAP_COLS / 2 - 1) continue;
                }
                int roll = static_cast<int>(rng() % 100);
                // 与已有障碍相邻可以形成墙段
                bool hasNeighbor = false;
                static const int dc[4] = { 0, 0, -1, 1 };
                static const int dr[4] = { -1, 1, 0, 0 };
                for (int k = 0; k < 4; ++k) {
                    int nc = c + dc[k], nr = r + dr[k];
                    if (nc >= 0 && nc < MAP_COLS && nr >= 0 && nr < MAP_ROWS && m_cellType[nr][nc] != 0) hasNeighbor = true;
                }
                if (roll < 20 || (hasNeighbor && roll < 42)) {
                    // 一定概率为钢墙，其余为砖墙
                    CWall::EWallType t = (rng() % 100 < 16) ? CWall::WallSteel : CWall::WallBrick;
                    AddWallSym(c, r, t);
                }
            }
        }

        // ---- 5. 校验连通性：从玩家一出生点 (3, MAP_ROWS-4) 出发能到达所有空地 ----
        std::vector<CGridPos> starts = {
            CGridPos{ 3, MAP_ROWS - 4 }, CGridPos{ 2, MAP_ROWS - 3 }, CGridPos{ 4, MAP_ROWS - 3 },
            CGridPos{ MAP_COLS - 4, 3 }, CGridPos{ MAP_COLS - 5, 2 }, CGridPos{ MAP_COLS - 3, 2 },
        };
        bool startsFree = true;
        for (auto& s : starts) {
            if (s.c < 0 || s.c >= MAP_COLS || s.r < 0 || s.r >= MAP_ROWS || m_cellType[s.r][s.c] != 0) startsFree = false;
        }
        if (!startsFree) continue;
        if (!IsConnected(3, MAP_ROWS - 4)) continue;
        if (!IsConnected(MAP_COLS - 4, 3)) continue;
        // 出生点周围至少要有 2 个可移动方向，避免开局被堵死
        return; // 生成成功
    }
}

int CGameMap::GetHitWallInfo(const CBullet& blt, CVector2D* pHitPoint, CVector2D* pNewVel, float* pTime) const {
    int bestIdx = -1;
    float bestT = 2.0f;
    CVector2D bestPt, bestVel;
    for (size_t i = 0; i < m_walls.size(); ++i) {
        if (!m_walls[i].m_alive) continue;
        CVector2D pt, vel;
        float t = 0.0f;
        if (m_walls[i].CheckHit(blt, &pt, &vel, &t)) {
            if (t < bestT) {
                bestT = t;
                bestPt = pt;
                bestVel = vel;
                bestIdx = static_cast<int>(i);
            }
        }
    }
    if (bestIdx >= 0) {
        if (pHitPoint) *pHitPoint = bestPt;
        if (pNewVel) *pNewVel = bestVel;
        if (pTime) *pTime = bestT;
    }
    return bestIdx;
}

bool CGameMap::IsHitTheWall(const CTankEntry& tank, const CVector2D& nextPos, bool /*bForward*/) const {
    for (const auto& w : m_walls) {
        if (!w.m_alive) continue;
        if (w.IsWillHit(tank, nextPos)) return true;
    }
    return false;
}

bool CGameMap::IsCircleBlocked(const CVector2D& pos, float r) const {
    for (const auto& w : m_walls) {
        if (!w.m_alive) continue;
        if (w.CircleHit(pos, r)) return true;
    }
    return false;
}

CGridPos CGameMap::WorldToGrid(const CVector2D& p) const {
    return CGridPos{ static_cast<int>(std::floor(p.x / TILE)), static_cast<int>(std::floor(p.y / TILE)) };
}

CVector2D CGameMap::GridToWorld(const CGridPos& g) const {
    return CVector2D((g.c + 0.5f) * TILE, (g.r + 0.5f) * TILE);
}

std::vector<std::vector<bool>> CGameMap::BuildBlockGrid(const std::vector<CTankEntry>& tanks, int ignoreTankId) const {
    std::vector<std::vector<bool>> block(MAP_ROWS, std::vector<bool>(MAP_COLS, false));
    // 坦克半径 17，格子 40：坦克圆心位于格子中心时，边距 3 像素——只要本格是空墙即可通行。
    // 为稳妥起见，按“坦克占据的格子”标记阻挡：圆心落在某个格内即认为该格被占。
    for (const auto& t : tanks) {
        if (t.IsDead() || t.m_id == ignoreTankId) continue;
        CGridPos g = WorldToGrid(t.Position());
        if (g.c >= 0 && g.c < MAP_COLS && g.r >= 0 && g.r < MAP_ROWS) block[g.r][g.c] = true;
    }
    return block;
}

void CGameMap::Draw(Gdiplus::Graphics& gh) const {
    // 先画地面
    Gdiplus::Bitmap* ground = CResourceManager::Instance().Get(L"ground.png");
    if (ground) {
        gh.DrawImage(ground, 0, 0, FIELD_W, FIELD_H);   // 1:1 像素绘制
    } else {
        Gdiplus::SolidBrush bg(Gdiplus::Color(255, 19, 26, 43));
        gh.FillRectangle(&bg, 0.0f, 0.0f, static_cast<Gdiplus::REAL>(FIELD_W), static_cast<Gdiplus::REAL>(FIELD_H));
    }
    // 再画墙体
    for (const auto& w : m_walls) w.Draw(gh);
}

} // namespace tb
