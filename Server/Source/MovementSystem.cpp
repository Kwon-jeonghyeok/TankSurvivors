#include <algorithm>
#include <cmath>

#include "MovementSystem.h"
#include "Tank.h"
#include "Terrain.h"

void MovementSystem::Update(std::vector<Tank>& tanks, const Terrain& terrain, float deltaSeconds)
{
    if (deltaSeconds <= 0.0f)
        return;

    for (Tank& tank : tanks)
    {
        MoveTank(tank, terrain, deltaSeconds);
    }
}

void MovementSystem::MoveTank(Tank& tank, const Terrain& terrain, float deltaSeconds)
{

}
