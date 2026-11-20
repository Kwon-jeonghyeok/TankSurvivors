#include "Tank.h"

Tank::Tank(int playerId, float x, float y, float z, float yaw, float hp)
{
    m_state.playerId = playerId;
    m_state.pos = { x, y, z };
    m_state.yaw = yaw;
    m_state.hp = hp;
}

void Tank::SetDashLevel(int level)
{
    const int previousMaxCharges = GetMaxDashCharges();
    m_dashLevel = std::clamp(level, 0, MAX_DASH_LEVEL);
    if (m_dashLevel == 0)
    {
        m_dash = {};
        return;
    }

    const int maxCharges = GetMaxDashCharges();
    const int addedCharges = std::max(0, maxCharges - previousMaxCharges);
    m_dash.charges = std::clamp(m_dash.charges + addedCharges, 0, maxCharges);
}

bool Tank::TrySetInput(std::uint8_t bits, std::uint32_t seq)
{
    if (m_hasInput)
    {
        // Unsigned subtraction handles wraparound. Only the next half-range
        // is newer; duplicates and ambiguous half-range jumps are rejected.
        const std::uint32_t distance = seq - m_state.lastInputSeq;
        if (distance == 0 || distance >= 0x80000000u)
            return false;
    }

    m_state.inputBits = bits;
    m_state.lastInputSeq = seq;
    m_hasInput = true;
    return true;
}

void Tank::SetAttackLevel(int level)
{
    level = std::clamp(level, 0, RulesConfig::MAX_STAT_LEVEL);
    m_attackDamage = RulesConfig::ATTACK_BY_LEVEL[level];
}

void Tank::SetSpeedLevel(int level)
{
    level = std::clamp(level, 0, RulesConfig::MAX_STAT_LEVEL);
    m_maxMoveSpeed = RulesConfig::SPEED_BY_LEVEL[level];
}

void Tank::SetHealthLevel(int level)
{
    level = std::clamp(level, 0, RulesConfig::MAX_STAT_LEVEL);

    const float previousMaxHp = m_maxHp;
    m_maxHp = RulesConfig::HEALTH_BY_LEVEL[level];

    // 최대 체력이 증가한 만큼만 회복한다.
    const float addedHp = std::max(0.0f, m_maxHp - previousMaxHp);
    SetHp(GetHp() + addedHp);
}