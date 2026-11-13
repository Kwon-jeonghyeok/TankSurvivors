#include "MonsterSystem.h"

void MonsterSystem::Update(std::vector<Monster>& monsters, const std::vector<Tank>& tanks,
    const Terrain& terrain, float deltaSeconds)
{

}

void MonsterSystem::SpawnByTime(std::vector<Monster>& monsters, const std::vector<Tank>& tanks,
    const Terrain& terrain)
{

}

const Tank* MonsterSystem::SelectTarget(const Monster& monster, const std::vector<Tank>& tanks) const
{

}

void MonsterSystem::UpdateAI(Monster& monster, const Tank* target, const Terrain& terrain,
    float deltaSeconds)
{

}