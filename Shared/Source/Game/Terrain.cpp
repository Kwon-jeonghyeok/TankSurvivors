#include "Terrain.h"

#include <cmath>
#include <random>

void Terrain::Generate(std::uint32_t seed)
{
    m_seed = seed;
    m_heights.assign(MAP_SIZE * MAP_SIZE, 0);

    // 전역 rand()와 분리해 다른 게임 로직의 난수 사용에 영향을 받지 않는다.
    // 서버·클라가 같은 결과를 내야 하므로 난수 호출 순서를 바꾸지 않는다.
    std::mt19937 random(seed);
    constexpr int MOUNTAIN_COUNT = 60;

    for (int mountain = 0; mountain < MOUNTAIN_COUNT; ++mountain)
    {
        const int centerX = static_cast<int>(random() % MAP_SIZE);
        const int centerZ = static_cast<int>(random() % MAP_SIZE);
        const int maxHeight = 3 + static_cast<int>(random() % 6);
        const float baseRadius = 40.0f + static_cast<float>(random() % 60);

        for (int height = 1; height <= maxHeight; ++height)
        {
            // 위층일수록 반경을 줄여 기존 InitMap()과 같은 계단형 언덕을 만든다.
            const float radius = baseRadius *
                (1.0f - static_cast<float>(height - 1) /
                    static_cast<float>(maxHeight + 1));

            const int layerX = centerX + static_cast<int>(random() % 10) - 5;
            const int layerZ = centerZ + static_cast<int>(random() % 10) - 5;
            const int range = static_cast<int>(radius) + 2;

            for (int x = layerX - range; x <= layerX + range; ++x)
            {
                for (int z = layerZ - range; z <= layerZ + range; ++z)
                {
                    if (x < 0 || x >= MAP_SIZE || z < 0 || z >= MAP_SIZE)
                        continue;

                    const float dx = static_cast<float>(x - layerX);
                    const float dz = static_cast<float>(z - layerZ);
                    const float distance = std::sqrt(dx * dx + dz * dz);

                    if (distance < radius)
                    {
                        int& cellHeight = m_heights[x * MAP_SIZE + z];
                        if (cellHeight < height)
                            cellHeight = height;
                    }
                }
            }
        }
    }
}

void Terrain::Clear()
{
    m_heights.clear();
    m_heights.shrink_to_fit();
    m_seed = 0;
}

bool Terrain::IsValidIndex(int gridX, int gridZ) const
{
    return gridX >= 0 && gridX < MAP_SIZE &&
        gridZ >= 0 && gridZ < MAP_SIZE;
}

int Terrain::GetCellHeight(int gridX, int gridZ) const
{
    if (!HasGenerated() || !IsValidIndex(gridX, gridZ))
        return -1;

    return m_heights[gridX * MAP_SIZE + gridZ];
}

float Terrain::GetHeight(float x, float z) const
{
    constexpr float HALF_MAP_WIDTH = MAP_SIZE * BLOCK_SIZE * 0.5f;
    if (!HasGenerated() || !(x >= -HALF_MAP_WIDTH && x < HALF_MAP_WIDTH &&
        z >= -HALF_MAP_WIDTH && z < HALF_MAP_WIDTH))
    {
        return -100.0f;
    }

    const int gridX = static_cast<int>(std::floor(x / BLOCK_SIZE)) + MAP_SIZE / 2;
    const int gridZ = static_cast<int>(std::floor(z / BLOCK_SIZE)) + MAP_SIZE / 2;
    return static_cast<float>(GetCellHeight(gridX, gridZ));
}

bool Terrain::CheckCollision(
    float targetX, float targetZ, float footY,
    float width, float depth) const
{
    constexpr float COLLISION_SCALE = 0.8f;
    constexpr float HEIGHT_TOLERANCE = 0.1f;
    constexpr float HALF_MAP_WIDTH = MAP_SIZE * BLOCK_SIZE * 0.5f;

    const float halfWidth = width * COLLISION_SCALE * 0.5f;
    const float halfDepth = depth * COLLISION_SCALE * 0.5f;

    const float corners[4][2] =
    {
        { targetX - halfWidth, targetZ - halfDepth },
        { targetX + halfWidth, targetZ - halfDepth },
        { targetX - halfWidth, targetZ + halfDepth },
        { targetX + halfWidth, targetZ + halfDepth }
    };

    for (const auto& corner : corners)
    {
        const float x = corner[0];
        const float z = corner[1];

        if (x < -HALF_MAP_WIDTH || x >= HALF_MAP_WIDTH ||
            z < -HALF_MAP_WIDTH || z >= HALF_MAP_WIDTH)
        {
            return true;
        }

        if (GetHeight(x, z) > footY + HEIGHT_TOLERANCE)
            return true;
    }

    return false;
}
