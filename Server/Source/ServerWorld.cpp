#include <algorithm>
#include <cstddef>

#include "ServerWorld.h"
#include "Game/GameTypes.h"
#include "Net/NetError.h"
#include "Codec/Protocol.h"     // EntityType
#include "Game/Progression.h"   // XpForMonster


void ServerWorld::PrepareRound(
    std::uint32_t terrainSeed, const std::vector<PlayerId>& playerIds)
{
    m_tanks.reserve(playerIds.size());
    m_terrain.Generate(terrainSeed);

    Reset();

    constexpr float SPAWN_SPACING = 4.0f;
    constexpr float SPAWN_Z = 0.0f;
    constexpr float INITIAL_YAW = 0.0f;
    constexpr float INITIAL_HP = 100.0f;

    const float firstX = -0.5f * (static_cast<float>(playerIds.size()) - 1.0f) * SPAWN_SPACING;

    for (std::size_t i = 0; i < playerIds.size(); ++i)
    {
        const float x = firstX + static_cast<float>(i) * SPAWN_SPACING;
        const float y = m_terrain.GetHeight(x, SPAWN_Z);
        m_tanks.emplace_back(playerIds[i], x, y, SPAWN_Z, INITIAL_YAW, INITIAL_HP);
        m_roundStats[playerIds[i]].lastHp = INITIAL_HP;     // [11/27] 결과 통계 시작값
    }
}

void ServerWorld::RemovePlayer(PlayerId playerId, std::uint32_t serverTick)
{
    // 해당 플레이어의 탱크를 월드에서 제거한다.
    auto it = std::find_if(m_tanks.begin(), m_tanks.end(),
        [playerId](const Tank& tank)
        {
            return tank.GetPlayerId() == playerId;
        });

    m_sentStatus.erase(playerId);

    // 월드에 없는 플레이어라면 삭제 사건도 만들지 않는다.
    if (it == m_tanks.end())
        return;

    // 월드에 없는 플레이어라면 삭제 사건도 만들지 않는다.
    if (it == m_tanks.end())
        return;

    CombatEvent event{};
    event.kind = CombatEventKind::Despawn;
    event.targetType = static_cast<std::uint8_t>(EntityType::Player);
    event.targetId = static_cast<std::uint32_t>(playerId);
    event.serverTick = serverTick;

    const auto& pos = it->GetState().pos;
    for (int i = 0; i < 3; ++i)
        event.pos[i] = pos[i];

    m_events.push_back(event);

    m_tanks.erase(it);
}

void ServerWorld::Tick(float deltaSeconds, std::uint32_t serverTick)
{
    // 계획서 4장 서버 틱 순서: 이동 → 몬스터(스폰·AI) → 전투(명중·피해) → 드롭·획득 → 정리
    const std::size_t firstEvent = m_events.size();     // 이번 틱 사건의 시작 위치
    if (m_roundFirstTick == 0)
        m_roundFirstTick = serverTick;                  // [11/27] 결과 통계: 판 진행 시간 기준

    // 만료된 케이지는 이동 경계를 검사하기 전에 제거한다.
    m_combatSystem.UpdateCage(deltaSeconds, serverTick, m_events);

    //-------------------[movement update]-------------------
    m_movementSystem.Update(m_tanks, m_terrain, m_combatSystem.GetCage(), deltaSeconds);

    //-------------------[boss update]-------------------
    const BossEncounterPhase previousPhase = m_bossSystem.GetPhase();
    const std::uint32_t previousBossId = m_boss ? m_boss->GetBossId() : 0;
    m_bossSystem.Update(m_boss, m_monsters, m_tanks, m_terrain, deltaSeconds, serverTick, m_events);
    // 새 보스가 생성된 틱에만 TCP 생성 사건을 남긴다.
    if (m_boss && m_boss->IsAlive() && m_boss->GetBossId() != previousBossId)
    {
        const BossState& state = m_boss->GetState();
        CombatEvent e{};
        e.kind = CombatEventKind::BossSpawn;
        e.targetType = static_cast<std::uint8_t>(EntityType::Boss);
        e.serverTick = serverTick;
        e.targetId = state.bossId;
        for (int i = 0; i < 3; ++i)
            e.pos[i] = state.pos[i];
        e.bossSpawn.size = state.size;
        e.bossSpawn.hp = state.hp;
        e.bossSpawn.maxHp = state.maxHp;
        m_events.push_back(e);
        // 생성 사건에 담은 HP를 기준으로 삼아 동일한 값의 중복 송신을 피한다.
        m_sentBossStatus = { state.bossId, state.hp, state.maxHp };
    }
    ProcessBossAttackRequests(serverTick);

    //-------------------[monster update]-------------------
    const BossEncounterPhase currentPhase = m_bossSystem.GetPhase();
    const bool allowSpawn = (currentPhase == BossEncounterPhase::Waiting);
    const bool allowAI = (currentPhase == BossEncounterPhase::Waiting ||
                        (previousPhase == BossEncounterPhase::Fighting &&
                        currentPhase == BossEncounterPhase::Fighting));
    m_monsterSystem.Update(m_monsters, m_tanks, m_terrain, deltaSeconds, serverTick, m_events,
        allowSpawn, allowAI);

    //-------------------[combat update]-------------------
    m_combatSystem.Update(m_tanks, m_monsters, m_boss.get(), m_terrain, deltaSeconds, serverTick, m_events);

    //-------------------[item update]-------------------
    m_itemSystem.Update(m_tanks, deltaSeconds, serverTick, m_events);

    // [11/17] 이번 틱 처치 → 경험치구 생성, 그다음 획득 판정 (이동이 끝난 위치 기준)      [11/21] 아이템 생성/획득 판정 추가
    SpawnDropsForKills(firstEvent, serverTick);
    m_pickupSystem.Resolve(m_tanks, m_progressionSystem, serverTick, m_events);
    m_itemSystem.Resolve(m_tanks, m_progressionSystem, serverTick, m_events);

    //[11/18] ProgressionSystem::Update. 현재로썬 RandUpgrade 함수 호출. 최적화를 위해 개선 필요.
    m_progressionSystem.Update(m_tanks, deltaSeconds, serverTick, m_events);
    RemoveDeadMonsters();
    CollectPlayerStatusEvents(serverTick);      // [11/20] 최대 HP·대시 충전이 바뀌었으면 알림
    CollectBossStatusEvents(serverTick);
    CollectRoundStats(firstEvent);              // [11/27] 이번 틱 사건으로 결과 통계를 센다
}

// =============================================================================
// [11/27] 결과 통계
//   - 이미 만들어진 사건을 세기만 한다 → 각 시스템 코드는 그대로, 클라가 본 사건과 숫자가 같다
// =============================================================================
void ServerWorld::CollectRoundStats(std::size_t firstEvent)
{
    const auto aboutPlayer = [](const CombatEvent& e)
    {
        return e.targetType == static_cast<std::uint8_t>(EntityType::Player);
    };
    const auto find = [this](std::uint32_t playerId) -> RoundStats*
    {
        auto it = m_roundStats.find(static_cast<PlayerId>(playerId));
        return it != m_roundStats.end() ? &it->second : nullptr;
    };

    for (std::size_t i = firstEvent; i < m_events.size(); ++i)
    {
        const CombatEvent& e = m_events[i];
        switch (e.kind)
        {
        case CombatEventKind::MonsterKill:          // sourceId = 처치한 playerId
            if (RoundStats* s = find(e.sourceId))
                ++s->data.kills;
            break;
        case CombatEventKind::DropPickup:           // sourceId = 주운 playerId
            if (RoundStats* s = find(e.sourceId))
                ++s->data.orbs;
            break;
        case CombatEventKind::ItemPickup:           // sourceId = 주운 playerId
            if (RoundStats* s = find(e.sourceId))
                if (s->data.items < 255) ++s->data.items;
            break;
        case CombatEventKind::PlayerXp:             // value = 누적 경험치, sourceId = 레벨
            if (aboutPlayer(e))
                if (RoundStats* s = find(e.targetId)) {
                    s->data.xp = static_cast<std::uint32_t>(e.value);
                    s->data.level = static_cast<std::uint8_t>((std::max)(1u, (std::min)(e.sourceId, 255u)));
                }
            break;
        case CombatEventKind::PlayerDead:
            if (aboutPlayer(e))
                if (RoundStats* s = find(e.targetId))
                    if (s->data.deaths < 255) ++s->data.deaths;
            break;
        case CombatEventKind::PlayerHit:            // value = 남은 HP → 직전 HP 와의 차이가 받은 피해
            if (aboutPlayer(e))
                if (RoundStats* s = find(e.targetId)) {
                    if (s->lastHp > e.value)
                        s->data.damageTaken += s->lastHp - e.value;
                    s->lastHp = e.value;
                }
            break;
        case CombatEventKind::PlayerHp:             // 치유·부활·최대 HP 변경: HP 기준만 맞춘다
        case CombatEventKind::PlayerHeal:
        case CombatEventKind::PlayerRevive:
            if (aboutPlayer(e))
                if (RoundStats* s = find(e.targetId))
                    s->lastHp = e.value;
            break;
        default:
            break;
        }
    }
}

// =============================================================================
// [11/30] 재접속 따라잡기
//   - BASELINE 에는 위치·HP 만 있다. 판 도중에 들어온 클라가 모르는 "지금 상태"를 사건 형식으로 다시 만든다
//   - 몬스터·탄·방패는 UDP 상태로 곧 채워지므로 보내지 않는다
// =============================================================================
void ServerWorld::BuildCatchUpEvents(std::uint32_t serverTick, std::vector<CombatEvent>& out) const
{
    auto make = [serverTick](CombatEventKind kind, EntityType type, std::uint32_t targetId,
        const std::array<float, 3>& pos)
    {
        CombatEvent e{};
        e.kind = kind;
        e.targetType = static_cast<std::uint8_t>(type);
        e.serverTick = serverTick;
        e.targetId = targetId;
        for (int k = 0; k < 3; ++k)
            e.pos[k] = pos[k];
        return e;
    };

    // 판 진행 시간 (클라 타이머·하늘색·보스 시간)
    CombatEvent clock{};
    clock.kind = CombatEventKind::RoundClock;
    clock.serverTick = serverTick;
    clock.value = (m_roundFirstTick != 0 && serverTick >= m_roundFirstTick)
        ? static_cast<float>(serverTick - m_roundFirstTick) / static_cast<float>(GAME_TICK_HZ) : 0.0f;
    out.push_back(clock);

    for (const Tank& tank : m_tanks)
    {
        const PlayerState& s = tank.GetState();
        const std::uint32_t id = static_cast<std::uint32_t>(s.playerId);

        CombatEvent xp = make(CombatEventKind::PlayerXp, EntityType::Player, id, s.pos);
        xp.sourceId = static_cast<std::uint32_t>(s.level);
        xp.value = static_cast<float>(s.xp);
        out.push_back(xp);

        CombatEvent hp = make(CombatEventKind::PlayerHp, EntityType::Player, id, s.pos);
        hp.value = tank.GetHp();
        hp.sourceId = static_cast<std::uint32_t>(tank.GetMaxHp() + 0.5f);
        out.push_back(hp);

        CombatEvent dash = make(CombatEventKind::PlayerDash, EntityType::Player, id, s.pos);
        dash.value = static_cast<float>(tank.GetDashState().charges);
        dash.sourceId = static_cast<std::uint32_t>(tank.GetMaxDashCharges());
        out.push_back(dash);

        // 증강 단계 6개: 단계마다 3비트 (0~4)
        std::uint32_t packed = 0;
        for (int k = 0; k < 6; ++k)
            packed |= static_cast<std::uint32_t>(std::clamp(s.upgrades[k], 0, 7)) << (3 * k);
        CombatEvent up = make(CombatEventKind::PlayerUpgradeLevels, EntityType::Player, id, s.pos);
        up.value = static_cast<float>(packed);
        out.push_back(up);

        if (!tank.IsAlive())
            out.push_back(make(CombatEventKind::PlayerDead, EntityType::Player, id, s.pos));

        if (tank.GetStarDuration() > 0.0f)
        {
            CombatEvent star = make(CombatEventKind::PlayerBuff, EntityType::Player, id, s.pos);
            star.value = tank.GetStarDuration();
            out.push_back(star);
        }

        if (s.WaitSelection)                            // 증강 선택을 기다리는 중이면 선택지를 다시
        {
            CombatEvent sel = make(CombatEventKind::PlayerSelection, EntityType::Player, id, s.pos);
            sel.sourceId = id;
            sel.value = static_cast<float>(
                static_cast<std::uint32_t>(s.lastUpgradeLevel) * 512 +
                static_cast<std::uint32_t>(s.UList[0]) * 64 +
                static_cast<std::uint32_t>(s.UList[1]) * 8 +
                static_cast<std::uint32_t>(s.UList[2]));
            out.push_back(sel);
        }
    }

    for (const XpDrop& drop : m_pickupSystem.GetDrops())
    {
        CombatEvent e = make(CombatEventKind::DropSpawn, EntityType::Drop, drop.dropId, drop.pos);
        e.value = static_cast<float>(drop.xp);
        out.push_back(e);
    }

    for (const ItemDrop& item : m_itemSystem.GetItems())
    {
        CombatEvent e = make(CombatEventKind::ItemSpawn, EntityType::Item, item.itemid, item.pos);
        e.value = static_cast<float>(item.type);
        out.push_back(e);
    }

    if (m_boss && m_boss->IsAlive())
    {
        const BossState& b = m_boss->GetState();
        CombatEvent e = make(CombatEventKind::BossSpawn, EntityType::Boss, b.bossId, b.pos);
        e.bossSpawn.size = b.size;
        e.bossSpawn.hp = b.hp;
        e.bossSpawn.maxHp = b.maxHp;
        out.push_back(e);
    }

    if (const auto* cage = m_combatSystem.GetCage())
    {
        CombatEvent e = make(CombatEventKind::CageSpawn, EntityType::Cage, cage->cageId, cage->center);
        e.sourceId = cage->ownerBossId;
        e.value = cage->remainingSeconds;
        e.cageSpawn.targetPlayerId = static_cast<std::uint32_t>(cage->targetPlayerId);
        for (int k = 0; k < 3; ++k)
            e.cageSpawn.size[k] = cage->size[k];
        out.push_back(e);
    }
}

void ServerWorld::PushResultEvents(std::uint32_t serverTick)
{
    const float seconds = (m_roundFirstTick != 0 && serverTick >= m_roundFirstTick)
        ? static_cast<float>(serverTick - m_roundFirstTick) / static_cast<float>(GAME_TICK_HZ)
        : 0.0f;

    for (const Tank& tank : m_tanks)                // 중간에 나간 사람은 탱크가 없으므로 빠진다
    {
        const PlayerId playerId = tank.GetPlayerId();
        CombatEvent e{};
        e.kind = CombatEventKind::PlayerResult;
        e.targetType = static_cast<std::uint8_t>(EntityType::Player);
        e.serverTick = serverTick;
        e.targetId = static_cast<std::uint32_t>(playerId);
        e.value = seconds;
        const auto& pos = tank.GetState().pos;
        for (int i = 0; i < 3; ++i)
            e.pos[i] = pos[i];
        auto it = m_roundStats.find(playerId);
        if (it != m_roundStats.end())
            e.playerResult = it->second.data;
        m_events.push_back(e);

        const PlayerResultData& r = e.playerResult;
        net::Log("ServerWorld", "결과 통계 player=%d 처치=%u 레벨=%u 경험치=%u 구슬=%u 아이템=%u 사망=%u 받은피해=%.0f 시간=%.0f초",
            playerId, r.kills, r.level, r.xp, r.orbs, r.items, r.deaths, r.damageTaken, seconds);
    }
}

// [11/20] 최대 HP·대시 충전이 바뀐 플레이어만 사건으로 알린다 (클라 HP 바·대시 충전 표시용)
//   - 체력 강화(최대 HP + 회복)·대시 시작(충전 -1)은 TCP 요청 처리 중에, 대시 끝(충전 회복)은 틱 안에서 바뀐다
//     → 어디서 바뀌었든 틱 끝에 지난번 보낸 값과 비교한다
//   - 현재 HP 는 피격 때마다 PlayerHit 으로 이미 가므로, 여기서는 최대 HP 가 바뀔 때만 같이 보낸다
void ServerWorld::CollectPlayerStatusEvents(std::uint32_t serverTick)
{
    for (const Tank& tank : m_tanks)
    {
        SentPlayerStatus& sent = m_sentStatus[tank.GetPlayerId()];
        const PlayerState& state = tank.GetState();

        CombatEvent e;
        e.targetType = static_cast<std::uint8_t>(EntityType::Player);
        e.serverTick = serverTick;
        e.targetId = static_cast<std::uint32_t>(tank.GetPlayerId());
        e.pos[0] = state.pos[0];
        e.pos[1] = state.pos[1];
        e.pos[2] = state.pos[2];

        const int maxHp = static_cast<int>(tank.GetMaxHp() + 0.5f);
        if (maxHp != sent.maxHp)
        {
            e.kind = CombatEventKind::PlayerHp;
            e.value = tank.GetHp();
            e.sourceId = static_cast<std::uint32_t>(maxHp);
            m_events.push_back(e);
            sent.maxHp = maxHp;
        }

        const int charges = tank.GetDashState().charges;
        const int maxCharges = tank.GetMaxDashCharges();
        if (charges != sent.dashCharges || maxCharges != sent.dashMaxCharges)
        {
            e.kind = CombatEventKind::PlayerDash;
            e.value = static_cast<float>(charges);
            e.sourceId = static_cast<std::uint32_t>(maxCharges);
            m_events.push_back(e);
            sent.dashCharges = charges;
            sent.dashMaxCharges = maxCharges;
        }
    }
}

void ServerWorld::CollectBossStatusEvents(std::uint32_t serverTick)
{
    if (!m_boss)
    {
        m_sentBossStatus = {};
        return;
    }

    const BossState& state = m_boss->GetState();
    if (state.bossId == m_sentBossStatus.bossId &&
        state.hp == m_sentBossStatus.hp && state.maxHp == m_sentBossStatus.maxHp)
    {
        return;
    }

    // HP 0도 보내 클라이언트의 생존 상태를 갱신한다.
    CombatEvent e{};
    e.kind = CombatEventKind::BossHp;
    e.targetType = static_cast<std::uint8_t>(EntityType::Boss);
    e.serverTick = serverTick;
    e.targetId = state.bossId;
    e.value = state.hp;
    e.bossHp.maxHp = state.maxHp;
    for (int i = 0; i < 3; ++i)
        e.pos[i] = state.pos[i];
    m_events.push_back(e);
    m_sentBossStatus = { state.bossId, state.hp, state.maxHp };
}

void ServerWorld::ProcessBossAttackRequests(std::uint32_t serverTick)
{
    // TakeAttackRequests()는 추가 방식이므로 매번 빈 목록으로 받는다.
    std::vector<BossAttackRequest> requests;
    m_bossSystem.TakeAttackRequests(requests);
    if (requests.empty() || !m_boss || !m_boss->IsAlive() ||
        m_bossSystem.GetPhase() != BossEncounterPhase::Fighting)
    {
        return;
    }

    const BossConfig& config = m_boss->GetConfig();
    for (const BossAttackRequest& request : requests)
    {
        if (request.bossId != m_boss->GetBossId())
            continue;

        const auto target = std::find_if(m_tanks.begin(), m_tanks.end(), [&](const Tank& tank)
        {
            return tank.GetPlayerId() == request.targetPlayerId && tank.IsAlive();
        });
        if (target == m_tanks.end())
            continue;

        bool created = false;
        switch (request.type)
        {
        case BossAttackType::Throw:
            created = m_monsterSystem.TrySpawnThrownMonster(
                request, config, m_monsters, m_terrain,
                serverTick, m_events);
            break;
        case BossAttackType::Freeze:
            created = m_combatSystem.TryCreateBossIceProjectile(request, config, serverTick, m_events);
            break;
        case BossAttackType::SummonCage:
        {
            // 준비 시점의 좌표가 아닌 실제 생성 시점의 대상 주위에 놓는다.
            BossAttackRequest cageRequest = request;
            cageRequest.targetPos = target->GetState().pos;
            cageRequest.targetPos[1] = m_terrain.GetHeight(
                cageRequest.targetPos[0], cageRequest.targetPos[2]);
            cageRequest.origin = cageRequest.targetPos;
            created = m_combatSystem.TryCreateBossCage(cageRequest, config, serverTick, m_events);
            break;
        }
        default:
            continue;
        }

        // 중복 생성이나 잘못된 설정으로 객체를 만들지 못했으면 실패를 남긴다.
        if (!created)
        {
            net::Log("ServerWorld", "보스 패턴 객체 생성 실패: bossId=%u type=%u tick=%u",
                static_cast<unsigned int>(request.bossId),
                static_cast<unsigned int>(request.type),
                static_cast<unsigned int>(serverTick));
        }
    }
}

bool ServerWorld::TryFire(PlayerId playerId, std::uint32_t serverTick)
{
    for (Tank& tank : m_tanks)
    {
        if (tank.GetPlayerId() == playerId)
            return m_combatSystem.TryFire(tank, m_monsters, m_boss.get(), serverTick, m_events);
    }
    return false;
}

bool ServerWorld::TryStartDash(PlayerId playerId)
{
    for (Tank& tank : m_tanks)
    {
        if (tank.GetPlayerId() == playerId)
            return m_movementSystem.TryStartDash(tank);
    }
    return false;
}

void ServerWorld::TakeEvents(std::vector<CombatEvent>& out)
{
    out.insert(out.end(), m_events.begin(), m_events.end());
    m_events.clear();
}

void ServerWorld::RemoveDeadMonsters()
{
    for (auto it = m_monsters.begin(); it != m_monsters.end();)
    {
        if (!it->second.IsAlive())
            it = m_monsters.erase(it);
        else
            ++it;
    }
}

void ServerWorld::SpawnDropsForKills(std::size_t firstEvent, std::uint32_t serverTick)
{
    const std::size_t endEvent = m_events.size();   // SpawnDrop 이 뒤에 사건을 덧붙이므로 끝을 먼저 고정
    for (std::size_t i = firstEvent; i < endEvent; ++i)
    {
        const CombatEvent e = m_events[i];          // 복사: push_back 으로 벡터가 다시 잡혀도 안전
        if (e.kind != CombatEventKind::MonsterKill ||
            e.targetType != static_cast<std::uint8_t>(EntityType::Monster))
            continue;
        
        const auto it = m_monsters.find(e.targetId);
        if (it == m_monsters.end())
            continue;
        
        const std::array<float, 3> pos = { e.pos[0],e.pos[1],e.pos[2] };

        const int xp = XpForMonster(it->second.GetState().type);   // 강할수록 많이
        float heartchance = 0.01 + (xp * 0.01);                         //Melee 1 percent, Dash 4 percent
        if (m_boss && m_boss->IsAlive()) heartchance *= 5;              //보스 등장시 드랍 확률이 증가한다.
        float chance = pow(xp + 1, 1.5) * 0.0025;                       //Melee 0.25 percent, Dash 2 percent
        if (m_boss && m_boss->IsAlive()) chance *= 3;                   //보스 등장시 드랍 확률이 증가한다.
        if (!m_itemSystem.HeartChanceSpawn(it->second.GetState().monsterId, { e.pos[0], e.pos[1], e.pos[2] }, heartchance, serverTick, m_events))   //하트 드랍을 시도한다.
            if (!m_itemSystem.RandItemChanceSpawn(it->second.GetState().monsterId, { e.pos[0], e.pos[1], e.pos[2] }, chance, serverTick, m_events)) //무작위 아이템 드랍을 시도한다.
                m_pickupSystem.SpawnDrop({ e.pos[0], e.pos[1], e.pos[2] }, xp, e.targetId, serverTick, m_events);                                   //경험치를 드랍한다.
    }
}

void ServerWorld::DebugSpawnContestDrop(std::uint32_t serverTick)
{
    // 살아 있는 탱크 두 대의 한가운데. 한 대뿐이면 그 탱크 앞(+Z) 4칸
    const Tank* a = nullptr;
    const Tank* b = nullptr;
    for (const Tank& tank : m_tanks)
    {
        if (!tank.IsAlive()) continue;
        if (a == nullptr) a = &tank;
        else if (b == nullptr) b = &tank;
    }
    if (a == nullptr)
    {
        net::Log("ServerWorld", "[테스트] 살아 있는 탱크가 없어 구슬을 만들지 않음");
        return;
    }

    const auto& pa = a->GetState().pos;
    std::array<float, 3> pos{ pa[0], pa[1], pa[2] + 4.0f };
    if (b != nullptr)
    {
        const auto& pb = b->GetState().pos;
        pos = { (pa[0] + pb[0]) * 0.5f, 0.0f, (pa[2] + pb[2]) * 0.5f };
    }
    pos[1] = m_terrain.GetHeight(pos[0], pos[2]);

    constexpr int TEST_XP = 5;
    m_pickupSystem.SpawnDrop(pos, TEST_XP, 0, serverTick, m_events);
    net::Log("ServerWorld", "[테스트] 경합 구슬 생성 pos=(%.1f, %.1f, %.1f) xp=%d (playerId %d / %d 사이)",
        pos[0], pos[1], pos[2], TEST_XP, a->GetPlayerId(), b ? b->GetPlayerId() : 0);
}

void ServerWorld::LogProgress() const
{
    net::Log("ServerWorld", "경험치: 생성 %d / 획득 %d, 남은 구슬 %zu개, 몬스터 %zu마리",
        m_pickupSystem.GetSpawnedXp(), m_pickupSystem.GetPickedXp(),
        m_pickupSystem.GetDrops().size(), m_monsters.size());
    for (const Tank& tank : m_tanks)
    {
        net::Log("ServerWorld", "  playerId=%d Lv%d xp=%d %s",
            tank.GetPlayerId(), tank.GetLevel(), tank.GetXp(), tank.IsAlive() ? "" : "(사망)");
    }
}

void ServerWorld::DebugKillAllMonsters(std::uint32_t serverTick)
{
    const std::size_t firstEvent = m_events.size();
    for (auto& [id, monster] : m_monsters)
    {
        if (!monster.IsAlive())
            continue;
        MonsterState& state = monster.GetState();
        state.hp = 0.0f;
        state.behavior = MonsterBehavior::Dead;

        CombatEvent e;
        e.kind = CombatEventKind::MonsterKill;
        e.targetType = static_cast<std::uint8_t>(EntityType::Monster);
        e.serverTick = serverTick;
        e.targetId = id;
        e.pos[0] = state.pos[0]; e.pos[1] = state.pos[1]; e.pos[2] = state.pos[2];
        m_events.push_back(e);
    }
    SpawnDropsForKills(firstEvent, serverTick);     // [11/17] 시험 처치도 구슬을 남긴다
    RemoveDeadMonsters();
    net::Log("ServerWorld", "[테스트] 몬스터 전체 처치");
}

void ServerWorld::Reset()
{
    // 이번 라운드의 객체와 사건을 정리한다.
    m_tanks.clear();
    m_monsters.clear();
    m_boss.reset();

    m_events.clear();
    m_sentStatus.clear();       // [11/20] 새 판은 HP·대시 상태를 처음부터 다시 알린다
    m_sentBossStatus = {};
    m_roundStats.clear();       // [11/27] 결과 통계 (PrepareRound 가 Reset 뒤에 다시 만든다)
    m_roundFirstTick = 0;

    // 각 시스템의 시간·ID·예약·보관 목록을 초기화한다.
    m_monsterSystem.Reset();
    m_bossSystem.Reset();
    m_combatSystem.Reset();
    m_pickupSystem.Reset();
    m_itemSystem.Reset();
}

bool ServerWorld::SetInput(PlayerId playerId, std::uint8_t keyBits, std::uint32_t inputSeq)
{
    for (Tank& tank : m_tanks)
    {
        if (tank.GetPlayerId() == playerId)
            return tank.TrySetInput(keyBits, inputSeq);
    }
    return false;
}

void ServerWorld::ResetInput(PlayerId playerId)
{
    for (Tank& tank : m_tanks)
        if (tank.GetPlayerId() == playerId)
            tank.ResetInput();
}

// [12/03] 접속 여부 표시: 부활 아이템은 접속해 있는 사망자만 살린다 (자리를 비운 사람을 살려도 움직일 수 없으므로)
void ServerWorld::SetPlayerConnected(PlayerId playerId, bool connected)
{
    for (Tank& tank : m_tanks)
        if (tank.GetPlayerId() == playerId)
            tank.SetConnected(connected);
}

bool ServerWorld::TryGetInput(PlayerId playerId, std::uint8_t& outKeyBits) const
{
    for (const Tank& tank : m_tanks)
    {
        if (tank.GetPlayerId() == playerId)
        {
            outKeyBits = tank.GetInputBits();
            return true;
        }
    }
    return false;
}

//[11/18] 클라이언트에서 증강 메세지가 왔을 때
bool ServerWorld::AttemptUpgrade(PlayerId playerId, int ulevel, int Choice, std::uint32_t serverTick)
{
    for (Tank& tank : m_tanks)
    {
        if (tank.GetPlayerId() == playerId)
        {
            return m_progressionSystem.GrantUpgrade(tank, ulevel, Choice, serverTick, m_events);
        }
    }
    return false;
}
//업그레이드가 하나 이상 밀려 있는 경우
void ServerWorld::TryAnotherUpgrade(PlayerId playerId, std::uint32_t serverTick)
{
    for (Tank& tank : m_tanks)
    {
        if (tank.GetPlayerId() == playerId)
        {
            if (tank.IfUpgradeLeft()) m_progressionSystem.SetUpgradeSelection(tank, serverTick, m_events);
        }
    }
}

void ServerWorld::LogMonsters() const
{
    net::Log("ServerWorld", "monsters=%zu", m_monsters.size());

    for (const auto& [monsterId, monster] : m_monsters)
    {
        const MonsterState& state = monster.GetState();

        net::Log("ServerWorld",
            "monsterId=%u pos=(%.2f, %.2f, %.2f) hp=%.1f",
            static_cast<unsigned int>(monsterId),
            state.pos[0], state.pos[1], state.pos[2], state.hp);
    }
}