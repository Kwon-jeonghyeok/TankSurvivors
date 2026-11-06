#include "ClientUdpThread.h"
#include "Net/NetError.h"
#include "Net/UdpPacket.h"
#include <mstcpip.h>       // SIO_UDP_CONNRESET
#include <cstring>

#define BUFSIZE NET_MAX_DATA

#ifndef SIO_UDP_CONNRESET
#define SIO_UDP_CONNRESET _WSAIOW(IOC_VENDOR, 12)
#endif


static char        g_serverIp[INET_ADDRSTRLEN];   // 시작 전에 한 번만 씀
static int         g_serverPort;
static sockaddr_in g_serveraddr;                  // sendto 대상 + 받은 패킷 검사용

static DWORD WINAPI ClientUdpThreadProc(LPVOID arg);
static void DrainSendRequests(SOCKET sock, UdpChannel* ch);
static void ReceivePackets(SOCKET sock, UdpChannel* ch);

HANDLE StartClientUdp(UdpChannel* ch, const char* serverIp, int port)
{
	strncpy(g_serverIp, serverIp, sizeof(g_serverIp) - 1);
	g_serverPort = port;

	// 소켓 주소 구조체 초기화 (교재 UDPClient 와 같음)
	memset(&g_serveraddr, 0, sizeof(g_serveraddr));
	g_serveraddr.sin_family = AF_INET;
	inet_pton(AF_INET, g_serverIp, &g_serveraddr.sin_addr);
	g_serveraddr.sin_port = htons(g_serverPort);

	return CreateThread(NULL, 0, ClientUdpThreadProc, ch, 0, NULL);
}

static DWORD WINAPI ClientUdpThreadProc(LPVOID arg)
{
	UdpChannel* ch = (UdpChannel*)arg;
	int retval;

	// 소켓 생성
	SOCKET sock = socket(AF_INET, SOCK_DGRAM, 0);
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
		ntohs(myaddr.sin_port), g_serverIp, g_serverPort);

	fd_set rset;
	while (!ch->stop.IsRequested()) {
		// (1) 메인이 넣은 송신 요청을 바로 sendto
		DrainSendRequests(sock, ch);

		// (2) 받기만 감시 (UDP 는 부분 송신이 없어 wset 불필요)
		FD_ZERO(&rset);
		FD_SET(sock, &rset);
		timeval timeout;
		timeout.tv_sec = 0;
		timeout.tv_usec = 10 * 1000;
		retval = select(0, &rset, NULL, NULL, &timeout);
		if (retval == SOCKET_ERROR) { err_display("select()"); break; }
		if (retval == 0) continue;

		// (3) 받기
		if (FD_ISSET(sock, &rset))
			ReceivePackets(sock, ch);
	}

	closesocket(sock);
	net::Log("UDP 클라", "소켓 정리 완료, 스레드 종료");
	return 0;
}

// 클라의 UDP 상대는 서버 하나뿐이므로 요청의 to 와 관계없이 서버 주소로 보낸다
static void DrainSendRequests(SOCKET sock, UdpChannel* ch)
{
	UdpSendRequest req;
	int count = 0;
	while (count < 64 && ch->sendQueue.TryPop(req)) {
		count++;
		int retval = sendto(sock, req.data, req.len, 0,
			(struct sockaddr*)&g_serveraddr, sizeof(g_serveraddr));
		if (retval == SOCKET_ERROR && WSAGetLastError() != WSAEWOULDBLOCK)
			err_display("sendto()");
	}
}

static void ReceivePackets(SOCKET sock, UdpChannel* ch)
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
		if (peeraddr.sin_addr.s_addr != g_serveraddr.sin_addr.s_addr ||
			peeraddr.sin_port != g_serveraddr.sin_port) {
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
		memcpy(ev.payload, buf + UDP_HEADER, h.payloadLen);
		if (!ch->recvQueue.Push(ev))
			net::Log("UDP 클라", "수신 큐가 가득 참: 패킷 버림");
	}
}