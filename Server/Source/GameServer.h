#pragma once

#include <conio.h>
#include <deque>
#include <map>

#include "Net/WinsockContext.h"
#include "Net/NetError.h"
#include "Net/NetInterface.h"
#include "Net/TcpFrame.h"
#include "TcpThread.h"
#include "ServerWorld.h"
#include "SessionManager.h"
#include "UdpThread.h"
#include "Net/UdpPacket.h"
#include "Codec/Protocol.h"

class GameServer
{

public:

	int Run();				// TCP 스레드를 시작하고 메인 루프를 돌린다.


private:

	void UpdateGame(float dt);	// 진행 중인 게임을 한 틱만 갱신 (입력 전달 → 월드 Tick → POSE 송신)
	void BroadcastPose(const std::vector<RoundUdpTarget>& targets);		// 월드 위치를 참가자 전원에게 UDP 로
	void BroadcastMonsters(const std::vector<RoundUdpTarget>& targets);	// 몬스터 상태를 참가자 전원에게 UDP 로
	void BroadcastEvents(const std::vector<RoundUdpTarget>& targets);	// [11/15] 이번 틱 전투·생성·삭제 사건을 참가자 전원에게 TCP 로 (14개씩 묶음)
	void BroadcastLobbyState();			// [11/15] 로비 참가자·준비 상태를 참가자 전원에게 TCP 로 (입장·준비·퇴장 때)
	// 마지막 전투 사건을 보낸 뒤 결과를 한 번 알리고 라운드 갱신을 멈춘다.
	void EndRound(msgEnum_GameState result, const std::vector<RoundUdpTarget>& targets);
	void BroadcastBoss(const std::vector<RoundUdpTarget>& targets);
	void BroadcastRangedBullet(const std::vector<RoundUdpTarget>& targets);
	void BroadcastShieldState(const std::vector<RoundUdpTarget>& targets);

	// ---- 통신 스레드 시작·종료 (계획서 5장: UDP 먼저 켜고, 끌 때는 신호를 먼저 모두 준 뒤 기다린다) ----
	bool StartThreads();								// UDP → TCP 순서로 시작. 하나라도 실패하면 이미 켠 것을 정리하고 false
	void BeginShutdown(const char* reason);		// 클라에 SHUTDOWN 안내를 넣고 두 채널에 종료 신호
	void StopThreads();								// 종료 신호를 보장한 뒤 두 스레드의 실제 종료를 기다리고 핸들을 닫는다
	// 메인 → TCP 스레드 송신 요청 만들기
	void SendToClient(TcpChannel& ch, int clientId, const char* data, int len, bool closeAfterSend = false);
	// [11/27] 송신 큐가 가득 찼을 때 버리지 않고 순서대로 다시 넣는다 (매 틱·종료 직전)
	void FlushPendingSends();
	void SendText(TcpChannel& ch, int clientId, const char* text, bool closeAfterSend = false);
	void HandleTcpPacket(NetEvent& ev);
	void HandleUdpPacket(const UdpEvent& uev);	// UDP 패킷 1개 처리 (BIND / 그 외)

	// 수신 msg type 에 따른 동작
	void HandleHelloMessage(NetEvent& ev);
	void HandleReadyMessage(NetEvent& ev);
	void TryBeginBaseline();
	void TryBeginSolo(int clientId);                // [11/30] 혼자 플레이 (READY_SOLO)
	void SendBaseline(const std::vector<int>& clientIds, std::uint32_t baselineId);   // [11/30] 참가자 확정 뒤 월드 준비·BASELINE 전송 (로비·혼자 공통)
	void HandleBaselineAckMessage(NetEvent& ev);
	void HandleActionRequestMessage(NetEvent& ev);	// [11/15] 클릭 발사 요청 → ServerWorld::TryFire
	void HandleUpgradeSelectMessage(NetEvent& ev);
	void HandleLeaveRound(int clientId);            // [11/30] ESC 메뉴 '로비로 복귀' (MSG_LEAVE): 탱크는 남기고 로비로

	// ---- [11/30] 재접속 ----
	void TryRejoin(int clientId);                   // READY_REJOIN: 지금 월드로 BASELINE 을 그 사람에게만

	// ---- [11/30] 단절 감지 (PING 시간 초과) ----
	void HandlePing(NetEvent& ev);                  // PING → 같은 본문으로 PONG
	void CheckPingTimeouts();                       // TCP 로 PING_TIMEOUT_MS 동안 아무것도 안 온 연결을 끊는다
	std::map<int, double> m_lastRecvMs;             // clientId → 마지막으로 TCP 를 받은 시각 (NetNowMs)
	std::map<int, bool>   m_timeoutKicked;          // 이미 끊기 요청을 보낸 연결 (중복 요청 방지)

	// ---- [11/30] 단절 통지 (별도 보관함 → 일반 수신보다 먼저) ----
	void ProcessDisconnects();                      // 보관함의 단절 통지를 모두 처리
	void HandleDisconnect(const NetEvent& ev);      // 세션·월드 정리 (예전 NET_DISCONNECTED case 본문)
	std::map<int, double> m_closedClientIds;        // 정리한 clientId → 시각. 큐에 남은 그 연결의 사건은 버린다 (id 는 다시 쓰이지 않음)
	void SendWorldBaseline(const std::vector<int>& clientIds, std::uint32_t baselineId);   // 현재 월드의 탱크로 BASELINE 작성·전송
	void SendStateChange(int clientId, msgEnum_GameState desc);                             // GAME_STATE_CHANGE 1개
	void SendEventFrames(const std::vector<CombatEvent>& events, const std::vector<int>& clientIds);   // 사건을 프레임 크기에 맞춰 묶어 전송

	// 통신 공유 공간 (계획서: ServerChannels). 기존 코드는 아래 두 별칭으로 그대로 접근한다
	NetChannels	m_channels;
	TcpChannel&	m_tcpChannel = m_channels.tcp;
	UdpChannel&	m_udpChannel = m_channels.udp;
	HANDLE		m_hTcpThread = NULL;
	HANDLE		m_hUdpThread = NULL;
	int			m_lastClientId;
	// [11/27] 송신 큐(TcpChannel::sendQueue, 256개)가 가득 차 못 넣은 요청. 순서를 지키려고 이게 비어야 큐에 바로 넣는다
	std::deque<NetSendRequest> m_pendingSends;
	static constexpr std::size_t PENDING_SEND_LIMIT = 2048;   // 약 1MB. 넘으면 TCP 스레드가 멈춘 것 → 버리고 로그

	ServerWorld		m_world;
	SessionManager	m_sessionManager;

	bool m_roundEnded = false; // 서버·연결은 유지하고 종료된 판의 갱신·요청만 차단한다.
	std::uint32_t m_nextBaselineId = 1;
	std::uint32_t m_serverTick = 0;		// 서버 실행 동안 누적하는 틱 (판 전환 시에도 유지)
	std::uint32_t m_poseSeq = 0;		// 서버 → 클라 UDP 헤더 seq
	std::uint32_t m_monsterSeq = 0;
	std::uint32_t m_bossSeq = 0;
	std::uint32_t m_projectileSeq = 0;
};