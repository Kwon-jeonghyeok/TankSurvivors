#include "ClientTcpThread.h"
#include "Net/NetError.h"
#include <cstring>

#define BUFSIZE NET_MAX_DATA

static char g_serverIp[INET_ADDRSTRLEN];   // 스레드가 읽을 서버 주소 (시작 전에 한 번만 씀)
static int  g_serverPort;

static DWORD WINAPI ClientTcpThreadProc(LPVOID arg);

HANDLE StartClientTcp(TcpChannel* ch, const char* serverIp, int port)
{
	strncpy(g_serverIp, serverIp, sizeof(g_serverIp) - 1);
	g_serverPort = port;
	return CreateThread(NULL, 0, ClientTcpThreadProc, ch, 0, NULL);
}

// 메인에 사건을 알린다 (서버의 NetEvent 와 같은 형식, 클라는 clientId = 0)
static void PushEvent(TcpChannel* ch, NetEventType type, const char* data = nullptr, int len = 0)
{
	NetEvent ev;
	memset(&ev, 0, sizeof(ev));
	ev.type = type;
	strcpy(ev.addr, g_serverIp);
	ev.port = g_serverPort;
	if (data && len > 0) {
		memcpy(ev.data, data, len);
		ev.len = len;
	}
	if (!ch->recvQueue.Push(ev))
		net::Log("TCP 클라", "수신 큐가 가득 참: 사건 버림");
}

static DWORD WINAPI ClientTcpThreadProc(LPVOID arg)
{
	TcpChannel* ch = (TcpChannel*)arg;
	int retval;

	// 소켓 생성
	SOCKET sock = socket(AF_INET, SOCK_STREAM, 0);
	if (sock == INVALID_SOCKET) {
		err_display("socket()");
		PushEvent(ch, NET_DISCONNECTED);
		return 1;
	}

	// connect()
	struct sockaddr_in serveraddr;
	memset(&serveraddr, 0, sizeof(serveraddr));
	serveraddr.sin_family = AF_INET;
	inet_pton(AF_INET, g_serverIp, &serveraddr.sin_addr);
	serveraddr.sin_port = htons(g_serverPort);
	retval = connect(sock, (struct sockaddr*)&serveraddr, sizeof(serveraddr));
	if (retval == SOCKET_ERROR) {
		err_display("connect()");
		closesocket(sock);
		PushEvent(ch, NET_DISCONNECTED);       // 메인이 "접속 실패"를 알 수 있게
		return 1;
	}

	// Nagle 끄기: 작은 메시지를 모으지 않고 바로 보냄
	BOOL optval = TRUE;
	setsockopt(sock, IPPROTO_TCP, TCP_NODELAY, (const char*)&optval, sizeof(optval));

	// 넌블로킹 소켓으로 전환
	u_long on = 1;
	ioctlsocket(sock, FIONBIO, &on);

	net::Log("TCP 클라", "서버 접속 성공 (%s:%d)", g_serverIp, g_serverPort);
	PushEvent(ch, NET_CONNECTED);

	char buf[BUFSIZE + 1];
	fd_set rset;

	while (!ch->stop.IsRequested()) {
		FD_ZERO(&rset);
		FD_SET(sock, &rset);

		timeval timeout;
		timeout.tv_sec = 0;
		timeout.tv_usec = 10 * 1000;            // 최대 10ms 대기 → 종료 신호를 주기적으로 확인
		retval = select(0, &rset, NULL, NULL, &timeout);
		if (retval == SOCKET_ERROR) { err_display("select()"); break; }
		if (retval == 0) continue;

		if (FD_ISSET(sock, &rset)) {
			retval = recv(sock, buf, BUFSIZE, 0);
			if (retval == SOCKET_ERROR) {
				if (WSAGetLastError() == WSAEWOULDBLOCK) continue;
				err_display("recv()");
				break;
			}
			else if (retval == 0) {
				net::Log("TCP 클라", "서버가 연결을 종료함");
				break;
			}
			buf[retval] = '\0';
			net::Log("TCP 클라", "%d바이트 수신: %s", retval, buf);
			PushEvent(ch, NET_RECEIVED, buf, retval);
		}
	}

	closesocket(sock);
	PushEvent(ch, NET_DISCONNECTED);
	net::Log("TCP 클라", "소켓 정리 완료, 스레드 종료");
	return 0;
}