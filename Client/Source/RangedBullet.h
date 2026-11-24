#pragma once

#include <array>
#include <cstdint>

#include "SnapshotBuffer.h"     // [11/17] 서버 틱 기준 보간

class RangedBullet
{
public:

    RangedBullet(std::uint32_t serverTick, const std::array<float, 3>& spawnPos);

    bool ApplyPose(std::uint32_t serverTick,  const std::array<float, 3>& pos);
    // [11/17] renderTick = 화면에 그릴 서버 시점 (ClientWorld 의 ServerClock)
    void Interpolate(double renderTick);

    const std::array<float, 3>& GetRenderPosition() const { return m_renderPos; }
    // [11/24] 보스 얼음탄 (EnemyFire value 1) → 크고 하늘색으로 그린다
    void SetIce(bool ice) { m_ice = ice; }
    bool IsIce() const { return m_ice; }


private:

    interp::SnapshotBuffer m_poses;     // [11/17] 최근 위치 8개 (예전 prev·latest 2개 대신)
    std::array<float, 3> m_renderPos;
    bool m_ice = false;                 // [11/24]
};
