#pragma once

#include <algorithm>
#include <array>
#include <cstdint>

#include "Game/GameTypes.h"
#include "Game/RulesConfig.h"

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

    std::array<UpgradeType, 3> UList;       //[11/18]증강 선택지의 목록.

    int lastUpgradeLevel = 1;       //[11/18]마지막으로 증강 선택지를 출력한 레벨.
    bool WaitSelection = false;     //[11/18]플레이어의 증강 선택을 기다리는 중인가?
    std::uint32_t SelectionTime = 0;//[11/18]마지막으로 증강 선택지를 출력했던 시점.

    int upgrades[6] = {0,};			//[11/18]적용된 업그레이드 목록. 순서는 공격력,이동속도,체력,멀티샷,대쉬,회전방패 순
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
    // 지형·감금 경계에 사용하는 탱크의 전체 충돌 폭·깊이.
    static constexpr float COLLISION_WIDTH = 1.0f;
    static constexpr float COLLISION_DEPTH = 2.0f;
    Tank(int playerId, float x, float y, float z, float yaw, float hp);

    // Accept the first input, then only newer sequence numbers.
    bool TrySetInput(std::uint8_t bits, std::uint32_t seq);
    // [11/30] 판에서 잠시 빠질 때(로비로 복귀·끊김): 입력을 비워 제자리에 멈추고, 다시 돌아온 연결의 순번을 처음부터 받는다
    void ResetInput() { m_state.inputBits = 0; m_hasInput = false; }
    // [12/03] 주인이 접속해 있는지 (로비로 복귀·끊김이면 false, 재접속하면 true). 부활 아이템 대상 선정에 쓴다
    bool    IsConnected() const { return m_connected; }
    void    SetConnected(bool connected) { m_connected = connected; }

    int     GetPlayerId() const { return m_state.playerId; }
    float   GetHp() const { return m_state.hp; }
    bool    IsAlive() const { return m_state.hp > 0.0f; }

    // ---- 전투 (11/15) ----
    void    SetHp(float hp) { m_state.hp = std::clamp(hp, 0.0f, m_maxHp); }
    float   GetFireCooldown() const { return m_fireCooldown; }       // 0 이하이면 발사 가능
    void    SetFireCooldown(float seconds) { m_fireCooldown = seconds; }
    float   GetStarDuration() const { return m_starDuration; }       // 0보다 크면 무적, 이속/공속 증가, 
    void    SetStarDuration(float seconds) { m_starDuration = seconds; }

    float GetFreezeDuration() const { return m_freezeRemainingSeconds; }
    bool IsFrozen() const { return m_freezeRemainingSeconds > 0.0f; }
    // 남은 빙결 시간. 0이면 해제되며, MovementSystem이 매 틱 감소시킨다.
    void SetFreezeDuration(float seconds) { m_freezeRemainingSeconds = (std::max)(0.0f, seconds); }

    int     GetMultishotLevel() const { return m_multishotLevel; }
    void    SetMultishotLevel(int level) { m_multishotLevel = std::clamp(level, 0, MAX_MULTISHOT_LEVEL); }

    int     GetShieldLevel() const { return m_shieldLevel; }
    void    SetShieldLevel(int level) { m_shieldLevel = std::clamp(level, 0, MAX_SHIELD_LEVEL); }

    // 대시 증강은 0~2단계다. 최초 획득과 단계 상승 시 늘어난 최대 충전만큼 보충한다.
    int     GetDashLevel() const { return m_dashLevel; }
    void    SetDashLevel(int level);
    int     GetMaxDashCharges() const { return m_dashLevel == 0 ? 0 : m_dashLevel + 1; }
    bool    IsDashing() const { return m_dash.active; }
    TankDashState&          GetDashState() { return m_dash; }
    const TankDashState&    GetDashState() const { return m_dash; }

    void SetAttackLevel(int level);
    void SetSpeedLevel(int level);
    void SetHealthLevel(int level);

    float GetAttackDamage() const { return m_attackDamage; }
    float GetMaxMoveSpeed() const { return m_maxMoveSpeed; }
    float GetMaxHp() const { return m_maxHp; }

    // ---- 경험치 (11/17) ----
    int     GetXp() const { return m_state.xp; }
    int     GetLevel() const { return m_state.level; }
    // ---- 증강 (11/18) ----
    std::uint32_t       GetSelectionTimestamp() const { return m_state.SelectionTime; }
    bool                IfWaitingSelection() const { return m_state.WaitSelection; }
    bool                IfUpgradeLeft() const { return (m_state.level > m_state.lastUpgradeLevel); }
    
    // ---- 아이템 (11/21) ----
    float   StarSpeedBoost() { if (GetStarDuration() > 0) return 1.5f; else return 1.0f; };
    float   StarTurnBoost() { if (GetStarDuration() > 0) return 1.2f; else return 1.0f; };
    float   StarReloadBoost() { if (GetStarDuration() > 0) return 1.5f; else return 1.0f; };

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
    bool m_connected = true;        // [12/03] 주인이 판에 접속해 있음

    float m_forwardSpeed = 0.0f;
    float m_verticalSpeed = 0.0f;
    bool m_grounded = true;
    bool m_jumpWasDown = false;
    float m_fireCooldown = 0.0f;    // 남은 발사 대기 시간(초). CombatSystem 이 줄인다
    float m_starDuration = 0.0f;     // [11/21] 남은 무적돌진 지속시간(초). CombatSystem에서 줄인다.

    float m_freezeRemainingSeconds = 0.0f;

    float m_attackDamage = RulesConfig::ATTACK_BY_LEVEL[0];
    float m_maxMoveSpeed = RulesConfig::SPEED_BY_LEVEL[0];
    float m_maxHp = RulesConfig::HEALTH_BY_LEVEL[0];
};
