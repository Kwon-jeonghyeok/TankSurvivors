#pragma once

#include <array>
#include <cstdint>

struct PlayerState
{
    int playerId = 0;
    std::array<float, 3> pos{};
    float yaw = 0.0f;
    float hp = 100.0f;
    std::uint8_t inputBits = 0;
    std::uint32_t lastInputSeq = 0;
};

class Tank
{
public:
    Tank(int playerId, float x, float y, float z, float yaw, float hp);

    // Accept the first input, then only newer sequence numbers.
    bool TrySetInput(std::uint8_t bits, std::uint32_t seq);

    int     GetPlayerId() const { return m_state.playerId; }
    float   GetHp() const { return m_state.hp; }

    std::uint8_t        GetInputBits() const { return m_state.inputBits; }
    std::uint32_t       GetInputSeq() const { return m_state.lastInputSeq; }

    PlayerState&        GetState() { return m_state; }
    const PlayerState&  GetState() const { return m_state; }

    float   GetForwardSpeed() const { return m_forwardSpeed; }
    void    SetForwardSpeed(float speed) { m_forwardSpeed = speed; }

    float   GetVerticalSpeed() const { return m_verticalSpeed; }
    void    SetVerticalSpeed(float speed) { m_verticalSpeed = speed; }

    bool    IsGrounded() const { return m_grounded; }
    void    SetGrounded(bool grounded) { m_grounded = grounded; }

    bool    WasJumpDown() const { return m_jumpWasDown; }
    void    SetJumpDown(bool down) { m_jumpWasDown = down; }

private:
    PlayerState m_state;
    bool m_hasInput = false;

    float m_forwardSpeed = 0.0f;
    float m_verticalSpeed = 0.0f;
    bool m_grounded = true;
    bool m_jumpWasDown = false;
};
