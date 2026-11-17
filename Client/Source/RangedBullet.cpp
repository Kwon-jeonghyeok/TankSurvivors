#include <algorithm>

#include "RangedBullet.h"

RangedBullet::RangedBullet(std::uint32_t serverTick,
    const std::array<float, 3>& spawnPos)
    : m_renderPos(spawnPos)
{
    interp::Snap s;                     // 발사 사건(EnemyFire)의 위치·틱이 첫 값
    s.tick = serverTick;
    s.pos = spawnPos;
    m_poses.Push(s);
}

bool RangedBullet::ApplyPose(std::uint32_t serverTick,
    const std::array<float, 3>& pos)
{
    interp::Snap s;
    s.tick = serverTick;
    s.pos = pos;
    return m_poses.Push(s);             // 이미 받은 틱 이하면 무시 (false)
}

void RangedBullet::Interpolate(double renderTick)
{
    float yaw = 0.0f;                   // 탄은 방향 없음
    m_poses.Sample(renderTick, m_renderPos, yaw);
}
