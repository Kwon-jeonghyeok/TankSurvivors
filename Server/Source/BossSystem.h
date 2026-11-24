#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <unordered_map>
#include <vector>

#include "Boss.h"

class Monster;
class Tank;
class Terrain;
struct CombatEvent;

// 라운드의 보스 진행 단계. BossBehavior와 별도로 관리한다.
enum class BossEncounterPhase : std::uint8_t
{
    Waiting,
    Gathering,
    Fighting,
    Finished
};

// 공격 객체 생성·피해 판정 쪽에 넘기는 서버 내부 요청. 통신 메시지가 아니다.
struct BossAttackRequest
{
    BossAttackType type = BossAttackType::Throw;
    std::uint32_t bossId = 0;
    int targetPlayerId = 0;
    std::array<float, 3> origin{};
    std::array<float, 3> targetPos{};
};

class BossSystem
{
public:
    BossSystem();

    // 생성된 보스는 월드가 소유한다. nullptr인 상태부터 집결·생성·성장·전투를 갱신한다.
    void Update(std::unique_ptr<Boss>& boss,
        std::unordered_map<std::uint32_t, Monster>& monsters,
        const std::vector<Tank>& tanks, const Terrain& terrain, float deltaSeconds,
        std::uint32_t serverTick, std::vector<CombatEvent>& events);

    // 생성·성장·패턴 수치를 설정한다.
    void SetConfig(const BossConfig& config);
    BossEncounterPhase GetPhase() const;

    // 패턴의 실제 실행 시점에 쌓인 요청을 꺼낸다.
    void TakeAttackRequests(std::vector<BossAttackRequest>& outRequests);

    // 새 라운드의 경과 시간·집결 대상·요청 목록을 초기화한다.
    void Reset();

private:
    bool ShouldBeginGathering() const;
    void BeginGathering(const std::unordered_map<std::uint32_t, Monster>& monsters);

    // 집결 대상을 중앙으로 이동시키고, 도착하면 보스 생성과 흡수를 처리한다.
    void UpdateGathering(std::unique_ptr<Boss>& boss,
        std::unordered_map<std::uint32_t, Monster>& monsters,
        const Terrain& terrain, float deltaSeconds,
        std::uint32_t serverTick, std::vector<CombatEvent>& events);
    void MoveGatheringMonster(Monster& monster, const Terrain& terrain, float deltaSeconds);
    bool HasReachedGatherPoint(const Monster& monster) const;
    std::unique_ptr<Boss> CreateBoss(const Terrain& terrain);
    void AbsorbMonster(Boss& boss, Monster& monster);
    bool IsGatheringComplete(const std::unordered_map<std::uint32_t, Monster>& monsters) const;

    // 살아 있는 플레이어 중 대상을 선택한다. 없으면 nullptr을 반환한다.
    const Tank* SelectTarget(const Boss& boss, const std::vector<Tank>& tanks) const;
    void UpdateAI(Boss& boss, const Tank* target, const Terrain& terrain, float deltaSeconds);
    void UpdateMovement(Boss& boss, const Tank* target, const Terrain& terrain, float deltaSeconds);

    // 패턴별 대기 시간과 준비·실행·회복 단계를 갱신한다.
    void UpdateAttackCooldowns(Boss& boss, float deltaSeconds);
    void UpdateAttack(Boss& boss, const Tank* target, float deltaSeconds);
    void BeginAttack(Boss& boss, BossAttackType type, const Tank& target);
    void EndAttack(Boss& boss);

    // 각 패턴의 실행 요청을 등록한다. 조준 정보는 BossAttackState를 사용한다.
    void ThrowAttack(const Boss& boss);
    void FreezeAttack(const Boss& boss);
    void SummonCage(const Boss& boss);

    static constexpr float GATHER_START_SECONDS = 60.0f;
    std::array<float, 3> m_gatherPoint{};
    float m_gatherArrivalRadius = 1.0f;
    float m_elapsedSeconds = 0.0f;
    BossEncounterPhase m_phase = BossEncounterPhase::Waiting;

    // 집결 시작 시의 대상 ID만 보관하고, 흡수하거나 사라지면 제외한다.
    std::vector<std::uint32_t> m_gatheringMonsterIds;
    std::uint32_t m_nextBossId = 1;
    BossConfig m_config{};
    std::vector<BossAttackRequest> m_attackRequests;
};
