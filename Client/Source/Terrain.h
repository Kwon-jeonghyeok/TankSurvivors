#pragma once

#include <cstdint>
#include <vector>

// 서버 시드로 만든 지형 데이터. ClientWorld가 소유하며 OpenGL 자원은 갖지 않는다.
class Terrain
{
public:
    static constexpr int MAP_SIZE = 1000;
    static constexpr float BLOCK_SIZE = 1.0f;

    // 서버 Terrain::Generate()와 난수 호출 순서와 높이 계산을 동일하게 유지한다.
    void Generate(std::uint32_t seed);
    void Clear();
    bool HasGenerated() const { return !m_heights.empty(); }
    std::uint32_t GetSeed() const { return m_seed; }
    int GetCellHeight(int gridX, int gridZ) const;
    float GetHeight(float x, float z) const;

private:
    bool IsValidIndex(int gridX, int gridZ) const;

    std::uint32_t m_seed = 0;
    std::vector<int> m_heights;
};
