#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>

#include "Game/GameTypes.h"

enum class BossBehavior : std::uint8_t
{
    Idle,
    Chase,
    Attack,
    Dead
};

enum class BossAttackType : std::uint8_t
{
    Throw,
    Freeze,
    SummonCage
};

// 패턴 준비와 실행·회복 단계를 구분한다.
enum class BossAttackPhase : std::uint8_t
{
    None,
    Windup,
    Active,
    Recovery
};

struct BossAttackState
{
    // phase가 None이면 공격 중이 아니다.
    BossAttackType type = BossAttackType::Throw;
    BossAttackPhase phase = BossAttackPhase::None;
    float phaseSecondsRemaining = 0.0f;

    // 패턴 시작 시 정한 대상과 조준 위치. 일반 추적 대상과 분리한다.
    int targetPlayerId = 0;
    std::array<float, 3> targetPos{};
};

struct BossState
{
    std::uint32_t bossId = 0;
    std::array<float, 3> pos{};
    float yaw = 0.0f;
    float hp = 0.0f;
    float maxHp = 0.0f;
    float size = 1.0f;
    int absorbedMonsterCount = 0;
    int targetPlayerId = 0; // 0이면 추적 대상이 없다.
    BossBehavior behavior = BossBehavior::Idle;
    BossAttackState attack{};
};

// 종류별로 독립적인 재사용 시간과 패턴 진행 규칙.
struct BossAttackConfig
{
    float cooldownSeconds = 0.0f;
    float windupSeconds = 0.0f;
    float activeSeconds = 0.0f;
    float recoverySeconds = 0.0f;
    float damage = 0.0f;
    float range = 0.0f;
};

struct BossConfig
{
    float maxHp;
    float moveSpeed;
    float attackDamage;
    float attackRange; // 몸통 경계에서 추가로 닿는 접촉 공격 거리.
    float attackCooldownSeconds;
    float collisionWidth;
    float collisionDepth;

    // 초기 크기와 몬스터 한 마리를 흡수했을 때의 성장량.
    float initialSize = 1.0f;
    float sizePerAbsorbedMonster = 0.0f;
    float hpPerAbsorbedMonster = 0.0f;

    // 지형 이동·점프·낙하 계산용 수치.
    float jumpSpeed = 0.0f;
    float gravity = 0.0f;

    // 인덱스는 BossAttackType의 Throw, Freeze, SummonCage 순서다.
    std::array<BossAttackConfig, 3> attacks{};
    float throwSpeed = 0.0f;
    float freezeProjectileSpeed = 0.0f;
    float freezeDurationSeconds = 0.0f;
    float cageDurationSeconds = 0.0f;
    std::array<float, 3> cageSize{};
};

class Boss
{
public:
    Boss(const std::array<float, 3>& spawnPos, const BossConfig& config);

    std::uint32_t           GetBossId() const { return m_state.bossId; }
    BossState&              GetState() { return m_state; }
    const BossState&        GetState() const { return m_state; }
    const BossConfig&       GetConfig() const { return m_config; }
    const BossAttackConfig& GetAttackConfig(BossAttackType type) const
    {
        return m_config.attacks.at(static_cast<std::size_t>(type));
    }

    float   GetHp() const { return m_state.hp; }
    float   GetMaxHp() const { return m_state.maxHp; }
    void    SetHp(float hp);
    bool    IsAlive() const;

    // 흡수 횟수·크기·최대 체력을 성장 규칙에 따라 갱신한다.
    void    AbsorbMonster();
    float   GetSize() const { return m_state.size; }
    float   GetCollisionWidth() const { return (std::max)(0.0f, m_config.collisionWidth) * m_state.size; }
    float   GetCollisionDepth() const { return (std::max)(0.0f, m_config.collisionDepth) * m_state.size; }

    // 추적 종료와 접촉 타격에 같은 XZ 중심 거리를 사용한다.
    float GetContactAttackRange() const
    {
        const float bodyRadius = (std::max)(GetCollisionWidth(), GetCollisionDepth()) * 0.5f;
        return bodyRadius + (std::max)(0.0f, m_config.attackRange);
    }

    float   GetVerticalSpeed() const { return m_verticalSpeed; }
    void    SetVerticalSpeed(float speed) { m_verticalSpeed = speed; }
    bool    IsGrounded() const { return m_grounded; }
    void    SetGrounded(bool grounded) { m_grounded = grounded; }

    // 접촉 공격의 남은 대기 시간.
    float   GetAttackCooldown() const { return m_attackCooldown; }
    void    SetAttackCooldown(float seconds) { m_attackCooldown = (std::max)(0.0f, seconds); }

    // 투척·얼음탄·감금의 대기 시간을 각각 보관한다.
    float GetPatternCooldown(BossAttackType type) const;
    void SetPatternCooldown(BossAttackType type, float seconds);

private:
    BossState m_state;
    BossConfig m_config;

    float m_verticalSpeed = 0.0f;
    bool m_grounded = true;
    float m_attackCooldown = 0.0f;
    std::array<float, 3> m_patternCooldowns{};
};
