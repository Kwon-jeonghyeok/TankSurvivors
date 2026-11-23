#include "Boss.h"

#include <algorithm>
#include <cstddef>

Boss::Boss(const std::array<float, 3>& spawnPos, const BossConfig& config)
    : m_config(config)
{
    m_state.pos = spawnPos;
    m_state.maxHp = std::max(0.0f, m_config.maxHp);
    m_state.hp = m_state.maxHp;
    m_state.size = std::max(0.0f, m_config.initialSize);

    for (std::size_t i = 0; i < m_patternCooldowns.size(); ++i)
        m_patternCooldowns[i] = std::max(0.0f, m_config.attacks[i].cooldownSeconds);

    if (m_state.hp <= 0.0f)
        m_state.behavior = BossBehavior::Dead;
}

void Boss::SetHp(float hp)
{
    m_state.hp = std::clamp(hp, 0.0f, m_state.maxHp);

    if (m_state.hp <= 0.0f)
    {
        m_state.behavior = BossBehavior::Dead;
        m_state.targetPlayerId = 0;
        m_state.attack = {};
    }
}

bool Boss::IsAlive() const
{
    return m_state.hp > 0.0f && m_state.behavior != BossBehavior::Dead;
}

void Boss::AbsorbMonster()
{
    if (!IsAlive())
        return;

    ++m_state.absorbedMonsterCount;
    const float absorbedCount = static_cast<float>(m_state.absorbedMonsterCount);
    const float previousMaxHp = m_state.maxHp;

    m_state.size = std::max(0.0f,
        m_config.initialSize + m_config.sizePerAbsorbedMonster * absorbedCount);
    m_state.maxHp = std::max(0.0f,
        m_config.maxHp + m_config.hpPerAbsorbedMonster * absorbedCount);

    // 성장으로 늘어난 최대 체력만큼만 회복해 기존에 입은 피해를 유지한다.
    const float addedHp = std::max(0.0f, m_state.maxHp - previousMaxHp);
    SetHp(m_state.hp + addedHp);
}

float Boss::GetPatternCooldown(BossAttackType type) const
{
    return m_patternCooldowns.at(static_cast<std::size_t>(type));
}

void Boss::SetPatternCooldown(BossAttackType type, float seconds)
{
    m_patternCooldowns.at(static_cast<std::size_t>(type)) = std::max(0.0f, seconds);
}