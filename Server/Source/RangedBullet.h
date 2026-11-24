#pragma once

#include <array>
#include <cstdint>

#include "Codec/Protocol.h" // EntityType

// =============================================================================
// RangedBullet - 서버가 판정하는 적 투사체 1발
//   - Normal은 발사 방향을 고정하고, Ice는 지정한 플레이어를 계속 추적한다.
//   - 최대 거리는 발사 위치로부터의 거리로 제한한다.
//   - 이동·충돌·빙결은 CombatSystem이 처리하고, 생성·소멸은 기존 CombatEvent로 알린다.
// =============================================================================

enum class EnemyBulletType : std::uint8_t
{
    Normal,
    Ice
};

struct RangedBullet
{
    std::uint32_t projectileId = 0;
    std::uint32_t ownerId = 0;
    EntityType ownerType = EntityType::Monster;

    std::array<float, 3> spawnPos{};  // 발사 위치
    std::array<float, 3> pos{};       // 현재 위치
    std::array<float, 3> velocity{};  // Ice는 속력을 유지하며 방향만 갱신한다.

    float damage = 0.0f;
    float maxTravelDistance = 0.0f;   // 발사 위치로부터 날아갈 수 있는 최대 거리

    int targetPlayerId = 0; // Ice의 유도 대상. 일반 직진탄은 0.
    EnemyBulletType type = EnemyBulletType::Normal;
    float freezeDurationSeconds = 0.0f;
};