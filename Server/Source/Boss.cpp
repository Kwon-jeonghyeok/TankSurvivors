#include "Boss.h"

Boss::Boss(const std::array<float, 3>& spawnPos, const BossConfig& config)
    : m_config(config)
{
    m_state.pos = spawnPos;
    m_state.hp = config.maxHp;
}