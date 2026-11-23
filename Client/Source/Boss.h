#pragma once

#include <array>
#include <cstdint>

#include "Game/GameTypes.h"
#include "SnapshotBuffer.h"

// 서버가 결정한 보스 상태와 표시 좌표만 관리한다. AI·이동 판정·GL 자원은 갖지 않는다.
class Boss
{
public:
    Boss(std::uint32_t bossId, std::uint32_t serverTick,
        const std::array<float, 3>& spawnPos, const BossSpawnData& spawn);

    // 위치·회전은 보간하고 크기는 최신 서버 값을 사용한다. 과거·중복 틱은 거절한다.
    bool ApplyPose(std::uint32_t serverTick, const std::array<float, 3>& pos,
        float yaw, float size);
    void Interpolate(double renderTick);
    void SetHp(float hp);
    void SetMaxHp(float maxHp);

    std::uint32_t GetBossId() const { return m_bossId; }
    std::uint32_t GetLastServerTick() const { return m_lastServerTick; }
    const std::array<float, 3>& GetRenderPosition() const { return m_renderPos; }
    float GetRenderYaw() const { return m_renderYaw; }
    float GetSize() const { return m_size; }
    float GetHp() const { return m_hp; }
    float GetMaxHp() const { return m_maxHp; }
    bool IsAlive() const { return m_hp > 0.0f; }

private:
    std::uint32_t m_bossId = 0;
    std::uint32_t m_lastServerTick = 0;
    float m_size = 1.0f;
    float m_maxHp = 0.0f;
    float m_hp = 0.0f;
    interp::SnapshotBuffer m_poses;
    std::array<float, 3> m_renderPos{};
    float m_renderYaw = 0.0f;
};
