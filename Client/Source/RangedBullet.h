#pragma once

#include <array>
#include <cstdint>

class RangedBullet
{
public:

    RangedBullet(std::uint32_t serverTick, const std::array<float, 3>& spawnPos, std::uint64_t recvMs);

    bool ApplyPose(std::uint32_t serverTick,  const std::array<float, 3>& pos, std::uint64_t recvMs);
    void Interpolate(std::uint64_t nowMs);

    const std::array<float, 3>& GetRenderPosition() const { return m_renderPos; }


private:

    struct PositionSample
    {
        std::array<float, 3> pos{};
        std::uint64_t recvMs = 0;
    };

    std::uint32_t m_lastServerTick;
    PositionSample m_prev;
    PositionSample m_latest;
    std::array<float, 3> m_renderPos;
};