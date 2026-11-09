#include "Terrain.h"

#include <algorithm>
#include <cmath>
#include <random>

void Terrain::Generate(std::uint32_t seed)
{
    m_seed = seed;
    std::fill(m_heights.begin(), m_heights.end(), 0);

    // 전역 rand()와 분리해 다른 게임 로직의 난수 사용에 영향을 받지 않는다.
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
