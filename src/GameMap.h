// GameMap.h - 游戏地图：网格数据、随机地图生成、墙体碰撞、寻路网格
#pragma once
#include "Wall.h"
#include "PathFinder.h"

namespace tb {

class CBullet;
class CTankEntry;

class CGameMap {
public:
    CGameMap() = default;

    // 以随机种子生成一张对称的迷宫式地图（保证左右两侧出生区与角落区域连通）
    void Generate(unsigned int seed);

    // 清空地图
    void Clear();

    // 墙体
    const std::vector<CWall>& Walls() const { return m_walls; }
    std::vector<CWall>& Walls() { return m_walls; }

    // 子弹与所有墙碰撞检测：返回命中的墙下标，-1 表示未命中；输出碰撞点与反射后的速度
    int GetHitWallInfo(const CBullet& blt, CVector2D* pHitPoint = nullptr, CVector2D* pNewVel = nullptr,
                       float* pTime = nullptr) const;

    // 判断坦克位于 nextPos 时是否撞到任意墙（bForward 保留给扩展逻辑，如履带方向）
    bool IsHitTheWall(const CTankEntry& tank, const CVector2D& nextPos, bool bForward = true) const;

    // 判断位置 pos（圆半径 r）是否与任意墙相交，用于出生点合法性校验
    bool IsCircleBlocked(const CVector2D& pos, float r) const;

    // 生成寻路用的可通行网格（坦克半径 r 的圆能否放在该格子中心）；
    // 忽略 ignoreTankId 所指坦克本身
    std::vector<std::vector<bool>> BuildBlockGrid(const std::vector<CTankEntry>& tanks, int ignoreTankId) const;

    // 把世界坐标转换为网格坐标
    CGridPos WorldToGrid(const CVector2D& p) const;
    CVector2D GridToWorld(const CGridPos& g) const;

    // 计算子弹撞墙反弹后的位置（多次反弹处理），返回是否撞墙、是否击碎砖墙等信息由调用方处理
    void Draw(Gdiplus::Graphics& gh) const;

    int Cols() const { return MAP_COLS; }
    int Rows() const { return MAP_ROWS; }
    float CellSize() const { return static_cast<float>(TILE); }

private:
    // 在网格坐标 (c, r) 放一块墙（对称放置）
    void AddWallSym(int c, int r, CWall::EWallType type);
    // 以 (c, r) 为中心放置一座矩形堡垒（四角为墙、中心为出生点）
    void BuildBastion(int c, int r, CWall::EWallType type);
    // 对网格做泛洪，检查从 (sc, sr) 出发能否到达所有非空区域
    bool IsConnected(int sc, int sr) const;

    std::vector<CWall> m_walls;
    int m_cellType[MAP_ROWS][MAP_COLS]{};   // 0=空, 1=钢墙, 2=砖墙
};

} // namespace tb
