#pragma once

#include <cstdint>
#include <vector>
#include <unordered_map>

#include "Tank.h"
#include "Monster.h"
#include "Game/Terrain.h"
#include "Systems.h"
#include "Monster.h"

using PlayerId = int;

class ServerWorld
{

public:

    void PrepareRound(std::uint32_t terrainSeed, const std::vector<PlayerId>& playerIds);
    std::uint32_t GetTerrainSeed() const { return m_terrain.GetSeed(); }
    const std::vector<Tank>& GetTanks() const { return m_tanks; }
    const std::unordered_map<std::uint32_t, Monster>& GetMonsters() const { return m_monsters; }
    const Boss* GetBoss() const { return m_boss.get(); }
    const std::vector<RangedBullet>& GetRangedBullets() const { return m_combatSystem.GetRangedBullets(); }
    const std::vector<ShieldState>& GetShields() const { return m_combatSystem.GetShields(); }

    void StartGame(const std::vector<PlayerId>& playerIds);         // 게임 시작 시 준비된 참가자들의 ID로 탱크를 생성한다.
    void RemovePlayer(PlayerId playerId, std::uint32_t serverTick); // 게임 도중 접속이 끊긴 플레이어의 탱크를 제거한다.
    void Tick(float deltaSeconds, std::uint32_t serverTick);        // 한 틱만큼 이동·충돌·전투를 갱신한다. (serverTick: 사건 기록용)
    void Reset();                                                   // 게임이 끝나면 플레이어·탄환 등 이번 판의 상태를 비운다.
    // 해당 탱크에 새 입력을 저장한다. 탱크가 없거나 최신 입력보다 순번이 이전 또는 같으면 false를 반환한다.
    bool SetInput(PlayerId playerId, std::uint8_t keyBits, std::uint32_t inputSeq);
    // 입력이 바뀔 때만 로그를 남길 수 있도록 현재 입력을 조회한다. 실패하면 출력 인자를 변경하지 않는다.
    bool TryGetInput(PlayerId playerId, std::uint8_t& outKeyBits) const;
    // [11/30] 판에서 빠진 플레이어: 탱크는 남기고 입력만 비운다 (제자리 정지, 피해는 계속 받음)
    void ResetInput(PlayerId playerId);
    void SetPlayerConnected(PlayerId playerId, bool connected);   // [12/03] 로비로 복귀·끊김(false) / 재접속(true)

    void LogMonsters() const; // 몬스터 목록을 로그로 찍는다.

    // ---- 전투 (11/15) ----
    // 클릭 발사 요청 1회. 발사 간격·표적 조건을 통과하면 true (Fire 사건이 쌓인다)
    bool TryFire(PlayerId playerId, std::uint32_t serverTick);
    // 세션에서 확인한 플레이어의 대시를 시도한다.
    bool TryStartDash(PlayerId playerId);
    // 이번 틱까지 쌓인 사건을 꺼낸다 (GameServer 가 TCP 로 전송). 꺼낸 뒤 내부 목록은 비워진다
    void TakeEvents(std::vector<CombatEvent>& out);
    // [테스트] 서버 콘솔 x: 살아 있는 몬스터를 모두 처치 (MonsterKill 사건 발생)
    void DebugKillAllMonsters(std::uint32_t serverTick);

    // ---- 경험치 (11/17) ----
    const std::vector<XpDrop>& GetDrops() const { return m_pickupSystem.GetDrops(); }
    // [테스트] 서버 콘솔 o: 첫 두 탱크의 한가운데에 구슬 1개 → 둘이 동시에 다가가 획득 경합 확인
    void DebugSpawnContestDrop(std::uint32_t serverTick);
    // [테스트] 서버 콘솔 p: 플레이어별 레벨·경험치, 남은 구슬, 생성·획득 경험치 총량
    void LogProgress() const;

    // ---- 증강 (11/18) ----
    bool AttemptUpgrade(PlayerId playerId, int ulevel, int Choice, std::uint32_t serverTick);
    void TryAnotherUpgrade(PlayerId playerId, std::uint32_t serverTick);

    // ---- 아이템 (11/20) ----
    const std::vector<ItemDrop>& GetItems() const { return m_itemSystem.GetItems(); }

    // ---- 결과 통계 (11/27) ----
    // 남아 있는 플레이어마다 PlayerResult 사건을 쌓는다 (GameServer::EndRound 가 결과 통지 직전에 호출 → 같은 TCP 로 먼저 도착)
    void PushResultEvents(std::uint32_t serverTick);

    // ---- 재접속 따라잡기 (11/30) ----
    // 재접속한 사람에게만 보낼 현재 상태: 판 시간, 플레이어별 경험치·HP·대시·증강·생사·별·선택 대기, 구슬·아이템·보스·케이지
    void BuildCatchUpEvents(std::uint32_t serverTick, std::vector<CombatEvent>& out) const;

private:


    // 객체 ================================
    Terrain                 m_terrain;
    std::vector<Tank>       m_tanks;
    std::unordered_map<std::uint32_t, Monster> m_monsters;
    std::unique_ptr<Boss>   m_boss;

    // 시스템 ==============================
    MovementSystem  m_movementSystem;
    MonsterSystem   m_monsterSystem;
    BossSystem      m_bossSystem;
    CombatSystem    m_combatSystem;
    PickupSystem        m_pickupSystem;         // [11/17] 경험치구 생성·획득 판정
    ProgressionSystem   m_progressionSystem;    // [11/17] 경험치 지급·레벨
    ItemSystem      m_itemSystem;               // [11/21] 아이템

    // 이번 틱에 일어난 사건 (생성·발사·명중·처치·피격·삭제). TakeEvents 로 비운다
    std::vector<CombatEvent> m_events;

    // [11/20] 마지막으로 알린 플레이어 상태. 바뀌면 PlayerHp·PlayerDash 사건 (클라 HP 바·대시 충전 표시용)
    struct SentPlayerStatus
    {
        int maxHp = -1;             // -1: 아직 안 보냄 → 판 첫 틱에 한 번씩 보낸다
        int dashCharges = -1;
        int dashMaxCharges = -1;
    };
    std::unordered_map<PlayerId, SentPlayerStatus> m_sentStatus;
    void CollectPlayerStatusEvents(std::uint32_t serverTick);

    // BossSpawn·BossHp로 마지막에 알린 값. 흡수와 피해를 모두 반영한 뒤 비교한다.
    struct SentBossStatus
    {
        std::uint32_t bossId = 0;
        float hp = 0.0f;
        float maxHp = 0.0f;
    };
    SentBossStatus m_sentBossStatus{};
    void CollectBossStatusEvents(std::uint32_t serverTick);

    // [11/27] 결과 통계. 이번 틱 사건(m_events[firstEvent..])을 보고 센다 (전투·획득 시스템은 건드리지 않음)
    struct RoundStats
    {
        PlayerResultData data{};
        float lastHp = 0.0f;        // 받은 피해 계산용: HP 가 실린 사건마다 갱신
    };
    std::unordered_map<PlayerId, RoundStats> m_roundStats;
    std::uint32_t m_roundFirstTick = 0;     // 판의 첫 틱 (0 = 아직 Tick 전) → 진행 시간
    void CollectRoundStats(std::size_t firstEvent);

    // 보스 요청을 비우며 회수하고, 유효한 요청을 생성 담당 시스템에 전달한다.
    void ProcessBossAttackRequests(std::uint32_t serverTick);

    void RemoveDeadMonsters();      // 처치된 몬스터를 목록에서 지운다 (MonsterKill 사건은 이미 기록됨)
    // [11/17] m_events[firstEvent..] 중 MonsterKill 마다 그 자리에 경험치구 생성 (몬스터를 지우기 전에 호출: 종류 확인)
    void SpawnDropsForKills(std::size_t firstEvent, std::uint32_t serverTick);
};

