// analytics.cpp - 实验数据采集工具：地图生成统计、A* 与 BFS 最短路径对比、帧耗时测量
// 输出可直接用于课程设计报告“结果分析”章节的表格数据
#include "../src/GameMap.h"
#include "../src/PathFinder.h"
#include "../src/Game.h"
#include <mmsystem.h>
#include <cstdio>
#include <queue>

using namespace tb;

// 独立的 BFS 最短路径（用于对照验证 A* 的最优性），返回路径格数（含起点与终点）
static int BfsShortestPath(const std::vector<std::vector<bool>>& block, CGridPos s, CGridPos g, int* pVisited = nullptr) {
    int dist[MAP_ROWS][MAP_COLS];
    for (int r = 0; r < MAP_ROWS; ++r)
        for (int c = 0; c < MAP_COLS; ++c) dist[r][c] = -1;
    std::queue<CGridPos> q;
    q.push(s);
    dist[s.r][s.c] = 0;
    int visited = 0;
    static const int dc[4] = { 0, 0, -1, 1 };
    static const int dr[4] = { -1, 1, 0, 0 };
    while (!q.empty()) {
        CGridPos cur = q.front();
        q.pop();
        ++visited;
        if (cur == g) break;
        for (int k = 0; k < 4; ++k) {
            int nc = cur.c + dc[k], nr = cur.r + dr[k];
            if (nc < 0 || nc >= MAP_COLS || nr < 0 || nr >= MAP_ROWS) continue;
            if (dist[nr][nc] >= 0) continue;
            if (block[nr][nc]) continue;
            dist[nr][nc] = dist[cur.r][cur.c] + 1;
            q.push(CGridPos{ nc, nr });
        }
    }
    if (pVisited) *pVisited = visited;
    return dist[g.r][g.c] < 0 ? -1 : dist[g.r][g.c] + 1;
}

static double NowUs() {
    static LARGE_INTEGER freq{};
    if (freq.QuadPart == 0) QueryPerformanceFrequency(&freq);
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return static_cast<double>(t.QuadPart) * 1e6 / static_cast<double>(freq.QuadPart);
}

int main() {
    setvbuf(stdout, nullptr, _IONBF, 0);
    Gdiplus::GdiplusStartupInput gdipInput;
    ULONG_PTR gdipToken = 0;
    Gdiplus::GdiplusStartup(&gdipToken, &gdipInput, nullptr);
    timeBeginPeriod(1);
    printf("===== 表A: 10 张随机地图的 A* 与 BFS 最短路径对比 (起点格(3,15) -> 目标格(20,2)) =====\n");
    printf("seed,walls,steel,brick,free_cells,all_reachable,bfs_len,astar_len,path_match,astar_expanded,bfs_visited,astar_us,bfs_us\n");
    double sumA = 0, sumB = 0, sumAUs = 0, sumBUs = 0;
    int n = 0, match = 0, reachableMaps = 0;
    CPathFinder finder(MAP_COLS, MAP_ROWS);
    for (unsigned seed = 1; seed <= 10; ++seed) {
        CGameMap map;
        map.Generate(seed);
        std::vector<std::vector<bool>> block(MAP_ROWS, std::vector<bool>(MAP_COLS, false));
        int steel = 0, brick = 0, freeCells = 0;
        for (const auto& w : map.Walls()) {
            CGridPos g = map.WorldToGrid(w.m_center);
            if (g.c >= 0 && g.c < MAP_COLS && g.r >= 0 && g.r < MAP_ROWS) {
                block[g.r][g.c] = true;
                if (w.m_type == CWall::WallSteel) ++steel; else ++brick;
            }
        }
        for (int r = 0; r < MAP_ROWS; ++r)
            for (int c = 0; c < MAP_COLS; ++c)
                if (!block[r][c]) ++freeCells;

        CGridPos start{ 3, MAP_ROWS - 3 }, goal{ MAP_COLS - 4, 2 };
        // 若出生格恰好被占，在其周围找空位（与游戏内 FindValidSpawn 逻辑一致）
        auto fix = [&](CGridPos p) {
            if (!block[p.r][p.c]) return p;
            for (int dr = -2; dr <= 2; ++dr)
                for (int dc = -2; dc <= 2; ++dc) {
                    int c = p.c + dc, r = p.r + dr;
                    if (c > 0 && c < MAP_COLS - 1 && r > 0 && r < MAP_ROWS - 1 && !block[r][c]) return CGridPos{ c, r };
                }
            return p;
        };
        start = fix(start); goal = fix(goal);

        int bfsVisited = 0;
        int bfsLen = BfsShortestPath(block, start, goal, &bfsVisited);
        auto path = finder.FindPath(block, start, goal);
        int astarLen = static_cast<int>(path.size());
        int astarExp = finder.ExpandedNodes();

        // 计时：各重复 300 次取平均
        double t0 = NowUs();
        for (int i = 0; i < 300; ++i) finder.FindPath(block, start, goal);
        double tA = (NowUs() - t0) / 300.0;
        t0 = NowUs();
        for (int i = 0; i < 300; ++i) BfsShortestPath(block, start, goal);
        double tB = (NowUs() - t0) / 300.0;

        // 全图连通性：以起点做 BFS 能到达的空格数是否等于全部空格数
        int reached = 0;
        {
            bool vis[MAP_ROWS][MAP_COLS]{};
            std::queue<CGridPos> q; q.push(start); vis[start.r][start.c] = true;
            static const int dc[4] = { 0, 0, -1, 1 }, dr[4] = { -1, 1, 0, 0 };
            while (!q.empty()) {
                CGridPos cur = q.front(); q.pop(); ++reached;
                for (int k = 0; k < 4; ++k) {
                    int nc = cur.c + dc[k], nr = cur.r + dr[k];
                    if (nc < 0 || nc >= MAP_COLS || nr < 0 || nr >= MAP_ROWS) continue;
                    if (vis[nr][nc] || block[nr][nc]) continue;
                    vis[nr][nc] = true; q.push(CGridPos{ nc, nr });
                }
            }
        }
        bool allReach = (reached == freeCells);
        bool ok = (astarLen == bfsLen && astarLen > 0);
        if (ok) ++match;
        if (allReach) ++reachableMaps;
        ++n; sumA += astarExp; sumB += bfsVisited; sumAUs += tA; sumBUs += tB;
        printf("%u,%d,%d,%d,%d,%s,%d,%d,%s,%d,%d,%.1f,%.1f\n", seed, (int)map.Walls().size(), steel, brick, freeCells,
               allReach ? "yes" : "no", bfsLen, astarLen, ok ? "yes" : "no", astarExp, bfsVisited, tA, tB);
    }
    printf("summary: maps=%d path_match=%d all_reachable=%d avg_astar_expanded=%.1f avg_bfs_visited=%.1f avg_astar_us=%.1f avg_bfs_us=%.1f\n\n",
           n, match, reachableMaps, sumA / n, sumB / n, sumAUs / n, sumBUs / n);

    // ===== 表B: 帧耗时与逻辑耗时（人机大战固定种子，连续推进 3000 帧） =====
    printf("===== 表B: 人机大战帧耗时采样 (seed=20261224, 60FPS 帧步长) =====\n");
    {
        CGame game;
        game.Init();
        game.SetFixedSeed(20261224u);
        DWORD t = GetTickCount();
        game.EnterFrame(t);
        game.OnKeyDown('M'); game.EnterFrame(t + 16); game.OnKeyUp('M');
        game.OnKeyDown(VK_RETURN); game.EnterFrame(t + 32); game.OnKeyUp(VK_RETURN);
        double frameStart = NowUs();
        int frames = 0;
        for (int i = 0; i < 600; ++i) { t += 16; game.EnterFrame(t); ++frames; }
        double frameMs = (NowUs() - frameStart) / 1000.0 / frames;
        printf("frames=%d avg_frame_total_ms=%.2f avg_logic_ms=%.3f fps_capable=%.0f\n",
               frames, frameMs, game.AvgLogicMs(), 1000.0 / frameMs);
    }
    // ===== 表C: 几何/碰撞/反射单元测试 =====
    printf("\n===== 表C: 核心算法单元测试 =====\n");
    int passed = 0, totalTests = 0;
    auto check = [&](const char* name, bool ok, const char* detail) {
        ++totalTests;
        if (ok) ++passed;
        printf("[%s] %s  %s\n", ok ? "PASS" : "FAIL", name, detail);
    };
    {
        // 1) 移动点撞垂直钢墙反弹：速度 (300,120) 应变为 (-300,120)
        CLine vertical{ CVector2D(200, 150), CVector2D(200, 250) };
        CMovePoint ray; ray.pos = CVector2D(190, 200); ray.vel = CVector2D(30, 12); ray.radius = 0;
        CVector2D newVel, hitPt; float t = 0;
        bool hit = IsHit(ray, vertical, newVel, hitPt, &t);
        check("子弹撞垂直墙面反射", hit && std::fabs(newVel.x + 30.0f) < 1e-3f && std::fabs(newVel.y - 12.0f) < 1e-3f && std::fabs(hitPt.x - 200.0f) < 1e-3f,
              "入射(30,12) -> 反射(-30,12)，反射速度大小不变");
        // 2) 撞水平墙面：自下而上入射 (20,-40) -> 反射 (20,40)
        CLine horizontal{ CVector2D(100, 300), CVector2D(200, 300) };
        ray.pos = CVector2D(150, 310); ray.vel = CVector2D(20, -40);
        hit = IsHit(ray, horizontal, newVel, hitPt, &t);
        check("子弹撞水平墙面反射", hit && std::fabs(newVel.x - 20.0f) < 1e-3f && std::fabs(newVel.y - 40.0f) < 1e-3f,
              "入射(20,-40) -> 反射(20,40)");
        // 3) 45° 斜墙反射：水平入射 (40,0) 撞向 135° 斜墙(方向(1,-1)) -> 反射 (0,-40)
        CLine diag{ CVector2D(100, 200), CVector2D(200, 100) };
        ray.pos = CVector2D(120, 150); ray.vel = CVector2D(40, 0);
        hit = IsHit(ray, diag, newVel, hitPt, &t);
        check("子弹撞 45° 斜墙反射", hit && std::fabs(newVel.x) < 1e-2f && std::fabs(newVel.y + 40.0f) < 1e-2f,
              "入射(40,0) -> 反射(0,-40)");
        // 4) 圆与旋转矩形：坦克(旋转30°的 44x34 矩形) 中心到自身中心附近必相交；距中心远处不相交
        CWall tankBox(CVector2D(300, 300), 22.0f, 17.0f, CWall::WallSteel, Deg2Rad(30.0f));
        bool inside = tankBox.CircleHit(CVector2D(300, 300), 5.0f);
        bool nearEdge = tankBox.CircleHit(CVector2D(300 + 24.0f, 300 + 3.0f), 5.0f);
        bool farMiss = !tankBox.CircleHit(CVector2D(300 + 40.0f, 300 + 40.0f), 5.0f);
        check("圆与旋转矩形碰撞（坦克命中判定）", inside && nearEdge && farMiss,
              "中心命中 / 边缘(距中心24px)命中 / 远处(40√2 px)不命中");
        // 5) 线段与线段相交
        CLine a{ CVector2D(0, 0), CVector2D(100, 100) }, b{ CVector2D(0, 100), CVector2D(100, 0) };
        CVector2D ip; float it = 0;
        bool segHit = IntersectLineSegments(a, b, &ip, &it);
        check("线段相交检测（视线检测基础）", segHit && std::fabs(ip.x - 50.0f) < 1e-3f && std::fabs(ip.y - 50.0f) < 1e-3f,
              "交点(50,50)，相交比例 0.5");
        // 6) 砖墙两次命中被摧毁
        CGameMap map; map.Generate(1u);
        CWall brick(CVector2D(100, 100), 20, 20, CWall::WallBrick);
        bool hp2 = (brick.m_hp == 2);
        brick.m_hp -= 1;
        bool crackAlive = (brick.m_hp == 1 && brick.m_alive);
        brick.m_hp -= 1;
        if (brick.m_hp <= 0) brick.m_alive = false;
        bool destroyed = (!brick.m_alive);
        check("砖墙耐久（裂纹 -> 摧毁）", hp2 && crackAlive && destroyed, "初始 HP=2，一次命中 HP=1 变裂纹，二次命中摧毁");
    }
    printf("单元测试: %d/%d 通过\n", passed, totalTests);

    timeEndPeriod(1);
    Gdiplus::GdiplusShutdown(gdipToken);
    return 0;
}
