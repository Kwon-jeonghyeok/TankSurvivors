#pragma once

#include <array>
#include <cstdint>

struct CageState
{
    std::uint32_t cageId = 0;
    std::uint32_t ownerBossId = 0;
    int targetPlayerId = 0;

    std::array<float, 3> center{};
    std::array<float, 3> size{}; // ÀüÃ¼ Æø¡¤³ôÀÌ¡¤±íÀÌ
    float remainingSeconds = 0.0f;
};