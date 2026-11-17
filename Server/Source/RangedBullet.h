#pragma once

#include <array>
#include <cstdint>

// =============================================================================
// RangedBullet - 서버가 판정하는 몬스터의 원거리 탄 1발
//   - 발사 순간 정한 속도 벡터를 유지하며 직선으로 이동한다.
//   - 발사 위치에서 최대 비행 거리에 도달하거나 탱크에 명중하면 소멸한다.
//   - 이동·명중·소멸은 CombatSystem이 처리하고, 전투 결과는 CombatEvent로 알린다.
// =============================================================================
struct RangedBullet
{
    std::uint32_t projectileId = 0;
    std::uint32_t ownerMonsterId = 0;

    std::array<float, 3> spawnPos{};  // 발사 위치
    std::array<float, 3> pos{};       // 현재 위치
    std::array<float, 3> velocity{};  // 발사 순간에 정한 속도 벡터

    float damage = 0.0f;
    float maxTravelDistance = 0.0f;   // 발사 위치로부터 날아갈 수 있는 최대 거리
};