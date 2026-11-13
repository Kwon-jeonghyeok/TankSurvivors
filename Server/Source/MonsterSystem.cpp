#include <algorithm>
#include <array>
#include <cmath>
#include <random>

#include "MonsterSystem.h"
#include "Monster.h"
#include "Tank.h"
#include "Terrain.h"

//===========================================================================
// 몬스터 유형에 따른 초기값
// TODO: 몬스터 4종 구현 시 더 추가 예정, 현재는 근접 몬스터만
constexpr MonsterConfig MELEE_CONFIG
{
    20.0f, // 최대 체력
    20.0f, // 이동 속도
    5.0f,  // 공격력
    1.5f,  // 공격 사거리
    1.0f,  // 공격 재사용 대기시간(초)
    1.0f,  // 충돌 너비
    1.0f   // 충돌 깊이
};
//===========================================================================


//===========================================================================
// 스폰 규칙을 갖는다.
struct SpawnRule
{
    float unlockSeconds;
    MonsterType type;
    MonsterConfig config;
};

// 해금 시간이 빠른 순서대로 배치한다.
static constexpr SpawnRule SPAWN_RULES[]
{
    { 0.0f, MonsterType::Melee, MELEE_CONFIG }
    // TODO: 몬스터 4종 구현 시 더 추가 예정
};
//===========================================================================

void MonsterSystem::Update(std::unordered_map<std::uint32_t, Monster>& monsters,
    const std::vector<Tank>& tanks, const Terrain& terrain, float deltaSeconds)
{
    if (deltaSeconds <= 0.0f)
        return;

    m_elapsedSeconds += deltaSeconds;
    SpawnByTime(monsters, tanks, terrain);

    for (auto& entry : monsters)
    {
        Monster& monster = entry.second;
        MonsterState& state = monster.GetState();

        if (state.hp <= 0.0f || state.behavior == MonsterBehavior::Dead)
            continue;

        const Tank* target = SelectTarget(monster, tanks);
        state.targetPlayerId = target ? target->GetPlayerId() : 0;

        UpdateAI(monster, target, terrain, deltaSeconds);
    }
}

void MonsterSystem::SpawnByTime(std::unordered_map<std::uint32_t, Monster>& monsters,
    const std::vector<Tank>& tanks, const Terrain& terrain)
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
    const SpawnRule& selected = SPAWN_RULES[pickRule(rng)];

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

    const std::uint32_t id = m_nextMonsterId;
    const std::array<float, 3> spawnPos{ x, y, z };

    monsters.try_emplace(id, id, selected.type, spawnPos, selected.config);
    ++m_nextMonsterId;
}

const Tank* MonsterSystem::SelectTarget(const Monster& monster, const std::vector<Tank>& tanks) const
{
    return nullptr;
}

void MonsterSystem::UpdateAI(Monster& monster, const Tank* target, const Terrain& terrain,
    float deltaSeconds)
{

}