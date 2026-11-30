#include "ClientUdpThread.h"
#include "Net/NetError.h"
#include "Net/UdpPacket.h"
#include "Net/ByteStream.h"
#include "Net/NetClock.h"      // [11/17] NetNowMs (도착 시각)
#include "Codec/Protocol.h"     // 메시지 종류 (보관함 키)
#include <mstcpip.h>       // SIO_UDP_CONNRESET
#include <cstring>

#define BUFSIZE NET_MAX_DATA

#ifndef SIO_UDP_CONNRESET
#define SIO_UDP_CONNRESET _WSAIOW(IOC_VENDOR, 12)
#endif


// 스레드 시작 전에 한 번만 쓰고, 스레드가 시작할 때 통신 객체로 복사한다
static char s_startIp[INET_ADDRSTRLEN];
static int  s_startPort;

static DWORD WINAPI ClientUdpThreadProc(LPVOID arg);

HANDLE StartClientUdp(UdpChannel* ch, const char* serverIp, int port)
{
	strncpy(s_startIp, serverIp, sizeof(s_startIp) - 1);
	s_startPort = port;
	return CreateThread(NULL, 0, ClientUdpThreadProc, ch, 0, NULL);
}

// 스레드 진입 함수: 통신 객체를 지역 변수로 만들고 Run() (계획서 5장)
static DWORD WINAPI ClientUdpThreadProc(LPVOID arg)
{
	ClientUdpNetwork net((UdpChannel*)arg, s_startIp, s_startPort);
	return (DWORD)net.Run();
}

ClientUdpNetwork::ClientUdpNetwork(UdpChannel* channel, const char* ip, int port)
	: ch(channel), serverPort(port)
{
	strncpy(serverIp, ip, sizeof(serverIp) - 1);

	// 소켓 주소 구조체 초기화 (교재 UDPClient 와 같음)
	memset(&serveraddr, 0, sizeof(serveraddr));
	serveraddr.sin_family = AF_INET;
	inet_pton(AF_INET, serverIp, &serveraddr.sin_addr);
	serveraddr.sin_port = htons(serverPort);
}

int ClientUdpNetwork::Run()
{
	int retval;

	// 소켓 생성
	sock = socket(AF_INET, SOCK_DGRAM, 0);
	if (sock == INVALID_SOCKET) {
		err_display("socket()");
		ch->stop.Request();
		return 1;
	}

	// bind(): 포트 0 = OS 가 빈 포트를 골라 준다 (교재는 첫 sendto 때 자동 바인딩)
	sockaddr_in localaddr;
	memset(&localaddr, 0, sizeof(localaddr));
	localaddr.sin_family = AF_INET;
	localaddr.sin_addr.s_addr = htonl(INADDR_ANY);
	localaddr.sin_port = htons(0);
	retval = bind(sock, (struct sockaddr*)&localaddr, sizeof(localaddr));
	if (retval == SOCKET_ERROR) {
		err_display("bind()");
		closesocket(sock);
		ch->stop.Request();
		return 1;
	}

	// 서버가 꺼져 있을 때 recvfrom 이 WSAECONNRESET 으로 계속 실패하는 동작 끄기
	BOOL reportReset = FALSE;
	DWORD bytes = 0;
	WSAIoctl(sock, SIO_UDP_CONNRESET, &reportReset, sizeof(reportReset), NULL, 0, &bytes, NULL, NULL);

	// 넌블로킹 소켓으로 전환
	u_long on = 1;
	ioctlsocket(sock, FIONBIO, &on);

	// 내가 받은 포트 확인 (로그용, 서버 로그의 포트와 같아야 함)
	sockaddr_in myaddr;
	int myaddrlen = sizeof(myaddr);
	getsockname(sock, (struct sockaddr*)&myaddr, &myaddrlen);
	net::Log("UDP 클라", "UDP 준비 완료 (내 포트 %d → 서버 %s:%d)",
		ntohs(myaddr.sin_port), serverIp, serverPort);

	fd_set rset;
	while (!ch->stop.IsRequested()) {
		// (1) 메인이 넣은 송신 요청을 바로 sendto
		DrainSendRequests();

		// (2) 받기만 감시 (UDP 는 부분 송신이 없어 wset 불필요)
		FD_ZERO(&rset);
		FD_SET(sock, &rset);
		timeval timeout;
		timeout.tv_sec = 0;
		timeout.tv_usec = 1 * 1000;      // [11/17] 10ms → 1ms: 메인이 넣은 송신 요청을 늦게 보내지 않도록 (최대 10ms 지연 → 1ms)
		retval = select(0, &rset, NULL, NULL, &timeout);
		if (retval == SOCKET_ERROR) { err_display("select()"); break; }
		if (retval == 0) continue;

		// (3) 받기
		if (FD_ISSET(sock, &rset))
			ReceivePackets();
	}

	closesocket(sock);
	sock = INVALID_SOCKET;
	net::Log("UDP 클라", "소켓 정리 완료, 스레드 종료");
	return 0;
}

// 클라의 UDP 상대는 서버 하나뿐이므로 요청의 to 와 관계없이 서버 주소로 보낸다
//   [11/20] ① 제어 큐(UDP_BIND, 하나도 빠지면 안 됨) → ② 상태 보관함(INPUT 최신 1개)
void ClientUdpNetwork::DrainSendRequests()
{
	UdpSendRequest req;
	int count = 0;
	while (count < 64 && ch->sendQueue.TryPop(req)) {
		count++;
		SendOne(req);
	}

	stateSendBuf.clear();
	ch->sendBox.TakeAll(stateSendBuf);           // 잠금은 꺼내는 동안만. sendto 는 잠금 밖에서
	for (const UdpSendRequest& state : stateSendBuf)
		SendOne(state);
}

void ClientUdpNetwork::SendOne(const UdpSendRequest& req)
{
	if (NetTestShouldDrop(ch->testLossPercent.load())) {  // [11/30] 손실 시험 (클라 F7)
		ch->testDropped.fetch_add(1);
		return;
	}
	int retval = sendto(sock, req.data, req.len, 0,
		(struct sockaddr*)&serveraddr, sizeof(serveraddr));
	if (retval == SOCKET_ERROR && WSAGetLastError() != WSAEWOULDBLOCK)
		err_display("sendto()");
}

void ClientUdpNetwork::ReceivePackets()
{
	char buf[BUFSIZE];
	sockaddr_in peeraddr;
	int addrlen;

	for (int count = 0; count < 64; count++) {
		addrlen = sizeof(peeraddr);
		int retval = recvfrom(sock, buf, BUFSIZE, 0,
			(struct sockaddr*)&peeraddr, &addrlen);
		if (retval == SOCKET_ERROR) {
			int err = WSAGetLastError();
			if (err == WSAEWOULDBLOCK) break;      // 더 받을 것 없음
			if (err == WSAEMSGSIZE) continue;      // 너무 큰 패킷 버림
			err_display("recvfrom()");
			break;
		}

		// 송신자의 주소 체크 (교재 UDPClient: 서버가 아닌 곳에서 온 데이터는 버림)
		if (peeraddr.sin_addr.s_addr != serveraddr.sin_addr.s_addr ||
			peeraddr.sin_port != serveraddr.sin_port) {
			net::Log("UDP 클라", "[오류] 잘못된 데이터입니다! (서버가 아닌 곳에서 옴)");
			continue;
		}

		UdpHeader h;
		if (!ParseUdpPacket(buf, retval, h)) {
			net::Log("UDP 클라", "잘못된 패킷 버림 (%d바이트)", retval);
			continue;
		}

		UdpEvent ev;
		memset(&ev, 0, sizeof(ev));
		ev.from = peeraddr;
		ev.type = h.type;
		ev.seq = h.seq;
		ev.token = h.token;
		ev.len = h.payloadLen;
		ev.recvMs = NetNowMs();                    // [11/17] 도착 순간을 정밀 시계로
		memcpy(ev.payload, buf + UDP_HEADER, h.payloadLen);

		// [11/15] 상태 패킷은 최신값 보관함에 덮어쓰기 (메인이 늦어도 쌓이지 않음)
		//   POSE: 칸 1개 / 몬스터 상태: 몬스터 ID 별 칸 (본문 [u32 tick][u32 monsterId]...)
		if (h.type == msg_PlayerPose || h.type == msg_ShieldState) {
			ch->stateBox.Replace(UdpStateKey(h.type, 0), ev, h.seq);
			continue;
		}
		if (h.type == msg_MonsterState && h.payloadLen >= 8) {
			uint32_t tick = 0, monsterId = 0;
			ByteReader r(ev.payload, h.payloadLen);
			r.ReadU32(tick);
			r.ReadU32(monsterId);
			ch->stateBox.Replace(UdpStateKey(h.type, monsterId), ev, h.seq);
			continue;
		}
		if (h.type == msg_BossState)
		{
			if (h.payloadLen != BOSS_STATE_PAYLOAD_SIZE)
				continue;

			std::uint32_t serverTick = 0;
			std::uint32_t bossId = 0;
			ByteReader reader(ev.payload, h.payloadLen);
			if (reader.ReadU32(serverTick) && reader.ReadU32(bossId) && bossId != 0)
				ch->stateBox.Replace(UdpStateKey(h.type, bossId), ev, h.seq);
			continue;
		}
		if (h.type == msg_ProjectileState && h.payloadLen == 25)
		{
			std::uint32_t serverTick = 0;
			std::uint32_t projectileId = 0;
			ByteReader reader(ev.payload, h.payloadLen);

			if (reader.ReadU32(serverTick) && reader.ReadU32(projectileId))
				ch->stateBox.Replace(UdpStateKey(h.type, projectileId), ev, h.seq);

			continue;
		}

		// 그 밖의 패킷은 큐로 (하나도 버리지 않음)
		if (!ch->recvQueue.Push(ev))
			net::Log("UDP 클라", "수신 큐가 가득 참: 패킷 버림");
	}
}