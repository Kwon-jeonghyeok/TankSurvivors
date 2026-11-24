#pragma once

#include <array>
#include <cstdint>

// 케이지는 고정 영역이므로 TCP 생성·삭제 사건으로만 관리한다.
struct WorldCage
{
	std::uint32_t cageId = 0;
	std::uint32_t ownerBossId = 0;
	std::uint32_t targetPlayerId = 0;
	std::uint32_t serverTick = 0;
	std::array<float, 3> center{};
	std::array<float, 3> size{};
	float durationSeconds = 0.0f;
};