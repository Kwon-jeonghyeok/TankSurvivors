#pragma once

#include <array>
#include <cstdint>

#include "Codec/Protocol.h" // EntityType

// 종류와 ID를 함께 보관해 몬스터와 보스의 ID가 같아도 구분한다.
struct CombatTarget
{
    EntityType type = EntityType::Monster;
    std::uint32_t id = 0;
};

// =============================================================================
// Projectile - 서버가 판정하는 포탄 1발 (11/15)
//   - 기존 클라 Bullet 과 같은 규칙: 쏠 때 정한 표적을 따라가는 유도탄, 속도 60
//   - 명중·소멸은 CombatSystem 이 판정하고 CombatEvent 로 알린다 (클라는 연출만)
// =============================================================================
struct Projectile
{
    std::uint32_t        projectileId = 0;
    int                  ownerPlayerId = 0;
    CombatTarget         target{};
    std::array<float, 3> pos{};
    float                speed = 0.0f;
    float                damage = 0.0f;
    float                lifeSeconds = 0.0f;   // 남은 수명. 0 이 되면 소멸
};
