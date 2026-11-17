#include <algorithm>

#include "RangedBullet.h"

RangedBullet::RangedBullet(std::uint32_t serverTick,
    const std::array<float, 3>& spawnPos, std::uint64_t recvMs)
    : m_lastServerTick(serverTick),
    m_prev{ spawnPos, recvMs },
    m_latest(m_prev),
    m_renderPos(spawnPos)
{
}

bool RangedBullet::ApplyPose(std::uint32_t serverTick,
    const std::array<float, 3>& pos, std::uint64_t recvMs)
{
    if (serverTick <= m_lastServerTick)
        return false;

    m_lastServerTick = serverTick;
    m_prev = m_latest;
    m_latest = { pos, recvMs };
    return true;
}

void RangedBullet::Interpolate(std::uint64_t nowMs)
{
    float t = 1.0f;

    if (m_latest.recvMs > m_prev.recvMs)
    {
        const auto intervalMs = m_latest.recvMs - m_prev.recvMs;
        const auto elapsedMs =
            nowMs >= m_latest.recvMs ? nowMs - m_latest.recvMs : 0;

        t = std::clamp(
            static_cast<float>(elapsedMs) / static_cast<float>(intervalMs),
            0.0f, 1.0f);
    }

    for (std::size_t i = 0; i < m_renderPos.size(); ++i)
        m_renderPos[i] = m_prev.pos[i] + (m_latest.pos[i] - m_prev.pos[i]) * t;
}