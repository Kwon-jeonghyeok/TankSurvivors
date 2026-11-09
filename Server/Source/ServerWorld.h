#pragma once

#include <cstdint>
#include <vector>

#include "Terrain.h"

using PlayerId = int;

class ServerWorld
{

public:

    struct PlayerState
    {
        PlayerId playerId;
        float x;
        float y;
        float z;
        float yaw;
        float hp;
    };

    void PrepareRound(std::uint32_t terrainSeed, const std::vector<PlayerId>& playerIds);
    std::uint32_t GetTerrainSeed() const { return m_terrain.GetSeed(); }
    const std::vector<PlayerState>& GetPlayers() const { return m_players; }

    void StartGame(const std::vector<PlayerId>& playerIds); // 게임 시작 시 준비된 참가자들의 ID로 탱크를 생성한다.
    void RemovePlayer(PlayerId playerId);                   // 게임 도중 접속이 끊긴 플레이어의 탱크를 제거한다.
    void Tick(float deltaSeconds);                          // 한 틱만큼 이동·충돌·전투를 갱신한다.
    void Reset();                                           // 게임이 끝나면 플레이어·탄환 등 이번 판의 상태를 비운다.
    

private:

    Terrain m_terrain;
    std::vector<PlayerState> m_players;

    // 플레이어, 탱크와 같은 객체

};

