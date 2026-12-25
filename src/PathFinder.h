// PathFinder.h - 最短路径算法（A* 算法，模板化的优先队列即最小堆）
#pragma once
#include "Vec2.h"

namespace tb {

// 泛型：最小堆（类模板），用于 A* 算法的开放列表
template <typename T, typename Compare = std::greater<T>>
class CMinHeap {
public:
    bool Empty() const { return m_heap.empty(); }
    size_t Size() const { return m_heap.size(); }
    void Clear() { m_heap.clear(); }

    // 压入元素并上浮：若子节点比父节点更“优先”（Compare(parent, child) 为真）则交换。
    // 默认 Compare = std::greater<T>，即父节点大于子节点时交换，堆顶为最小元素（最小堆）。
    void Push(const T& item) {
        m_heap.push_back(item);
        int i = static_cast<int>(m_heap.size()) - 1;
        while (i > 0) {
            int parent = (i - 1) / 2;
            if (!Compare()(m_heap[parent], m_heap[i])) break;
            std::swap(m_heap[i], m_heap[parent]);
            i = parent;
        }
    }

    // 弹出堆顶并下沉：在左右孩子中选出更“优先”（更小）的一个与当前节点比较
    T Pop() {
        T top = m_heap[0];
        m_heap[0] = m_heap.back();
        m_heap.pop_back();
        int i = 0;
        int n = static_cast<int>(m_heap.size());
        while (true) {
            int l = i * 2 + 1, r = i * 2 + 2, best = i;
            if (l < n && Compare()(m_heap[best], m_heap[l])) best = l;
            if (r < n && Compare()(m_heap[best], m_heap[r])) best = r;
            if (best == i) break;
            std::swap(m_heap[i], m_heap[best]);
            i = best;
        }
        return top;
    }

private:
    std::vector<T> m_heap;
};

// 寻路节点：网格坐标 + 代价
struct CSearchNode {
    int c{ 0 }, r{ 0 };
    float g{ 0.0f };   // 从起点到本格的累计代价
    float f{ 0.0f };   // g + 启发式代价
    // 大于号 => 最小堆
    bool operator>(const CSearchNode& o) const { return f > o.f; }
};

// 最短路径算法类：在可通行网格上计算从起点到终点的最短路径（A*，八方向，禁止穿墙角）
class CPathFinder {
public:
    enum EDir { DirUp = 0, DirDown = 1, DirLeft = 2, DirRight = 3 };

    CPathFinder(int cols, int rows) : m_cols(cols), m_rows(rows) {}

    // block[r][c] 为 true 表示不可通行；返回从 start 到 goal 的格子序列（含起点与终点），无路返回空
    std::vector<CGridPos> FindPath(const std::vector<std::vector<bool>>& block, const CGridPos& start,
                                   const CGridPos& goal);

    // 将相邻移动方向映射为移动方向向量（0=上,1=下,2=左,3=右）
    static CVector2D DirToVector(int dir);

    int ExpandedNodes() const { return m_expanded; }   // 上一次搜索扩展的节点数（性能统计）
    int LastPathLength() const { return m_lastLen; }

private:
    int Index(int c, int r) const { return r * m_cols + c; }
    bool InBounds(int c, int r) const { return c >= 0 && c < m_cols && r >= 0 && r < m_rows; }

    int m_cols, m_rows;
    int m_expanded{ 0 };
    int m_lastLen{ 0 };
};

} // namespace tb
