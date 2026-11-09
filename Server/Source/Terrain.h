#pragma once

#include <cstdint>
#include <vector>

// 지형 데이터와 판정만 담당한다. 렌더링 코드는 포함하지 않는다.
class Terrain
{
public:
    static constexpr int MAP_SIZE = 1000;
    static constexpr float BLOCK_SIZE = 1.0f;

    // 기존 높이를 초기화하고 지정한 시드로 지형을 생성.
    void Generate(std::uint32_t seed);

    // Generate()에 사용한 시드를 반환. 생성 전에는 0.
    std::uint32_t GetSeed() const { return m_seed; }

    // 월드 X·Z 좌표의 지면 높이. 맵 밖이면 기존 클라이언트와 같이 -100을 반환.
    float GetHeight(float x, float z) const;

    // 격자 한 칸의 높이 단계. 범위 밖이면 -1을 반환.
    // 클라이언트에서 렌더링 목록을 만들 때도 사용 가능.
    int GetCellHeight(int gridX, int gridZ) const;

    // 이동할 위치의 네 모서리를 검사. 지형에 막히면 true.
    // footY는 발 높이, width·depth는 몸체의 가로·세로 크기.
    bool CheckCollision(
        float targetX, float targetZ, float footY,
        float width, float depth) const;

private:
    bool IsValidIndex(int gridX, int gridZ) const;

    std::uint32_t m_seed = 0;

    // 기존 mapHeight[x][z]를 m_heights[x * MAP_SIZE + z]로 저장.
    // 약 4MB의 높이 데이터는 객체 내부 배열 대신 힙에 보관.
    std::vector<int> m_heights = std::vector<int>(MAP_SIZE * MAP_SIZE, 0);
};
