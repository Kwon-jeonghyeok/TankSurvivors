#include "Tank.h"

Tank::Tank(int playerId, float x, float y, float z, float yaw, float hp)
{
    m_state.playerId = playerId;
    m_state.pos = { x, y, z };
    m_state.yaw = yaw;
    m_state.hp = hp;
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
