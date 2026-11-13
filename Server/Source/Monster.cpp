#include "Monster.h"

Monster::Monster(std::uint32_t id, MonsterType type,
    const std::array<float, 3>& spawnPos, const MonsterConfig& config)
    : m_config(config)
{
    m_state.monsterId = id;
    m_state.type = type;
    m_state.pos = spawnPos;
    m_state.hp = config.maxHp;
}
