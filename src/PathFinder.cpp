// PathFinder.cpp - A* 最短路径算法实现
#include "PathFinder.h"

namespace tb {

CVector2D CPathFinder::DirToVector(int dir) {
    switch (dir) {
        case DirUp:    return CVector2D(0.0f, -1.0f);
        case DirDown:  return CVector2D(0.0f, 1.0f);
        case DirLeft:  return CVector2D(-1.0f, 0.0f);
        case DirRight: return CVector2D(1.0f, 0.0f);
    }
    return CVector2D(0.0f, 0.0f);
}

// A* 算法：
// f(n) = g(n) + h(n)，g 为起点到 n 的实际代价，h 为 n 到终点的曼哈顿距离。
// 使用泛型最小堆作为开放列表，parent 数组回溯路径。
std::vector<CGridPos> CPathFinder::FindPath(const std::vector<std::vector<bool>>& block, const CGridPos& start,
                                            const CGridPos& goal) {
    std::vector<CGridPos> result;
    m_expanded = 0;
    m_lastLen = 0;
    if (!InBounds(start.c, start.r) || !InBounds(goal.c, goal.r)) return result;
    if (block[start.r][start.c] || block[goal.r][goal.c]) return result;
    if (start == goal) {
        result.push_back(start);
        return result;
    }

    const int total = m_cols * m_rows;
    const float kInf = 1e9f;
    std::vector<float> gScore(total, kInf);
    std::vector<int> parent(total, -1);
    std::vector<bool> closed(total, false);

    auto heuristic = [&](int c, int r) {
        // 四方向（上/下/左/右）移动，启发式采用曼哈顿距离
        return static_cast<float>(std::abs(c - goal.c) + std::abs(r - goal.r));
    };

    CMinHeap<CSearchNode> open;
    gScore[Index(start.c, start.r)] = 0.0f;
    open.Push(CSearchNode{ start.c, start.r, 0.0f, heuristic(start.c, start.r) });

    static const int kDc[4] = { 0, 0, -1, 1 };
    static const int kDr[4] = { -1, 1, 0, 0 };

    bool found = false;
    while (!open.Empty()) {
        CSearchNode cur = open.Pop();
        int curIdx = Index(cur.c, cur.r);
        if (closed[curIdx]) continue;
        closed[curIdx] = true;
        ++m_expanded;

        if (cur.c == goal.c && cur.r == goal.r) {
            found = true;
            break;
        }

        for (int k = 0; k < 4; ++k) {
            int nc = cur.c + kDc[k], nr = cur.r + kDr[k];
            if (!InBounds(nc, nr) || block[nr][nc]) continue;
            int nIdx = Index(nc, nr);
            if (closed[nIdx]) continue;
            float tentative = gScore[curIdx] + 1.0f;
            if (tentative < gScore[nIdx]) {
                gScore[nIdx] = tentative;
                parent[nIdx] = curIdx;
                open.Push(CSearchNode{ nc, nr, tentative, tentative + heuristic(nc, nr) });
            }
        }
    }

    if (!found) return result;

    // 通过 parent 数组回溯出路径，再反转
    for (int idx = Index(goal.c, goal.r); idx != -1; idx = parent[idx]) {
        result.push_back(CGridPos{ idx % m_cols, idx / m_cols });
    }
    std::reverse(result.begin(), result.end());
    m_lastLen = static_cast<int>(result.size());
    return result;
}

} // namespace tb
