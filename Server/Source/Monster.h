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


private:

    MonsterState    m_state;
    MonsterConfig   m_config;
};
