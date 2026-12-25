// selftest.cpp - 无窗口自测 & 截图工具（复用游戏核心逻辑，用于自动化验证与报告截图）
#include "../src/Game.h"
#include <mmsystem.h>
#include <cstdio>

using namespace tb;

static DWORD g_t = 0;

// 推进 n 帧，每帧 16ms
static void RunFrames(CGame& game, int n) {
    for (int i = 0; i < n; ++i) {
        g_t += 16;
        game.EnterFrame(g_t);
    }
}

static void Snap(CGame& game, const wchar_t* outDir, const wchar_t* name) {
    std::wstring path = std::wstring(outDir) + L"\\" + name;
    bool ok = game.SaveSnapshot(path);
    wprintf(L"  [%s] %ls (%s)\n", game.StepName(), name, ok ? L"ok" : L"FAIL");
}

static int Run(int argc, wchar_t** argv) {
    const wchar_t* outDir = (argc > 1) ? argv[1] : L"snapshots";
    CreateDirectoryW(outDir, nullptr);

    CGame game;
    game.SetFixedSeed(20261224u);
    if (!game.Init()) {
        wprintf(L"init failed\n");
        return 1;
    }
    g_t = GetTickCount();
    game.EnterFrame(g_t);

    // 1. 主菜单（鼠标悬停在“人机大战”上）
    RunFrames(game, 30);
    game.TestSetMouse(POINT{ 480, 390 });
    RunFrames(game, 20);
    Snap(game, outDir, L"01_menu.png");

    // 2. 人机大战准备界面
    game.OnKeyDown('M');
    RunFrames(game, 1);
    game.OnKeyUp('M');
    game.TestSetMouse(POINT{ 480, 650 });
    RunFrames(game, 10);
    Snap(game, outDir, L"02_bot_menu.png");

    // 3. 进入战斗：倒计时
    game.OnKeyDown(VK_RETURN);
    RunFrames(game, 1);
    game.OnKeyUp(VK_RETURN);
    RunFrames(game, 30);
    Snap(game, outDir, L"03_bot_countdown.png");

    // 4. 倒计时结束，战斗开始（电脑开始沿 A* 路径寻路）
    RunFrames(game, 220);
    Snap(game, outDir, L"04_bot_path.png");

    // 5. 玩家开火并移动，等待场上出现子弹（体现连发与寻路中的战斗）
    game.TestSetMouse(POINT{ 760, 200 });
    game.OnKeyDown('D');
    RunFrames(game, 24);
    game.OnKeyUp('D');
    game.OnKeyDown(VK_SPACE);
    int guard = 0;
    while (game.Step() == EGameOne2Bot && game.BulletCount() < 2 && guard < 240) { RunFrames(game, 1); ++guard; }
    RunFrames(game, 4);
    Snap(game, outDir, L"05_bot_battle.png");
    game.OnKeyUp(VK_SPACE);

    // 6. 继续推进，直到分出胜负（最多 90 秒）
    int frames = 0;
    while (game.Step() == EGameOne2Bot && frames < 5600) {
        g_t += 16;
        game.EnterFrame(g_t);
        ++frames;
    }
    wprintf(L"  battle ended after %d extra frames, step=%ls\n", frames, game.StepName());
    RunFrames(game, 20);
    Snap(game, outDir, L"06_bot_end.png");

    // 7. 返回主菜单 -> 双人对战
    game.OnKeyDown(VK_ESCAPE);
    RunFrames(game, 1);
    game.OnKeyUp(VK_ESCAPE);
    RunFrames(game, 5);
    game.SetFixedSeed(777u);
    game.OnKeyDown('S');
    RunFrames(game, 1);
    game.OnKeyUp('S');
    game.OnKeyDown('M');
    RunFrames(game, 1);
    game.OnKeyUp('M');
    game.TestSetMouse(POINT{ 480, 650 });
    RunFrames(game, 10);
    Snap(game, outDir, L"07_pvp_menu.png");

    game.OnKeyDown(VK_RETURN);
    RunFrames(game, 1);
    game.OnKeyUp(VK_RETURN);
    RunFrames(game, 200);
    // 玩家一（蓝方）向右移动并射击；玩家二（黄方）向下移动并射击
    game.TestSetMouse(POINT{ 700, 300 });
    game.OnKeyDown('D');
    game.OnKeyDown(VK_DOWN);
    RunFrames(game, 45);
    game.OnKeyUp('D');
    game.OnKeyUp(VK_DOWN);
    game.OnKeyDown(VK_SPACE);
    game.OnKeyDown(VK_RETURN);
    RunFrames(game, 25);
    game.OnKeyUp(VK_SPACE);
    game.OnKeyUp(VK_RETURN);
    Snap(game, outDir, L"08_pvp_battle.png");

    wprintf(L"done, fps=%d avgLogic=%.2fms\n", game.Fps(), game.AvgLogicMs());
    return 0;
}

int wmain(int argc, wchar_t** argv) {
    Gdiplus::GdiplusStartupInput gdipInput;
    ULONG_PTR gdipToken = 0;
    Gdiplus::GdiplusStartup(&gdipToken, &gdipInput, nullptr);
    timeBeginPeriod(1);

    int ret = Run(argc, argv);   // CGame 在 Run 内部析构（先于 GdiplusShutdown）

    timeEndPeriod(1);
    Gdiplus::GdiplusShutdown(gdipToken);
    return ret;
}
