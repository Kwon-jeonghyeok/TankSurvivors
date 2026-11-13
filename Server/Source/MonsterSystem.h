#pragma once

#include <cstdint>
#include <vector>
#include <unordered_map>

class Monster;
class Tank;
class Terrain;

class MonsterSystem
{
public:

    // 이번 틱의 몬스터 생성, 대상 선택, 행동 갱신을 처리한다.
    void Update(std::unordered_map<std::uint32_t, Monster>& monsters,
        const std::vector<Tank>& tanks, const Terrain& terrain, float deltaSeconds);

    // 새 라운드가 시작되면 스폰 시간과 몬스터 ID 카운터를 초기화한다.
    void Reset();


private:

    void SpawnByTime(std::unordered_map<std::uint32_t, Monster>& monsters,
        const std::vector<Tank>& tanks, const Terrain& terrain);

    // 이번 틱의 탱크 목록에서 대상을 찾는다. 대상이 없으면 nullptr을 반환한다.
    const Tank* SelectTarget(const Monster& monster, const std::vector<Tank>& tanks) const;

    void UpdateAI(Monster& monster, const Tank* target, const Terrain& terrain,
        float deltaSeconds);

    float m_elapsedSeconds = 0.0f;
    float m_lastSpawnTimeSeconds = 0.0f;
    std::uint32_t m_nextMonsterId = 1;
};
