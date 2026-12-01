#pragma once

#include "Session.h"
#include "Codec/EventCodec.h"   // LobbyPlayerInfo

#include <map>
#include <vector>

enum class HelloResult
{
	Accepted,
	InvalidSession,
	VersionMismatch,
	LobbyFull,
	InvalidName,
	InternalError,
	DuplicateName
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
};

// 서버 메인 스레드가 소유한다. 소켓과 송수신 버퍼는 통신 스레드가 관리한다.
class SessionManager
{
public:
	// TCP 접속 이벤트로 Connected 세션을 등록한다. 중복 ID이면 false.
	bool AddSession(int clientId);
	void LogSessions() const;

	// 이후 도착한 HELLO의 버전·이름(중복 포함)과 서버의 참가 인원을 검증한다.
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

	// [11/15] 로비 상태: HELLO 승인된 참가자(Lobby·InGame) 목록 (playerId 순)
	void GetLobbyEntries(std::vector<LobbyPlayerInfo>& out) const;
	void GetLobbyClientIds(std::vector<int>& out) const;   // 로비 상태를 받을 clientId

	// 시작 조건을 만족하면 이번 판 참가자와 초기 상태 ID를 고정한다.
	// 반환값은 초기 월드를 받을 clientId 목록이다. 시작할 수 없으면 빈 목록이다.
	std::vector<int> BeginBaseline(std::uint32_t baselineId);
	// [11/30] 혼자 플레이: 진행 중인 판이 없고 이 세션이 로비·UDP 연결 완료면 이 1명만으로 참가자를 확정한다.
	//   다른 로비 인원은 그대로 로비에 남는다. 시작할 수 없으면 빈 목록
	std::vector<int> BeginSoloBaseline(int clientId, std::uint32_t baselineId);

	// 이번 초기 상태에 대한 ACK만 집계한다. 전원이 InGame으로 전환된 순간에만 true.
	bool OnBaselineAck(int clientId, std::uint32_t baselineId);
	// ACK 대기 중 이탈한 참가자이면 준비 판을 취소한다. 2명 이상 남으면 READY를 유지해 새 BASELINE을 준비할 수 있게 한다.
	bool CancelBaselineOnDisconnect(int clientId);
	// 이번 판 참가자 중 Lobby(ACK 대기)·InGame 세션이 남아 있는지 확인한다.
	bool HasRoundParticipants() const;
	void ReturnToLobby(); // 결과 통지·시작 취소 시 참가자를 로비로 돌리고 준비·ACK를 초기화한다.
	// [11/30] 로비로 복귀(ESC 메뉴): 진행 중인 판의 InGame 참가자를 로비로 돌린다. 판 참가자 목록에는 남는다(탱크 유지)
	bool DetachFromRound(int clientId);

	// ---- [11/30] 재접속 (판이 끝날 때까지 자리 유지, 닉네임으로 확인) ----
	// 판 진행 중 연결이 끊긴 참가자의 자리를 남긴다. true 면 탱크를 지우지 말고 입력만 비운다
	bool DetachOnDisconnect(int clientId);
	bool IsRejoinable(int clientId) const;                  // 판 참가자인데 지금 로비에 있음 (로비로 복귀·재접속 HELLO)
	std::vector<int> GetRejoinableClientIds() const;
	bool BeginRejoin(int clientId, std::uint32_t baselineId);   // 재접속 BASELINE 전송 직전
	bool OnRejoinAck(int clientId, std::uint32_t baselineId);   // 그 ACK 이면 InGame 으로 (true)

	// 단절·퇴장 통지를 먼저 처리해 Closing으로 전환하고 이후 게임 요청을 차단한다.
	// true면 메인이 채널 정리를 요청한다. 중복 통지에는 다시 요청하지 않는다.
	bool BeginClosing(int clientId);
	void OnChannelCleaned(int clientId, SessionChannel channel);

	// Frozen round participants who are InGame and have a bound UDP address.
	std::vector<RoundUdpTarget> GetRoundUdpTargets() const;
private:

	std::map<int, Session>	m_sessions;
	std::vector<int>		m_roundClientIds;	// 초기 상태를 보낸 시점에 확정한 참가자
	std::uint32_t			m_baselineId = 0;
	bool					m_roundStarted = false;	// [11/30] 전원 ACK 로 판이 시작됨 (이후 퇴장은 BASELINE 취소가 아님)	// 이번 판 참가자 목록이 있을 때만 유효

	int						m_nextPlayerId = 1;	// 다음에 발급할 플레이어 ID

	// [11/30] 연결이 끊긴 판 참가자의 자리 (같은 닉네임으로 HELLO 하면 같은 playerId 로 돌려준다)
	struct DetachedSeat
	{
		int         playerId = 0;
		std::string nickname;
	};
	std::vector<DetachedSeat> m_detachedSeats;
};
