#include <algorithm>
#include <array>
#include <cmath>
#include <random>

#include "MonsterSystem.h"
#include "BossSystem.h"
#include "Tank.h"
#include "Terrain.h"
#include "Codec/Protocol.h"   // EntityType

// 테스트용 해금 시점(초). 해금 시간이 빠른 순서대로 배치한다.
static constexpr SpawnRule SPAWN_RULES[]
{
    {  0.0f, MonsterType::Melee,      MELEE_CONFIG },
    { 15.0f, MonsterType::Ranged,     RANGED_CONFIG },
    { 30.0f, MonsterType::HeavyMelee, HEAVY_MELEE_CONFIG },
    { 45.0f, MonsterType::Dash,       DASH_CONFIG }
};
//===========================================================================

bool MonsterSystem::TrySpawnThrownMonster(
    const BossAttackRequest& request,
    const BossConfig& bossConfig,
    std::unordered_map<std::uint32_t, Monster>& monsters,
    const Terrain& terrain,
    std::uint32_t serverTick,
    std::vector<CombatEvent>& events)
{
    constexpr float GRAVITY = -60.0f;
    constexpr float FLIGHT_TIME = 0.5f;

    if (request.type != BossAttackType::Throw)
        return false;

    const auto& origin = request.origin;
    const auto& targetPos = request.targetPos;

    // 타겟과 보스 사이의 위치 차이
    const float dx = targetPos[0] - origin[0];
    const float dy = targetPos[1] - origin[1];
    const float dz = targetPos[2] - origin[2];

    // 초기 투척 속도 계산
    const float velocityX = dx / FLIGHT_TIME;
    const float velocityZ = dz / FLIGHT_TIME;

    const float velocityY =
        (dy - 0.5f * GRAVITY * FLIGHT_TIME * FLIGHT_TIME) / FLIGHT_TIME;

    // 몬스터 종류 랜덤 선택
    static std::mt19937 rng{ std::random_device{}() };
    std::uniform_int_distribution<int> pickRule(0, 3);
    //const SpawnRule& selected = SPAWN_RULES[pickRule(rng)];
    const SpawnRule& selected = GetSpawnRule((MonsterType)(pickRule(rng)));

    // 보스 위치에서 몬스터 생성
    Monster* monster = SpawnMonster(
        monsters,
        selected.type,
        origin,
        selected.config,
        serverTick,
        events);

    if (monster == nullptr)
        return false;

    // 투척 상태 초기화
    monster->SetThrown(true);
    monster->SetGrounded(false);
    monster->SetThrowVelocity(velocityX, velocityZ);
    monster->SetVerticalSpeed(velocityY);

    return true;
}

void MonsterSystem::Reset()
{
    m_elapsedSeconds = 0.0f;
    m_lastSpawnTimeSeconds = 0.0f;
    m_nextMonsterId = 1;
}

void MonsterSystem::Update(std::unordered_map<std::uint32_t, Monster>& monsters,
    const std::vector<Tank>& tanks, const Terrain& terrain, float deltaSeconds,
    std::uint32_t serverTick, std::vector<CombatEvent>& events,
    bool allowSpawn, bool allowAI)
{
    if (deltaSeconds <= 0.0f)
        return;

    m_elapsedSeconds += deltaSeconds;

    if (allowSpawn)
        SpawnByTime(monsters, tanks, terrain, serverTick, events);

    if (!allowAI)
        return;

    for (auto& entry : monsters)
    {
        Monster& monster = entry.second;
        MonsterState& state = monster.GetState();

        if (!monster.IsAlive())
            continue;

        if (monster.IsThrown())
        {
            state.targetPlayerId = 0;
            ApplyThrowing(monster, terrain, deltaSeconds);
        }
        else
        {
            const Tank* target = SelectTarget(monster, tanks);
            state.targetPlayerId = target ? target->GetPlayerId() : 0;
            UpdateAI(monster, target, terrain, deltaSeconds);
        }
    }
}

void MonsterSystem::SpawnByTime(std::unordered_map<std::uint32_t, Monster>& monsters,
    const std::vector<Tank>& tanks, const Terrain& terrain,
    std::uint32_t serverTick, std::vector<CombatEvent>& events)
{
    constexpr float SPAWN_INTERVAL_SECONDS = 1.0f;
    constexpr int MAX_MONSTERS = 50;
    constexpr float DEG_TO_RAD = 3.14159265f / 180.0f;
    constexpr float MAP_MARGIN = 5.0f;
    constexpr float SPAWN_LIMIT =
        Terrain::MAP_SIZE * Terrain::BLOCK_SIZE * 0.5f - MAP_MARGIN;

    if (monsters.size() >= MAX_MONSTERS ||
        m_elapsedSeconds - m_lastSpawnTimeSeconds < SPAWN_INTERVAL_SECONDS)
    {
        return;
    }

    // 살아 있는 첫 탱크를 스폰 위치의 기준으로 사용한다.
    const auto anchor = std::find_if(tanks.begin(), tanks.end(),
        [](const Tank& tank)
        {
            return tank.GetHp() > 0.0f;
        });

    if (anchor == tanks.end())
        return;

    // SPAWN_RULES는 해금 시간이 빠른 순서로 정렬되어 있다.
    int unlockedCount = 0;
    for (const SpawnRule& rule : SPAWN_RULES)
    {
        if (m_elapsedSeconds < rule.unlockSeconds)
            break;

        ++unlockedCount;
    }

    if (unlockedCount == 0)
        return;

    static std::mt19937 rng{ std::random_device{}() };
    // 해금된 종류 중 하나를 같은 확률로 고른다.
    std::uniform_int_distribution<int> pickRule(0, unlockedCount - 1);
    //const SpawnRule& selected = SPAWN_RULES[pickRule(rng)];
    const SpawnRule& selected = GetSpawnRule((MonsterType)(pickRule(rng)));

    // 기존 클라이언트 방식대로 방향과 거리(60.0~119.9)를 뽑는다.
    std::uniform_int_distribution<int> angleDegrees(0, 359);
    std::uniform_int_distribution<int> distanceTenths(600, 1199);

    const auto& tankPos = anchor->GetState().pos;
    const float angle = angleDegrees(rng) * DEG_TO_RAD;
    const float distance = distanceTenths(rng) / 10.0f;

    // 맵 경계에서 5만큼 여유를 두고 좌표를 보정한 뒤 지면 높이를 구한다.
    const float x = std::clamp(
        tankPos[0] + distance * std::cos(angle), -SPAWN_LIMIT, SPAWN_LIMIT);
    const float z = std::clamp(
        tankPos[2] + distance * std::sin(angle), -SPAWN_LIMIT, SPAWN_LIMIT);
    const float y = terrain.GetHeight(x, z);

    // 충돌로 스폰이 취소되어도 다음 스폰 간격까지 기다린다.
    m_lastSpawnTimeSeconds = m_elapsedSeconds;

    if (terrain.CheckCollision(x, z, y,
        selected.config.collisionWidth, selected.config.collisionDepth))
    {
        return;
    }

    SpawnMonster(monsters, selected.type, { x, y, z }, selected.config, serverTick, events);
}

Monster* MonsterSystem::SpawnMonster(
    std::unordered_map<std::uint32_t, Monster>& monsters,
    MonsterType type,
    const std::array<float, 3>& spawnPos,
    const MonsterConfig& config,
    std::uint32_t serverTick,
    std::vector<CombatEvent>& events)
{
    const std::uint32_t id = m_nextMonsterId;

    auto [it, inserted] = monsters.try_emplace(
        id, id, type, spawnPos, config);

    if (!inserted)
        return nullptr;

    ++m_nextMonsterId;

    // 몬스터 생성 이벤트
    CombatEvent e{};
    e.kind = CombatEventKind::MonsterSpawn;
    e.targetType = static_cast<std::uint8_t>(EntityType::Monster);
    e.serverTick = serverTick;
    e.targetId = id;
    e.value = static_cast<float>(type);

    e.pos[0] = spawnPos[0];
    e.pos[1] = spawnPos[1];
    e.pos[2] = spawnPos[2];

    events.push_back(e);

    return &it->second;
}

const Tank* MonsterSystem::SelectTarget(const Monster& monster, const std::vector<Tank>& tanks) const
{
    const auto& pos = monster.GetState().pos;

    const Tank* closest = nullptr;
    float closestDistanceSquared = 0.0f;

    for (const Tank& tank : tanks)
    {
        if (tank.GetHp() <= 0.0f)
            continue;

        const auto& tankPos = tank.GetState().pos;
        const float dx = tankPos[0] - pos[0];
        const float dz = tankPos[2] - pos[2];
        const float distanceSquared = dx * dx + dz * dz;

        if (closest == nullptr || distanceSquared < closestDistanceSquared)
        {
            closest = &tank;
            closestDistanceSquared = distanceSquared;
        }
    }

    return closest;
}

namespace
{
    constexpr float DASH_WINDUP_SECONDS = 0.4f;
    constexpr float DASH_SPEED = 60.0f;
    constexpr float DASH_MAX_DISTANCE = 12.0f;

    void UpdateDash(Monster& monster, const Terrain& terrain, float deltaSeconds)
    {
        MonsterState& state = monster.GetState();
        MonsterDashState& dash = state.dash;

        switch (dash.phase)
        {
        case DashPhase::Windup:
            dash.phaseSecondsRemaining -= deltaSeconds;
            if (dash.phaseSecondsRemaining <= 0.0f)
            {
                dash.phase = DashPhase::Dashing;
                dash.phaseSecondsRemaining = 0.0f;
            }
            break;

        case DashPhase::Dashing:
        {
            constexpr float COLLISION_SAMPLE_STEP = Terrain::BLOCK_SIZE * 0.25f;
            const float step = std::min(DASH_SPEED * deltaSeconds, dash.distanceRemaining);
            const int sampleCount = std::max(
                1, static_cast<int>(std::ceil(step / COLLISION_SAMPLE_STEP)));

            const MonsterConfig& config = monster.GetConfig();
            dash.moveStartPos = state.pos;
            const auto& start = dash.moveStartPos;
            float traveled = 0.0f;
            for (int i = 1; i <= sampleCount; ++i)
            {
                const float distance = step * (static_cast<float>(i) / sampleCount);
                const float nextX = start[0] + dash.directionXZ[0] * distance;
                const float nextZ = start[2] + dash.directionXZ[1] * distance;

                if (terrain.CheckCollision(nextX, nextZ, start[1],
                    config.collisionWidth, config.collisionDepth))
                {
                    break;
                }

                state.pos[0] = nextX;
                state.pos[2] = nextZ;
                traveled = distance;
            }

            dash.movedThisTick = state.pos[0] != start[0] || state.pos[2] != start[2];
            dash.distanceRemaining -= traveled;
            if (traveled < step || dash.distanceRemaining <= 0.0f)
                monster.BeginDashRecovery();
            break;
        }

        case DashPhase::Recovery:
            dash.phaseSecondsRemaining -= deltaSeconds;
            if (dash.phaseSecondsRemaining <= 0.0f)
                dash = {};
            break;

        case DashPhase::None:
            break;
        }
    }
}

void MonsterSystem::UpdateAI(Monster& monster, const Tank* target,
    const Terrain& terrain, float deltaSeconds)
{
    constexpr float RAD_TO_DEG = 180.0f / 3.14159265f;
    constexpr float JUMP_SPEED = 20.0f;
    constexpr float GRAVITY = -60.0f;

    MonsterState& state = monster.GetState();
    const MonsterConfig& config = monster.GetConfig();
    auto& pos = state.pos;

    MonsterDashState& dash = state.dash;
    dash.movedThisTick = false;

    bool blocked = false;
    if (dash.phase != DashPhase::None)
    {
        UpdateDash(monster, terrain, deltaSeconds);
    }
    else if (target)
    {
        const auto& targetPos = target->GetState().pos;
        const float dx = targetPos[0] - pos[0];
        const float dy = targetPos[1] - pos[1];
        const float dz = targetPos[2] - pos[2];
        const float horizontalSquared = dx * dx + dz * dz;
        const float rangeSquared = config.attackRange * config.attackRange;

        // 서버 좌표계에서 yaw 0도는 +Z 방향이다.
        if (horizontalSquared > 0.0f)
        {
            state.yaw = std::atan2(dx, dz) * RAD_TO_DEG;
            if (state.yaw < 0.0f)
                state.yaw += 360.0f;
        }

        const float distanceSquared = horizontalSquared + dy * dy;
        if (state.type == MonsterType::Dash && distanceSquared <= rangeSquared &&
            monster.IsGrounded() && monster.GetAttackCooldown() <= 0.0f)
        {
            const float headingRadians = state.yaw / RAD_TO_DEG;
            dash.phase = DashPhase::Windup;
            dash.phaseSecondsRemaining = DASH_WINDUP_SECONDS;
            dash.directionXZ = { std::sin(headingRadians), std::cos(headingRadians) };
            dash.distanceRemaining = DASH_MAX_DISTANCE;
        }
        else if (horizontalSquared > 0.0f && distanceSquared > rangeSquared)
        {
            // 사거리 밖 + 5이면 대상 쪽으로 이동한다.
            const float distance = std::sqrt(horizontalSquared);
            const float step = std::min(config.moveSpeed * deltaSeconds, distance);
            const float nextX = pos[0] + dx / distance * step;
            const float nextZ = pos[2] + dz / distance * step;

            if (nextX != pos[0])
            {
                if (terrain.CheckCollision(nextX, pos[2], pos[1],
                    config.collisionWidth, config.collisionDepth))
                    blocked = true;
                else
                    pos[0] = nextX;
            }

            if (nextZ != pos[2])
            {
                if (terrain.CheckCollision(pos[0], nextZ, pos[1],
                    config.collisionWidth, config.collisionDepth))
                    blocked = true;
                else
                    pos[2] = nextZ;
            }
        }
    }

    // 추적 대상이 없어져도 공중에 있으면 낙하를 계속한다.
    float verticalSpeed = monster.GetVerticalSpeed();
    if (blocked && monster.IsGrounded())
        verticalSpeed = JUMP_SPEED;

    verticalSpeed += GRAVITY * deltaSeconds;
    const float nextY = pos[1] + verticalSpeed * deltaSeconds;
    const float groundY = terrain.GetHeight(pos[0], pos[2]);
    const bool landed = nextY <= groundY;

    pos[1] = landed ? groundY : nextY;
    monster.SetVerticalSpeed(landed ? 0.0f : verticalSpeed);
    monster.SetGrounded(landed);

    if (!target || dash.phase != DashPhase::None)
    {
        state.behavior = MonsterBehavior::Idle;
        return;
    }

    // 이동이 끝난 위치에서 사거리를 다시 확인한다.
    const auto& targetPos = target->GetState().pos;
    const float dx = targetPos[0] - pos[0];
    const float dy = targetPos[1] - pos[1];
    const float dz = targetPos[2] - pos[2];
    const float distanceSquared = dx * dx + dy * dy + dz * dz;
    const float rangeSquared = config.attackRange * config.attackRange;

    if (distanceSquared > rangeSquared)
    {
        state.behavior = MonsterBehavior::Chase;
        return;
    }

    const bool usesAttackState =
        state.type == MonsterType::Melee ||
        state.type == MonsterType::HeavyMelee ||
        state.type == MonsterType::Ranged;

    state.behavior = usesAttackState ? MonsterBehavior::Attack : MonsterBehavior::Idle;
}

void MonsterSystem::ApplyThrowing(Monster& monster, const Terrain& terrain, float deltaSeconds)
{
    constexpr float GRAVITY = -60.0f;

    MonsterState& state = monster.GetState();
    auto& pos = state.pos;

    const auto& velocity = monster.GetThrowVelocity();
    float verticalSpeed = monster.GetVerticalSpeed();

    // 중력 적용
    verticalSpeed += GRAVITY * deltaSeconds;

    // 위치 갱신
    pos[0] += velocity[0] * deltaSeconds;
    pos[1] += verticalSpeed * deltaSeconds;
    pos[2] += velocity[1] * deltaSeconds;

    // 착지 검사
    const float groundY = terrain.GetHeight(pos[0], pos[2]);
    const bool landed = pos[1] <= groundY;

    if (landed)
    {
        pos[1] = groundY;
        verticalSpeed = 0.0f;
        monster.SetThrown(false);
    }

    monster.SetVerticalSpeed(verticalSpeed);
    monster.SetGrounded(landed);

    state.behavior = MonsterBehavior::Idle;
}

SpawnRule MonsterSystem::GetSpawnRule(MonsterType type)
{
    SpawnRule result = { 0,type,TimeScaleConfig(type) };
    switch (type)
    {
    case MonsterType::Melee: {
        result.unlockSeconds = 0.0f;
        break;
        }
    case MonsterType::Ranged: {
        result.unlockSeconds = 15.0f;
        break;
        }
    case MonsterType::HeavyMelee: {
        result.unlockSeconds = 30.0f;
        break;
        }
    case MonsterType::Dash: {
        result.unlockSeconds = 45.0f;
        break;
        }
    }
    return result;
};

MonsterConfig MonsterSystem::TimeScaleConfig(MonsterType type,float basetime)
{
    MonsterConfig increment_config = { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f };
    MonsterConfig result = { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
    switch (type)
    {
    case MonsterType::Melee: {
        result = MELEE_CONFIG;
        increment_config.maxHp += 0.1;
        increment_config.moveSpeed += 0.01;
        break;
        }
    case MonsterType::Ranged: {
        result = RANGED_CONFIG;
        increment_config.maxHp += 0.05;
        break;
        }
    case MonsterType::HeavyMelee: {
        result = HEAVY_MELEE_CONFIG;
        increment_config.maxHp += 0.6;
        break;
        }
    case MonsterType::Dash: {
        result = DASH_CONFIG;
        increment_config.maxHp += 0.4;
        increment_config.moveSpeed += 0.005;
        break;
        }
    }
    result = result + increment_config * (30.0f * (int)((m_elapsedSeconds - basetime) / 30));  //*5(테스트용);
    return result;
}