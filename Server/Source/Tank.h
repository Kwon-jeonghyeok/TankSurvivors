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
    int xp = 0;         // [11/17] 누적 경험치 (ProgressionSystem 이 올린다)
    int level = 1;      // [11/17] 1 ~ GAME_MAX_LEVEL (Shared/Game/Progression.h)

    int upgrades[6] = {0,};			//[11/18]업그레이드 목록. 순서는 공격력,이동속도,체력,멀티샷,대쉬,회전방패 순.
    bool isPstared=false;           //[11/18]
    float pstarTime=0;			    //[11/18]pstarTime은 현재로썬 남은 지속시간. 구현 과정에서 종료 시간으로써 사용해야 할지도.
};

class Tank
{
public:
    Tank(int playerId, float x, float y, float z, float yaw, float hp);

    // Accept the first input, then only newer sequence numbers.
    bool TrySetInput(std::uint8_t bits, std::uint32_t seq);

    int     GetPlayerId() const { return m_state.playerId; }
    float   GetHp() const { return m_state.hp; }
    bool    IsAlive() const { return m_state.hp > 0.0f; }

    // ---- 전투 (11/15) ----
    void    SetHp(float hp) { m_state.hp = hp < 0.0f ? 0.0f : hp; }
    float   GetFireCooldown() const { return m_fireCooldown; }       // 0 이하이면 발사 가능
    void    SetFireCooldown(float seconds) { m_fireCooldown = seconds; }

    // ---- 경험치 (11/17) ----
    int     GetXp() const { return m_state.xp; }
    int     GetLevel() const { return m_state.level; }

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
    float m_fireCooldown = 0.0f;    // 남은 발사 대기 시간(초). CombatSystem 이 줄인다
};
