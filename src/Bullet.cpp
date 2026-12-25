// Bullet.cpp - 子弹实现
#include "Bullet.h"
#include "ResourceManager.h"

namespace tb {

CBullet::CBullet(const CVector2D& pos, const CVector2D& vel, int ownerId, int ownerTeam)
    : m_ownerId(ownerId), m_ownerTeam(ownerTeam) {
    m_pos = pos;
    m_vel = vel;
    m_radius = 5.0f;
    for (auto& p : m_trail) p = pos;
}

void CBullet::Advance(float dt) {
    m_age += dt;
    // 拖尾：整体后移一格，记录当前头部位置
    for (int i = m_trailCount < 8 ? m_trailCount : 7; i > 0; --i) m_trail[i] = m_trail[i - 1];
    m_trail[0] = m_pos;
    if (m_trailCount < 8) ++m_trailCount;
    m_pos += m_step;
}

void CBullet::Draw(Gdiplus::Graphics& gh) const {
    // 拖尾
    for (int i = m_trailCount - 1; i >= 1; --i) {
        float k = 1.0f - static_cast<float>(i) / static_cast<float>(m_trailCount);
        float r = 1.5f + 3.5f * k;
        Gdiplus::SolidBrush br(Gdiplus::Color(static_cast<BYTE>(150 * k), 255, 200, 90));
        gh.FillEllipse(&br, m_trail[i].x - r, m_trail[i].y - r, r * 2.0f, r * 2.0f);
    }
    Gdiplus::Bitmap* bmp = CResourceManager::Instance().Get(L"bullet.png");
    if (bmp) {
        gh.DrawImage(bmp, static_cast<INT>(m_pos.x - 10.0f), static_cast<INT>(m_pos.y - 10.0f), 20, 20);
    } else {
        Gdiplus::SolidBrush br(Gdiplus::Color(255, 255, 220, 120));
        gh.FillEllipse(&br, m_pos.x - 5.0f, m_pos.y - 5.0f, 10.0f, 10.0f);
    }
}

} // namespace tb
