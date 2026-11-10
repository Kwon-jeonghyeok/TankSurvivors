#include "ClientNet.h"
#include "ClientTcpThread.h"
#include "Net/NetError.h"
#include "Net/TcpFrame.h"
#include "Codec/TcpCodec.h"
#include <cstring>
#include <memory>
#include "ClientUdpThread.h"
#include "Net/UdpPacket.h"
#include "Net/NetControl.h"
#include "Codec/Protocol.h"
#include <gl/glm/glm.hpp>
#include "MyUtils.h"
#include "ClientWorld.h"

static ClientWorld* g_world = nullptr;   // BindClientWorld 로 받음 (게임 쪽 소유)
static uint32_t     g_lastPoseSeq = 0;   // 마지막으로 받은 POSE 의 UDP 헤더 seq

static TcpChannel g_tcp;                 // 메인 ↔ TCP 스레드 (main.cpp 에서 이쪽으로 옮김)
static HANDLE     g_hTcpThread = NULL;
static bool       g_connected = false;   // 메인 스레드만 읽고 씀

static UdpChannel g_udp;                 // 메인 ↔ UDP 스레드
static HANDLE     g_hUdpThread = NULL;
static uint32_t   g_udpSeq = 0;          // 보낼 때마다 1씩 증가 (메인 스레드만 사용)
static uint64_t   g_token = 0;           // WELCOME 으로 받은 토큰
static int        g_playerId = 0;        // WELCOME 으로 받은 플레이어 ID
static bool       g_hasWelcome = false;  // WELCOME 받음 → BIND 시작
static bool       g_udpBound = false;    // UDP_BIND_ACK 받음 → UDP 사용 가능
static ULONGLONG  g_lastBindTick = 0;    // 마지막으로 BIND 를 보낸 시각
static int        g_bindTries = 0;       // BIND 보낸 횟수

static uint8_t    g_inputBits = 0;       // 지금 눌려 있는 키 (메인 스레드만 사용)
static ULONGLONG  g_lastInputTick = 0;   // 마지막 INPUT 송신 시각

constexpr ULONGLONG INPUT_INTERVAL_MS = 33;   // 약 30Hz (서버 틱과 같게)

constexpr ULONGLONG BIND_INTERVAL_MS = 200;   // 재전송 간격
constexpr int       BIND_MAX_TRIES = 25;    // 200ms × 25 = 5초 동안 ACK 가 없으면 포기

bool StartNetwork(const char* serverIp, int port)
{
	// UDP 먼저: TCP 로 WELCOME(토큰)을 받자마자 UDP 로 BIND 를 보낼 수 있게
	g_hUdpThread = StartClientUdp(&g_udp, serverIp, port);
	if (g_hUdpThread == NULL) {
		net::Log("ClientNet", "UDP 스레드 생성 실패: %lu", GetLastError());
		return false;
	}

	g_hTcpThread = StartClientTcp(&g_tcp, serverIp, port);
	if (g_hTcpThread == NULL) {
		net::Log("ClientNet", "TCP 스레드 생성 실패: %lu", GetLastError());
		StopNetwork();                      // 먼저 켠 UDP 스레드 정리
		return false;
	}
	return true;
}
// 스레드 1개의 종료를 기다리고 핸들을 닫는다
static void WaitAndCloseThread(HANDLE& h, const char* name)
{
	if (h == NULL) return;
	if (WaitForSingleObject(h, 3000) != WAIT_OBJECT_0)
		net::Log("ClientNet", "%s 스레드 종료 대기 시간 초과", name);
	CloseHandle(h);
	h = NULL;
}

void StopNetwork()
{
	// 두 스레드에 신호를 먼저 → 동시에 정리 시작
	//  - TCP: 남은 송신(LEAVE) 전송 → FIN → 서버가 닫을 때까지 최대 0.5초 (GracefulClose)
	//  - UDP: 바로 closesocket
	g_udp.stop.Request();
	g_tcp.stop.Request();

	WaitAndCloseThread(g_hUdpThread, "UDP");
	WaitAndCloseThread(g_hTcpThread, "TCP");
	g_connected = false;
}

void ProcessNetwork()
{
	NetEvent ev;
	int count = 0;
	while (count < 64 && g_tcp.recvQueue.TryPop(ev)) {   // 한 프레임에 너무 많이 처리하지 않게
		count++;
		switch (ev.type) {
		case NET_CONNECTED:
			g_connected = true;
			net::Log("ClientNet", "서버 접속됨 (%s:%d)", ev.addr, ev.port);
			break;
		case NET_RECEIVED:
			if (ev.msgType == MSG_SHUTDOWN) {
				net::Log("ClientNet", "서버가 종료를 알림");
				break;
			}
			if (ev.msgType == msg_Welcome) {
				if (DecodeWelcome(ev.data, ev.len, g_playerId, g_token)) {
					g_hasWelcome = true;
					g_lastPoseSeq = 0;                       // 새 접속: 서버 seq 다시 처음부터
					if (g_world) {
						g_world->Clear();
						g_world->SetLocalPlayerId(g_playerId);
					}
					g_udpBound = false;
					g_bindTries = 0;
					g_lastBindTick = 0;            // 0 이면 다음 확인 때 바로 BIND 전송
					net::Log("ClientNet", "WELCOME: playerId=%d token=%llu → UDP_BIND 시작",
						g_playerId, (unsigned long long)g_token);
				}
				else {
					net::Log("ClientNet", "WELCOME 형식 오류 (%d바이트)", ev.len);
				}
				break;
			}
			if (ev.msgType == msg_UdpBindAck) {
				if (!g_udpBound)
					net::Log("ClientNet", "UDP_BIND_ACK: UDP 연결 확인 (BIND %d회)", g_bindTries);
				g_udpBound = true;                 // 재전송 중 중복 ACK 는 무시
				break;
			}
			if (ev.msgType == msg_Baseline) {
				constexpr int playerCountOffset = 8;
				constexpr int headerSize = playerCountOffset + 1;
				constexpr int playerRecordSize = 24;

				if (ev.len < headerSize) {
					net::Log("ClientNet", "Invalid BASELINE payload length: %d", ev.len);
					break;
				}

				const auto playerCount = static_cast<std::uint8_t>(ev.data[playerCountOffset]);
				if (playerCount < 2 || playerCount > BASELINE_MAX_PLAYERS ||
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

				InitMap(baseline->m_terrainSeed);
				net::Log("ClientNet", "BASELINE map generated: baselineId=%u terrainSeed=%u",
					static_cast<unsigned int>(baseline->m_baselineId),
					static_cast<unsigned int>(baseline->m_terrainSeed));
				if (g_world)
					g_world->OnBaseline(*baseline);          // 이번 판 플레이어 목록 확정
				// TODO: baseline->m_players의 초기 위치, 회전, HP를 playerId에 해당하는 탱크에 적용한다.
				//
				//**************************************************************************

				// 적용 완료 후 msg_BaselineAck 를 서버에 전송
				MsgBaselineAck ack{};
				ack.m_baselineId = baseline->m_baselineId;
				SendFrameToServer(msg_BaselineAck, &ack);

				break;
			}
			net::Log("ClientNet", "메시지(type %u) %d바이트: %s", ev.msgType, ev.len, ev.data);
			break;
		case NET_DISCONNECTED:
			if (g_world) g_world->Clear();
			g_connected = false;
			g_hasWelcome = false;
			g_udpBound = false;
			net::Log("ClientNet", "서버와 연결 끊김");
			break;
		}
	}

	// UDP 스레드가 받은 패킷 처리
	//  - 이번 프레임에 받은 POSE 중 가장 새 것 1개만 ClientWorld 로 (보관함 자리: 11/7 신승민)
	UdpEvent uev;
	int ucount = 0;
	PoseSnapshot newest;
	bool hasNewest = false;
	while (ucount < 64 && g_udp.recvQueue.TryPop(uev)) {
		ucount++;

		// ① 내 token 이 아니면 버림 (WELCOME 전이거나 이전 접속·다른 판의 패킷)
		if (uev.token != g_token || g_token == 0)
			continue;

		if (uev.type == msg_PlayerState) {
			// ② 늦게 온 POSE 버림
			if (uev.seq <= g_lastPoseSeq)
				continue;

			// ③ 디코딩
			PoseEntry entries[POSE_MAX_PLAYERS];
			uint32_t  serverTick = 0;
			int       count = 0;
			if (!DecodePose(uev.payload, uev.len, serverTick, entries, count)) {
				net::Log("ClientNet", "POSE 형식 오류 (%d바이트)", uev.len);
				continue;
			}
			g_lastPoseSeq = uev.seq;

			// ④ 가장 새 것으로 덮어쓰기 (NetControl 형식 → ClientWorld 형식 변환)
			newest.serverTick = serverTick;
			newest.count = count;
			for (int i = 0; i < count; i++) {
				newest.entries[i].playerId = entries[i].playerId;
				for (int k = 0; k < 3; k++) newest.entries[i].pos[k] = entries[i].pos[k];
				newest.entries[i].yaw = entries[i].yaw;
				newest.entries[i].lastInputSeq = entries[i].lastInputSeq;
			}
			hasNewest = true;
			continue;
		}

		net::Log("ClientNet", "UDP 알 수 없는 종류: type=%u", uev.type);
	}
	if (hasNewest && g_world)
		g_world->OnPoseSnapshot(newest);


	// UDP_BIND 재전송: WELCOME 을 받았고 아직 ACK 가 없으면 200ms 마다 다시 보낸다
	if (g_hasWelcome && !g_udpBound) {
		ULONGLONG now = GetTickCount64();
		if (now - g_lastBindTick >= BIND_INTERVAL_MS) {
			if (g_bindTries >= BIND_MAX_TRIES) {
				net::Log("ClientNet", "UDP_BIND 실패: %d회 동안 ACK 없음 (UDP 차단 여부 확인)", g_bindTries);
				g_hasWelcome = false;              // 더 보내지 않음
			}
			else {
				char payload[UDPBIND_LEN];
				int plen = EncodeUdpBind(g_playerId, payload);
				SendUdpToServer(msg_UdpBind, payload, plen);
				g_lastBindTick = now;
				g_bindTries++;
			}
		}
	}
	// INPUT 송신: UDP 가 확인된 뒤에만, 약 33ms 마다 현재 키 상태를 보낸다 (바뀌지 않아도 보냄)
	if (g_udpBound) {
		ULONGLONG now = GetTickCount64();
		if (now - g_lastInputTick >= INPUT_INTERVAL_MS) {
			char payload[INPUT_LEN];
			int plen = EncodeInput(g_inputBits, payload);
			SendUdpToServer(msg_UserInput, payload, plen);
			g_lastInputTick = now;
		}
	}

}

static bool SendToServer(const char* data, int len)
{
	if (!g_connected) {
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
	if (!g_tcp.sendQueue.Push(req)) {
		net::Log("ClientNet", "송신 큐가 가득 참: 요청 버림");
		return false;
	}
	return true;
}

//bool SendFrameToServer(unsigned short type, const void* payload, int len)
bool SendFrameToServer(unsigned short type, void* message)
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

	return SendToServer(frame, n);
}


//bool SendTextToServer(const char* text)
//{
//	return SendFrameToServer(MSG_TEST_TEXT, text, (int)strlen(text));
//}


bool IsConnected()
{
	return g_connected;
}

bool SendUdpToServer(unsigned short type, const void* payload, int len)
{
	UdpSendRequest req;
	memset(&req, 0, sizeof(req));                     // to 는 UDP 스레드가 서버 주소로 채움
	req.len = BuildUdpPacket(type, ++g_udpSeq, g_token, payload, len, req.data, sizeof(req.data));
	if (req.len < 0) {
		net::Log("ClientNet", "UDP 패킷 생성 실패 (%d바이트)", len);
		return false;
	}
	if (!g_udp.sendQueue.Push(req)) {
		net::Log("ClientNet", "UDP 송신 큐가 가득 참: 요청 버림");
		return false;
	}
	return true;
}

void SetNetInput(unsigned char bit, bool down)
{
	if (down) g_inputBits |= bit;          // 해당 비트 켜기
	else      g_inputBits &= ~bit;         // 해당 비트 끄기
}

void BindClientWorld(ClientWorld* world)
{
	g_world = world;
}