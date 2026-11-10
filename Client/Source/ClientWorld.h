#pragma once
#include <cstdint>
#include <vector>

// =============================================================================
// ClientWorld — 클라가 알고 있는 "이번 판" 상태 (메인 스레드 전용)
//   - 소켓·바이트·보관함을 모른다. ClientNet 이 디코딩한 값만 함수 인자로 받는다.
//   - 서버의 ServerWorld 와 짝: 서버가 계산한 결과를 받아 화면에 보여 줄 준비를 한다.
// =============================================================================

struct MsgBaseline;          // Codec/Protocol.h
class Tank;                  // 화면의 탱크 (11/12 에 연결)

// 서버가 확정한 한 시점의 위치
struct PoseSample
{
	std::uint32_t serverTick = 0;
	float pos[3]{};
	float yaw = 0.0f;
};

// ClientNet 이 넘겨주는 POSE 1개 분량 (보관함이 생겨도 이 모양은 그대로)
struct PoseSnapshot
{
	static constexpr int MAX = 3;
	struct Entry
	{
		int           playerId;
		float         pos[3];
		float         yaw;
		std::uint32_t lastInputSeq;
	};

	std::uint32_t serverTick = 0;
	int           count = 0;
	Entry         entries[MAX]{};
};

// 이번 판 플레이어 1명 (나 포함)
struct WorldPlayer
{
	int           playerId = 0;
	bool          isLocal = false;     // WELCOME 으로 받은 내 ID 와 같으면 true
	PoseSample    prev;                // 직전 POSE ┐ 11/12 보간
	PoseSample    latest;              // 최신 POSE ┘
	std::uint32_t lastInputSeq = 0;    // 서버가 반영한 내 입력 (왕복 확인용)
	float         hp = 0.0f;
	Tank* tank = nullptr;      // BASELINE 적용 때 연결 (이재민 TODO)
};

class ClientWorld
{
public:
	void SetLocalPlayerId(int playerId);              // WELCOME
	void OnBaseline(const MsgBaseline& baseline);     // 이번 판 플레이어 목록 확정
	bool OnPoseSnapshot(const PoseSnapshot& snap);    // POSE 반영. 무시했으면 false
	void Update(float dt);                            // 11/12: prev~latest 보간 → tank 적용
	void Clear();                                     // 연결 끊김·판 종료

	bool HasRound() const { return m_baselineId != 0; }
	const WorldPlayer* FindPlayer(int playerId) const;
	void LogPlayers() const;                          // 시험용 (p 키)

private:
	WorldPlayer* FindPlayerMutable(int playerId);

	int                      m_localPlayerId = 0;
	std::uint32_t            m_baselineId = 0;      // 0 = 아직 BASELINE 없음
	std::uint32_t            m_lastServerTick = 0;  // 이보다 오래된 스냅샷은 무시
	std::vector<WorldPlayer> m_players;             // 최대 3명
};