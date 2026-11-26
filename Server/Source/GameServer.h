#pragma once

#include <conio.h>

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
	void BroadcastEvents(const std::vector<RoundUdpTarget>& targets);
	void BroadcastLobbyState();			// [11/15] 로비 참가자·준비 상태를 참가자 전원에게 TCP 로 (입장·준비·퇴장 때)	// [11/15] 이번 틱 전투·생성·삭제 사건을 참가자 전원에게 TCP 로 (14개씩 묶음)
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
	void SendText(TcpChannel& ch, int clientId, const char* text, bool closeAfterSend = false);
	void HandleTcpPacket(NetEvent& ev);
	void HandleUdpPacket(const UdpEvent& uev);	// UDP 패킷 1개 처리 (BIND / 그 외)

	// 수신 msg type 에 따른 동작
	void HandleHelloMessage(NetEvent& ev);
	void HandleReadyMessage(NetEvent& ev);
	void TryBeginBaseline();
	void HandleBaselineAckMessage(NetEvent& ev);
	void HandleActionRequestMessage(NetEvent& ev);	// [11/15] 클릭 발사 요청 → ServerWorld::TryFire
	void HandleUpgradeSelectMessage(NetEvent& ev);

	// 통신 공유 공간 (계획서: ServerChannels). 기존 코드는 아래 두 별칭으로 그대로 접근한다
	NetChannels	m_channels;
	TcpChannel&	m_tcpChannel = m_channels.tcp;
	UdpChannel&	m_udpChannel = m_channels.udp;
	HANDLE		m_hTcpThread = NULL;
	HANDLE		m_hUdpThread = NULL;
	int			m_lastClientId;

	ServerWorld		m_world;
	SessionManager	m_sessionManager;

	bool m_roundEnded = false; // 서버·연결은 유지하고 종료된 판의 갱신·요청만 차단한다.
	std::uint32_t m_nextBaselineId = 1;
	std::uint32_t m_serverTick = 0;		// 판이 진행된 틱 수 (POSE 의 serverTick)
	std::uint32_t m_poseSeq = 0;		// 서버 → 클라 UDP 헤더 seq
	std::uint32_t m_monsterSeq = 0;
	std::uint32_t m_bossSeq = 0;
	std::uint32_t m_projectileSeq = 0;
};