#pragma once

#include <cstdint>
#include <string>

enum class SessionState
{
	Connected,
	Lobby,
	InGame,
	Closing
};

// HELLO 승인 후 클라이언트에 전달할 식별 정보
struct SessionIdentity
{
	int playerId;
	std::uint64_t token;
};

class Session
{
	friend class SessionManager;

public:
	explicit Session(int clientId)
		: m_clientId(clientId)
	{
	}

private:
	int m_clientId;					// TCP 접속 이벤트에서 받은 ID
	SessionState m_state = SessionState::Connected;
	SessionIdentity m_identity{};

	std::string m_playerName;

	bool m_hasIdentity = false;		// HELLO 승인 시 true
	bool m_ready = false;
	bool m_udpBound = false;
	// UDP_BIND 가 확인된 주소 (네트워크 바이트 순서 그대로 저장, 비교용)
	std::uint32_t m_udpIp = 0;
	std::uint16_t m_udpPort = 0;

	bool m_baselineAcked = false;
	std::uint32_t m_rejoinBaselineId = 0;	// [11/30] 재접속용 BASELINE 을 보낸 뒤 ACK 대기 (0 = 없음)	// 새 초기 월드를 보낼 때 false로 초기화

	// Closing에서 각 채널의 정리 완료 통지를 기다린다.
	bool m_tcpCleanupPending = false;
	bool m_udpCleanupPending = false;
};
