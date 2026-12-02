#pragma once
#include "Net/NetInterface.h"   // NetChannels (winsock2.h 를 windows.h 보다 먼저)
#include <cstdint>
#include <vector>
#include <functional>
#include <utility>
#include "Game/GameTypes.h"
#include "Codec/Protocol.h"

class ClientWorld;

// =============================================================================
// ClientNet - 클라 메인 스레드의 통신 창구 (계획서: ClientChannels + 스레드 핸들 + 수신 처리)
//   - ClientApp 이 하나 소유한다. TCP·UDP 스레드를 시작·종료하고, 받은 사건을 매 프레임 처리한다.
//   - 받은 BASELINE·POSE 는 BindWorld 로 받은 ClientWorld 에 값으로 넘긴다 (게임 객체를 직접 고치지 않음).
// =============================================================================
class ClientNet
{
public:
	ClientNet() = default;
	ClientNet(const ClientNet&) = delete;
	ClientNet& operator=(const ClientNet&) = delete;

	void BindWorld(ClientWorld* world) { m_world = world; }   // Start 전에 한 번
	bool Start(const char* serverIp, int port);              // UDP → TCP 스레드 시작
	void Stop();                                             // 두 스레드에 신호 → 종료 대기 → 핸들 정리

	// Timer 에서 매 프레임 호출: 받은 TCP·UDP 사건 처리, BIND 재전송, INPUT 30Hz 송신
	void Process(std::uint8_t inputBits);

	bool IsConnected() const { return m_connected; }
	bool IsConnecting() const { return m_connecting; } // 스레드 시작 후 TCP 연결 결과 대기 중
	bool SendFrame(unsigned short type, void* message);                 // 메시지 객체 → 코덱 → TCP 프레임
	bool RequestFire();                                                 // [11/15] 클릭 발사 요청 (msg_ActionRequest, TCP). 판정은 서버
	bool RequestDash(); // 왼쪽 Shift 대시 요청. 시작 가능 여부는 서버가 판정한다.
	bool SendUpgradeSelect(std::uint32_t id, int level, int num, UpgradeType type);				// [11/18] 업그레이드 선택지 (msg_UpgradeSelect, TCP), 판정은 서버
	bool SendHello(const char* nickname);                               // [11/15] 로비 입장 요청 (기존 t 시험 키)
	bool SendReady(bool ready);                                         // [11/15] 준비 / 준비 취소 (기존 r 시험 키)
	bool SendSoloStart();                                               // [11/30] 혼자 플레이: 서버에 1인 판 시작 요청 (READY_SOLO)
	bool LeaveRound();                                                  // [11/30] ESC 메뉴 '로비로 복귀' (MSG_LEAVE). 입력 송신·결과 수신을 멈춘다
	bool SendRejoin();                                                  // [11/30] 재접속: 진행 중인 판의 내 탱크로 (READY_REJOIN)
	bool CanRejoin() const { return m_rejoinAvailable; }                // [11/30] 서버가 재접속 가능을 알림 (state_rejoinable)
	double GetRttMs() const { return m_rttMs; }                         // [11/30] PING 왕복 시간 (아직 없으면 -1)
	bool LostByTimeout() const { return m_lostByTimeout; }              // [11/30] 서버 응답이 없어 끊었음

	// [11/30] 손실·느린 수신자 시험 (F7·F8)
	int  CycleTestLoss();                                               // 클라 → 서버 UDP 손실 0/10/30/50%
	bool ToggleTestPauseRecv();                                         // TCP 받기 멈춤 켜기/끄기
	int  GetTestLoss() const { return m_udp.testLossPercent.load(); }
	unsigned GetTestDropped() const { return m_udp.testDropped.load(); }
	bool IsTestPauseRecv() const { return m_tcp.testPauseRecv.load(); }
	bool HasWelcome() const { return m_hasWelcome; }
	bool TakeHelloError(MsgErrorCode& outCode); // 미처리 HELLO 오류를 한 번 꺼낸다.
	bool IsUdpBound() const { return m_udpBound; }
	bool HasUdpBindFailed() const { return m_udpBindFailed; }
	int  GetPlayerId() const { return m_playerId; }
	bool SendUdp(unsigned short type, const void* payload, int len);    // UDP 헤더(seq·token)를 채워 송신

	// BASELINE 데이터 적용 후 메인 스레드에서 호출한다. GPU 준비까지 마친 뒤 ACK를 보낸다.
	void SetBaselineAppliedHandler(std::function<void()> handler);
	void SetGameStartHandler(std::function<void()> handler);
	void SetGameEndHandler(std::function<void(msgEnum_GameState)> handler);

private:
	void ProcessTcpEvents();
	void ProcessUdpPackets();
	void UpdateUdpBind();
	void SendInput(std::uint8_t inputBits);
	void UpdatePing();                                                  // [11/30] PING 1초마다, 응답 없으면 끊김 처리
	void MarkDisconnected(const char* reason);                          // [11/30] 연결 끊김 상태로 정리
	bool SendRaw(const char* data, int len);                            // 완성된 TCP 프레임을 송신 큐로

	NetChannels  m_channels;                     // 메인 ↔ TCP·UDP 스레드 공유 공간 (계획서: ClientChannels)
	TcpChannel&  m_tcp = m_channels.tcp;
	UdpChannel&  m_udp = m_channels.udp;
	void*        m_hTcpThread = nullptr;         // HANDLE
	void*        m_hUdpThread = nullptr;

	ClientWorld* m_world = nullptr;              // BindWorld 로 받음 (ClientApp 소유)

	bool          m_connecting = false;
	bool          m_connected = false;
	bool          m_gameRunning = false; // 서버 시작·종료 통지 사이에만 입력을 송신한다.
	std::uint32_t m_udpSeq = 0;                  // 보낼 때마다 1씩 증가
	std::uint64_t m_token = 0;                   // WELCOME 으로 받은 토큰
	int           m_playerId = 0;                // WELCOME 으로 받은 플레이어 ID
	bool          m_helloPending = false;       // HELLO 응답 대기 중 중복 송신 방지
	MsgErrorCode  m_helloError = MsgErrorCode::None;
	bool          m_hasWelcome = false;          // WELCOME 받음 → BIND 시작
	bool          m_udpBound = false;            // UDP_BIND_ACK 받음 → UDP 사용 가능
	bool          m_udpBindFailed = false;      // 재시도 상한에 도달하면 새 접속을 시도할 수 있게 알린다.
	bool          m_rejoinAvailable = false;     // [11/30] 진행 중인 판에 재접속 가능 (로비 '재접속' 버튼)
	double        m_lastRecvMs = 0.0;            // [11/30] 마지막으로 서버에서 TCP 를 받은 시각
	double        m_lastPingMs = 0.0;            // [11/30] 마지막 PING 송신 시각
	double        m_rttMs = -1.0;                // [11/30] 최근 PING 왕복 시간
	bool          m_lostByTimeout = false;       // [11/30] PING 시간 초과로 끊음
	unsigned long long m_lastBindTick = 0;       // 마지막으로 BIND 를 보낸 시각
	int           m_bindTries = 0;               // BIND 보낸 횟수
	double m_lastInputTick = 0.0;               // 마지막 INPUT 송신 시각 ([11/17] NetNowMs)
	std::uint32_t m_lastPoseSeq = 0;             // 마지막으로 받은 POSE 의 UDP 헤더 seq

	std::function<void()> m_baselineAppliedHandler;
	std::function<void()> m_gameStartHandler;
	std::function<void(msgEnum_GameState)> m_gameEndHandler;

	std::vector<NetEvent> m_pendingClose;        // [11/30] 보관함에서 꺼낸 단절 통지 (수신 큐를 다 읽은 뒤 처리)
};
