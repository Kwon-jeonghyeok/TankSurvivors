#include <cstring>
#include <cstdlib>
#include <memory>
#include <gl/glm/glm.hpp>

#include "ClientNet.h"
#include "ClientTcpThread.h"
#include "Net/NetError.h"
#include "Net/TcpFrame.h"
#include "Codec/TcpCodec.h"
#include "Codec/UdpCodec.h"
#include "Codec/EventCodec.h"
#include "Net/NetClock.h"       // [11/17] NetNowMs (입력 송신 간격)
#include "Game/GameTypes.h"     // GAME_TICK_MS
#include "ClientUdpThread.h"
#include "Net/UdpPacket.h"
#include "Net/NetControl.h"
#include "Codec/Protocol.h"
#include "ClientWorld.h"

constexpr double INPUT_INTERVAL_MS = GAME_TICK_MS;   // [11/17] 서버 틱과 같게 (GameTypes.h GAME_TICK_HZ)
constexpr ULONGLONG BIND_INTERVAL_MS = 200;   // 재전송 간격
constexpr int       BIND_MAX_TRIES = 25;      // 200ms × 25 = 5초 동안 ACK 가 없으면 포기

bool ClientNet::Start(const char* serverIp, int port)
{
	m_pendingClose.clear();                 // [11/30] 이전 연결의 단절 통지가 남지 않게
	// UDP 먼저: TCP 로 WELCOME(토큰)을 받자마자 UDP 로 BIND 를 보낼 수 있게
	m_hUdpThread = StartClientUdp(&m_udp, serverIp, port);
	if (m_hUdpThread == NULL) {
		net::Log("ClientNet", "UDP 스레드 생성 실패: %lu", GetLastError());
		return false;
	}

	m_connecting = true;
	m_hTcpThread = StartClientTcp(&m_tcp, serverIp, port);
	if (m_hTcpThread == NULL) {
		net::Log("ClientNet", "TCP 스레드 생성 실패: %lu", GetLastError());
		Stop();                             // 먼저 켠 UDP 스레드 정리
		return false;
	}
	return true;
}
// 스레드 1개의 종료를 기다리고 핸들을 닫는다
static bool WaitAndCloseThread(void*& h, const char* name)
{
	if (h == NULL)
		return true; // 시작되지 않았거나 이미 정리된 스레드

	DWORD result = WaitForSingleObject(h, 3000);
	if (result == WAIT_TIMEOUT)
	{
		net::Log("ClientNet", "%s 스레드 종료 지연: 종료될 때까지 추가 대기", name);
		result = WaitForSingleObject(h, INFINITE);
	}

	if (result == WAIT_FAILED)
	{
		const DWORD error = GetLastError();
		net::Log("ClientNet", "%s 스레드 종료 대기 실패: %lu", name, error);
		return false; // 종료를 확인하지 못했으므로 핸들을 유지한다.
	}
	if (result != WAIT_OBJECT_0)
	{
		net::Log("ClientNet", "%s 스레드 대기 결과 오류: %lu", name, result);
		return false;
	}

	DWORD exitCode = 0;
	if (GetExitCodeThread(h, &exitCode))
		net::Log("ClientNet", "%s 스레드 종료 확인 (종료 코드 %lu)", name, exitCode);
	else
	{
		const DWORD error = GetLastError();
		net::Log("ClientNet", "%s 스레드 종료는 확인됐으나 종료 코드 조회 실패: %lu", name, error);
	}

	if (!CloseHandle(h))
	{
		const DWORD error = GetLastError();
		net::Log("ClientNet", "%s 스레드 핸들 정리 실패: %lu", name, error);
		return false;
	}
	h = NULL;
	return true;
}

void ClientNet::Stop()
{
	// 두 스레드에 신호를 먼저 → 동시에 정리 시작
	//  - TCP: 남은 송신(LEAVE) 전송 → FIN → 서버가 닫을 때까지 최대 0.5초 (GracefulClose)
	//  - UDP: 바로 closesocket
	m_udp.stop.Request();
	m_tcp.stop.Request();

	const bool udpStopped = WaitAndCloseThread(m_hUdpThread, "UDP");
	const bool tcpStopped = WaitAndCloseThread(m_hTcpThread, "TCP");
	if (!udpStopped || !tcpStopped)
	{
		// 그대로 반환하면 소유 객체와 Channels가 파괴될 수 있다.
		// 정리 실패 시에는 스택 해제를 거치지 않고 프로세스를 비정상 종료한다.
		net::Log("ClientNet", "통신 스레드 종료 정리 실패: 정상 종료를 중단함");
		std::abort();
	}
	m_connecting = false;
	m_connected = false;
	m_gameRunning = false;
}

void ClientNet::Process(std::uint8_t inputBits)
{
	ProcessTcpEvents();     // ① TCP: 접속·WELCOME·BASELINE·종료
	ProcessUdpPackets();    // ② UDP: BIND_ACK·상태 패킷 (POSE는 프레임당 최신 1개만 ClientWorld로)
	UpdateUdpBind();        // ③ ACK 가 올 때까지 UDP_BIND 재전송
	SendInput(inputBits);   // ④ INPUT 30Hz
	UpdatePing();           // ⑤ [11/30] PING 1초마다 + 시간 초과 검사
}

// [11/30] 단절 감지: 1초마다 PING(본문 = 보낸 시각). 서버에서 TCP 가 PING_TIMEOUT_MS 동안 안 오면 끊긴 것으로 본다
void ClientNet::UpdatePing()
{
	if (!m_connected)
		return;
	const double now = NetNowMs();
	// [11/30] 느린 수신자 시험(F8) 동안은 '완전히 멈춘 클라'처럼: PING 도 안 보내고 시간 초과도 보지 않는다
	//   → 서버 쪽 PING 시간 초과(5초)나 송신 상한 초과가 먼저 걸리는지 볼 수 있다 (예전에는 클라가 먼저 끊었다)
	if (m_tcp.testPauseRecv.load()) {
		m_lastRecvMs = now;                 // 다시 켰을 때 바로 시간 초과로 보지 않게
		m_lastPingMs = now;
		return;
	}
	if (now - m_lastRecvMs > PING_TIMEOUT_MS) {
		m_lostByTimeout = true;
		MarkDisconnected("PING 시간 초과 (서버 응답 없음)");
		m_tcp.stop.Request();              // 소켓 정리 (스레드는 Stop 에서 기다린다)
		m_udp.stop.Request();
		return;
	}
	if (now - m_lastPingMs >= PING_INTERVAL_MS) {
		const std::uint32_t sentMs = static_cast<std::uint32_t>(now);
		char payload[PING_PAYLOAD_LEN];
		std::memcpy(payload, &sentMs, sizeof(sentMs));   // 서버는 그대로 돌려주기만 하므로 바이트 순서 무관
		char frame[TCP_MAX_FRAME];
		const int n = BuildTcpFrame(msg_Ping, payload, PING_PAYLOAD_LEN, frame, sizeof(frame));
		if (n > 0) SendRaw(frame, n);
		m_lastPingMs = now;
	}
}

// [11/30] 손실 시험: 클라 → 서버 UDP(INPUT 등)를 일부러 버린다
int ClientNet::CycleTestLoss()
{
	const int now = m_udp.testLossPercent.load();
	const int next = (now == 0) ? 10 : (now == 10) ? 30 : (now == 30) ? 50 : 0;
	m_udp.testLossPercent.store(next);
	net::Log("ClientNet", "[시험] UDP 송신 손실 %d%% → %d%% (지금까지 버린 패킷 %u개)", now, next, m_udp.testDropped.load());
	return next;
}

// [11/30] 느린 수신자 시험: TCP 받기를 멈추면 서버의 미전송 데이터가 쌓여 상한(8KB) 초과 → 서버가 끊는다
//   멈춘 동안은 PING 송신·시간 초과 검사도 쉰다 (UpdatePing) → 서버의 PING 시간 초과가 먼저 걸린다
//   다시 켜면 서버가 닫은 연결을 읽고 NET_DISCONNECTED 로 정리된다
bool ClientNet::ToggleTestPauseRecv()
{
	const bool next = !m_tcp.testPauseRecv.load();
	m_tcp.testPauseRecv.store(next);
	net::Log("ClientNet", "[시험] TCP 받기 %s", next ? "멈춤 (느린 수신자)" : "다시 시작");
	return next;
}

void ClientNet::MarkDisconnected(const char* reason)
{
	if (m_world) m_world->Clear();
	m_connecting = false;
	m_connected = false;
	m_gameRunning = false;
	m_hasWelcome = false;
	m_helloPending = false;
	// ERROR 직후 단절돼도 UI가 읽을 때까지 거절 사유는 유지한다.
	m_udpBound = false;
	m_rejoinAvailable = false;
	net::Log("ClientNet", "서버와 연결 끊김: %s", reason);
}

void ClientNet::ProcessTcpEvents()
{
	NetEvent ev;
	int count = 0;
	while (count < 64 && m_tcp.recvQueue.TryPop(ev)) {   // 한 프레임에 너무 많이 처리하지 않게
		count++;
		switch (ev.type) {
		case NET_CONNECTED:
			m_connecting = false;
			m_helloError = MsgErrorCode::None;
			m_connected = true;
			m_lostByTimeout = false;            // [11/30]
			m_lastRecvMs = NetNowMs();
			m_lastPingMs = 0.0;
			net::Log("ClientNet", "서버 접속됨 (%s:%d)", ev.addr, ev.port);
			break;
		case NET_RECEIVED:
			m_lastRecvMs = NetNowMs();          // [11/30] 어떤 TCP 메시지든 서버가 살아 있다는 뜻
			if (ev.msgType == msg_Pong) {       // [11/30] 왕복 시간
				if (ev.len == PING_PAYLOAD_LEN) {
					std::uint32_t sentMs = 0;
					std::memcpy(&sentMs, ev.data, sizeof(sentMs));
					m_rttMs = static_cast<double>(static_cast<std::uint32_t>(m_lastRecvMs) - sentMs);
				}
				break;
			}
			if (ev.msgType == MSG_SHUTDOWN) {
				net::Log("ClientNet", "서버가 종료를 알림");
				break;
			}
			if (ev.msgType == msg_Error)
			{
				if (ev.len != ERROR_PAYLOAD_SIZE)
				{
					net::Log("ClientNet", "ERROR 본문 길이 오류: len=%d", ev.len);
					break;
				}
				MsgGeneral* decoded = nullptr;
				const bool decodedOk = TcpCodecTryDecode(msg_Error, ev.data, decoded);
				std::unique_ptr<MsgGeneral> message(decoded);
				const MsgError* error = dynamic_cast<const MsgError*>(message.get());
				if (!decodedOk || error == nullptr || !m_helloPending || m_hasWelcome)
					break;

				m_helloPending = false;
				m_helloError = error->code;
				net::Log("ClientNet", "HELLO 거절: error=%u",
				static_cast<unsigned int>(error->code));
				break;
			}
			if (ev.msgType == msg_Welcome) {
				if (DecodeWelcome(ev.data, ev.len, m_playerId, m_token)) {
					m_hasWelcome = true;
					m_helloPending = false;
					m_helloError = MsgErrorCode::None;
					m_rejoinAvailable = false;               // [11/30] 재접속 가능이면 서버가 WELCOME 뒤에 알려 준다
					m_lastPoseSeq = 0;                       // 새 접속: 서버 seq 다시 처음부터
					if (m_world) {
						m_world->Clear();
						m_world->SetLocalPlayerId(m_playerId);
					}
					m_udpBound = false;
					m_udpBindFailed = false;
					m_bindTries = 0;
					m_lastBindTick = 0;            // 0 이면 다음 확인 때 바로 BIND 전송
					net::Log("ClientNet", "WELCOME: playerId=%d token=%llu → UDP_BIND 시작",
						m_playerId, (unsigned long long)m_token);
				}
				else {
					net::Log("ClientNet", "WELCOME 형식 오류 (%d바이트)", ev.len);
				}
				break;
			}
			if (ev.msgType == msg_Baseline) {
				constexpr int playerCountOffset = BASELINE_HEADER_SIZE - 1;
				constexpr int headerSize = BASELINE_HEADER_SIZE;
				constexpr int playerRecordSize = BASELINE_PLAYER_SIZE;

				if (ev.len < headerSize) {
					net::Log("ClientNet", "Invalid BASELINE payload length: %d", ev.len);
					break;
				}

				const auto playerCount = static_cast<std::uint8_t>(ev.data[playerCountOffset]);
				if (playerCount < 1 || playerCount > BASELINE_MAX_PLAYERS ||   // [11/30] 혼자 플레이 1명
					ev.len != headerSize + playerRecordSize * playerCount) {
					net::Log("ClientNet", "Invalid BASELINE payload: length=%d playerCount=%u",
						ev.len, static_cast<unsigned int>(playerCount));
					break;
				}

				MsgGeneral* decoded = nullptr;
				const bool decodedOk = TcpCodecTryDecode(msg_Baseline, ev.data, decoded);
				const std::unique_ptr<MsgGeneral> message(decoded);
				const auto* baseline = dynamic_cast<const MsgBaseline*>(message.get());
				if (!decodedOk || baseline == nullptr) {
					net::Log("ClientNet", "BASELINE decode failed");
					break;
				}

				if (!m_world)
				{
					net::Log("ClientNet", "BASELINE ignored: no ClientWorld bound");
					break;
				}

				if (!m_baselineAppliedHandler)
				{
					net::Log("ClientNet", "BASELINE ignored: no preparation handler registered");
					break;
				}

				// 지형·참가자 데이터와 GPU 메시를 모두 준비한 뒤 ACK를 보낸다.
				m_world->ApplyInitialState(*baseline);
				m_baselineAppliedHandler();
				net::Log("ClientNet", "BASELINE map generated: baselineId=%u terrainSeed=%u",
					static_cast<unsigned int>(baseline->m_baselineId),
					static_cast<unsigned int>(baseline->m_terrainSeed));

				// 적용 완료 메시지 전송 (클라 -> 서버)
				MsgBaselineAck ack{};
				ack.m_baselineId = baseline->m_baselineId;
				SendFrame(msg_BaselineAck, &ack);

				break;
			}
			if (ev.msgType == msg_Gamestatechange) {
				if (ev.len != 1) {
					net::Log("ClientNet", "Invalid GAME_STATE_CHANGE length: %d", ev.len);
					break;
				}

				MsgGeneral* decoded = nullptr;
				const bool decodedOk = TcpCodecTryDecode(msg_Gamestatechange, ev.data, decoded);
				const std::unique_ptr<MsgGeneral> message(decoded);

				const auto* stateChange = dynamic_cast<const MsgGameStateChange*>(message.get());
				if (!decodedOk || stateChange == nullptr) {
					net::Log("ClientNet", "GAME_STATE_CHANGE decode failed");
					break;
				}

				switch (stateChange->m_Desc)
				{
				case state_rejoinable:          // [11/30] 로비에 '재접속' 버튼
					m_rejoinAvailable = true;
					net::Log("ClientNet", "GAME_STATE_CHANGE: 재접속 가능");
					break;
				case state_rejoin_closed:       // [11/30] 그 판이 끝남
					m_rejoinAvailable = false;
					net::Log("ClientNet", "GAME_STATE_CHANGE: 재접속 종료 (판이 끝남)");
					break;
				case state_gamestart:
					if (!m_gameRunning && m_world && m_world->HasRound() && m_gameStartHandler)
					{
						m_gameRunning = true;
						m_rejoinAvailable = false;  // [11/30]
						net::Log("ClientNet", "GAME_STATE_CHANGE: game start received");
						m_gameStartHandler();
					}
					break;
				case state_gameover:
				case state_gameclear:
					if (m_gameRunning && m_world && m_world->HasRound())
					{
						m_gameRunning = false;
						net::Log("ClientNet", "GAME_STATE_CHANGE: %s received",
							stateChange->m_Desc == state_gameover ? "gameover" : "gameclear");
						if (m_gameEndHandler)
							m_gameEndHandler(stateChange->m_Desc);
					}
					break;
				default:
					net::Log("ClientNet", "Unknown game state: %u",
						static_cast<unsigned int>(stateChange->m_Desc));
					break;
				}

				break;
			}
			if (ev.msgType == msg_CombatEvent) {         // [11/15] 전투·생성·삭제 사건 묶음
				std::vector<CombatEvent> events;
				if (!DecodeCombatEvents(ev.data, ev.len, events)) {
					net::Log("ClientNet", "COMBAT_EVENT 디코딩 실패: len=%d", ev.len);
					break;
				}
				if (m_world) {
					for (const CombatEvent& e : events)
						m_world->ApplyCombatEvent(e);
				}
				break;
			}
			if (ev.msgType == msg_LobbyState) {          // [11/15] 로비 참가자 목록
				std::vector<LobbyPlayerInfo> players;
				if (!DecodeLobbyState(ev.data, ev.len, players)) {
					net::Log("ClientNet", "LOBBY_STATE 디코딩 실패: len=%d", ev.len);
					break;
				}
				if (m_world)
					m_world->SetLobby(players);
				break;
			}
			if (ev.msgType == msg_ActionRequest) {       // 발사·대시 거절 응답
				// 성공은 Fire 사건이나 POSE로 반영한다. 거절 응답은 현재 별도로 표시하지 않는다.
				break;
			}
			net::Log("ClientNet", "메시지(type %u) %d바이트: %s", ev.msgType, ev.len, ev.data);
			break;
		case NET_DISCONNECTED:
			if (m_connected || m_connecting)
				MarkDisconnected("TCP 연결 종료");   // [11/30] 정리 내용은 시간 초과와 같음
			break;
		}
	}

	// [11/30] 단절 통지 (별도 보관함, 유실 없음)
	//   서버가 끊기 직전에 보낸 안내(종료·거절 사유·결과)를 먼저 읽도록 수신 큐가 빈 뒤에 처리한다
	//   보관함을 먼저 꺼내고 큐를 확인: TCP 스레드는 마지막 프레임 → 단절 순서로 넣으므로,
	//   단절을 꺼냈다면 그 앞의 프레임은 이미 큐에 있다 (비어 있지 않으면 다음 프레임으로 미룸)
	m_tcp.closeBox.TakeAll(m_pendingClose);
	if (!m_pendingClose.empty() && m_tcp.recvQueue.Empty()) {
		m_pendingClose.clear();
		if (m_connected || m_connecting)
			MarkDisconnected("TCP 연결 종료");
	}

}

// UDP 스레드가 받은 패킷 처리
void ClientNet::ProcessUdpPackets()
{
	//  [11/15] 상태 패킷(POSE·몬스터)은 최신값 보관함에서 키별 최신 1개씩, 그 밖의 패킷은 큐에서 꺼낸다
	std::vector<UdpEvent> received;
	m_udp.stateBox.TakeAll(received);
	{
		UdpEvent q;
		int qcount = 0;
		while (qcount < 64 && m_udp.recvQueue.TryPop(q)) {
			qcount++;
			received.push_back(q);
		}
	}

	PoseSnapshot newest;
	bool hasNewest = false;
	double newestRecvMs = 0.0;              // [11/17] 그 POSE 를 UDP 스레드가 받은 순간
	for (const UdpEvent& uev : received) {

		// ① 내 token 이 아니면 버림. 이전 판 여부는 ClientWorld에서 시작 틱으로 검사한다.
		if (uev.token != m_token || m_token == 0)
			continue;

		// 서버 주소는 UDP 스레드에서, 현재 연결의 토큰은 위에서 확인했다.
		// 게임 시작 전에도 ACK를 처리해 양방향 UDP 연결을 확인한다.
		if (uev.type == msg_UdpBindAck)
		{
			if (!m_connected || !m_hasWelcome || m_bindTries == 0)
				continue;
			if (uev.len != 0)
			{
				net::Log("ClientNet", "UDP_BIND_ACK 본문 길이 오류: len=%d", uev.len);
				continue;
			}
			if (!m_udpBound)
				net::Log("ClientNet", "UDP_BIND_ACK: 양방향 UDP 연결 확인 (BIND %d회)", m_bindTries);
			m_udpBound = true;
			continue; // 중복 ACK는 연결 상태를 유지한다.
		}

		if (uev.type == msg_PlayerPose) {
			// ② 늦게 온 POSE 버림
			if (uev.seq <= m_lastPoseSeq)
				continue;

			// ③ 디코딩 → ④ 가장 새 것으로 덮어쓰기 (서버와 같은 PoseSnapshot 형식이라 변환 불필요)
			if (!DecodePose(uev.payload, uev.len, newest)) {
				net::Log("ClientNet", "POSE 형식 오류 (%d바이트)", uev.len);
				continue;
			}
			m_lastPoseSeq = uev.seq;
			hasNewest = true;
			newestRecvMs = uev.recvMs;
			continue;
		}
		if (uev.type == msg_MonsterState) {
			if (uev.len != MONSTER_STATE_PAYLOAD_SIZE)
			{
				net::Log("ClientNet",
					"MONSTER_STATE invalid length: client=%d len=%d",
					m_playerId, uev.len);
				continue;
			}

			void* decoded = nullptr;
			const bool success = UdpCodecTryDecode(msg_MonsterState, const_cast<char*>(uev.payload), decoded);

			// 디코더가 생성한 객체를 자동으로 해제한다.
			std::unique_ptr<MsgMonsterDisp> message(static_cast<MsgMonsterDisp*>(decoded));

			if (!success || !message)
			{
				net::Log("ClientNet",
					"MONSTER_STATE decode failed: client=%d", m_playerId);
				continue;
			}

			// 디코딩한 몬스터 위치와 방향을 수신 시각과 함께 ClientWorld에 반영.
			if (m_world)
			{
				MonsterPose pose{};
				pose.monsterId = message->m_Id;
				pose.serverTick = message->m_Time;
				pose.type = static_cast<std::uint8_t>(message->m_MonsterType);
				pose.dashPhase = message->m_DashPhase;
				pose.yaw = message->m_Rot;

				for (int i = 0; i < 3; ++i)
					pose.pos[i] = message->m_Pos[i];

				m_world->ApplyMonsterPose(pose);
			}

			continue;
		}

		if (uev.type == msg_BossState)
		{
			// 기존 디코더는 길이 인자가 없으므로 호출 전 고정 본문 길이를 검사한다.
			if (uev.len != BOSS_STATE_PAYLOAD_SIZE)
			{
				net::Log("ClientNet", "BOSS_STATE 길이 오류: len=%d", uev.len);
				continue;
			}

			void* decoded = nullptr;
			const bool success = UdpCodecTryDecode(msg_BossState,
				const_cast<char*>(uev.payload), decoded);
			const std::unique_ptr<MsgBossDisp> message(static_cast<MsgBossDisp*>(decoded));
			if (!success || !message)
			{
				net::Log("ClientNet", "BOSS_STATE 디코딩 실패");
				continue;
			}

			if (m_world)
			{
				BossPose pose{};
				pose.bossId = message->m_Id;
				pose.serverTick = message->m_Time;
				for (int i = 0; i < 3; ++i)
					pose.pos[i] = message->m_Pos[i];
				pose.yaw = message->m_Rot;
				pose.size = message->m_Size;
				m_world->ApplyBossPose(pose);
			}
			continue;
		}

		if (uev.type == msg_ShieldState) {
			if (uev.len < SHIELD_STATE_HEADER_SIZE) {
				net::Log("ClientNet", "SHIELD_STATE invalid header length: %d", uev.len);
				continue;
			}

			const auto count = static_cast<std::uint8_t>(uev.payload[SHIELD_STATE_HEADER_SIZE - 1]);
			if (count > GAME_MAX_SHIELDS ||
				uev.len != SHIELD_STATE_HEADER_SIZE + count * SHIELD_STATE_ENTRY_SIZE) {
				net::Log("ClientNet", "SHIELD_STATE invalid payload: length=%d count=%u",
					uev.len, static_cast<unsigned int>(count));
				continue;
			}

			void* decoded = nullptr;
			const bool success = UdpCodecTryDecode(
				msg_ShieldState, const_cast<char*>(uev.payload), decoded);
			const std::unique_ptr<ShieldSnapshot> snapshot(static_cast<ShieldSnapshot*>(decoded));
			if (!success || !snapshot) {
				net::Log("ClientNet", "SHIELD_STATE decode failed");
				continue;
			}

			if (m_world)
				m_world->ApplyShieldSnapshot(*snapshot);

			if (snapshot->serverTick % GAME_TICK_HZ == 0)
				net::Log("ClientNet", "SHIELD_STATE received: tick=%u count=%d",
					snapshot->serverTick, snapshot->count);

			continue;
		}

		if (uev.type == msg_ProjectileState) {
			if (!m_world || uev.len != 25)
				continue;

			void* decoded = nullptr;
			const bool success = UdpCodecTryDecode(
				msg_ProjectileState, const_cast<char*>(uev.payload), decoded);
			std::unique_ptr<MsgProjectileDisp> message(
				static_cast<MsgProjectileDisp*>(decoded));

			if (success && message) {
				m_world->ApplyProjectilePose(message->m_Id, message->m_Time,
					{ message->m_Pos[0], message->m_Pos[1], message->m_Pos[2] });
			}

			continue;
		}

		net::Log("ClientNet", "UDP 알 수 없는 종류: type=%u", uev.type);
	}
	if (hasNewest && m_world)
		m_world->ApplyPose(newest, newestRecvMs);   // 이번 프레임에 받은 가장 새 POSE + UDP 스레드가 받은 시각 [11/17]
}

// UDP_BIND 재전송: WELCOME 을 받았고 아직 ACK 가 없으면 200ms 마다 다시 보낸다
void ClientNet::UpdateUdpBind()
{
	if (m_hasWelcome && !m_udpBound) {
		ULONGLONG now = GetTickCount64();
		if (now - m_lastBindTick >= BIND_INTERVAL_MS) {
			if (m_bindTries >= BIND_MAX_TRIES) {
				net::Log("ClientNet", "UDP_BIND 실패: %d회 동안 ACK 없음 (UDP 차단 여부 확인)", m_bindTries);
				m_hasWelcome = false;              // 더 보내지 않음
				m_udpBindFailed = true;
			}
			else {
				char payload[UDPBIND_LEN];
				int plen = EncodeUdpBind(m_playerId, payload);
				SendUdp(msg_UdpBind, payload, plen);
				m_lastBindTick = now;
				m_bindTries++;
			}
		}
	}
}

// INPUT 송신: UDP 가 확인된 뒤에만, 약 33ms 마다 현재 키 상태를 보낸다 (바뀌지 않아도 보냄)
void ClientNet::SendInput(std::uint8_t inputBits)
{
	if (m_udpBound && m_gameRunning) {
		const double now = NetNowMs();          // [11/17] GetTickCount64(16ms 단위) → 정밀 시계
		// 프레임(약 16.7ms)이 2번 지나면 33.3ms 에 살짝 못 미칠 수 있어 2ms 여유를 둔다 (없으면 3프레임=50ms 마다 보내게 됨)
		if (now - m_lastInputTick >= INPUT_INTERVAL_MS - 2.0) {
			char payload[INPUT_LEN];
			int plen = EncodeInput(inputBits, payload);
			SendUdp(msg_UserInput, payload, plen);
			m_lastInputTick = now;
		}
	}

}

bool ClientNet::SendRaw(const char* data, int len)
{
	if (!m_connected) {
		net::Log("ClientNet", "연결되지 않아 보내지 않음");
		return false;
	}
	NetSendRequest req;
	memset(&req, 0, sizeof(req));
	req.clientId = 0;                                     // 클라는 대상이 서버 하나뿐
	if (len > NET_MAX_DATA) {
		net::Log("ClientNet", "송신 데이터가 너무 큼 (%d바이트) → 보내지 않음", len);
		return false;
	}
	req.len = len;
	memcpy(req.data, data, req.len);
	if (!m_tcp.sendQueue.Push(req)) {
		net::Log("ClientNet", "송신 큐가 가득 참: 요청 버림");
		return false;
	}
	return true;
}

bool ClientNet::SendFrame(unsigned short type, void* message)
{
	if (message == nullptr)
		return false;

	// 메시지 객체 → 본문 바이트
	char payload[TCP_BUFSIZE]{};

	int payloadLen = TcpCodecEncode(
		message,
		static_cast<MessageType>(type),
		payload);

	if (payloadLen <= 0 || payloadLen > TCP_MAX_PAYLOAD)
	{
		net::Log("ClientNet", "인코딩 실패 또는 본문 크기 초과");
		return false;
	}

	char frame[TCP_MAX_FRAME];

	int n = BuildTcpFrame(
		type, payload, payloadLen, frame, sizeof(frame));

	if (n < 0)
	{
		net::Log("ClientNet", "프레임 생성 실패");
		return false;
	}

	return SendRaw(frame, n);
}





bool ClientNet::SendUdp(unsigned short type, const void* payload, int len)
{
	UdpSendRequest req;
	memset(&req, 0, sizeof(req));                     // to 는 UDP 스레드가 서버 주소로 채움
	req.len = BuildUdpPacket(type, ++m_udpSeq, m_token, payload, len, req.data, sizeof(req.data));
	if (req.len < 0) {
		net::Log("ClientNet", "UDP 패킷 생성 실패 (%d바이트)", len);
		return false;
	}
	// [11/20] INPUT(지금 눌린 키 = 상태)은 송신 보관함: UDP 스레드가 늦어도 마지막 입력 1개만 나간다
	//   UDP_BIND 같은 제어 패킷은 하나도 빠지면 안 되므로 큐로
	if (type == msg_UserInput) {
		m_udp.sendBox.Replace(UdpStateKey(type, 0), req, m_udpSeq);
		return true;
	}
	if (!m_udp.sendQueue.Push(req)) {
		net::Log("ClientNet", "UDP 송신 큐가 가득 참: 요청 버림");
		return false;
	}
	return true;
}

void ClientNet::SetBaselineAppliedHandler(std::function<void()> handler)
{
	m_baselineAppliedHandler = std::move(handler);
}

void ClientNet::SetGameStartHandler(std::function<void()> handler)
{
	m_gameStartHandler = std::move(handler);
}

void ClientNet::SetGameEndHandler(std::function<void(msgEnum_GameState)> handler)
{
	m_gameEndHandler = std::move(handler);
}

// [11/15] 클릭 발사 요청. 서버가 발사 간격·표적을 판정해 Fire 사건(승인) 또는 거절을 돌려준다
bool ClientNet::RequestFire()
{
	if (!m_connected || !m_gameRunning)
		return false;
	MsgActionRequest request(action_shoot, permit_request);
	return SendFrame(msg_ActionRequest, &request);
}

bool ClientNet::RequestDash()
{
	if (!m_connected || !m_gameRunning)
		return false;

	MsgActionRequest request(action_dash, permit_request);
	return SendFrame(msg_ActionRequest, &request);
}

// [11/15] 로비 입장 요청 (닉네임 최대 15자 + '\0', 프로토콜 버전)
bool ClientNet::TakeHelloError(MsgErrorCode& outCode)
{
	if (m_helloError == MsgErrorCode::None)
		return false;
	outCode = m_helloError;
	m_helloError = MsgErrorCode::None;
	return true;
}

bool ClientNet::SendHello(const char* nickname)
{
	if (!m_connected || m_hasWelcome || m_helloPending || nickname == nullptr)
		return false;
	MsgEnterLobby hello;
	std::memset(hello.nickname, 0, sizeof(hello.nickname));
	size_t len = std::strlen(nickname);
	if (len >= sizeof(hello.nickname))
		len = sizeof(hello.nickname) - 1;
	std::memcpy(hello.nickname, nickname, len);
	hello.protocolVersion = PROTOCOL_VERSION;
	if (!SendFrame(msg_Hello, &hello))
		return false;
	m_helloPending = true;
	m_helloError = MsgErrorCode::None;
	return true;
}

bool ClientNet::SendReady(bool ready)
{
	if (!m_connected || !m_hasWelcome)
		return false;
	MsgReady message{};
	message.ready = ready ? READY_ON : READY_CANCEL;
	return SendFrame(msg_Ready, &message);
}

// [11/30] ESC 메뉴 '로비로 복귀': 서버에 알리고(탱크는 판이 끝날 때까지 남음) 이 판의 입력 송신을 멈춘다
bool ClientNet::LeaveRound()
{
	m_gameRunning = false;
	char frame[TCP_MAX_FRAME];
	const int n = BuildTcpFrame(MSG_LEAVE, nullptr, 0, frame, sizeof(frame));
	return n > 0 && SendRaw(frame, n);
}

// [11/30] 재접속: 서버가 지금 월드로 BASELINE 을 보내 주면 기존 흐름(ACK → 시작 통지)으로 판에 들어간다
bool ClientNet::SendRejoin()
{
	if (!m_connected || !m_hasWelcome || !m_udpBound || !m_rejoinAvailable)
		return false;
	MsgReady message{};
	message.ready = READY_REJOIN;
	return SendFrame(msg_Ready, &message);
}

// [11/30] 혼자 플레이: 로비를 거치지 않고 서버에 1인 판을 요청 (UDP 연결이 끝난 뒤에만 서버가 받아 준다)
bool ClientNet::SendSoloStart()
{
	if (!m_connected || !m_hasWelcome || !m_udpBound)
		return false;
	MsgReady message{};
	message.ready = READY_SOLO;
	return SendFrame(msg_Ready, &message);
}

//[11/18] 증강 선택 송신
bool ClientNet::SendUpgradeSelect(std::uint32_t id, int level, int num, UpgradeType type)
{
	MsgUpgradeSelect message(
		id,
		static_cast<std::uint8_t>(level),
		static_cast<std::uint8_t>(num),
		static_cast<std::uint8_t>(type));
	return SendFrame(msg_UpgradeSelect, &message);
}