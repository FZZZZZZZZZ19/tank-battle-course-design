// Game.h - 游戏核心类：状态机、初始化流程、帧循环、输入处理、渲染调度
#pragma once
#include "GameMap.h"
#include "TankEntry.h"
#include "Bullet.h"
#include "Bot.h"
#include "UI.h"
#include "ResourceManager.h"

namespace tb {

// 粒子 / 火花效果（结构体）
struct CSpark {
    CVector2D pos;
    CVector2D vel;
    float life{ 0.0f };
    float maxLife{ 1.0f };
    float size{ 3.0f };
    Gdiplus::Color color;
};

// 游戏阶段（与课题要求的状态划分一致）
enum EGameType {
    EGameMenu = 0,          // 主菜单：选择对战模式
    EGameOne2BotMenu,       // 人机大战：操作说明与准备
    EGameOne2Bot,           // 人机大战：对战中
    EGameOne2BotEnd,        // 人机大战：结算
    EGameOne2OneMenu,       // 双人对战：操作说明与准备
    EGameOne2One,           // 双人对战：对战中
    EGameOne2OneEnd,        // 双人对战：结算
    EGameTypeCount
};

// 失败/胜利结果
enum EWinner { WinnerNone = -1, WinnerBlue = 0, WinnerRed = 1, WinnerDraw = 2 };

class CGame {
public:
    CGame();
    ~CGame();

    // 程序启动时调用：加载资源、初始化游戏数据并进入主菜单
    bool Init();

    // 设置输出窗口句柄
    void SetHandle(HWND hWnd) { m_hWnd = hWnd; }

    // 进入游戏帧（由主循环定时器调用）：更新逻辑并渲染一帧
    bool EnterFrame(DWORD dwTime);

    // 输入事件
    void OnMouseMove(UINT nFlags, POINT point);
    void OnLButtonDown(UINT nFlags, POINT point);
    void OnLButtonUp(UINT nFlags, POINT point);
    void OnKeyDown(UINT vk);
    void OnKeyUp(UINT vk);
    void OnLButtonDblClk(UINT nFlags, POINT point) { OnLButtonDown(nFlags, point); }

    // 设置当前游戏所处阶段，并根据阶段执行初始化
    void SetStep(EGameType step);
    EGameType Step() const { return m_step; }

    // WM_PAINT 时把后台缓冲区复制到窗口
    void OnPaint(HDC hdc);

    // 当前阶段名称（用于调试与自测输出）
    const wchar_t* StepName() const;

    // 测试用接口（Selftest / 截图工具使用）
    void TestSetKey(UINT vk, bool down) { m_keyDown[vk] = down; }
    void TestSetMouse(POINT pt) { m_mouse = pt; m_mouseInField = true; }
    void SetFixedSeed(unsigned int seed) { m_fixedSeed = seed; m_useFixedSeed = true; }
    int Fps() const { return m_fps; }
    CTankEntry* P1() const { return m_player1; }
    CTankEntry* P2() const { return m_player2; }
    CTankEntry* Bot() const { return m_bot; }
    const CBot& BotAI() const { return m_botAI; }
    const CGameMap& Map() const { return m_map; }
    int BulletCount() const { return static_cast<int>(m_bullets.size()); }
    int TotalBounces() const { return m_totalBounces; }
    int Winner() const { return m_winner; }
    float AvgLogicMs() const { return m_avgLogicMs; }

    // 无窗口渲染（供截图/自测工具调用）：将当前一帧画到指定 Graphics
    void RenderTo(Gdiplus::Graphics& gh);

    // 保存当前画面为 PNG 文件（用 GDI+ 编码器）
    bool SaveSnapshot(const std::wstring& path);

private:
    // ---- 初始化函数组（与 PPT 中的阶段划分一一对应）----
    bool GameInit();
    bool GameInitMenu();
    bool GameInitOne2BotMenu();
    bool GameInitOne2Bot();
    bool GameInitOne2BotEnd();
    bool GameInitOne2OneMenu();
    bool GameInitOne2One();
    bool GameInitOne2OneEnd();

    // 把上述初始化方法放入数组，方便 SetStep 按阶段调用
    bool (CGame::*m_initFunc[EGameTypeCount])() = {
        &CGame::GameInitMenu,
        &CGame::GameInitOne2BotMenu,
        &CGame::GameInitOne2Bot,
        &CGame::GameInitOne2BotEnd,
        &CGame::GameInitOne2OneMenu,
        &CGame::GameInitOne2One,
        &CGame::GameInitOne2OneEnd,
    };

    // ---- 逻辑更新 ----
    void Update(float dt);
    void UpdateMenu(float dt);
    void UpdateBattle(float dt);
    void UpdateSparks(float dt);
    void SpawnSparks(const CVector2D& pos, int count, Gdiplus::Color color, float speedMin, float speedMax);
    void ApplyTankInput(float dt);
    void ResolveTankMotions(const std::vector<CVector2D>& oldPos);
    void CollectBullets();
    void UpdateBullets(float dt);
    void CheckBattleEnd(float dt);

    // ---- 渲染 ----
    void RenderMenu(Gdiplus::Graphics& gh);
    void RenderModeMenu(Gdiplus::Graphics& gh);
    void RenderBattle(Gdiplus::Graphics& gh);
    void RenderEnd(Gdiplus::Graphics& gh);
    void RenderHud(Gdiplus::Graphics& gh);
    void RenderSparks(Gdiplus::Graphics& gh) const;
    void RenderBotPath(Gdiplus::Graphics& gh) const;
    void GameRunDraw(Gdiplus::Graphics& gh);
    void DrawFps(Gdiplus::Graphics& gh, float x, float y);
    void DrawCountdown(Gdiplus::Graphics& gh);

    static bool HitTest(const Gdiplus::RectF& rc, const POINT& pt);

    // ---- 窗口与计时 ----
    HWND m_hWnd{ nullptr };
    // 后台缓冲区：DIB 内存位图（GDI+ 渲染 + BitBlt 快速呈现，双缓冲防止闪烁）
    HDC m_memDC{ nullptr };
    HBITMAP m_dib{ nullptr };
    HBITMAP m_oldBmp{ nullptr };
    void* m_dibBits{ nullptr };
    std::unique_ptr<Gdiplus::Bitmap> m_backBuffer;
    void EnsureBackBuffer();
    std::vector<CSpark> m_menuSparks;
    float m_menuSparkTimer{ 0.0f };
    float m_goFlash{ 0.0f };       // 开局“开战！”提示剩余时间
    CTankEntry* FindTank(int id);
    EGameType m_step{ EGameMenu };
    DWORD m_lastTime{ 0 };
    float m_time{ 0.0f };        // 全局累计时间（秒）
    float m_stepTime{ 0.0f };    // 当前阶段经过的时间
    bool m_hasLast{ false };

    // 帧率与性能统计
    int m_frameCount{ 0 };
    float m_fpsTimer{ 0.0f };
    int m_fps{ 0 };
    float m_logicAccum{ 0.0f };
    int m_logicFrames{ 0 };
    float m_avgLogicMs{ 0.0f };
    float m_avgFrameMs{ 0.0f };
    float m_frameMsAccum{ 0.0f };

    // ---- 输入状态 ----
    bool m_keyDown[256]{};
    POINT m_mouse{ 0, 0 };
    bool m_mouseDown{ false };
    bool m_mouseInField{ false };
    bool m_mouseAim{ false };    // 玩家一是否使用鼠标瞄准
    int m_menuHover{ -1 };       // 当前悬停的菜单项
    int m_menuSelect{ 0 };       // 当前选中的菜单项（键盘）

    // ---- 游戏数据 ----
    CGameMap m_map;
    std::vector<std::unique_ptr<CTankEntry>> m_tankList;   // 拥有所有权（玩家一、玩家二、电脑）
    std::vector<CTankEntry*> m_tanks;                      // 裸指针视图，供遍历
    CTankEntry* m_player1{ nullptr };
    CTankEntry* m_player2{ nullptr };
    CTankEntry* m_bot{ nullptr };
    std::vector<std::unique_ptr<CBullet>> m_bullets;
    std::vector<CSpark> m_sparks;
    CBot m_botAI;

    // 战斗统计
    float m_battleTime{ 0.0f };
    float m_countdown{ 0.0f };     // 开局倒计时（秒）
    float m_endDelay{ 0.0f };      // 分出胜负后等待爆炸播放的时间
    int m_winner{ WinnerNone };
    float m_shakeTime{ 0.0f };     // 屏幕震动剩余时间
    float m_hitFlash{ 0.0f };      // 玩家被击中红屏闪烁
    int m_totalShots{ 0 };
    int m_totalBounces{ 0 };
    int m_totalHits{ 0 };
    int m_totalExplosions{ 0 };
    unsigned int m_battleSeed{ 1 };
    bool m_showBotPath{ true };    // F1 切换：显示电脑寻路路径

    // 固定随机种子（测试/截图时使用）
    bool m_useFixedSeed{ false };
    unsigned int m_fixedSeed{ 1 };

    // 菜单按钮区域（布局见 Game.cpp）
    Gdiplus::RectF m_rcBtnBot{ 240.0f, 330.0f, 480.0f, 118.0f };
    Gdiplus::RectF m_rcBtnPvp{ 240.0f, 478.0f, 480.0f, 118.0f };
    Gdiplus::RectF m_rcEndAgain{ 250.0f, 590.0f, 210.0f, 56.0f };
    Gdiplus::RectF m_rcEndMenu{ 500.0f, 590.0f, 210.0f, 56.0f };
};

} // namespace tb
