#pragma once

#include <vector>

class Tank;
class Terrain;

class MovementSystem
{
public:
    // 모든 탱크의 입력을 반영하여 이동 상태를 갱신한다.
    void Update(std::vector<Tank>& tanks, const Terrain& terrain, float deltaSeconds);
    bool TryStartJump(Tank& tank);

private:
    // 탱크 한 대의 이동·회전과 지형 판정을 처리한다.
    void MoveTank(Tank& tank, const Terrain& terrain, float deltaSeconds);
};