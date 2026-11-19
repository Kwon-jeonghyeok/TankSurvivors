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
    m_tanks.clear();

    // [11/15] 이전 판의 몬스터·포탄·사건을 비운다 (몬스터 ID 도 1부터 다시)
    m_monsters.clear();
    m_events.clear();
    m_monsterSystem.Reset();
    m_combatSystem.Reset();
    m_pickupSystem.Reset();     // [11/17] 이전 판 경험치구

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

        m_tanks.back().SetMultishotLevel(3);    // [테스트] 생성되는 모든 Tank 의 Multishot level 을 3으로 지정
        m_tanks.back().SetShieldLevel(3);       // [테스트] 생성되는 모든 Tank 의 Shield level 을 3으로 지정
        m_tanks.back().SetDashLevel(2);
    }
}

void ServerWorld::StartGame(const std::vector<PlayerId>& playerIds)
{

}

void ServerWorld::RemovePlayer(PlayerId playerId)
{

}

void ServerWorld::Tick(float deltaSeconds, std::uint32_t serverTick)
{
    // 계획서 4장 서버 틱 순서: 이동 → 몬스터(스폰·AI) → 전투(명중·피해) → 드롭·획득 → 정리
    const std::size_t firstEvent = m_events.size();     // 이번 틱 사건의 시작 위치

    m_movementSystem.Update(m_tanks, m_terrain, deltaSeconds);
    m_monsterSystem.Update(m_monsters, m_tanks, m_terrain, deltaSeconds, serverTick, m_events);
    m_combatSystem.Update(m_tanks, m_monsters, m_terrain, deltaSeconds, serverTick, m_events);

    // [11/17] 이번 틱 처치 → 경험치구 생성, 그다음 획득 판정 (이동이 끝난 위치 기준)
    SpawnDropsForKills(firstEvent, serverTick);
    m_pickupSystem.Resolve(m_tanks, m_progressionSystem, serverTick, m_events);

    //[11/18] ProgressionSystem::Update. 현재로썬 RandUpgrade 함수 호출. 최적화를 위해 개선 필요.
    m_progressionSystem.Update(m_tanks, deltaSeconds, serverTick, m_events);
    RemoveDeadMonsters();
}

bool ServerWorld::TryFire(PlayerId playerId, std::uint32_t serverTick)
{
    for (Tank& tank : m_tanks)
    {
        if (tank.GetPlayerId() == playerId)
            return m_combatSystem.TryFire(tank, m_monsters, serverTick, m_events);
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

        const int xp = XpForMonster(it->second.GetState().type);   // 강할수록 많이
        m_pickupSystem.SpawnDrop({ e.pos[0], e.pos[1], e.pos[2] }, xp, e.targetId, serverTick, m_events);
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
            if (!m_progressionSystem.GrantUpgrade(tank, ulevel, Choice, serverTick, m_events)) return true;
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