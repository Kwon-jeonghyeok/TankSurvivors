#pragma once

#include <cstdint>
#include <vector>
#include <unordered_map>

#include "Game/GameTypes.h"   // CombatEvent
#include "Monster.h"

class Monster;
class Tank;
class Terrain;
struct BossAttackRequest;
struct BossConfig;

//===========================================================================
// 몬스터 종류별 초기 설정. 기본 근접형 외 수치는 테스트용이다.
constexpr MonsterConfig MELEE_CONFIG
{
    20.0f, // 최대 체력
    15.0f, // 이동 속도
    5.0f,  // 공격력
    1.5f,  // 공격 사거리
    1.0f,  // 공격 재사용 대기시간(초)
    1.0f,  // 충돌 너비
    1.0f   // 충돌 깊이
};

constexpr MonsterConfig RANGED_CONFIG
{
    30.0f, // 최대 체력
    18.0f, // 이동 속도
    5.0f,  // 공격력
    15.0f, // 공격 사거리
    1.5f,  // 공격 재사용 대기시간(초)
    1.0f,  // 충돌 너비
    1.0f   // 충돌 깊이
};

constexpr MonsterConfig HEAVY_MELEE_CONFIG
{
    60.0f, // 최대 체력
    10.0f, // 이동 속도
    5.0f,  // 공격력
    1.5f,  // 공격 사거리
    1.0f,  // 공격 재사용 대기시간(초)
    1.0f,  // 충돌 너비
    1.0f   // 충돌 깊이
};

constexpr MonsterConfig DASH_CONFIG
{
    80.0f, // 최대 체력
    15.0f, // 이동 속도
    10.0f, // 공격력
    8.0f,  // 돌진을 준비하는 거리
    2.0f,  // 공격 재사용 대기시간(초)
    1.5f,  // 충돌 너비
    1.5f   // 충돌 깊이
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


class MonsterSystem
{
public:

    SpawnRule GetSpawnRule(MonsterType type);
    MonsterConfig TimeScaleConfig(MonsterType type, float basetime=0);

    // 이번 틱의 몬스터 생성, 대상 선택, 행동 갱신을 처리한다.
    // 새로 생긴 몬스터는 events 에 MonsterSpawn 으로 남긴다 (11/15)
    void Update(std::unordered_map<std::uint32_t, Monster>& monsters,
        const std::vector<Tank>& tanks, const Terrain& terrain, float deltaSeconds,
        std::uint32_t serverTick, std::vector<CombatEvent>& events,
        bool allowSpawn = true, bool allowAI = true);

    // 새 라운드가 시작되면 스폰 시간과 몬스터 ID 카운터를 초기화한다.
    void Reset();

    // 보스의 투척 요청 진입점. 객체 생성 구현 전까지는 false를 반환한다.
    bool TrySpawnThrownMonster(const BossAttackRequest& request,
        const BossConfig& bossConfig, std::unordered_map<std::uint32_t, Monster>& monsters,
        const Terrain& terrain, std::uint32_t serverTick, std::vector<CombatEvent>& events);
private:

    void SpawnByTime(std::unordered_map<std::uint32_t, Monster>& monsters,
        const std::vector<Tank>& tanks, const Terrain& terrain,
        std::uint32_t serverTick, std::vector<CombatEvent>& events);

    Monster* SpawnMonster(std::unordered_map<std::uint32_t, Monster>& monsters,
        MonsterType type, const std::array<float, 3>& spawnPos, const MonsterConfig& config,
        std::uint32_t serverTick, std::vector<CombatEvent>& events);

    // 이번 틱의 탱크 목록에서 대상을 찾는다. 대상이 없으면 nullptr을 반환한다.
    const Tank* SelectTarget(const Monster& monster, const std::vector<Tank>& tanks) const;

    void UpdateAI(Monster& monster, const Tank* target, const Terrain& terrain,
        float deltaSeconds);

    void ApplyThrowing(Monster& monster, const Terrain& terrain, float deltaSeconds);

    float m_elapsedSeconds = 0.0f;
    float m_lastSpawnTimeSeconds = 0.0f;
    std::uint32_t m_nextMonsterId = 1;
};