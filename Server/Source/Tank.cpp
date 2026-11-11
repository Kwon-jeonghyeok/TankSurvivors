#include "Tank.h"

Tank::Tank(int playerId, float x, float y, float z, float yaw, float hp)
{
    m_state.playerId = playerId;
    m_state.pos = { x, y, z };
    m_state.yaw = yaw;
    m_state.hp = hp;
}

void Tank::SetInput(std::uint8_t bits, std::uint32_t seq)
{
    m_state.inputBits = bits;
    m_state.lastInputSeq = seq;
}
