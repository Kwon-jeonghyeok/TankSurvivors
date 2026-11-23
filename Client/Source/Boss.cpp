#include "Boss.h"

#include <algorithm>
#include <cmath>

Boss::Boss(std::uint32_t bossId, std::uint32_t serverTick,
    const std::array<float, 3>& spawnPos, const BossSpawnData& spawn)
    : m_bossId(bossId),
      m_lastServerTick(serverTick),
      m_size((std::max)(0.0f, spawn.size)),
      m_maxHp((std::max)(0.0f, spawn.maxHp)),
      m_hp(std::clamp(spawn.hp, 0.0f, m_maxHp)),
      m_renderPos(spawnPos)
{
    interp::Snap sample;
    sample.tick = serverTick;
    sample.pos = spawnPos;
    m_poses.Push(sample);
}

bool Boss::ApplyPose(std::uint32_t serverTick, const std::array<float, 3>& pos,
    float yaw, float size)
{
    if (serverTick <= m_lastServerTick || !std::isfinite(yaw) ||
        !std::isfinite(size) || size <= 0.0f)
    {
        return false;
    }
    for (float value : pos)
    {
        if (!std::isfinite(value))
            return false;
    }

    interp::Snap sample;
    sample.tick = serverTick;
    sample.pos = pos;
    sample.yawDeg = yaw;
    if (!m_poses.Push(sample))
        return false;

    m_lastServerTick = serverTick;
    m_size = size;
    return true;
}

void Boss::Interpolate(double renderTick)
{
    m_poses.Sample(renderTick, m_renderPos, m_renderYaw);
}

void Boss::SetHp(float hp)
{
    if (std::isfinite(hp))
        m_hp = std::clamp(hp, 0.0f, m_maxHp);
}

void Boss::SetMaxHp(float maxHp)
{
    if (!std::isfinite(maxHp) || maxHp < 0.0f)
        return;

    m_maxHp = maxHp;
    m_hp = (std::min)(m_hp, m_maxHp);
}
