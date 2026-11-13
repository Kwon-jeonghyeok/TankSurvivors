#pragma once

#include <array>
#include <cstdint>

enum class MonsterType : std::uint8_t
{
    Melee,
    Ranged,
    Dash
};

enum class MonsterBehavior : std::uint8_t
{
    Idle,
    Chase,
    Attack,
    Dead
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


private:

    MonsterState    m_state;
    MonsterConfig   m_config;

    float m_verticalSpeed = 0.0f;
    bool m_grounded = true;
};
