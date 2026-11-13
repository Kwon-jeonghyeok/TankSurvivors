#pragma once
#include <cstdint>

// =============================================================================
// GameTypes.h — 서버와 클라이언트가 함께 쓰는 게임 값 형식 (계획서 6장 공용 모듈)
//   - 네트워크(바이트)를 모른다. 코덱은 이 값을 바이트로, 바이트를 이 값으로 바꾼다.
//   - 계획서의 MonsterState·BossState·ProjectileState 등은 해당 기능을 만들 때 여기에 추가한다.
// =============================================================================

constexpr int GAME_MAX_PLAYERS = 3;

// ---- 입력 (InputCmd) : 지금 눌려 있는 키 = 상태 (사건이 아님) -------------------------
enum InputBit : uint8_t
{
	INPUT_FORWARD  = 1 << 0,   // w
	INPUT_BACKWARD = 1 << 1,   // s
	INPUT_LEFT     = 1 << 2,   // a
	INPUT_RIGHT    = 1 << 3,   // d
	INPUT_JUMP     = 1 << 4,   // space
};
constexpr uint8_t INPUT_VALID_MASK = 0x1F;   // 쓰는 5비트

// ---- 플레이어 위치 1명분 (POSE 의 한 항목) -------------------------------------------
struct PlayerPose
{
	int      playerId = 0;
	float    pos[3]{};            // BASELINE 과 같은 좌표계
	float    yaw = 0.0f;          // 도 단위, 0도 = +Z
	uint32_t lastInputSeq = 0;    // 서버가 마지막으로 반영한 이 플레이어의 INPUT seq
};

// ---- 한 시점의 플레이어 위치 묶음 (POSE 1개 = 이것 1개) -------------------------------
struct PoseSnapshot
{
	uint32_t   serverTick = 0;
	int        count = 0;
	PlayerPose players[GAME_MAX_PLAYERS]{};
};

// ---- 몬스터 상태 1마리분 -------------------------------------------------------------
enum class MonsterType : std::uint8_t
{
	Melee,
	Ranged,
	Dash
};

struct MonsterPose
{
	std::uint32_t monsterId = 0;
	std::uint32_t serverTick = 0;
	std::uint8_t type = 0;
	float pos[3]{};
	float yaw = 0.0f;
};