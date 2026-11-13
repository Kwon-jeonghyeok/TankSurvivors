#pragma once
#include <cstdint>
#include <vector>
#include <unordered_map>
#include <memory>
#include "Monster.h"
#include "Game/GameTypes.h"     // PoseSnapshot, PlayerPose

// =============================================================================
// ClientWorld — 클라가 알고 있는 "이번 판" 상태 (메인 스레드 전용)
//   - 소켓·바이트·보관함을 모른다. ClientNet 이 디코딩한 값만 함수 인자로 받는다.
//   - 서버의 ServerWorld 와 짝: 서버가 계산한 결과를 받아 화면에 보여 줄 준비를 한다.
// =============================================================================

struct MsgBaseline;          // Codec/Protocol.h

// 서버가 확정한 한 시점의 위치
struct PoseSample
{
	std::uint32_t serverTick = 0;
	float pos[3]{};
	float yaw = 0.0f;
	std::uint64_t recvMs = 0;      // 이 POSE 를 받은 시각 (GetTickCount64, ms). 0 = 시작 위치(BASELINE)
};

// PoseSnapshot (POSE 1개 분량) 은 Shared/Game/GameTypes.h 에 정의 — 서버와 같은 형식을 쓴다

// 이번 판 플레이어 1명 (나 포함)
struct WorldPlayer
{
	int           playerId = 0;
	bool          isLocal = false;     // WELCOME 으로 받은 내 ID 와 같으면 true
	PoseSample    prev;                // 직전 POSE ┐ 11/12 보간
	PoseSample    latest;              // 최신 POSE ┘
	float         renderPos[3]{};      // Interpolate 결과: 이번 프레임에 그릴 위치
	float         renderYaw = 0.0f;    // Interpolate 결과: 이번 프레임에 그릴 방향 (도, 0~360)
	std::uint32_t lastInputSeq = 0;    // 서버가 반영한 내 입력 (왕복 확인용)
	float         hp = 0.0f;
};

struct WorldMonster
{
	std::uint8_t type = 0;
	PoseSample latest;
	std::unique_ptr<Monster> renderObject;
};

class ClientWorld
{
public:
	void SetLocalPlayerId(int playerId);              // WELCOME
	void ApplyInitialState(const MsgBaseline& baseline);   // 이번 판 플레이어 목록 확정
	bool ApplyPose(const PoseSnapshot& snap, std::uint64_t recvMs);   // POSE 반영 (받은 시각 포함). 무시했으면 false
	bool ApplyMonsterPose(const MonsterPose& pose, std::uint64_t recvMs);
	void Interpolate(std::uint64_t nowMs);                 // prev~latest 보간 → renderPos·renderYaw
	void Clear();                                     // 연결 끊김·판 종료

	bool HasRound() const { return m_baselineId != 0; }
	const WorldPlayer* FindPlayer(int playerId) const;
	const WorldPlayer* FindLocalPlayer() const { return FindPlayer(m_localPlayerId); }   // 나 (없으면 nullptr)
	const std::vector<WorldPlayer>& GetPlayers() const { return m_players; }   // ClientApp 이 화면 탱크와 맞출 때
	const auto& GetMonsters() const { return m_monsters; }
	void LogPlayers() const;                          // 시험용 (p 키)
	void LogMonsters() const;						  // 시험용 (m 키)

private:
	WorldPlayer* FindPlayerMutable(int playerId);

	int                      m_localPlayerId = 0;
	std::uint32_t            m_baselineId = 0;      // 0 = 아직 BASELINE 없음
	std::uint32_t            m_lastServerTick = 0;  // 이보다 오래된 스냅샷은 무시
	std::vector<WorldPlayer> m_players;             // 최대 3명
	std::unordered_map<std::uint32_t, WorldMonster> m_monsters;
};