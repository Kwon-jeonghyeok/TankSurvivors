#pragma once

#include <array>
#include <cstdint>

#include "SnapshotBuffer.h"

struct ShieldPose;

class Shield
{
public:
    Shield(std::uint32_t serverTick, const ShieldPose& pose);

    bool ApplyPose(std::uint32_t serverTick, const ShieldPose& pose);
    void Interpolate(double renderTick);

    const std::array<float, 3>& GetRenderPosition() const { return m_renderPos; }
    float GetRenderYaw() const { return m_renderYaw; }

private:
    interp::SnapshotBuffer m_poses;
    std::array<float, 3> m_renderPos{};
    float m_renderYaw = 0.0f;
};
