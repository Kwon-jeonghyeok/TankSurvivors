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

bool Boss::ApplyPose(const BossPose& pose)
{
    if (pose.bossId != m_bossId || pose.serverTick <= m_lastServerTick ||
        !std::isfinite(pose.yaw) || !std::isfinite(pose.size) || pose.size <= 0.0f)
    {
        return false;
    }
    for (float value : pose.pos)
    {
        if (!std::isfinite(value))
            return false;
    }

    interp::Snap sample;
    sample.tick = pose.serverTick;
    sample.pos = { pose.pos[0], pose.pos[1], pose.pos[2] };
    sample.yawDeg = pose.yaw;
    if (!m_poses.Push(sample))
        return false;

    m_lastServerTick = pose.serverTick;
    m_size = pose.size;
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
