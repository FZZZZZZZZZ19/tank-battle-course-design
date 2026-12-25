// main.cpp - 程序入口：Win32 窗口注册、GDI+ 初始化、消息循环、定帧驱动游戏循环
#include "Game.h"
#include "resource.h"
#include <mmsystem.h>

using namespace tb;

// 游戏对象（在 wWinMain 中 new/delete，保证先于 GdiplusShutdown 析构）
static CGame* g_pGame = nullptr;

// 窗口过程
LRESULT CALLBACK WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_CREATE: {
            if (g_pGame) {
                g_pGame->SetHandle(hWnd);
                g_pGame->Init();
            }
            return 0;
        }
        case WM_ERASEBKGND:
            return 1; // 由双缓冲绘制，禁止系统擦除背景
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hWnd, &ps);
            if (g_pGame) g_pGame->OnPaint(hdc);
            EndPaint(hWnd, &ps);
            return 0;
        }
        case WM_MOUSEMOVE: {
            POINT pt{ static_cast<short>(LOWORD(lParam)), static_cast<short>(HIWORD(lParam)) };
            if (g_pGame) g_pGame->OnMouseMove(static_cast<UINT>(wParam), pt);
            return 0;
        }
        case WM_LBUTTONDOWN: {
            POINT pt{ static_cast<short>(LOWORD(lParam)), static_cast<short>(HIWORD(lParam)) };
            if (g_pGame) g_pGame->OnLButtonDown(static_cast<UINT>(wParam), pt);
            return 0;
        }
        case WM_LBUTTONUP: {
            POINT pt{ static_cast<short>(LOWORD(lParam)), static_cast<short>(HIWORD(lParam)) };
            if (g_pGame) g_pGame->OnLButtonUp(static_cast<UINT>(wParam), pt);
            return 0;
        }
        case WM_LBUTTONDBLCLK: {
            POINT pt{ static_cast<short>(LOWORD(lParam)), static_cast<short>(HIWORD(lParam)) };
            if (g_pGame) g_pGame->OnLButtonDown(static_cast<UINT>(wParam), pt);
            return 0;
        }
        case WM_KEYDOWN: {
            if (g_pGame) g_pGame->OnKeyDown(static_cast<UINT>(wParam));
            return 0;
        }
        case WM_KEYUP: {
            if (g_pGame) g_pGame->OnKeyUp(static_cast<UINT>(wParam));
            return 0;
        }
        case WM_KILLFOCUS: {
            // 失去焦点时释放所有按键，避免“粘键”
            if (g_pGame) {
                for (int i = 0; i < 256; ++i) g_pGame->OnKeyUp(static_cast<UINT>(i));
                g_pGame->OnLButtonUp(0, POINT{ 0, 0 });
            }
            return 0;
        }
        case WM_DESTROY: {
            PostQuitMessage(0);
            return 0;
        }
    }
    return DefWindowProcW(hWnd, msg, wParam, lParam);
}

// 注册窗口类并创建主窗口（固定客户区大小 960x784）
static HWND CreateMainWindow(HINSTANCE hInst) {
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    // 窗口图标：优先使用内嵌在 exe 中的图标资源，取不到时回退到 res\app.ico 文件
    wc.hIcon = LoadIconW(hInst, MAKEINTRESOURCEW(IDI_APP_ICON));
    if (!wc.hIcon) wc.hIcon = static_cast<HICON>(LoadImageW(hInst, L"res\\app.ico", IMAGE_ICON, 32, 32, LR_LOADFROMFILE));
    wc.hIconSm = static_cast<HICON>(LoadImageW(hInst, MAKEINTRESOURCEW(IDI_APP_ICON), IMAGE_ICON, 16, 16, 0));
    if (!wc.hIconSm) wc.hIconSm = static_cast<HICON>(LoadImageW(hInst, L"res\\app.ico", IMAGE_ICON, 16, 16, LR_LOADFROMFILE));
    wc.hbrBackground = nullptr;
    wc.lpszClassName = L"TankBattleWndClass";
    RegisterClassExW(&wc);

    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    RECT rc{ 0, 0, WINDOW_W, WINDOW_H };
    AdjustWindowRect(&rc, style, FALSE);
    int w = rc.right - rc.left;
    int h = rc.bottom - rc.top;
    int x = (GetSystemMetrics(SM_CXSCREEN) - w) / 2;
    int y = (GetSystemMetrics(SM_CYSCREEN) - h) / 2;

    return CreateWindowExW(0, L"TankBattleWndClass", L"坦克大战", style, x, y, w, h, nullptr, nullptr, hInst, nullptr);
}

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, LPWSTR, int nCmdShow) {
    // 1. 初始化 GDI+（全程序生命周期内有效）
    Gdiplus::GdiplusStartupInput gdipInput;
    ULONG_PTR gdipToken = 0;
    Gdiplus::GdiplusStartup(&gdipToken, &gdipInput, nullptr);

    // 2. 提高系统定时器精度（1ms），保证 60FPS 稳定
    timeBeginPeriod(1);

    // 3. 创建游戏对象与窗口
    g_pGame = new CGame();
    HWND hWnd = CreateMainWindow(hInst);
    if (!hWnd) {
        delete g_pGame;
        g_pGame = nullptr;
        timeEndPeriod(1);
        Gdiplus::GdiplusShutdown(gdipToken);
        return 1;
    }
    ShowWindow(hWnd, nCmdShow);
    UpdateWindow(hWnd);

    // 4. 游戏主循环：定帧步长 16ms（约 60FPS）
    //    空闲时处理消息，到达下一帧时刻时调用 CGame::EnterFrame 更新逻辑并渲染
    const DWORD kFrameMs = 16;
    DWORD nextFrame = timeGetTime();
    bool running = true;
    while (running) {
        MSG msg;
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) {
                running = false;
                break;
            }
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        if (!running) break;

        DWORD now = timeGetTime();
        if (now >= nextFrame) {
            g_pGame->EnterFrame(now);
            nextFrame += kFrameMs;
            // 如果落后超过一帧（如窗口被拖动），丢弃积压避免连续追帧
            if (nextFrame < now) nextFrame = now + kFrameMs;
        } else {
            Sleep(1);   // 让出 CPU，等待下一帧
        }
    }

    // 5. 清理（先释放游戏对象，再关闭 GDI+）
    delete g_pGame;
    g_pGame = nullptr;
    timeEndPeriod(1);
    Gdiplus::GdiplusShutdown(gdipToken);
    return 0;
}
