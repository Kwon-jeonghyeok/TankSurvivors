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

void Monster::BeginDashRecovery()
{
    constexpr float DASH_RECOVERY_SECONDS = 0.4f;
    m_state.dash.phase = DashPhase::Recovery;
    m_state.dash.phaseSecondsRemaining = DASH_RECOVERY_SECONDS;
    m_state.dash.distanceRemaining = 0.0f;
    SetAttackCooldown(m_config.attackCooldownSeconds);
}
