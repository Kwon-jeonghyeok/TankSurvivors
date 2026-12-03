#pragma once

#include <cstdint>
#include <vector>

// =============================================================================
// [12/03] 지형 데이터와 판정 (계획서 6장: Shared 의 Terrain)
//   서버와 클라가 같은 시드로 같은 지형을 만든다. 렌더링(OpenGL) 코드는 넣지 않는다.
//     서버: ServerWorld 가 이동·충돌·스폰 판정에 사용 (CheckCollision, GetHeight)
//     클라: ClientWorld 가 보유하고 TerrainRenderer 가 메시를 만든다 (GetCellHeight)
//   예전에는 Server/Source/Terrain 과 Client/Source/Terrain 에 생성 코드가 두 벌 복사돼 있어서
//   한쪽만 고치면 서버 판정과 화면의 지형이 어긋날 수 있었다 → 이 파일 하나로 합침
// =============================================================================
class Terrain
{
public:
    static constexpr int MAP_SIZE = 1000;
    static constexpr float BLOCK_SIZE = 1.0f;

    // 기존 높이를 지우고 지정한 시드로 지형을 생성한다.
    void Generate(std::uint32_t seed);

    // 판이 끝났을 때 높이 데이터(약 4MB)를 비운다. 생성 전 상태로 돌아간다.
    void Clear();

    bool HasGenerated() const { return !m_heights.empty(); }

    // Generate()에 사용한 시드. 생성 전에는 0.
    std::uint32_t GetSeed() const { return m_seed; }

    // 월드 X·Z 좌표의 지면 높이. 맵 밖이거나 생성 전이면 -100.
    float GetHeight(float x, float z) const;

    // 격자 한 칸의 높이 단계. 범위 밖이거나 생성 전이면 -1.
    int GetCellHeight(int gridX, int gridZ) const;

    // 이동할 위치의 네 모서리를 검사. 지형(또는 맵 밖)에 막히면 true.
    // footY는 발 높이, width·depth는 몸체의 가로·세로 크기.
    bool CheckCollision(
        float targetX, float targetZ, float footY,
        float width, float depth) const;

private:
    bool IsValidIndex(int gridX, int gridZ) const;

    std::uint32_t m_seed = 0;

    // 기존 mapHeight[x][z]를 m_heights[x * MAP_SIZE + z]로 저장 (생성 전에는 비어 있음)
    std::vector<int> m_heights;
};
