// TankEntry.cpp - 坦克实现
#include "TankEntry.h"
#include "ResourceManager.h"

namespace tb {

CTankEntry::CTankEntry(int id, EOwnerKind kind, const std::wstring& name, const std::wstring& texName)
    : m_id(id), m_kind(kind), m_name(name), m_texName(texName) {
    m_radius = 17.0f;
    m_team = (kind == OwnerPlayer1) ? 0 : 1;
}

void CTankEntry::ResetPose(const CVector2D& pos, float bodyAngle, float turretAngle) {
    m_pos = pos;
    m_bodyAngle = bodyAngle;
    m_turretAngle = turretAngle;
    m_targetTurretAngle = turretAngle;
    m_moveDir = CVector2D(0.0f, 0.0f);
    m_actualMoveDir = CVector2D(0.0f, 0.0f);
    m_wantFire = false;
    m_fireCooldown = 0.0f;
    m_dead = false;
    m_explodeTimer = 0.0f;
    m_alive = true;
    m_shotsFired = 0;
    m_kills = 0;
    m_hitsTaken = 0;
    m_lastAttackerId = -1;
    m_pendingBullets.clear();
}

CVector2D CTankEntry::MuzzlePos() const {
    // 炮管长 28 像素，从炮塔中心沿朝向伸出
    return m_pos + CVector2D(std::cos(m_turretAngle), std::sin(m_turretAngle)) * 28.0f;
}

void CTankEntry::Update(float dt) {
    if (m_dead) {
        if (m_explodeTimer > 0.0f) m_explodeTimer -= dt;
        return;
    }

    // 1. 车体移动（方向在 m_moveDir 中给出；由 CGame 负责移动前的位置合法性校验与回退）
    if (m_moveDir.LengthSq() > 1e-6f) {
        CVector2D want = m_moveDir;
        float speed = m_moveSpeed;
        // 前后方向与车体朝向相反（倒车）时速度稍慢
        if (want.Length() > 0.01f) {
            m_actualMoveDir = want.Normalized();
            m_bodyAngle = m_actualMoveDir.Angle();
            m_pos += m_actualMoveDir * (speed * dt);
            m_animTime += dt;
        }
    } else {
        m_actualMoveDir = CVector2D(0.0f, 0.0f);
        m_animTime = 0.0f;
    }

    // 2. 炮塔平滑转动到目标角度（处理角度环绕）
    float delta = NormalizeAngle(m_targetTurretAngle - m_turretAngle);
    float maxStep = m_turretSpeed * dt;
    if (std::fabs(delta) <= maxStep) m_turretAngle = m_targetTurretAngle;
    else m_turretAngle = NormalizeAngle(m_turretAngle + (delta > 0 ? maxStep : -maxStep));

    // 3. 开火冷却
    if (m_fireCooldown > 0.0f) m_fireCooldown -= dt;

    // 4. 请求开火
    if (m_wantFire && m_fireCooldown <= 0.0f) {
        m_pendingBullets.push_back(MuzzlePos());
        ++m_shotsFired;
        m_fireCooldown = m_fireInterval;
    }
}

std::vector<CVector2D> CTankEntry::TakePendingBullets() {
    std::vector<CVector2D> out;
    out.swap(m_pendingBullets);
    return out;
}

bool CTankEntry::TakeHit(int attackerId) {
    if (m_dead) return false;
    ++m_hitsTaken;
    m_lastAttackerId = attackerId;
    Kill();
    return true;
}

void CTankEntry::Kill() {
    m_dead = true;
    m_explodeTimer = 0.75f;   // 爆炸动画持续 0.75 秒
    m_moveDir = CVector2D(0.0f, 0.0f);
    m_wantFire = false;
}

void CTankEntry::Draw(Gdiplus::Graphics& gh) const {
    if (m_dead) {
        if (m_explodeTimer > 0.0f) DrawExplosion(gh);
        return;
    }
    DrawTank(gh);
}

// 画正常的坦克：按车体角度旋转贴图，再叠加炮塔独立朝向的炮管
void CTankEntry::DrawTank(Gdiplus::Graphics& gh) const {
    Gdiplus::Bitmap* bmp = CResourceManager::Instance().Get(m_texName);
    Gdiplus::GraphicsState st = gh.Save();
    gh.TranslateTransform(m_pos.x, m_pos.y);
    // 贴图默认车头朝右（+x）
    float bodyDeg = Rad2Deg(m_bodyAngle);
    gh.RotateTransform(bodyDeg);
    // 旋转后的贴图采用线性插值，边缘更平滑
    if (bmp) {
        Gdiplus::InterpolationMode oldMode = gh.GetInterpolationMode();
        gh.SetInterpolationMode(Gdiplus::InterpolationModeBilinear);
        gh.DrawImage(bmp, Gdiplus::RectF(-32.0f, -32.0f, 64.0f, 64.0f));
        gh.SetInterpolationMode(oldMode);
    } else {
        Gdiplus::SolidBrush br(Gdiplus::Color(255, 80, 200, 150));
        gh.FillEllipse(&br, -20.0f, -20.0f, 40.0f, 40.0f);
    }
    gh.Restore(st);

    // 炮塔环形装饰与炮管：以炮塔朝向单独绘制
    Gdiplus::GraphicsState st2 = gh.Save();
    gh.TranslateTransform(m_pos.x, m_pos.y);
    gh.RotateTransform(Rad2Deg(m_turretAngle));
    // 炮管
    Gdiplus::Pen pen(Gdiplus::Color(255, 230, 238, 250), 6.0f);
    pen.SetStartCap(Gdiplus::LineCapRound);
    pen.SetEndCap(Gdiplus::LineCapRound);
    gh.DrawLine(&pen, 4.0f, 0.0f, 26.0f, 0.0f);
    Gdiplus::Pen pen2(Gdiplus::Color(255, 70, 80, 98), 1.2f);
    gh.DrawLine(&pen2, 4.0f, -3.2f, 26.0f, -3.2f);
    gh.DrawLine(&pen2, 4.0f, 3.2f, 26.0f, 3.2f);
    // 炮口
    Gdiplus::SolidBrush mz(Gdiplus::Color(255, 40, 48, 62));
    gh.FillRectangle(&mz, 24.0f, -4.5f, 5.0f, 9.0f);
    // 炮塔高光圆
    Gdiplus::SolidBrush tb(Gdiplus::Color(255, 245, 248, 255));
    gh.FillEllipse(&tb, -3.0f, -3.0f, 6.0f, 6.0f);

    // 血条（仅在被击中过一次后仍存活时不需要，坦克一击即毁，这里画阵营识别环）
    gh.Restore(st2);

    // 车体下方阵营光环
    Gdiplus::Color ring = (m_team == 0) ? Gdiplus::Color(110, 56, 189, 248) : Gdiplus::Color(110, 248, 113, 113);
    Gdiplus::Pen ringPen(ring, 2.0f);
    gh.DrawEllipse(&ringPen, m_pos.x - 21.0f, m_pos.y - 21.0f, 42.0f, 42.0f);
}

// 画爆炸中的坦克：使用 8 帧爆炸序列图（每帧 80x80）
void CTankEntry::DrawExplosion(Gdiplus::Graphics& gh) const {
    Gdiplus::Bitmap* bmp = CResourceManager::Instance().Get(L"explosion.png");
    const int frames = 8;
    const float total = 0.75f;
    float progress = 1.0f - ClampF(m_explodeTimer / total, 0.0f, 1.0f);
    int frame = static_cast<int>(progress * frames);
    if (frame >= frames) frame = frames - 1;
    if (frame < 0) frame = 0;
    if (bmp) {
        Gdiplus::RectF dst(m_pos.x - 40.0f, m_pos.y - 40.0f, 80.0f, 80.0f);
        gh.DrawImage(bmp, dst, frame * 80.0f, 0.0f, 80.0f, 80.0f, Gdiplus::UnitPixel);
    } else {
        Gdiplus::SolidBrush br(Gdiplus::Color(200, 255, 140, 40));
        gh.FillEllipse(&br, m_pos.x - 30.0f, m_pos.y - 30.0f, 60.0f, 60.0f);
    }
}

} // namespace tb
