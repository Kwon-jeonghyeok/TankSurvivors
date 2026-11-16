#include <cstddef>

#include "ServerWorld.h"
#include "Net/NetError.h"
#include "Codec/Protocol.h"     // EntityType


void ServerWorld::PrepareRound(
    std::uint32_t terrainSeed, const std::vector<PlayerId>& playerIds)
{
    m_tanks.reserve(playerIds.size());
    m_terrain.Generate(terrainSeed);
    m_tanks.clear();

    // [11/15] 이전 판의 몬스터·포탄·사건을 비운다 (몬스터 ID 도 1부터 다시)
    m_monsters.clear();
    m_rangedBullets.clear();
    m_events.clear();
    m_monsterSystem.Reset();
    m_combatSystem.Reset();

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
    // 계획서 4장 서버 틱 순서: 이동 → 몬스터(스폰·AI) → 전투(명중·피해) → 정리
    m_movementSystem.Update(m_tanks, m_terrain, deltaSeconds);
    m_monsterSystem.Update(m_monsters, m_tanks, m_terrain, deltaSeconds, serverTick, m_events);
    m_combatSystem.Update(m_tanks, m_monsters, m_rangedBullets, deltaSeconds, serverTick, m_events);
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

void ServerWorld::DebugKillAllMonsters(std::uint32_t serverTick)
{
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