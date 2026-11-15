#pragma once

#include <array>
#include <cstdint>

// =============================================================================
// Projectile - 서버가 판정하는 포탄 1발 (11/15)
//   - 기존 클라 Bullet 과 같은 규칙: 쏠 때 정한 몬스터를 따라가는 유도탄, 속도 60
//   - 명중·소멸은 CombatSystem 이 판정하고 CombatEvent 로 알린다 (클라는 연출만)
// =============================================================================
struct Projectile
{
    std::uint32_t        projectileId = 0;
    int                  ownerPlayerId = 0;
    std::uint32_t        targetMonsterId = 0;
    std::array<float, 3> pos{};
    float                speed = 0.0f;
    float                damage = 0.0f;
    float                lifeSeconds = 0.0f;   // 남은 수명. 0 이 되면 소멸
};
