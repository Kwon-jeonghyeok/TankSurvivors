#pragma once

#include <algorithm>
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
};

// 대시의 일시 상태. 증강 단계는 Tank가 별도로 보관한다.
struct TankDashState
{
    int charges = 0;                        // 현재 사용 가능한 충전 수
    bool active = false;                    // 대시 이동 진행 여부
    std::array<float, 2> directionXZ{};      // 시작 시 확정한 수평 단위 방향
    float distanceRemaining = 0.0f;         // 남은 대시 거리
    float cooldownRemainingSeconds = 0.0f; // 사용 종료 후 남은 쿨타임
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

    int GetMultishotLevel() const { return m_multishotLevel; }
    void SetMultishotLevel(int level) { m_multishotLevel = std::clamp(level, 0, MAX_MULTISHOT_LEVEL); }

    int GetShieldLevel() const { return m_shieldLevel; }
    void SetShieldLevel(int level) { m_shieldLevel = std::clamp(level, 0, MAX_SHIELD_LEVEL); }

    // 대시 증강은 0~2단계다. 최초 획득과 단계 상승 시 늘어난 최대 충전만큼 보충한다.
    int GetDashLevel() const { return m_dashLevel; }
    void SetDashLevel(int level);
    int GetMaxDashCharges() const { return m_dashLevel == 0 ? 0 : m_dashLevel + 1; }
    bool IsDashing() const { return m_dash.active; }
    TankDashState& GetDashState() { return m_dash; }
    const TankDashState& GetDashState() const { return m_dash; }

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
    static constexpr int MAX_MULTISHOT_LEVEL = 3;
    static constexpr int MAX_SHIELD_LEVEL = 3;
    static constexpr int MAX_DASH_LEVEL = 2;

    PlayerState m_state;
    int m_multishotLevel = 0;
    int m_shieldLevel = 0;
    int m_dashLevel = 0;
    TankDashState m_dash{};
    bool m_hasInput = false;

    float m_forwardSpeed = 0.0f;
    float m_verticalSpeed = 0.0f;
    bool m_grounded = true;
    bool m_jumpWasDown = false;
    float m_fireCooldown = 0.0f;    // 남은 발사 대기 시간(초). CombatSystem 이 줄인다
};
