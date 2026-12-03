#include "BossSystem.h"

#include <algorithm>
#include <cmath>

#include "Monster.h"
#include "Tank.h"
#include "Game/Terrain.h"
#include "Game/RulesConfig.h"
#include "Codec/Protocol.h"   // EntityType

namespace
{
    // 보스의 기본 수치. 밸런스 조정은 이 설정에서 한다.
    constexpr BossConfig BOSS_CONFIG
    {
        500.0f, // 초기 최대 체력
        10.0f,  // 이동 속도
        10.0f,  // 접촉 공격력
        2.0f,   // 몸통 경계에서의 접촉 공격 거리
        1.0f,   // 접촉 공격 간격(초)
        1.0f,   // 크기 1일 때의 충돌 폭
        1.0f,   // 크기 1일 때의 충돌 깊이
        3.0f,   // 초기 크기
        0.75f,   // 몬스터 한 마리 흡수 시 크기 증가량
        50.0f, // 몬스터 한 마리 흡수 시 최대 체력 증가량
        20.0f,  // 점프 초기 속도
        -60.0f, // 중력

        // 패턴별 대기·준비·회복 시간과 사거리.
        {{
            //Throw
            {   
                5.0f,   // cooldownSeconds
                0.5f,   // windupSeconds
                0.2f,   // activeSeconds
                1.0f,   // recoverySeconds
                0.0f,   // damage
                400.0f  // range
            },
        
            // Freeze: 기존 로컬 보스의 10초 주기를 기준으로 한다.
            {
                10.0f,  // cooldownSeconds
                0.5f,   // windupSeconds
                0.2f,   // activeSeconds
                1.0f,   // recoverySeconds
                0.0f,   // damage: 얼음탄은 빙결만 적용한다.
                400.0f  // range
            },

            // SummonCage: 기존 로컬 Stage의 15초 주기를 기준으로 한다.
            {
                25.0f,  // cooldownSeconds
                0.5f,   // windupSeconds
                0.2f,   // activeSeconds
                1.0f,   // recoverySeconds
                0.0f,   // damage
                400.0f  // range
            }
        }},

        0.0f,   // 투척 속도
        30.0f,  // 얼음탄 속도 (기존 60의 절반)
        3.0f,   // 빙결 지속 시간 (초)
        10.0f,  // 감금 지속 시간 (초)
        { 100.0f, 20.0f, 100.0f } // 감금 영역의 전체 폭·높이·깊이
    };

    constexpr float RAD_TO_DEG = 180.0f / 3.14159265f;
    constexpr float GATHER_SPEED_MULTIPLIER = 10.0f;
    constexpr float MONSTER_JUMP_SPEED = 20.0f;
    constexpr float MONSTER_GRAVITY = -60.0f;

    // 기존 클라이언트의 패턴 검사 순서를 유지한다.
    constexpr std::array<BossAttackType, 3> ATTACK_PRIORITY
    {
        BossAttackType::Throw,
        BossAttackType::SummonCage,
        BossAttackType::Freeze
    };

    struct GroundMoveConfig
    {
        float speed = 0.0f;
        float stopDistance = 0.0f;
        float width = 0.0f;
        float depth = 0.0f;
        float jumpSpeed = 0.0f;
        float gravity = 0.0f;
    };

    float HorizontalDistanceSquared(const std::array<float, 3>& a,
        const std::array<float, 3>& b)
    {
        const float dx = a[0] - b[0];
        const float dz = a[2] - b[2];
        return dx * dx + dz * dz;
    }

    // 빠른 집결 이동도 지형을 통과하지 않도록 경로를 잘라 검사한다.
    void MoveOnTerrain(std::array<float, 3>& pos, float& yaw,
        float& verticalSpeed, bool& grounded, const std::array<float, 3>& targetPos,
        const GroundMoveConfig& config, const Terrain& terrain, float deltaSeconds)
    {
        const float dx = targetPos[0] - pos[0];
        const float dz = targetPos[2] - pos[2];
        const float distanceSquared = dx * dx + dz * dz;
        bool blocked = false;

        if (distanceSquared > 0.0f)
        {
            yaw = std::atan2(dx, dz) * RAD_TO_DEG;
            if (yaw < 0.0f)
                yaw += 360.0f;

            const float distance = std::sqrt(distanceSquared);
            const float step = std::min(std::max(0.0f, config.speed) * deltaSeconds,
                std::max(0.0f, distance - config.stopDistance));

            if (step > 0.0f)
            {
                const float sampleStep = Terrain::BLOCK_SIZE * 0.25f;
                const int sampleCount = std::max(1,
                    static_cast<int>(std::ceil(step / sampleStep)));
                const auto start = pos;
                bool blockedX = false;
                bool blockedZ = false;

                for (int i = 1; i <= sampleCount; ++i)
                {
                    const float traveled = step * static_cast<float>(i) / sampleCount;
                    const float nextX = start[0] + dx / distance * traveled;
                    const float nextZ = start[2] + dz / distance * traveled;

                    if (!blockedX && nextX != pos[0])
                    {
                        blockedX = terrain.CheckCollision(nextX, pos[2], pos[1],
                            config.width, config.depth);
                        if (!blockedX)
                            pos[0] = nextX;
                    }

                    if (!blockedZ && nextZ != pos[2])
                    {
                        blockedZ = terrain.CheckCollision(pos[0], nextZ, pos[1],
                            config.width, config.depth);
                        if (!blockedZ)
                            pos[2] = nextZ;
                    }

                    if (blockedX && blockedZ)
                        break;
                }
                blocked = blockedX || blockedZ;
            }
        }

        if (blocked && grounded)
            verticalSpeed = std::max(0.0f, config.jumpSpeed);

        verticalSpeed += config.gravity * deltaSeconds;
        const float nextY = pos[1] + verticalSpeed * deltaSeconds;
        const float groundY = terrain.GetHeight(pos[0], pos[2]);
        grounded = nextY <= groundY;
        pos[1] = grounded ? groundY : nextY;
        if (grounded)
            verticalSpeed = 0.0f;
    }
}

BossSystem::BossSystem()
    : m_config(BOSS_CONFIG)
{
}

void BossSystem::Update(std::unique_ptr<Boss>& boss,
    std::unordered_map<std::uint32_t, Monster>& monsters,
    const std::vector<Tank>& tanks, const Terrain& terrain, float deltaSeconds,
    std::uint32_t serverTick, std::vector<CombatEvent>& events)
{
    if (!std::isfinite(deltaSeconds) || deltaSeconds <= 0.0f ||
        m_phase == BossEncounterPhase::Finished)
    {
        return;
    }

    m_elapsedSeconds += deltaSeconds;

    if (boss && !boss->IsAlive())
    {
        m_phase = BossEncounterPhase::Finished;
        m_attackRequests.clear();
        return;
    }

    if (ShouldBeginGathering())
        BeginGathering(monsters);

    if (m_phase == BossEncounterPhase::Gathering)
    {
        UpdateGathering(boss, monsters, terrain, deltaSeconds, serverTick, events);
        return;
    }

    if (m_phase != BossEncounterPhase::Fighting)
        return;

    if (!boss)
    {
        m_phase = BossEncounterPhase::Finished;
        return;
    }

    const Tank* target = SelectTarget(*boss, tanks);
    UpdateAI(*boss, target, terrain, deltaSeconds);
}

void BossSystem::SetConfig(const BossConfig& config)
{
    m_config = config;
}

BossEncounterPhase BossSystem::GetPhase() const
{
    return m_phase;
}

void BossSystem::TakeAttackRequests(std::vector<BossAttackRequest>& outRequests)
{
    outRequests.insert(outRequests.end(), m_attackRequests.begin(), m_attackRequests.end());
    m_attackRequests.clear();
}

void BossSystem::Reset()
{
    m_elapsedSeconds = 0.0f;
    m_phase = BossEncounterPhase::Waiting;
    m_gatheringMonsterIds.clear();
    m_nextBossId = 1;
    m_attackRequests.clear();
}

bool BossSystem::ShouldBeginGathering() const
{
    return m_phase == BossEncounterPhase::Waiting &&
        m_elapsedSeconds >= RulesConfig::BOSS_GATHER_START_SECONDS;
}

void BossSystem::BeginGathering(const std::unordered_map<std::uint32_t, Monster>& monsters)
{
    m_gatheringMonsterIds.clear();
    m_gatheringMonsterIds.reserve(monsters.size());

    for (const auto& entry : monsters)
    {
        if (entry.second.IsAlive())
            m_gatheringMonsterIds.push_back(entry.first);
    }

    std::sort(m_gatheringMonsterIds.begin(), m_gatheringMonsterIds.end());
    m_phase = BossEncounterPhase::Gathering;
}

void BossSystem::UpdateGathering(std::unique_ptr<Boss>& boss,
    std::unordered_map<std::uint32_t, Monster>& monsters,
    const Terrain& terrain, float deltaSeconds,
    std::uint32_t serverTick, std::vector<CombatEvent>& events)
{
    for (auto id = m_gatheringMonsterIds.begin(); id != m_gatheringMonsterIds.end();)
    {
        auto monster = monsters.find(*id);
        if (monster == monsters.end() || !monster->second.IsAlive())
        {
            id = m_gatheringMonsterIds.erase(id);
            continue;
        }

        MoveGatheringMonster(monster->second, terrain, deltaSeconds);
        if (!HasReachedGatherPoint(monster->second))
        {
            ++id;
            continue;
        }

        if (!boss)
            boss = CreateBoss(terrain);
        if (!boss)
            return;

        AbsorbMonster(*boss, monster->second);

        // 흡수는 처치 보상 없이 사라지므로 Despawn으로 클라이언트에도 삭제를 알린다.
        const MonsterState& state = monster->second.GetState();
        CombatEvent despawn{};
        despawn.kind = CombatEventKind::Despawn;
        despawn.targetType = static_cast<std::uint8_t>(EntityType::Monster);
        despawn.serverTick = serverTick;
        despawn.sourceId = boss->GetBossId();
        despawn.targetId = state.monsterId;
        for (int i = 0; i < 3; ++i)
            despawn.pos[i] = state.pos[i];
        events.push_back(despawn);

        monsters.erase(monster);
        id = m_gatheringMonsterIds.erase(id);
    }

    if (!IsGatheringComplete(monsters))
        return;

    // 집결할 몬스터가 없어도 보스 전투로 넘어갈 수 있게 한다.
    if (!boss)
        boss = CreateBoss(terrain);
    if (boss)
        m_phase = BossEncounterPhase::Fighting;
}

void BossSystem::MoveGatheringMonster(Monster& monster, const Terrain& terrain,
    float deltaSeconds)
{
    MonsterState& state = monster.GetState();
    const MonsterConfig& config = monster.GetConfig();
    state.targetPlayerId = 0;
    state.behavior = MonsterBehavior::Chase;
    state.dash = {};

    GroundMoveConfig movement;
    movement.speed = std::max(0.0f, config.moveSpeed) * GATHER_SPEED_MULTIPLIER;
    movement.width = std::max(0.0f, config.collisionWidth);
    movement.depth = std::max(0.0f, config.collisionDepth);
    movement.jumpSpeed = MONSTER_JUMP_SPEED;
    movement.gravity = MONSTER_GRAVITY;

    float verticalSpeed = monster.GetVerticalSpeed();
    bool grounded = monster.IsGrounded();
    MoveOnTerrain(state.pos, state.yaw, verticalSpeed, grounded,
        m_gatherPoint, movement, terrain, deltaSeconds);
    monster.SetVerticalSpeed(verticalSpeed);
    monster.SetGrounded(grounded);
}

bool BossSystem::HasReachedGatherPoint(const Monster& monster) const
{
    return HorizontalDistanceSquared(monster.GetState().pos, m_gatherPoint) <=
        m_gatherArrivalRadius * m_gatherArrivalRadius;
}

std::unique_ptr<Boss> BossSystem::CreateBoss(const Terrain& terrain)
{
    if (!std::isfinite(m_config.maxHp) || m_config.maxHp <= 0.0f)
        return {};

    auto spawnPos = m_gatherPoint;
    spawnPos[1] = terrain.GetHeight(spawnPos[0], spawnPos[2]);
    auto boss = std::make_unique<Boss>(spawnPos, m_config);
    boss->GetState().bossId = m_nextBossId++;
    return boss;
}

void BossSystem::AbsorbMonster(Boss& boss, Monster& monster)
{
    if (!boss.IsAlive() || !monster.IsAlive())
        return;

    boss.AbsorbMonster();
    MonsterState& state = monster.GetState();
    state.hp = 0.0f;
    state.behavior = MonsterBehavior::Dead;
    state.targetPlayerId = 0;
    state.dash = {};
    monster.SetVerticalSpeed(0.0f);
}

bool BossSystem::IsGatheringComplete(
    const std::unordered_map<std::uint32_t, Monster>& monsters) const
{
    for (std::uint32_t id : m_gatheringMonsterIds)
    {
        const auto monster = monsters.find(id);
        if (monster != monsters.end() && monster->second.IsAlive())
            return false;
    }
    return true;
}

const Tank* BossSystem::SelectTarget(const Boss& boss, const std::vector<Tank>& tanks) const
{
    const BossState& state = boss.GetState();
    if (state.attack.phase != BossAttackPhase::None)
    {
        for (const Tank& tank : tanks)
        {
            if (tank.GetPlayerId() == state.attack.targetPlayerId)
                return tank.IsAlive() ? &tank : nullptr;
        }
        return nullptr;
    }

    const Tank* nearest = nullptr;
    float nearestSquared = 0.0f;
    for (const Tank& tank : tanks)
    {
        if (!tank.IsAlive())
            continue;

        const float distanceSquared = HorizontalDistanceSquared(state.pos, tank.GetState().pos);
        if (!nearest || distanceSquared < nearestSquared ||
            (distanceSquared == nearestSquared && tank.GetPlayerId() < nearest->GetPlayerId()))
        {
            nearest = &tank;
            nearestSquared = distanceSquared;
        }
    }
    return nearest;
}

void BossSystem::UpdateAI(Boss& boss, const Tank* target, const Terrain& terrain,
    float deltaSeconds)
{
    BossState& state = boss.GetState();
    state.targetPlayerId = target ? target->GetPlayerId() : 0;

    UpdateAttackCooldowns(boss, deltaSeconds);
    UpdateMovement(boss, target, terrain, deltaSeconds);
    UpdateAttack(boss, target, deltaSeconds);

    if (state.attack.phase != BossAttackPhase::None)
        state.behavior = BossBehavior::Attack;
    else if (!target)
        state.behavior = BossBehavior::Idle;
    else
    {
        const float range = boss.GetContactAttackRange();
        state.behavior = HorizontalDistanceSquared(state.pos, target->GetState().pos) <= range * range
            ? BossBehavior::Attack : BossBehavior::Chase;
    }
}

void BossSystem::UpdateMovement(Boss& boss, const Tank* target, const Terrain& terrain,
    float deltaSeconds)
{
    BossState& state = boss.GetState();
    const BossConfig& config = boss.GetConfig();
    GroundMoveConfig movement;
    if (target && state.attack.phase == BossAttackPhase::None)
        movement.speed = std::max(0.0f, config.moveSpeed);
    movement.stopDistance = boss.GetContactAttackRange();
    movement.width = boss.GetCollisionWidth();
    movement.depth = boss.GetCollisionDepth();
    movement.jumpSpeed = std::max(0.0f, config.jumpSpeed);
    movement.gravity = std::min(0.0f, config.gravity);

    const auto targetPos = target ? target->GetState().pos : state.pos;
    float verticalSpeed = boss.GetVerticalSpeed();
    bool grounded = boss.IsGrounded();
    MoveOnTerrain(state.pos, state.yaw, verticalSpeed, grounded,
        targetPos, movement, terrain, deltaSeconds);
    boss.SetVerticalSpeed(verticalSpeed);
    boss.SetGrounded(grounded);
}

void BossSystem::UpdateAttackCooldowns(Boss& boss, float deltaSeconds)
{
    boss.SetAttackCooldown(boss.GetAttackCooldown() - deltaSeconds);
    for (BossAttackType type : ATTACK_PRIORITY)
        boss.SetPatternCooldown(type, boss.GetPatternCooldown(type) - deltaSeconds);
}

void BossSystem::UpdateAttack(Boss& boss, const Tank* target, float deltaSeconds)
{
    BossState& state = boss.GetState();
    BossAttackState& attack = state.attack;
    bool started = false;

    if (attack.phase == BossAttackPhase::None)
    {
        if (!target)
            return;

        const float distanceSquared = HorizontalDistanceSquared(state.pos, target->GetState().pos);
        for (BossAttackType type : ATTACK_PRIORITY)
        {
            const BossAttackConfig& config = boss.GetAttackConfig(type);
            if (boss.GetPatternCooldown(type) > 0.0f || config.range <= 0.0f ||
                distanceSquared > config.range * config.range)
            {
                continue;
            }

            BeginAttack(boss, type, *target);
            started = true;
            break;
        }
        if (!started)
            return;
    }

    // 새로 시작한 준비 시간은 다음 틱부터 줄인다. 0초 단계는 즉시 넘어간다.
    float remainingSeconds = started ? 0.0f : deltaSeconds;
    for (int transition = 0; transition < 3; ++transition)
    {
        if (attack.phase == BossAttackPhase::Windup &&
            (!target || !target->IsAlive() || target->GetPlayerId() != attack.targetPlayerId))
        {
            EndAttack(boss);
            return;
        }

        if (attack.phaseSecondsRemaining > remainingSeconds)
        {
            attack.phaseSecondsRemaining -= remainingSeconds;
            return;
        }

        remainingSeconds -= std::max(0.0f, attack.phaseSecondsRemaining);
        attack.phaseSecondsRemaining = 0.0f;
        const BossAttackConfig& config = boss.GetAttackConfig(attack.type);

        switch (attack.phase)
        {
        case BossAttackPhase::Windup:
            switch (attack.type)
            {
            case BossAttackType::Throw:
                ThrowAttack(boss);
                break;
            case BossAttackType::Freeze:
                FreezeAttack(boss);
                break;
            case BossAttackType::SummonCage:
                SummonCage(boss);
                break;
            }
            boss.SetPatternCooldown(attack.type, config.cooldownSeconds - remainingSeconds);
            attack.phase = BossAttackPhase::Active;
            attack.phaseSecondsRemaining = std::max(0.0f, config.activeSeconds);
            break;

        case BossAttackPhase::Active:
            attack.phase = BossAttackPhase::Recovery;
            attack.phaseSecondsRemaining = std::max(0.0f, config.recoverySeconds);
            break;

        case BossAttackPhase::Recovery:
            EndAttack(boss);
            return;

        default:
            EndAttack(boss);
            return;
        }
    }
}

void BossSystem::BeginAttack(Boss& boss, BossAttackType type, const Tank& target)
{
    BossState& state = boss.GetState();
    state.attack = {};
    state.attack.type = type;
    state.attack.phase = BossAttackPhase::Windup;
    state.attack.phaseSecondsRemaining = std::max(0.0f, boss.GetAttackConfig(type).windupSeconds);
    state.attack.targetPlayerId = target.GetPlayerId();
    state.attack.targetPos = target.GetState().pos;
    state.behavior = BossBehavior::Attack;
}

void BossSystem::EndAttack(Boss& boss)
{
    BossState& state = boss.GetState();
    state.attack = {};
    state.behavior = state.targetPlayerId == 0 ? BossBehavior::Idle : BossBehavior::Chase;
}

void BossSystem::ThrowAttack(const Boss& boss)
{
    const BossState& state = boss.GetState();
    BossAttackRequest request{};
    request.type = BossAttackType::Throw;
    request.bossId = state.bossId;
    request.targetPlayerId = state.attack.targetPlayerId;
    request.origin = state.pos;
    request.origin[1] += state.size * 0.5f;
    request.targetPos = state.attack.targetPos;
    m_attackRequests.push_back(request);
}

void BossSystem::FreezeAttack(const Boss& boss)
{
    const BossState& state = boss.GetState();
    BossAttackRequest request{};
    request.type = BossAttackType::Freeze;
    request.bossId = state.bossId;
    request.targetPlayerId = state.attack.targetPlayerId;
    request.origin = state.pos;
    request.origin[1] += state.size * 0.5f;
    request.targetPos = state.attack.targetPos;
    m_attackRequests.push_back(request);
}

void BossSystem::SummonCage(const Boss& boss)
{
    const BossState& state = boss.GetState();
    BossAttackRequest request{};
    request.type = BossAttackType::SummonCage;
    request.bossId = state.bossId;
    request.targetPlayerId = state.attack.targetPlayerId;
    request.origin = state.attack.targetPos;
    request.targetPos = state.attack.targetPos;
    m_attackRequests.push_back(request);
}
