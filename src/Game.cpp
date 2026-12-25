// Game.cpp - 游戏核心逻辑与渲染实现
#include "Game.h"

namespace tb {

// 战场世界坐标：以战场左上角为原点，范围 [0,960) x [0,720)
// 窗口客户区坐标：战场向下偏移 HUD_H(64) 像素

CGame::CGame() {
    for (auto& t : m_tanks) t = nullptr;
}

CGame::~CGame() {
    // 先释放引用 DIB 像素内存的 GDI+ 位图，再释放 DIB 与内存 DC
    m_backBuffer.reset();
    if (m_memDC && m_oldBmp) SelectObject(m_memDC, m_oldBmp);
    if (m_dib) DeleteObject(m_dib);
    if (m_memDC) DeleteDC(m_memDC);
    m_memDC = nullptr;
    m_dib = nullptr;
    m_oldBmp = nullptr;
    m_dibBits = nullptr;
}

bool CGame::HitTest(const Gdiplus::RectF& rc, const POINT& pt) {
    return pt.x >= rc.X && pt.x <= rc.X + rc.Width && pt.y >= rc.Y && pt.y <= rc.Y + rc.Height;
}

const wchar_t* CGame::StepName() const {
    switch (m_step) {
        case EGameMenu: return L"主菜单";
        case EGameOne2BotMenu: return L"人机大战-准备";
        case EGameOne2Bot: return L"人机大战";
        case EGameOne2BotEnd: return L"人机大战-结算";
        case EGameOne2OneMenu: return L"双人对战-准备";
        case EGameOne2One: return L"双人对战";
        case EGameOne2OneEnd: return L"双人对战-结算";
        default: return L"未知";
    }
}

CTankEntry* CGame::FindTank(int id) {
    for (auto* t : m_tanks)
        if (t && t->m_id == id) return t;
    return nullptr;
}

// ============================================================================
// 阶段切换与初始化
// ============================================================================
void CGame::SetStep(EGameType step) {
    m_step = step;
    m_stepTime = 0.0f;
    m_menuHover = -1;
    m_menuSelect = 0;
    // 根据阶段调用对应的初始化方法
    if (m_initFunc[step]) (this->*m_initFunc[step])();
}

bool CGame::Init() {
    m_avgLogicMs = 0.0f;
    m_logicAccum = 0.0f;
    m_logicFrames = 0;
    m_fps = 0;
    m_frameCount = 0;
    m_fpsTimer = 0.0f;
    for (int i = 0; i < 256; ++i) m_keyDown[i] = false;
    m_mouseDown = false;
    // 加载贴图资源（资源目录默认为可执行文件同级的 res\）
    if (!CResourceManager::Instance().LoadAll()) return false;
    return GameInit();
}

bool CGame::GameInit() {
    return GameInitMenu();
}

bool CGame::GameInitMenu() {
    m_tankList.clear();
    m_tanks.clear();
    m_player1 = m_player2 = m_bot = nullptr;
    m_bullets.clear();
    m_sparks.clear();
    m_map.Clear();
    m_menuSparks.clear();
    m_menuSparkTimer = 0.0f;
    m_winner = WinnerNone;
    m_countdown = 0.0f;
    m_battleTime = 0.0f;
    m_goFlash = 0.0f;
    m_botAI.Reset();
    return true;
}

bool CGame::GameInitOne2BotMenu() {
    m_menuSparks.clear();
    return true;
}

bool CGame::GameInitOne2OneMenu() {
    m_menuSparks.clear();
    return true;
}

// 在寻路阻挡网格之外，寻找一个不与墙、其他坦克重叠的合法出生点
static CVector2D FindValidSpawn(const CGameMap& map, const std::vector<CTankEntry*>& tanks, const CGridPos& preferred,
                                float radius) {
    CVector2D p = map.GridToWorld(preferred);
    bool ok = !map.IsCircleBlocked(p, radius);
    for (auto* t : tanks) {
        if (t && (t->Position() - p).Length() < radius * 2.0f + 2.0f) ok = false;
    }
    if (ok) return p;
    // 在出生点周围一圈内搜索空格
    for (int dr = -2; dr <= 2; ++dr) {
        for (int dc = -2; dc <= 2; ++dc) {
            int c = preferred.c + dc, r = preferred.r + dr;
            if (c <= 0 || c >= MAP_COLS - 1 || r <= 0 || r >= MAP_ROWS - 1) continue;
            CVector2D q = map.GridToWorld(CGridPos{ c, r });
            if (map.IsCircleBlocked(q, radius)) continue;
            bool free = true;
            for (auto* t : tanks) {
                if (t && (t->Position() - q).Length() < radius * 2.0f + 2.0f) free = false;
            }
            if (free) return q;
        }
    }
    return p;
}

bool CGame::GameInitOne2Bot() {
    m_tankList.clear();
    m_tanks.clear();
    m_bullets.clear();
    m_sparks.clear();
    m_winner = WinnerNone;
    m_battleTime = 0.0f;
    m_endDelay = 0.0f;
    m_totalShots = m_totalBounces = m_totalHits = m_totalExplosions = 0;
    m_countdown = 3.0f;
    m_goFlash = 0.0f;
    m_hitFlash = 0.0f;
    m_shakeTime = 0.0f;

    // 1. 随机生成地图（种子：固定种子或当前时间）
    unsigned int seed = m_useFixedSeed ? m_fixedSeed : static_cast<unsigned int>(GetTickCount());
    m_battleSeed = seed;
    m_map.Generate(seed);

    // 2. 创建玩家一与电脑坦克
    m_tankList.push_back(std::make_unique<CTankEntry>(0, CTankEntry::OwnerPlayer1, L"玩家一", L"tank_player1.png"));
    m_tankList.push_back(std::make_unique<CTankEntry>(1, CTankEntry::OwnerBot, L"电脑", L"tank_bot.png"));
    m_player1 = m_tankList[0].get();
    m_bot = m_tankList[1].get();
    m_player2 = nullptr;
    m_tanks = { m_player1, m_bot };

    // 3. 初始化位置：玩家一位于左下角堡垒，电脑位于右上角堡垒
    m_player1->ResetPose(FindValidSpawn(m_map, m_tanks, CGridPos{ 3, MAP_ROWS - 3 }, m_player1->m_radius), 0.0f, 0.0f);
    // 把玩家一自身从占位检测中排除后，为电脑寻找出生点
    std::vector<CTankEntry*> placed = { m_player1 };
    m_bot->ResetPose(FindValidSpawn(m_map, placed, CGridPos{ MAP_COLS - 4, 2 }, m_bot->m_radius), kPi, kPi);
    m_botAI.Reset();
    return true;
}

bool CGame::GameInitOne2One() {
    m_tankList.clear();
    m_tanks.clear();
    m_bullets.clear();
    m_sparks.clear();
    m_winner = WinnerNone;
    m_battleTime = 0.0f;
    m_endDelay = 0.0f;
    m_totalShots = m_totalBounces = m_totalHits = m_totalExplosions = 0;
    m_countdown = 3.0f;
    m_goFlash = 0.0f;
    m_hitFlash = 0.0f;
    m_shakeTime = 0.0f;

    unsigned int seed = m_useFixedSeed ? m_fixedSeed : static_cast<unsigned int>(GetTickCount());
    m_battleSeed = seed;
    m_map.Generate(seed);

    m_tankList.push_back(std::make_unique<CTankEntry>(0, CTankEntry::OwnerPlayer1, L"玩家一", L"tank_player1.png"));
    m_tankList.push_back(std::make_unique<CTankEntry>(1, CTankEntry::OwnerPlayer2, L"玩家二", L"tank_player2.png"));
    m_player1 = m_tankList[0].get();
    m_player2 = m_tankList[1].get();
    m_bot = nullptr;
    m_tanks = { m_player1, m_player2 };

    m_player1->ResetPose(FindValidSpawn(m_map, m_tanks, CGridPos{ 3, MAP_ROWS - 3 }, m_player1->m_radius), 0.0f, 0.0f);
    std::vector<CTankEntry*> placed = { m_player1 };
    m_player2->ResetPose(FindValidSpawn(m_map, placed, CGridPos{ MAP_COLS - 4, 2 }, m_player2->m_radius), kPi, kPi);
    return true;
}

bool CGame::GameInitOne2BotEnd() {
    return true;
}

bool CGame::GameInitOne2OneEnd() {
    return true;
}

// ============================================================================
// 输入事件
// ============================================================================
void CGame::OnMouseMove(UINT /*nFlags*/, POINT point) {
    m_mouse = point;
    m_mouseInField = (point.y >= HUD_H && point.y < WINDOW_H);
}

void CGame::OnLButtonDown(UINT /*nFlags*/, POINT point) {
    m_mouse = point;
    m_mouseDown = true;
    // 菜单阶段：点击按钮直接触发
    if (m_step == EGameMenu) {
        if (HitTest(m_rcBtnBot, point)) {
            m_menuSelect = 0;
            m_mouseDown = false;
            SetStep(EGameOne2BotMenu);
        } else if (HitTest(m_rcBtnPvp, point)) {
            m_menuSelect = 1;
            m_mouseDown = false;
            SetStep(EGameOne2OneMenu);
        }
    } else if (m_step == EGameOne2BotMenu || m_step == EGameOne2OneMenu) {
        // 点击“开始战斗”按钮
        Gdiplus::RectF startBtn(330.0f, 622.0f, 300.0f, 62.0f);
        if (HitTest(startBtn, point)) {
            m_mouseDown = false;
            SetStep(m_step == EGameOne2BotMenu ? EGameOne2Bot : EGameOne2One);
        }
    } else if (m_step == EGameOne2BotEnd || m_step == EGameOne2OneEnd) {
        if (HitTest(m_rcEndAgain, point)) {
            m_mouseDown = false;
            SetStep(m_step == EGameOne2BotEnd ? EGameOne2Bot : EGameOne2One);
        } else if (HitTest(m_rcEndMenu, point)) {
            m_mouseDown = false;
            SetStep(EGameMenu);
        }
    } else if (m_step == EGameOne2Bot || m_step == EGameOne2One) {
        // 战斗中左键开火（由 Update 读取 m_mouseDown）
    }
}

void CGame::OnLButtonUp(UINT /*nFlags*/, POINT point) {
    m_mouse = point;
    m_mouseDown = false;
}

void CGame::OnKeyDown(UINT vk) {
    if (vk < 256) m_keyDown[vk] = true;
}

void CGame::OnKeyUp(UINT vk) {
    if (vk < 256) m_keyDown[vk] = false;
}

// ============================================================================
// 帧更新
// ============================================================================
bool CGame::EnterFrame(DWORD dwTime) {
    static LARGE_INTEGER s_qf{};
    if (s_qf.QuadPart == 0) QueryPerformanceFrequency(&s_qf);
    LARGE_INTEGER fwStart, fwEnd;
    QueryPerformanceCounter(&fwStart);
    DWORD now = dwTime ? dwTime : GetTickCount();
    float dt = 0.0f;
    if (!m_hasLast) {
        m_hasLast = true;
        dt = 1.0f / 60.0f;
    } else {
        dt = static_cast<float>(now - m_lastTime) / 1000.0f;
        if (dt < 0.0f) dt = 0.0f;
        if (dt > 0.05f) dt = 0.05f;   // 防止卡顿导致穿透
    }
    m_lastTime = now;

    // 逻辑计时（高精度计数器，单位：毫秒）
    static LARGE_INTEGER s_freq{};
    if (s_freq.QuadPart == 0) QueryPerformanceFrequency(&s_freq);
    LARGE_INTEGER logicStart, logicEnd;
    QueryPerformanceCounter(&logicStart);
    Update(dt);
    QueryPerformanceCounter(&logicEnd);
    m_logicAccum += static_cast<float>(logicEnd.QuadPart - logicStart.QuadPart) * 1000.0f / static_cast<float>(s_freq.QuadPart);
    ++m_logicFrames;
    if (m_logicFrames >= 60) {
        m_avgLogicMs = m_logicAccum / static_cast<float>(m_logicFrames);
        m_logicAccum = 0.0f;
        m_logicFrames = 0;
    }

    // 帧率统计（每 0.5 秒刷新一次）
    ++m_frameCount;
    m_fpsTimer += dt;
    if (m_fpsTimer >= 0.5f) {
        m_fps = static_cast<int>(m_frameCount / m_fpsTimer + 0.5f);
        m_frameCount = 0;
        m_fpsTimer = 0.0f;
    }

    // 渲染到后台缓冲区（GDI+ 内存位图，双缓冲）
    EnsureBackBuffer();
    if (m_backBuffer) {
        {
            Gdiplus::Graphics gh(m_backBuffer.get());
            gh.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
            gh.SetTextRenderingHint(Gdiplus::TextRenderingHintAntiAlias);
            // 贴图均为 1:1 像素绘制，采用最近邻插值速度最快；需要缩放/旋转的个别绘制在调用处单独切换
            gh.SetInterpolationMode(Gdiplus::InterpolationModeNearestNeighbor);
            gh.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
            RenderTo(gh);
        } // Graphics 析构时完成绘制刷新
        // 用 BitBlt 把后台 DIB 内容快速拷贝到窗口（比 GDI+ DrawImage 到屏幕 DC 快得多）
        if (m_hWnd && m_memDC) {
            HDC hdc = GetDC(m_hWnd);
            if (hdc) {
                BitBlt(hdc, 0, 0, WINDOW_W, WINDOW_H, m_memDC, 0, 0, SRCCOPY);
                ReleaseDC(m_hWnd, hdc);
            }
        }
    }
    QueryPerformanceCounter(&fwEnd);
    m_frameMsAccum += static_cast<float>(fwEnd.QuadPart - fwStart.QuadPart) * 1000.0f / static_cast<float>(s_qf.QuadPart);
    static int s_fwCount = 0;
    if (++s_fwCount >= 30) {
        m_avgFrameMs = m_frameMsAccum / static_cast<float>(s_fwCount);
        m_frameMsAccum = 0.0f;
        s_fwCount = 0;
    }
    return true;
}

void CGame::EnsureBackBuffer() {
    if (m_backBuffer) return;
    // 创建 32 位 DIB 内存位图作为后台缓冲区，GDI+ 直接渲染到其像素内存
    HDC screen = GetDC(nullptr);
    m_memDC = CreateCompatibleDC(screen);
    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = WINDOW_W;
    bmi.bmiHeader.biHeight = -WINDOW_H;   // 自顶向下
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;
    m_dib = CreateDIBSection(screen, &bmi, DIB_RGB_COLORS, &m_dibBits, nullptr, 0);
    ReleaseDC(nullptr, screen);
    if (!m_dib || !m_dibBits) return;
    m_oldBmp = static_cast<HBITMAP>(SelectObject(m_memDC, m_dib));
    m_backBuffer = std::make_unique<Gdiplus::Bitmap>(WINDOW_W, WINDOW_H, WINDOW_W * 4, PixelFormat32bppPARGB,
                                                     static_cast<BYTE*>(m_dibBits));
}

void CGame::OnPaint(HDC hdc) {
    if (m_memDC) {
        BitBlt(hdc, 0, 0, WINDOW_W, WINDOW_H, m_memDC, 0, 0, SRCCOPY);
    } else {
        RECT rc;
        GetClientRect(m_hWnd, &rc);
        FillRect(hdc, &rc, static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH)));
    }
}

void CGame::Update(float dt) {
    m_time += dt;
    m_stepTime += dt;
    if (m_goFlash > 0.0f) m_goFlash -= dt;
    if (m_hitFlash > 0.0f) m_hitFlash -= dt;
    if (m_shakeTime > 0.0f) m_shakeTime -= dt;
    UpdateSparks(dt);

    switch (m_step) {
        case EGameMenu: UpdateMenu(dt); break;
        case EGameOne2BotMenu:
        case EGameOne2OneMenu:
        case EGameOne2BotEnd:
        case EGameOne2OneEnd:
            // 菜单类阶段：处理键盘确认
            if (m_step == EGameOne2BotMenu || m_step == EGameOne2OneMenu) {
                if (m_keyDown[VK_RETURN] || m_keyDown['M']) {
                    m_keyDown[VK_RETURN] = false;
                    m_keyDown['M'] = false;
                    SetStep(m_step == EGameOne2BotMenu ? EGameOne2Bot : EGameOne2One);
                }
            } else {
                if (m_keyDown[VK_RETURN] || m_keyDown['R']) {
                    m_keyDown[VK_RETURN] = false;
                    m_keyDown['R'] = false;
                    SetStep(m_step == EGameOne2BotEnd ? EGameOne2Bot : EGameOne2One);
                }
                if (m_keyDown[VK_ESCAPE]) {
                    m_keyDown[VK_ESCAPE] = false;
                    SetStep(EGameMenu);
                }
            }
            if (m_keyDown[VK_ESCAPE] && (m_step == EGameOne2BotMenu || m_step == EGameOne2OneMenu)) {
                m_keyDown[VK_ESCAPE] = false;
                SetStep(EGameMenu);
            }
            break;
        case EGameOne2Bot:
        case EGameOne2One: UpdateBattle(dt); break;
        default: break;
    }
}

void CGame::UpdateMenu(float dt) {
    // 菜单背景漂浮粒子
    m_menuSparkTimer -= dt;
    if (m_menuSparkTimer <= 0.0f) {
        m_menuSparkTimer = 0.08f;
        CSpark s;
        s.pos = CVector2D(static_cast<float>(rand() % WINDOW_W), static_cast<float>(WINDOW_H + 10));
        s.vel = CVector2D(static_cast<float>(rand() % 30 - 15), -20.0f - static_cast<float>(rand() % 45));
        s.maxLife = s.life = 4.0f + static_cast<float>(rand() % 40) / 10.0f;
        s.size = 1.5f + static_cast<float>(rand() % 20) / 10.0f;
        s.color = Gdiplus::Color(255, rand() % 2 ? 56 : 125, rand() % 2 ? 189 : 211, 248);
        m_menuSparks.push_back(s);
    }
    for (auto it = m_menuSparks.begin(); it != m_menuSparks.end();) {
        it->pos += it->vel * dt;
        it->life -= dt;
        if (it->life <= 0.0f) it = m_menuSparks.erase(it);
        else ++it;
    }

    // 鼠标悬停
    m_menuHover = -1;
    if (HitTest(m_rcBtnBot, m_mouse)) m_menuHover = 0;
    else if (HitTest(m_rcBtnPvp, m_mouse)) m_menuHover = 1;
    if (m_menuHover >= 0) m_menuSelect = m_menuHover;

    // 键盘选择（两项之间切换）
    if (m_keyDown[VK_UP] || m_keyDown['W'] || m_keyDown[VK_DOWN] || m_keyDown['S']) {
        m_keyDown[VK_UP] = false;
        m_keyDown['W'] = false;
        m_keyDown[VK_DOWN] = false;
        m_keyDown['S'] = false;
        m_menuSelect = 1 - m_menuSelect;
    }
    if (m_keyDown[VK_RETURN] || m_keyDown['M'] || m_keyDown[VK_SPACE]) {
        m_keyDown[VK_RETURN] = false;
        m_keyDown['M'] = false;
        m_keyDown[VK_SPACE] = false;
        SetStep(m_menuSelect == 0 ? EGameOne2BotMenu : EGameOne2OneMenu);
    }
}

void CGame::UpdateSparks(float dt) {
    for (auto it = m_sparks.begin(); it != m_sparks.end();) {
        it->pos += it->vel * dt;
        it->vel = it->vel * (1.0f - 2.2f * dt);
        it->life -= dt;
        if (it->life <= 0.0f) it = m_sparks.erase(it);
        else ++it;
    }
}

void CGame::RenderSparks(Gdiplus::Graphics& gh) const {
    for (const auto& s : m_sparks) {
        float k = ClampF(s.life / s.maxLife, 0.0f, 1.0f);
        Gdiplus::Color c(static_cast<BYTE>(ClampF(s.color.GetA() * k, 0.0f, 255.0f)), s.color.GetR(), s.color.GetG(), s.color.GetB());
        Gdiplus::SolidBrush br(c);
        float r = s.size * (0.4f + 0.6f * k);
        gh.FillEllipse(&br, s.pos.x - r, s.pos.y - r, r * 2.0f, r * 2.0f);
    }
}

void CGame::SpawnSparks(const CVector2D& pos, int count, Gdiplus::Color color, float speedMin, float speedMax) {
    for (int i = 0; i < count; ++i) {
        float ang = static_cast<float>(rand() % 360) * kPi / 180.0f;
        float sp = speedMin + static_cast<float>(rand() % 1000) / 1000.0f * (speedMax - speedMin);
        CSpark s;
        s.pos = pos;
        s.vel = CVector2D(std::cos(ang), std::sin(ang)) * sp;
        s.maxLife = s.life = 0.25f + static_cast<float>(rand() % 40) / 100.0f;
        s.size = 1.5f + static_cast<float>(rand() % 30) / 10.0f;
        s.color = color;
        m_sparks.push_back(s);
    }
}

void CGame::ApplyTankInput(float /*dt*/) {
    auto pressed = [&](int vk) { return m_keyDown[vk] != 0; };
    // 把鼠标位置转换为战场坐标
    CVector2D mouseWorld(static_cast<float>(m_mouse.x), static_cast<float>(m_mouse.y - HUD_H));
    bool mouseValid = m_mouseInField;

    // ---- 玩家一：WASD 移动，鼠标瞄准，鼠标左键 / 空格 开火 ----
    if (m_player1 && !m_player1->IsDead()) {
        CVector2D dir(0.0f, 0.0f);
        if (pressed('W')) dir.y -= 1.0f;
        if (pressed('S')) dir.y += 1.0f;
        if (pressed('A')) dir.x -= 1.0f;
        if (pressed('D')) dir.x += 1.0f;
        m_player1->SetMoveDir(dir);

        if (mouseValid) {
            CVector2D d = mouseWorld - m_player1->Position();
            m_player1->SetTurretAngle(d.Angle());
        } else if (dir.LengthSq() > 1e-4f) {
            m_player1->SetTurretAngle(dir.Angle());
        }
        bool fire = m_mouseDown || pressed(VK_SPACE) || pressed(VK_LBUTTON);
        m_player1->SetWantFire(fire && m_countdown <= 0.0f);
    }

    // ---- 玩家二：方向键移动，炮塔朝移动方向，回车 / 右 Shift / 小键盘 0 开火 ----
    if (m_player2 && !m_player2->IsDead()) {
        CVector2D dir(0.0f, 0.0f);
        if (pressed(VK_UP)) dir.y -= 1.0f;
        if (pressed(VK_DOWN)) dir.y += 1.0f;
        if (pressed(VK_LEFT)) dir.x -= 1.0f;
        if (pressed(VK_RIGHT)) dir.x += 1.0f;
        m_player2->SetMoveDir(dir);
        if (dir.LengthSq() > 1e-4f) m_player2->SetTurretAngle(dir.Angle());
        bool fire = pressed(VK_RCONTROL) || pressed(VK_RETURN) || pressed(VK_NUMPAD0) || pressed(VK_RSHIFT);
        m_player2->SetWantFire(fire && m_countdown <= 0.0f);
    }

    // ---- 战斗中的通用按键：F1 切换路径显示，Esc 返回主菜单 ----
    if (pressed(VK_F1)) {
        m_keyDown[VK_F1] = false;
        m_showBotPath = !m_showBotPath;
    }
    if (pressed(VK_ESCAPE)) {
        m_keyDown[VK_ESCAPE] = false;
        SetStep(EGameMenu);
    }
}

void CGame::ResolveTankMotions(const std::vector<CVector2D>& oldPos) {
    // 1. 墙体阻挡：若新位置与墙相交则退回旧位置
    for (size_t i = 0; i < m_tanks.size(); ++i) {
        CTankEntry* t = m_tanks[i];
        if (!t || t->IsDead()) continue;
        if (m_map.IsHitTheWall(*t, t->Position())) {
            t->SetPosition(oldPos[i]);
        }
    }
    // 2. 坦克之间互斥：两圆相交时各退一半重叠量，若仍相交则退回旧位置
    for (size_t i = 0; i < m_tanks.size(); ++i) {
        for (size_t j = i + 1; j < m_tanks.size(); ++j) {
            CTankEntry* a = m_tanks[i];
            CTankEntry* b = m_tanks[j];
            if (!a || !b || a->IsDead() || b->IsDead()) continue;
            CVector2D d = b->Position() - a->Position();
            float minDist = a->m_radius + b->m_radius;
            float len = d.Length();
            if (len < minDist) {
                if (len < 1e-3f) {
                    a->SetPosition(oldPos[i]);
                    b->SetPosition(oldPos[j]);
                } else {
                    CVector2D n = d / len;
                    float overlap = minDist - len;
                    // 简化：谁移动了谁退回，避免互相“抖动”
                    if ((a->Position() - oldPos[i]).LengthSq() > 1e-4f && (b->Position() - oldPos[j]).LengthSq() <= 1e-4f) {
                        a->SetPosition(a->Position() - n * overlap);
                        if (m_map.IsHitTheWall(*a, a->Position())) a->SetPosition(oldPos[i]);
                    } else if ((b->Position() - oldPos[j]).LengthSq() > 1e-4f && (a->Position() - oldPos[i]).LengthSq() <= 1e-4f) {
                        b->SetPosition(b->Position() + n * overlap);
                        if (m_map.IsHitTheWall(*b, b->Position())) b->SetPosition(oldPos[j]);
                    } else {
                        a->SetPosition(a->Position() - n * (overlap * 0.5f));
                        b->SetPosition(b->Position() + n * (overlap * 0.5f));
                        if (m_map.IsHitTheWall(*a, a->Position())) a->SetPosition(oldPos[i]);
                        if (m_map.IsHitTheWall(*b, b->Position())) b->SetPosition(oldPos[j]);
                    }
                }
            }
        }
    }
}

void CGame::CollectBullets() {
    for (auto* t : m_tanks) {
        if (!t) continue;
        auto muzzles = t->TakePendingBullets();
        if (muzzles.empty()) continue;
        // 统计持有者当前在场子弹数，超过弹药上限则忽略新发射
        for (size_t k = 0; k < muzzles.size(); ++k) {
            int owned = 0;
            for (const auto& b : m_bullets)
                if (b->m_ownerId == t->m_id && b->IsAlive()) ++owned;
            if (owned >= t->m_ammo) continue;
            CVector2D dir(std::cos(t->TurretAngle()), std::sin(t->TurretAngle()));
            CVector2D start = muzzles[k] + dir * 4.0f;
            // 炮口若已顶进墙里，避免子弹卡在墙内：稍微向后收
            if (m_map.IsCircleBlocked(start, 5.0f)) start = t->Position() + dir * (t->m_radius + 6.0f);
            // 子弹初速度叠加坦克移动速度分量的一部分（手感更自然）
            CVector2D vel = dir * t->m_bulletSpeed;
            m_bullets.push_back(std::make_unique<CBullet>(start, vel, t->m_id, t->m_team));
            ++m_totalShots;
            SpawnSparks(start, 4, Gdiplus::Color(255, 255, 220, 130), 40.0f, 120.0f);
        }
    }
}

void CGame::UpdateBullets(float dt) {
    // 1. 子弹两两碰撞（撞击子弹功能）：圆与圆相交则同归于尽
    for (size_t i = 0; i < m_bullets.size(); ++i) {
        for (size_t j = i + 1; j < m_bullets.size(); ++j) {
            CBullet* a = m_bullets[i].get();
            CBullet* b = m_bullets[j].get();
            if (!a->IsAlive() || !b->IsAlive()) continue;
            if ((a->m_pos - b->m_pos).Length() <= a->m_radius + b->m_radius) {
                a->SetAlive(false);
                b->SetAlive(false);
                SpawnSparks((a->m_pos + b->m_pos) * 0.5f, 10, Gdiplus::Color(255, 255, 200, 90), 60.0f, 220.0f);
            }
        }
    }

    // 2. 逐颗子弹推进、撞墙反弹、命中坦克
    for (auto& up : m_bullets) {
        CBullet* blt = up.get();
        if (!blt->IsAlive()) continue;

        blt->m_step = blt->m_vel * dt;
        blt->Advance(dt);

        // 越界保护（正常情况下边界钢墙会挡住）
        if (blt->m_pos.x < 0.0f || blt->m_pos.x > FIELD_W || blt->m_pos.y < 0.0f || blt->m_pos.y > FIELD_H) {
            blt->SetAlive(false);
            continue;
        }
        if (blt->m_age > 12.0f || blt->m_bounces > 12) {
            blt->SetAlive(false);
            continue;
        }

        // ---- 圆与线段（旋转矩形四边）碰撞检测：撞墙 ----
        // 循环处理同一帧内多次反弹
        for (int iter = 0; iter < 3; ++iter) {
            CVector2D hitPt, newVel;
            float delay = 0.0f;
            int wallIdx = m_map.GetHitWallInfo(*blt, &hitPt, &newVel, &delay);
            if (wallIdx < 0) break;

            CWall& wall = m_map.Walls()[wallIdx];
            // 把子弹移动到碰撞点
            blt->m_pos = hitPt;
            SpawnSparks(hitPt, 6, Gdiplus::Color(255, 255, 210, 140), 50.0f, 170.0f);

            if (wall.m_type == CWall::WallBrick) {
                // 砖墙：受到伤害 -> 变裂纹 -> 被摧毁；子弹被砖墙吸收
                wall.m_hp -= 1;
                SpawnSparks(hitPt, 10, Gdiplus::Color(255, 210, 110, 60), 60.0f, 200.0f);
                if (wall.m_hp <= 0) {
                    wall.m_alive = false;
                    SpawnSparks(wall.m_center, 18, Gdiplus::Color(255, 180, 92, 48), 60.0f, 260.0f);
                }
                blt->SetAlive(false);
                break;
            }

            // 钢墙：子弹反弹
            blt->m_bounces++;
            ++m_totalBounces;
            CVector2D dir = newVel.Normalized();
            blt->m_vel = newVel;
            float remain = 1.0f - delay;
            if (remain < 0.0f) remain = 0.0f;
            blt->m_step = newVel * dt * remain;
            // 沿法线方向推离墙面 0.6 像素，避免重复检测到同一次碰撞
            blt->m_pos += dir * 0.6f;
            if (iter == 2) {
                // 极端情况（夹角内）直接结束
                blt->Advance(0.0f);
            }
        }
        if (!blt->IsAlive()) continue;

        // ---- 子弹与坦克碰撞：圆与圆是否相交（线段到圆心距离 <= 半径和） ----
        CVector2D segA = blt->m_pos - blt->m_step;
        CVector2D segB = blt->m_pos;
        for (auto* t : m_tanks) {
            if (!t || t->IsDead()) continue;
            // 未反弹的子弹不会击中发射者自己；反弹后的子弹可以打爆自己的坦克
            if (t->m_id == blt->m_ownerId && blt->m_bounces == 0) continue;
            float dist = DistancePointToSegment(t->Position(), segA, segB);
            if (dist <= t->m_radius + blt->m_radius) {
                blt->SetAlive(false);
                ++m_totalHits;
                t->TakeHit(blt->m_ownerId);
                // 击杀统计
                CTankEntry* shooter = FindTank(blt->m_ownerId);
                if (shooter && shooter != t) shooter->m_kills++;
                ++m_totalExplosions;
                SpawnSparks(t->Position(), 36, Gdiplus::Color(255, 255, 150, 60), 80.0f, 380.0f);
                SpawnSparks(t->Position(), 16, Gdiplus::Color(255, 255, 240, 200), 60.0f, 240.0f);
                m_shakeTime = 0.35f;
                if (t == m_player1) m_hitFlash = 0.35f;
                break;
            }
        }
    }

    // 3. 清理死亡子弹
    m_bullets.erase(std::remove_if(m_bullets.begin(), m_bullets.end(),
                                   [](const std::unique_ptr<CBullet>& b) { return !b->IsAlive(); }),
                    m_bullets.end());
}

void CGame::CheckBattleEnd(float dt) {
    // 已经判定出结果：等待爆炸动画播放完再进入结算
    if (m_winner != WinnerNone) {
        m_endDelay -= dt;
        if (m_endDelay <= 0.0f) {
            SetStep((m_step == EGameOne2Bot) ? EGameOne2BotEnd : EGameOne2OneEnd);
        }
        return;
    }
    bool p1Dead = !m_player1 || m_player1->IsDead();
    if (m_player2) {
        bool p2Dead = m_player2->IsDead();
        if (p1Dead && p2Dead) { m_winner = WinnerDraw; m_endDelay = 0.85f; }
        else if (p1Dead) { m_winner = WinnerRed; m_endDelay = 0.85f; }
        else if (p2Dead) { m_winner = WinnerBlue; m_endDelay = 0.85f; }
    } else if (m_bot) {
        bool botDead = m_bot->IsDead();
        if (p1Dead && botDead) { m_winner = WinnerDraw; m_endDelay = 0.85f; }
        else if (p1Dead) { m_winner = WinnerRed; m_endDelay = 0.85f; }
        else if (botDead) { m_winner = WinnerBlue; m_endDelay = 0.85f; }
    }
}

void CGame::UpdateBattle(float dt) {
    // 开局倒计时期间只允许转动炮塔
    if (m_countdown > 0.0f) {
        m_countdown -= dt;
        if (m_countdown <= 0.0f) {
            m_countdown = 0.0f;
            m_goFlash = 0.9f;
        }
        ApplyTankInput(dt);
        for (auto* t : m_tanks) {
            if (t && !t->IsDead()) t->SetMoveDir(CVector2D(0.0f, 0.0f));
        }
        return;
    }
    m_battleTime += dt;

    // 1. 收集玩家输入
    ApplyTankInput(dt);

    // 2. 电脑 AI 决策（自动寻路、瞄准、开火）
    if (m_bot && !m_bot->IsDead() && m_countdown <= 0.0f) {
        m_botAI.m_showPath = m_showBotPath;
        m_botAI.Update(dt, m_map, m_tanks, *m_bot);
    }

    // 3. 记录旧位置并更新坦克（移动、炮塔转动、开火冷却）
    std::vector<CVector2D> oldPos;
    oldPos.reserve(m_tanks.size());
    for (auto* t : m_tanks) oldPos.push_back(t ? t->Position() : CVector2D());
    for (auto* t : m_tanks)
        if (t) t->Update(dt);

    // 4. 碰撞修正（墙、坦克相互）
    ResolveTankMotions(oldPos);

    // 5. 生成子弹并更新子弹
    CollectBullets();
    UpdateBullets(dt);

    // 6. 胜负判定
    CheckBattleEnd(dt);
}

// ============================================================================
// 渲染
// ============================================================================
void CGame::RenderTo(Gdiplus::Graphics& gh) {
    switch (m_step) {
        case EGameMenu: RenderMenu(gh); break;
        case EGameOne2BotMenu:
        case EGameOne2OneMenu: RenderModeMenu(gh); break;
        case EGameOne2Bot:
        case EGameOne2One: RenderBattle(gh); break;
        case EGameOne2BotEnd:
        case EGameOne2OneEnd: RenderEnd(gh); break;
        default: break;
    }
}

void CGame::RenderMenu(Gdiplus::Graphics& gh) {
    // 背景
    Gdiplus::Bitmap* bg = CResourceManager::Instance().Get(L"menu_background.png");
    if (bg) {
        gh.DrawImage(bg, Gdiplus::RectF(0.0f, 0.0f, static_cast<float>(WINDOW_W), static_cast<float>(WINDOW_H)));
    } else {
        Gdiplus::SolidBrush b(Gdiplus::Color(255, 10, 16, 32));
        gh.FillRectangle(&b, 0.0f, 0.0f, static_cast<float>(WINDOW_W), static_cast<float>(WINDOW_H));
    }
    // 漂浮粒子
    for (const auto& s : m_menuSparks) {
        float k = ClampF(s.life / s.maxLife, 0.0f, 1.0f);
        float a = (k < 0.2f ? k / 0.2f : (1.0f - k) / 0.8f) * 0.55f;
        Gdiplus::SolidBrush br(Gdiplus::Color(static_cast<BYTE>(a * 255), s.color.GetR(), s.color.GetG(), s.color.GetB()));
        gh.FillEllipse(&br, s.pos.x - s.size, s.pos.y - s.size, s.size * 2.0f, s.size * 2.0f);
    }

    // 标题区
    {
        Gdiplus::Font* fTitle = MakeFont(84.0f, true);
        Gdiplus::RectF rcTitle(0.0f, 78.0f, static_cast<float>(WINDOW_W), 108.0f);
        DrawTextAligned(gh, L"坦克大战", fTitle, rcTitle, Gdiplus::Color(255, 56, 189, 248), 1, 1, true, Gdiplus::Color(200, 8, 30, 80), 5.0f);
        DrawTextAligned(gh, L"坦克大战", fTitle, Gdiplus::RectF(0.0f, 74.0f, static_cast<float>(WINDOW_W), 108.0f),
                        Gdiplus::Color(255, 240, 248, 255), 1, 1, false);
        delete fTitle;

        Gdiplus::Font* fSub = MakeFont(22.0f, false);
        DrawTextAligned(gh, L"单机版 · C++ / Win32 / GDI+ 课程设计", fSub, Gdiplus::RectF(0.0f, 196.0f, static_cast<float>(WINDOW_W), 40.0f),
                        Gdiplus::Color(220, 147, 197, 253), 1, 1, true, Gdiplus::Color(180, 0, 0, 0), 2.0f);
        delete fSub;

        // 标题两侧的坦克剪影装饰
        Gdiplus::Bitmap* t1 = CResourceManager::Instance().Get(L"tank_player1.png");
        Gdiplus::Bitmap* t2 = CResourceManager::Instance().Get(L"tank_bot.png");
        DrawBitmapFit(gh, t1, Gdiplus::RectF(150.0f, 104.0f, 76.0f, 76.0f), 0.0f);
        DrawBitmapFit(gh, t2, Gdiplus::RectF(WINDOW_W - 150.0f - 76.0f, 104.0f, 76.0f, 76.0f), 180.0f);
    }

    // 两个模式按钮
    bool h0 = (m_menuHover == 0) || (m_menuSelect == 0);
    bool h1 = (m_menuHover == 1) || (m_menuSelect == 1);
    DrawButton(gh, m_rcBtnBot, L"人机大战", 40.0f, h0, m_mouseDown && h0, Gdiplus::Color(255, 30, 82, 130), Gdiplus::Color(255, 14, 42, 78),
               Gdiplus::Color(255, 56, 189, 248), Gdiplus::Color(255, 56, 189, 248), m_menuSelect == 0);
    DrawButton(gh, m_rcBtnPvp, L"双人对战", 40.0f, h1, m_mouseDown && h1, Gdiplus::Color(255, 130, 40, 44), Gdiplus::Color(255, 74, 20, 26),
               Gdiplus::Color(255, 248, 113, 113), Gdiplus::Color(255, 248, 113, 113), m_menuSelect == 1);

    // 按钮内的小图标和副标题
    Gdiplus::Bitmap* iconBot = CResourceManager::Instance().Get(L"tank_bot.png");
    Gdiplus::Bitmap* iconPvp = CResourceManager::Instance().Get(L"tank_player2.png");
    DrawBitmapFit(gh, iconBot, Gdiplus::RectF(m_rcBtnBot.X + 30.0f, m_rcBtnBot.Y + 26.0f, 66.0f, 66.0f));
    DrawBitmapFit(gh, iconPvp, Gdiplus::RectF(m_rcBtnPvp.X + 30.0f, m_rcBtnPvp.Y + 26.0f, 66.0f, 66.0f));
    Gdiplus::Font* fDesc = MakeFont(17.0f, false);
    DrawTextAligned(gh, L"1 名玩家 VS 电脑 AI  ·  A* 自动寻路", fDesc,
                    Gdiplus::RectF(m_rcBtnBot.X + 110.0f, m_rcBtnBot.Y + 70.0f, 350.0f, 30.0f), Gdiplus::Color(210, 191, 219, 254), 0, 1, false);
    DrawTextAligned(gh, L"同屏双人对战  ·  比拼反应与走位", fDesc,
                    Gdiplus::RectF(m_rcBtnPvp.X + 110.0f, m_rcBtnPvp.Y + 70.0f, 350.0f, 30.0f), Gdiplus::Color(210, 254, 202, 202), 0, 1, false);
    delete fDesc;

    // 底部操作提示
    Gdiplus::Font* fHint = MakeFont(18.0f, false);
    DrawTextAligned(gh, L"↑ / ↓ 或 W / S 选择模式      Enter / M / 空格 确认     鼠标点击按钮亦可", fHint,
                    Gdiplus::RectF(0.0f, WINDOW_H - 78.0f, static_cast<float>(WINDOW_W), 34.0f), Gdiplus::Color(200, 148, 163, 184), 1, 1, true);
    DrawTextAligned(gh, L"C++ 课程设计 · 单机版坦克大战", fHint, Gdiplus::RectF(0.0f, WINDOW_H - 40.0f, static_cast<float>(WINDOW_W), 26.0f),
                    Gdiplus::Color(140, 100, 116, 139), 1, 1, false);
    delete fHint;
}

void CGame::RenderModeMenu(Gdiplus::Graphics& gh) {
    bool isBot = (m_step == EGameOne2BotMenu);
    Gdiplus::Bitmap* bg = CResourceManager::Instance().Get(L"menu_background.png");
    if (bg) {
        gh.DrawImage(bg, Gdiplus::RectF(0.0f, 0.0f, static_cast<float>(WINDOW_W), static_cast<float>(WINDOW_H)));
    } else {
        Gdiplus::SolidBrush b(Gdiplus::Color(255, 10, 16, 32));
        gh.FillRectangle(&b, 0.0f, 0.0f, static_cast<float>(WINDOW_W), static_cast<float>(WINDOW_H));
    }
    // 半透明遮罩
    Gdiplus::SolidBrush mask(Gdiplus::Color(140, 4, 8, 18));
    gh.FillRectangle(&mask, 0.0f, 0.0f, static_cast<float>(WINDOW_W), static_cast<float>(WINDOW_H));

    // 中央面板
    Gdiplus::RectF panel(140.0f, 48.0f, 680.0f, 648.0f);
    Gdiplus::Color accent = isBot ? Gdiplus::Color(255, 56, 189, 248) : Gdiplus::Color(255, 248, 113, 113);
    DrawPanelGlow(gh, panel, 24.0f, Gdiplus::Color(90, accent.GetR(), accent.GetG(), accent.GetB()));
    DrawPanel(gh, panel, 24.0f, Gdiplus::Color(240, 23, 36, 64), Gdiplus::Color(240, 11, 19, 36), accent, 2.2f);

    Gdiplus::Font* fTitle = MakeFont(44.0f, true);
    DrawTextAligned(gh, isBot ? L"人机大战" : L"双人对战", fTitle, Gdiplus::RectF(panel.X, panel.Y + 18.0f, panel.Width, 58.0f),
                    Gdiplus::Color(255, 240, 248, 255), 1, 1, true);
    delete fTitle;
    Gdiplus::Font* fSub = MakeFont(19.0f, false);
    DrawTextAligned(gh, isBot ? L"玩家一（蓝方）   VS   电脑（红方）" : L"玩家一（蓝方）   VS   玩家二（黄方）", fSub,
                    Gdiplus::RectF(panel.X, panel.Y + 78.0f, panel.Width, 28.0f), Gdiplus::Color(220, 147, 197, 253), 1, 1, true);
    delete fSub;

    // 操作说明
    Gdiplus::Font* fSec = MakeFont(21.0f, true);
    Gdiplus::Font* fTxt = MakeFont(19.0f, false);

    float y = panel.Y + 124.0f;
    auto rowTitle = [&](const std::wstring& s, Gdiplus::Color c) {
        DrawTextAligned(gh, s, fSec, Gdiplus::RectF(panel.X + 40.0f, y, panel.Width - 80.0f, 30.0f), c, 0, 1, true);
        y += 40.0f;
    };

    rowTitle(L"玩家一（蓝方）：WASD 移动 · 鼠标瞄准 · 左键 / 空格开火", Gdiplus::Color(255, 110, 231, 183));
    // 绘制键帽示意
    float kx = panel.X + 62.0f;
    DrawKeyCap(gh, kx + 34.0f, y, 34.0f, 34.0f, L"W", m_keyDown['W'] != 0);
    DrawKeyCap(gh, kx, y + 40.0f, 34.0f, 34.0f, L"A", m_keyDown['A'] != 0);
    DrawKeyCap(gh, kx + 34.0f, y + 40.0f, 34.0f, 34.0f, L"S", m_keyDown['S'] != 0);
    DrawKeyCap(gh, kx + 68.0f, y + 40.0f, 34.0f, 34.0f, L"D", m_keyDown['D'] != 0);
    // 鼠标示意图
    Gdiplus::RectF mouseRc(kx + 160.0f, y + 2.0f, 52.0f, 74.0f);
    DrawPanel(gh, mouseRc, 24.0f, Gdiplus::Color(255, 52, 66, 92), Gdiplus::Color(255, 28, 38, 58), Gdiplus::Color(255, 96, 118, 152), 1.6f);
    Gdiplus::SolidBrush lb(Gdiplus::Color(m_mouseDown ? 255 : 180, 56, 189, 248));
    gh.FillEllipse(&lb, mouseRc.X + 11.0f, mouseRc.Y + 8.0f, 14.0f, 20.0f);
    Gdiplus::SolidBrush rb(Gdiplus::Color(120, 148, 163, 184));
    gh.FillEllipse(&rb, mouseRc.X + 27.0f, mouseRc.Y + 8.0f, 14.0f, 20.0f);
    DrawTextAligned(gh, L"移动鼠标瞄准，按住左键连发", fTxt, Gdiplus::RectF(kx + 228.0f, y + 18.0f, 360.0f, 34.0f), Gdiplus::Color(220, 203, 213, 225), 0, 1, true);
    y += 96.0f;

    if (!isBot) {
        rowTitle(L"玩家二（黄方）：方向键移动 · 炮塔随移动方向 · 回车开火", Gdiplus::Color(255, 253, 224, 130));
        float kx2 = panel.X + 62.0f;
        DrawKeyCap(gh, kx2 + 0.0f, y, 40.0f, 34.0f, L"←", m_keyDown[VK_LEFT] != 0);
        DrawKeyCap(gh, kx2 + 44.0f, y, 40.0f, 34.0f, L"↑", m_keyDown[VK_UP] != 0);
        DrawKeyCap(gh, kx2 + 88.0f, y, 40.0f, 34.0f, L"↓", m_keyDown[VK_DOWN] != 0);
        DrawKeyCap(gh, kx2 + 132.0f, y, 40.0f, 34.0f, L"→", m_keyDown[VK_RIGHT] != 0);
        DrawKeyCap(gh, kx2 + 192.0f, y, 92.0f, 34.0f, L"Enter", m_keyDown[VK_RETURN] != 0);
        DrawTextAligned(gh, L"移动方向键，按 Enter 发射", fTxt, Gdiplus::RectF(kx2 + 300.0f, y + 2.0f, 320.0f, 34.0f), Gdiplus::Color(220, 203, 213, 225), 0, 1, true);
        y += 58.0f;
    } else {
        rowTitle(L"电脑（红方）：自动寻路接近 + 自动瞄准连发（A* 最短路径）", Gdiplus::Color(255, 254, 160, 160));
        y += 8.0f;
    }

    rowTitle(L"游戏规则", Gdiplus::Color(255, 226, 232, 240));
    const wchar_t* rules[] = {
        L"· 坦克被子弹击中即被摧毁，先被击毁的一方失败；",
        L"· 每辆坦克最多同时发射 3 颗子弹，可连续发射；",
        L"· 子弹撞到钢墙会反弹，反弹后的子弹可能击中自己；",
        L"· 子弹撞到砖墙会将其打裂，再命中一次即可击碎砖墙；",
        L"· 两颗子弹相撞会同时抵消；F1 切换寻路显示，Esc 返回。",
    };
    for (const wchar_t* r : rules) {
        DrawTextAligned(gh, r, fTxt, Gdiplus::RectF(panel.X + 62.0f, y, panel.Width - 122.0f, 28.0f), Gdiplus::Color(220, 203, 213, 225), 0, 1, true);
        y += 29.0f;
    }

    // 开始按钮
    Gdiplus::RectF startBtn(330.0f, 622.0f, 300.0f, 62.0f);
    bool hov = HitTest(startBtn, m_mouse);
    DrawButton(gh, startBtn, L"开始战斗  (M)", 30.0f, hov, m_mouseDown && hov, Gdiplus::Color(255, 22, 163, 74), Gdiplus::Color(255, 15, 95, 52),
               Gdiplus::Color(255, 74, 222, 128), Gdiplus::Color(255, 74, 222, 128), true);
    DrawTextAligned(gh, L"按 M / Enter 或点击按钮开始，Esc 返回", fTxt, Gdiplus::RectF(0.0f, 706.0f, static_cast<float>(WINDOW_W), 26.0f),
                    Gdiplus::Color(180, 148, 163, 184), 1, 1, true);

    delete fSec;
    delete fTxt;
}

void CGame::RenderHud(Gdiplus::Graphics& gh) {
    DrawHudBackground(gh);
    bool isBot = (m_step == EGameOne2Bot || m_step == EGameOne2BotEnd);

    Gdiplus::Font* fMode = MakeFont(24.0f, true);
    Gdiplus::Font* fSmall = MakeFont(15.0f, false);
    Gdiplus::Font* fName = MakeFont(19.0f, true);

    // 左侧：模式 + 计时
    DrawTextAligned(gh, isBot ? L"人机大战" : L"双人对战", fMode, Gdiplus::RectF(16.0f, 6.0f, 180.0f, 30.0f),
                    isBot ? Gdiplus::Color(255, 125, 211, 252) : Gdiplus::Color(255, 253, 224, 130), 0, 1, true);
    int secs = static_cast<int>(m_battleTime);
    wchar_t buf[64];
    swprintf(buf, 64, L"用时 %02d:%02d   FPS %d", secs / 60, secs % 60, m_fps);
    DrawTextAligned(gh, buf, fSmall, Gdiplus::RectF(16.0f, 36.0f, 220.0f, 22.0f), Gdiplus::Color(200, 148, 163, 184), 0, 1, false);

    // 蓝方信息
    Gdiplus::Bitmap* t1 = CResourceManager::Instance().Get(L"tank_player1.png");
    DrawBitmapFit(gh, t1, Gdiplus::RectF(210.0f, 8.0f, 48.0f, 48.0f), 0.0f);
    DrawTextAligned(gh, L"玩家一 · 蓝方", fName, Gdiplus::RectF(264.0f, 8.0f, 180.0f, 26.0f), Gdiplus::Color(255, 110, 231, 183), 0, 1, true);
    if (m_player1) {
        swprintf(buf, 64, L"射击 %d   击杀 %d", m_player1->m_shotsFired, m_player1->m_kills);
        DrawTextAligned(gh, buf, fSmall, Gdiplus::RectF(264.0f, 34.0f, 200.0f, 22.0f), Gdiplus::Color(210, 203, 213, 225), 0, 1, false);
    }

    // 红方信息
    Gdiplus::Bitmap* t2 = CResourceManager::Instance().Get(isBot ? L"tank_bot.png" : L"tank_player2.png");
    DrawBitmapFit(gh, t2, Gdiplus::RectF(620.0f, 8.0f, 48.0f, 48.0f), 180.0f);
    DrawTextAligned(gh, isBot ? L"电脑 · 红方" : L"玩家二 · 黄方", fName, Gdiplus::RectF(674.0f, 8.0f, 180.0f, 26.0f),
                    isBot ? Gdiplus::Color(255, 254, 160, 160) : Gdiplus::Color(255, 253, 224, 130), 0, 1, true);
    CTankEntry* red = isBot ? m_bot : m_player2;
    if (red) {
        swprintf(buf, 64, L"射击 %d   击杀 %d", red->m_shotsFired, red->m_kills);
        DrawTextAligned(gh, buf, fSmall, Gdiplus::RectF(674.0f, 34.0f, 200.0f, 22.0f), Gdiplus::Color(210, 203, 213, 225), 0, 1, false);
    }
    // 右侧状态（仅人机大战显示寻路开关）
    if (isBot) {
        DrawTextAligned(gh, m_showBotPath ? L"F1 路径:开" : L"F1 路径:关", fSmall, Gdiplus::RectF(WINDOW_W - 130.0f, 8.0f, 118.0f, 22.0f),
                        Gdiplus::Color(190, 148, 163, 184), 2, 1, false);
    }
    DrawTextAligned(gh, L"Esc 菜单", fSmall, Gdiplus::RectF(WINDOW_W - 130.0f, 32.0f, 118.0f, 22.0f),
                    Gdiplus::Color(160, 148, 163, 184), 2, 1, false);

    delete fMode;
    delete fSmall;
    delete fName;
}

void CGame::RenderBotPath(Gdiplus::Graphics& gh) const {
    if (!m_bot || m_bot->IsDead() || !m_showBotPath) return;
    const auto& path = m_botAI.Path();
    if (path.empty()) return;
    // 路径点连线
    Gdiplus::Pen pen(Gdiplus::Color(170, 255, 214, 102), 3.0f);
    static const Gdiplus::REAL kDash[2] = { 4.0f, 3.0f };
    pen.SetDashPattern(kDash, 2);
    Gdiplus::PointF prev = Gdiplus::PointF(m_bot->Position().x, m_bot->Position().y);
    for (size_t i = 0; i < path.size(); ++i) {
        CVector2D wp = m_map.GridToWorld(path[i]);
        gh.DrawLine(&pen, prev, Gdiplus::PointF(wp.x, wp.y));
        prev = Gdiplus::PointF(wp.x, wp.y);
    }
    // 路径点
    Gdiplus::SolidBrush dot(Gdiplus::Color(220, 255, 214, 102));
    for (size_t i = 0; i < path.size(); ++i) {
        CVector2D wp = m_map.GridToWorld(path[i]);
        gh.FillEllipse(&dot, wp.x - 3.5f, wp.y - 3.5f, 7.0f, 7.0f);
    }
}

void CGame::DrawCountdown(Gdiplus::Graphics& gh) {
    if (m_countdown > 0.0f) {
        int n = static_cast<int>(std::ceil(m_countdown));
        if (n < 1) n = 1;
        if (n > 3) n = 3;
        float frac = m_countdown - std::floor(m_countdown);   // 1 -> 0
        float scale = 1.0f + frac * 0.35f;
        wchar_t buf[16];
        swprintf(buf, 16, L"%d", n);
        Gdiplus::Font* f = MakeFont(120.0f * scale, true);
        DrawTextAligned(gh, buf, f, Gdiplus::RectF(0.0f, 0.0f, FIELD_W, FIELD_H), Gdiplus::Color(static_cast<BYTE>(120 + 120 * (1.0f - frac)), 255, 255, 255), 1, 1, true,
                        Gdiplus::Color(200, 0, 0, 0), 5.0f);
        delete f;
        Gdiplus::Font* fs = MakeFont(28.0f, true);
        DrawTextAligned(gh, L"准备战斗", fs, Gdiplus::RectF(0.0f, FIELD_H * 0.5f + 90.0f, FIELD_W, 40.0f), Gdiplus::Color(220, 191, 219, 254), 1, 1, true);
        delete fs;
    } else if (m_goFlash > 0.0f) {
        float a = ClampF(m_goFlash / 0.9f, 0.0f, 1.0f);
        Gdiplus::Font* f = MakeFont(96.0f, true);
        DrawTextAligned(gh, L"开战！", f, Gdiplus::RectF(0.0f, 0.0f, FIELD_W, FIELD_H),
                        Gdiplus::Color(static_cast<BYTE>(a * 255), 74, 222, 128), 1, 1, true, Gdiplus::Color(static_cast<BYTE>(a * 180), 0, 0, 0), 5.0f);
        delete f;
    }
}

void CGame::RenderBattle(Gdiplus::Graphics& gh) {
    // 背景（HUD 由 RenderHud 绘制）
    Gdiplus::SolidBrush bg(Gdiplus::Color(255, 10, 14, 26));
    gh.FillRectangle(&bg, 0.0f, 0.0f, static_cast<float>(WINDOW_W), static_cast<float>(WINDOW_H));

    // ---- 战场区域：平移到 HUD 下方 ----
    Gdiplus::GraphicsState st = gh.Save();
    float shakeX = 0.0f, shakeY = 0.0f;
    if (m_shakeTime > 0.0f) {
        float amp = 5.0f * (m_shakeTime / 0.35f);
        shakeX = (static_cast<float>(rand() % 100) / 100.0f - 0.5f) * 2.0f * amp;
        shakeY = (static_cast<float>(rand() % 100) / 100.0f - 0.5f) * 2.0f * amp;
    }
    gh.TranslateTransform(shakeX, static_cast<float>(HUD_H) + shakeY);
    // 用矩形裁剪，防止物体越出战场绘制到 HUD 上
    gh.SetClip(Gdiplus::RectF(0.0f, 0.0f, static_cast<float>(FIELD_W), static_cast<float>(FIELD_H)));

    // 1. 地面与墙体
    m_map.Draw(gh);
    // 2. 电脑寻路路径
    RenderBotPath(gh);
    // 3. 坦克
    for (auto* t : m_tanks)
        if (t) t->Draw(gh);
    // 4. 子弹
    for (auto& b : m_bullets) b->Draw(gh);
    // 5. 粒子效果
    RenderSparks(gh);
    // 6. 开场倒计时
    DrawCountdown(gh);

    // 玩家一准星
    if (m_player1 && !m_player1->IsDead() && m_mouseInField && m_countdown <= 0.0f) {
        float mx = static_cast<float>(m_mouse.x), my = static_cast<float>(m_mouse.y - HUD_H);
        Gdiplus::Pen pen(Gdiplus::Color(200, 56, 189, 248), 2.0f);
        gh.DrawEllipse(&pen, mx - 11.0f, my - 11.0f, 22.0f, 22.0f);
        gh.DrawLine(&pen, mx - 18.0f, my, mx - 6.0f, my);
        gh.DrawLine(&pen, mx + 6.0f, my, mx + 18.0f, my);
        gh.DrawLine(&pen, mx, my - 18.0f, mx, my - 6.0f);
        gh.DrawLine(&pen, mx, my + 6.0f, mx, my + 18.0f);
    }

    // 玩家一被击中时的红屏闪烁
    if (m_hitFlash > 0.0f) {
        BYTE a = static_cast<BYTE>(ClampF(m_hitFlash / 0.35f, 0.0f, 1.0f) * 110.0f);
        Gdiplus::SolidBrush flash(Gdiplus::Color(a, 255, 60, 60));
        gh.FillRectangle(&flash, 0.0f, 0.0f, static_cast<float>(FIELD_W), static_cast<float>(FIELD_H));
    }

    gh.Restore(st);

    // ---- HUD ----
    RenderHud(gh);
}

void CGame::RenderEnd(Gdiplus::Graphics& gh) {
    // 先画战场作为背景（冻结的最后一帧）
    RenderBattle(gh);
    // 半透明遮罩
    Gdiplus::SolidBrush mask(Gdiplus::Color(170, 4, 8, 18));
    gh.FillRectangle(&mask, 0.0f, 0.0f, static_cast<float>(WINDOW_W), static_cast<float>(WINDOW_H));

    bool isBot = (m_step == EGameOne2BotEnd);
    Gdiplus::RectF panel(180.0f, 80.0f, 600.0f, 640.0f);
    bool blueWin = (m_winner == WinnerBlue);
    Gdiplus::Color accent = blueWin ? Gdiplus::Color(255, 56, 189, 248) : Gdiplus::Color(255, 248, 113, 113);
    if (m_winner == WinnerDraw) accent = Gdiplus::Color(255, 250, 204, 21);
    DrawPanelGlow(gh, panel, 24.0f, Gdiplus::Color(120, accent.GetR(), accent.GetG(), accent.GetB()));
    DrawPanel(gh, panel, 24.0f, Gdiplus::Color(245, 23, 36, 64), Gdiplus::Color(245, 11, 19, 36), accent, 2.4f);

    // 结果标题
    std::wstring title;
    if (m_winner == WinnerBlue) title = isBot ? L"胜利！" : L"玩家一 获胜！";
    else if (m_winner == WinnerRed) title = isBot ? L"失败！" : L"玩家二 获胜！";
    else title = L"同归于尽 · 平局";
    Gdiplus::Font* fTitle = MakeFont(64.0f, true);
    DrawTextAligned(gh, title, fTitle, Gdiplus::RectF(panel.X, panel.Y + 18.0f, panel.Width, 82.0f), accent, 1, 1, true, Gdiplus::Color(200, 0, 0, 0), 4.0f);
    delete fTitle;

    // 胜者坦克图标
    Gdiplus::Bitmap* winBmp = CResourceManager::Instance().Get(
        m_winner == WinnerBlue ? L"tank_player1.png" : (isBot ? L"tank_bot.png" : L"tank_player2.png"));
    if (m_winner != WinnerDraw) {
        DrawBitmapFit(gh, winBmp, Gdiplus::RectF(WINDOW_W * 0.5f - 38.0f, panel.Y + 102.0f, 76.0f, 76.0f), 0.0f);
    }

    // 统计表
    Gdiplus::Font* fHead = MakeFont(19.0f, true);
    Gdiplus::Font* fCell = MakeFont(19.0f, false);
    float ty = panel.Y + 198.0f;
    Gdiplus::Pen linePen(Gdiplus::Color(90, 148, 163, 184), 1.2f);
    gh.DrawLine(&linePen, panel.X + 40.0f, ty - 6.0f, panel.X + panel.Width - 40.0f, ty - 6.0f);
    DrawTextAligned(gh, L"统计项", fHead, Gdiplus::RectF(panel.X + 50.0f, ty, 180.0f, 30.0f), Gdiplus::Color(180, 148, 163, 184), 0, 1, false);
    DrawTextAligned(gh, L"玩家一（蓝方）", fHead, Gdiplus::RectF(panel.X + 230.0f, ty, 170.0f, 30.0f), Gdiplus::Color(255, 110, 231, 183), 1, 1, false);
    DrawTextAligned(gh, isBot ? L"电脑（红方）" : L"玩家二（黄方）", fHead, Gdiplus::RectF(panel.X + 400.0f, ty, 160.0f, 30.0f),
                    isBot ? Gdiplus::Color(255, 254, 160, 160) : Gdiplus::Color(255, 253, 224, 130), 1, 1, false);
    ty += 34.0f;
    gh.DrawLine(&linePen, panel.X + 40.0f, ty, panel.X + panel.Width - 40.0f, ty);
    ty += 12.0f;

    CTankEntry* red = isBot ? m_bot : m_player2;
    wchar_t buf1[64], buf2[64];
    const wchar_t* rowNames[4] = { L"射击次数", L"击毁敌方", L"承受命中", L"对局用时" };
    for (int i = 0; i < 4; ++i) {
        int a = 0, b = 0;
        switch (i) {
            case 0: a = m_player1 ? m_player1->m_shotsFired : 0; b = red ? red->m_shotsFired : 0; break;
            case 1: a = m_player1 ? m_player1->m_kills : 0; b = red ? red->m_kills : 0; break;
            case 2: a = m_player1 ? m_player1->m_hitsTaken : 0; b = red ? red->m_hitsTaken : 0; break;
            case 3: break;
        }
        DrawTextAligned(gh, rowNames[i], fCell, Gdiplus::RectF(panel.X + 50.0f, ty, 180.0f, 30.0f), Gdiplus::Color(220, 203, 213, 225), 0, 1, false);
        if (i < 3) {
            swprintf(buf1, 64, L"%d", a);
            swprintf(buf2, 64, L"%d", b);
        } else {
            int secs = static_cast<int>(m_battleTime);
            swprintf(buf1, 64, L"%02d:%02d", secs / 60, secs % 60);
            buf2[0] = 0;
            DrawTextAligned(gh, L"—", fCell, Gdiplus::RectF(panel.X + 230.0f, ty, 170.0f, 30.0f), Gdiplus::Color(220, 203, 213, 225), 1, 1, false);
        }
        DrawTextAligned(gh, buf1, fCell, Gdiplus::RectF(panel.X + 230.0f, ty, 170.0f, 30.0f), Gdiplus::Color(240, 240, 248, 255), 1, 1, false);
        if (buf2[0]) DrawTextAligned(gh, buf2, fCell, Gdiplus::RectF(panel.X + 400.0f, ty, 160.0f, 30.0f), Gdiplus::Color(240, 240, 248, 255), 1, 1, false);
        ty += 32.0f;
    }
    // 全局数据
    ty += 6.0f;
    gh.DrawLine(&linePen, panel.X + 40.0f, ty, panel.X + panel.Width - 40.0f, ty);
    ty += 12.0f;
    swprintf(buf1, 64, L"总发射 %d 发   总命中 %d 次   反弹 %d 次   爆炸 %d 次", m_totalShots, m_totalHits, m_totalBounces, m_totalExplosions);
    DrawTextAligned(gh, buf1, fCell, Gdiplus::RectF(panel.X + 40.0f, ty, panel.Width - 80.0f, 28.0f), Gdiplus::Color(200, 148, 163, 184), 1, 1, false);
    ty += 32.0f;
    if (isBot) {
        swprintf(buf1, 64, L"电脑寻路：重新规划 %d 次 · 最近路径 %d 格 · 扩展节点 %d 个", m_botAI.RepathCount(), m_botAI.PathLength(), m_botAI.LastExpandedNodes());
        DrawTextAligned(gh, buf1, fCell, Gdiplus::RectF(panel.X + 40.0f, ty, panel.Width - 80.0f, 28.0f), Gdiplus::Color(200, 148, 163, 184), 1, 1, false);
    }

    // 按钮
    bool hA = HitTest(m_rcEndAgain, m_mouse);
    bool hM = HitTest(m_rcEndMenu, m_mouse);
    DrawButton(gh, m_rcEndAgain, L"再来一局 (R)", 24.0f, hA, m_mouseDown && hA, Gdiplus::Color(255, 22, 163, 74), Gdiplus::Color(255, 15, 95, 52),
               Gdiplus::Color(255, 74, 222, 128), Gdiplus::Color(255, 74, 222, 128), true);
    DrawButton(gh, m_rcEndMenu, L"返回主菜单", 24.0f, hM, m_mouseDown && hM, Gdiplus::Color(255, 51, 65, 85), Gdiplus::Color(255, 30, 41, 59),
               Gdiplus::Color(255, 148, 163, 184), Gdiplus::Color(255, 148, 163, 184), false);
    Gdiplus::Font* fHint = MakeFont(15.0f, false);
    DrawTextAligned(gh, L"按 Enter / R 再来一局    Esc 返回主菜单", fHint, Gdiplus::RectF(0.0f, 660.0f, static_cast<float>(WINDOW_W), 24.0f),
                    Gdiplus::Color(180, 148, 163, 184), 1, 1, true);
    delete fHint;
    delete fHead;
    delete fCell;
}

void CGame::DrawFps(Gdiplus::Graphics& gh, float x, float y) {
    wchar_t buf[64];
    swprintf(buf, 64, L"FPS %d  逻辑 %.2f ms", m_fps, m_avgLogicMs);
    Gdiplus::Font* f = MakeFont(14.0f, false);
    DrawTextAligned(gh, buf, f, Gdiplus::RectF(x, y, 220.0f, 20.0f), Gdiplus::Color(180, 148, 163, 184), 0, 1, false);
    delete f;
}

void CGame::GameRunDraw(Gdiplus::Graphics& gh) {
    RenderTo(gh);
}

// ============================================================================
// 截图保存（PNG 编码器）
// ============================================================================
bool CGame::SaveSnapshot(const std::wstring& path) {
    EnsureBackBuffer();
    if (!m_backBuffer) return false;
    // 查询 PNG 编码器
    UINT num = 0, size = 0;
    Gdiplus::GetImageEncodersSize(&num, &size);
    if (size == 0) return false;
    std::vector<BYTE> buf(size);
    Gdiplus::ImageCodecInfo* codecs = reinterpret_cast<Gdiplus::ImageCodecInfo*>(buf.data());
    Gdiplus::GetImageEncoders(num, size, codecs);
    CLSID pngClsid{};
    bool found = false;
    for (UINT i = 0; i < num; ++i) {
        if (wcscmp(codecs[i].MimeType, L"image/png") == 0) {
            pngClsid = codecs[i].Clsid;
            found = true;
            break;
        }
    }
    if (!found) return false;
    return m_backBuffer->Save(path.c_str(), &pngClsid, nullptr) == Gdiplus::Ok;
}

} // namespace tb
