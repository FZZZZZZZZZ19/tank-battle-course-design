// stress.cpp - 帧循环压力测试：连续推进 N 帧（无截图），用于排查稳定性问题
#include "../src/Game.h"
#include <mmsystem.h>
#include <cstdio>

using namespace tb;

static volatile long g_frameNo = 0;
static DWORD WINAPI Watchdog(LPVOID) {
    long last = -1; DWORD lastChange = GetTickCount();
    while (true) {
        Sleep(200);
        long f = g_frameNo;
        if (f != last) { last = f; lastChange = GetTickCount(); }
        else if (GetTickCount() - lastChange > 4000) {
            fprintf(stderr, "[watchdog] stuck at frame %ld\n", f);
            fflush(stderr);
            ExitProcess(2);
        }
    }
}

static int Run(int argc, wchar_t** argv) {
    int total = (argc > 1) ? _wtoi(argv[1]) : 3000;
    CGame game;
    if (!game.Init()) { printf("init failed\n"); return 1; }
    game.SetFixedSeed(20261224u);
    DWORD t = GetTickCount();
    game.EnterFrame(t);
    game.OnKeyDown('M'); game.EnterFrame(t + 16); game.OnKeyUp('M');
    game.OnKeyDown(VK_RETURN); game.EnterFrame(t + 32); game.OnKeyUp(VK_RETURN);
    CreateThread(nullptr, 0, Watchdog, nullptr, 0, nullptr);
    DWORD t0 = GetTickCount();
    for (int i = 0; i < total; ++i) {
        g_frameNo = i;
        t += 16;
        if (i % 500 == 0) { fprintf(stderr, "[stress] %d step=%d wall=%lums\n", i, (int)game.Step(), GetTickCount() - t0); fflush(stderr); }
        game.EnterFrame(t);
        if (game.Step() == EGameOne2BotEnd) {
            fprintf(stderr, "[stress] end at frame %d\n", i);
            game.OnKeyDown('R'); game.EnterFrame(t + 16); game.OnKeyUp('R');
        }
    }
    fprintf(stderr, "[stress] finished %d frames, fps=%d\n", total, game.Fps());
    return 0;
}

int wmain(int argc, wchar_t** argv) {
    Gdiplus::GdiplusStartupInput gdipInput;
    ULONG_PTR gdipToken = 0;
    Gdiplus::GdiplusStartup(&gdipToken, &gdipInput, nullptr);
    timeBeginPeriod(1);
    int ret = Run(argc, argv);
    timeEndPeriod(1);
    Gdiplus::GdiplusShutdown(gdipToken);
    return ret;
}
