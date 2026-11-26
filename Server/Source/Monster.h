#pragma once

#include <array>
#include <cstdint>

#include "Game/GameTypes.h"

enum class MonsterBehavior : std::uint8_t
{
    Idle,
    Chase,
    Attack,
    Dead
};

struct MonsterDashState
{
    DashPhase phase = DashPhase::None;
    float phaseSecondsRemaining = 0.0f;
    std::array<float, 2> directionXZ{};
    float distanceRemaining = 0.0f;
    std::array<float, 3> moveStartPos{};
    bool movedThisTick = false;
};

struct MonsterState
{
    std::uint32_t monsterId = 0;
    MonsterType type = MonsterType::Melee;
    std::array<float, 3> pos{};
    float yaw = 0.0f;
    float hp = 0.0f;
    int targetPlayerId = 0; // 0 means no target.
    MonsterBehavior behavior = MonsterBehavior::Idle;
    MonsterDashState dash{};
};

struct MonsterConfig
{
    float maxHp;
    float moveSpeed;
    float attackDamage;
    float attackRange;
    float attackCooldownSeconds;
    float collisionWidth;
    float collisionDepth;
    MonsterConfig operator+(const MonsterConfig& other) const {
        return
        {
            this->maxHp + other.maxHp,
            this->moveSpeed + other.moveSpeed,
            this->attackDamage + other.attackDamage,
            this->attackRange + other.attackRange,
            this->attackCooldownSeconds + other.attackCooldownSeconds,
            this->collisionWidth + other.collisionWidth,
            this->collisionDepth + other.collisionDepth
        };
    }
    MonsterConfig operator*(float other) const {
        return
        {
            this->maxHp * other,
            this->moveSpeed * other,
            this->attackDamage * other,
            this->attackRange * other,
            this->attackCooldownSeconds * other,

            this->collisionWidth,
            this->collisionDepth
        };
    }
};

class Monster
{
public:

    Monster(std::uint32_t id, MonsterType type,
        const std::array<float, 3>& spawnPos, const MonsterConfig& config);

    MonsterState&       GetState() { return m_state; }
    const MonsterState& GetState() const { return m_state; }
    MonsterConfig&      GetConfig() { return m_config; }

    float   GetVerticalSpeed() const { return m_verticalSpeed; }
    void    SetVerticalSpeed(float speed) { m_verticalSpeed = speed; }
    bool    IsGrounded() const { return m_grounded; }
    void    SetGrounded(bool grounded) { m_grounded = grounded; }
    bool    IsThrown() const { return m_thrown; }
    void    SetThrown(bool thrown) { m_thrown = thrown; }

    // ---- 전투 (11/15) ----
    bool    IsAlive() const { return m_state.hp > 0.0f && m_state.behavior != MonsterBehavior::Dead; }
    float   GetAttackCooldown() const { return m_attackCooldown; }   // 0 이하이면 공격 가능
    void    SetAttackCooldown(float seconds) { m_attackCooldown = seconds; }
    void    BeginDashRecovery();

    const std::array<float, 2>& GetThrowVelocity() const { return m_throwVelocityXZ; }
    void SetThrowVelocity(float x, float z) { m_throwVelocityXZ = { x, z }; }

private:

    MonsterState    m_state;
    MonsterConfig   m_config;

    std::array<float, 2> m_throwVelocityXZ{};
    float m_verticalSpeed = 0.0f;
    bool m_grounded = true;
    bool m_thrown = false;
    float m_attackCooldown = 0.0f;  // 남은 공격 대기 시간(초)
};
