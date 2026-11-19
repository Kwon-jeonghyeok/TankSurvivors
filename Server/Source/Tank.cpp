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
