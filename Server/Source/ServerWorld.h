#pragma once

#include <cstdint>
#include <vector>

#include "Tank.h"
#include "Monster.h"
#include "Terrain.h"
#include "Systems.h"

using PlayerId = int;

class ServerWorld
{

public:

    void PrepareRound(std::uint32_t terrainSeed, const std::vector<PlayerId>& playerIds);
    std::uint32_t GetTerrainSeed() const { return m_terrain.GetSeed(); }
    const std::vector<Tank>& GetTanks() const { return m_tanks; }

    void StartGame(const std::vector<PlayerId>& playerIds); // 게임 시작 시 준비된 참가자들의 ID로 탱크를 생성한다.
    void RemovePlayer(PlayerId playerId);                   // 게임 도중 접속이 끊긴 플레이어의 탱크를 제거한다.
    void Tick(float deltaSeconds);                          // 한 틱만큼 이동·충돌·전투를 갱신한다.
    void Reset();                                           // 게임이 끝나면 플레이어·탄환 등 이번 판의 상태를 비운다.
    // Store newer input for an existing tank. Return false for missing or stale input.
    bool SetInput(PlayerId playerId, std::uint8_t keyBits, std::uint32_t inputSeq);
    // Read the current input for change-only logging. Preserve output on failure.
    bool TryGetInput(PlayerId playerId, std::uint8_t& outKeyBits) const;

    void LogMonsters() const; // 몬스터 목록을 로그로 찍는다.

private:


    // 객체 ================================
    Terrain                 m_terrain;
    std::vector<Tank>       m_tanks;
    std::vector<Monster>    m_monsters;

    // 시스템 ==============================
    MovementSystem  m_movementSystem;
    MonsterSystem   m_monsterSystem;
};

