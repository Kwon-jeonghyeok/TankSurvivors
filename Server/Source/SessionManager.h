#pragma once

#include "Session.h"

#include <map>
#include <vector>

enum class HelloResult
{
	Accepted,
	InvalidSession,
	VersionMismatch,
	LobbyFull,
	InvalidName,
	InternalError
};

enum class SessionChannel
{
	Tcp,
	Udp
};

// 이번 판 참가자 중 UDP 로 주고받을 수 있는 세션 1명분 (메인이 매 틱 사용)
struct RoundUdpTarget
{
	int           clientId;
	int           playerId;
	std::uint64_t token;          // POSE 헤더에 넣을 받는 사람의 token
	std::uint32_t ip;             // UDP_BIND 로 확인된 주소 (네트워크 순서)
	std::uint16_t port;
	std::uint32_t lastInputSeq;   // 세션에 저장된 최신 입력
	std::uint8_t  inputBits;
};

// 서버 메인 스레드가 소유한다. 소켓과 송수신 버퍼는 통신 스레드가 관리한다.
class SessionManager
{
public:
	// TCP 접속 이벤트로 Connected 세션을 등록한다. 중복 ID이면 false.
	bool AddSession(int clientId);
	void LogSessions() const;

	// 이후 도착한 HELLO의 버전·이름과 서버의 참가 인원을 검증한다.
	// 승인하면 ID·토큰을 발급하고 Lobby로 전환한다. 거절 사유는 메인이 ERROR 응답에 사용한다.
	HelloResult HandleHello(int clientId, std::uint8_t version, const std::string& nickname);

	// 조회에 성공할 때만 출력 인자에 값을 기록한다.
	bool TryGetState(int clientId, SessionState& outState) const;
	bool TryGetIdentity(int clientId, SessionIdentity& outIdentity) const;
	bool TryGetPlayerId(int clientId, int& outPlayerId) const;
	bool TryGenerateToken(std::uint64_t& outToken);

	// Lobby에서 READY(취소 포함)와 UDP 바인딩 확인을 각각 반영한다.
	bool SetReady(int clientId, bool ready);
	// UDP_BIND: playerId·token 이 같은 세션에 이 UDP 주소를 기록한다. 성공하면 clientId 를 돌려준다.
	bool OnUdpBound(const SessionIdentity& identity, std::uint32_t ip, std::uint16_t port, int& outClientId);

	// BIND 이후의 UDP 패킷: token 과 보낸 주소가 모두 등록된 것과 같을 때만 clientId 를 돌려준다.
	bool TryGetClientByUdp(std::uint64_t token, std::uint32_t ip, std::uint16_t port, int& outClientId) const;
	bool AllReady() const; // 로비 참가자가 2~3명이고 전원이 READY·UDP 바인딩 완료

	// 시작 조건을 만족하면 이번 판 참가자와 초기 상태 ID를 고정한다.
	// 반환값은 초기 월드를 받을 clientId 목록이다. 시작할 수 없으면 빈 목록이다.
	std::vector<int> BeginBaseline(std::uint32_t baselineId);

	// 이번 초기 상태에 대한 ACK만 집계한다. 전원이 InGame으로 전환된 순간에만 true.
	bool OnBaselineAck(int clientId, std::uint32_t baselineId);
	void ReturnToLobby(); // 결과 표시 후 메인이 호출한다. 남은 참가자의 준비·ACK 상태를 초기화한다.

	// 단절·퇴장 통지를 먼저 처리해 Closing으로 전환하고 이후 게임 요청을 차단한다.
	// true면 메인이 채널 정리를 요청한다. 중복 통지에는 다시 요청하지 않는다.
	bool BeginClosing(int clientId);
	void OnChannelCleaned(int clientId, SessionChannel channel);

	// UDP INPUT: 이전보다 seq 가 클 때만 반영한다 (늦게 온·중복 패킷은 false)
	bool OnInput(int clientId, std::uint32_t seq, std::uint8_t keyBits);
	// 서버 이동 판정(11/10)이 매 틱 읽어 간다
	bool TryGetInput(int clientId, std::uint8_t& outKeyBits) const;
	// 이번 판 참가자 중 UDP_BIND 가 끝났고 나가는 중이 아닌 세션 목록 (판이 시작 전이면 빈 목록)
	std::vector<RoundUdpTarget> GetRoundUdpTargets() const;
private:
	// 필요한 채널의 정리가 모두 확인된 세션만 삭제한다.
	void RemoveSession(int clientId);

	std::map<int, Session>	m_sessions;
	std::vector<int>		m_roundClientIds;	// 초기 상태를 보낸 시점에 확정한 참가자
	std::uint32_t			m_baselineId = 0;	// 이번 판 참가자 목록이 있을 때만 유효

	int						m_nextPlayerId = 1;	// 다음에 발급할 플레이어 ID
};
