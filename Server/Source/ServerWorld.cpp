#include "ServerWorld.h"

#include <cstddef>

void ServerWorld::PrepareRound(
    std::uint32_t terrainSeed, const std::vector<PlayerId>& playerIds)
{
    m_tanks.reserve(playerIds.size());
    m_terrain.Generate(terrainSeed);
    m_tanks.clear();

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

void ServerWorld::Tick(float deltaSeconds)
{
    m_movementSystem.Update(m_tanks, m_terrain, deltaSeconds);
    m_monsterSystem.Update(m_monsters, m_tanks, m_terrain, deltaSeconds);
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
