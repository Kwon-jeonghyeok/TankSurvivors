#include "ClientTcpThread.h"
#include "Net/NetError.h"
#include "Net/TcpFrame.h"
#include <cstring>

#define BUFSIZE NET_MAX_DATA

#define SENDBUFSIZE 8192   // 미전송 데이터 상한 (서버와 동일)

// 보낼 데이터를 쌓아 두는 곳 (교재 SOCKETINFO 의 sendbytes 개념)
struct SendBuffer
{
	char buf[SENDBUFSIZE];
	int  len = 0;      // 쌓인 길이
	int  bytes = 0;    // 그중 이미 보낸 길이
};

// 메인의 송신 요청을 꺼내 sendbuf 뒤에 붙인다. 상한을 넘으면 false
static bool DrainSendRequests(TcpChannel* ch, SendBuffer* sb)
{
	NetSendRequest req;
	int count = 0;
	while (count < 64 && ch->sendQueue.TryPop(req)) {
		count++;
		// 이미 보낸 앞부분은 버리고 남은 데이터를 앞으로 당긴다
		if (sb->bytes > 0) {
			memmove(sb->buf, sb->buf + sb->bytes, sb->len - sb->bytes);
			sb->len -= sb->bytes;
			sb->bytes = 0;
		}
		if (sb->len + req.len > SENDBUFSIZE) {
			net::Log("TCP 클라", "미전송 데이터 상한 초과 → 연결 종료");
			return false;
		}
		memcpy(sb->buf + sb->len, req.data, req.len);
		sb->len += req.len;
	}
	return true;
}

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
static void PushEvent(TcpChannel* ch, NetEventType type, const char* data = nullptr, int len = 0, unsigned short msgType = 0)
{
	NetEvent ev;
	memset(&ev, 0, sizeof(ev));
	ev.msgType = msgType;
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
	SendBuffer sb;
	RecvBuffer rb;
	fd_set rset, wset;
	
	while (!ch->stop.IsRequested()) {
		// (1) 메인이 넣은 송신 요청을 sendbuf 에 쌓는다
		if (!DrainSendRequests(ch, &sb)) break;

		// (2) 받기는 항상, 보내기는 쌓인 게 있을 때만 감시
		FD_ZERO(&rset);
		FD_ZERO(&wset);
		FD_SET(sock, &rset);
		if (sb.len > sb.bytes) FD_SET(sock, &wset);

		timeval timeout;
		timeout.tv_sec = 0;
		timeout.tv_usec = 10 * 1000;
		retval = select(0, &rset, &wset, NULL, &timeout);
		if (retval == SOCKET_ERROR) { err_display("select()"); break; }
		if (retval == 0) continue;

		// (3) 받기
		if (FD_ISSET(sock, &rset)) {
			retval = recv(sock, buf, BUFSIZE, 0);
			if (retval == SOCKET_ERROR) {
				if (WSAGetLastError() != WSAEWOULDBLOCK) {
					err_display("recv()");
					break;
				}
			}
			else if (retval == 0) {
				net::Log("TCP 클라", "서버가 연결을 종료함");
				break;
			}
			else {
				if (!rb.Append(buf, retval)) {
					net::Log("TCP 클라", "수신 버퍼 초과 → 연결 종료");
					break;
				}
				uint16_t type;
				char payload[TCP_MAX_PAYLOAD + 1];
				int  plen;
				FrameResult fr;
				while ((fr = rb.TryPopFrame(type, payload, plen)) == FrameResult::Ok) {
					payload[plen] = '\0';
					PushEvent(ch, NET_RECEIVED, payload, plen, type);
				}
				if (fr == FrameResult::Error) {
					net::Log("TCP 클라", "잘못된 프레임 → 연결 종료");
					break;
				}
			}
		}

		// (4) 보내기: 보낸 위치(sb.bytes)부터 남은 만큼. 일부만 보내져도 다음 바퀴에 이어서
		if (FD_ISSET(sock, &wset)) {
			retval = send(sock, sb.buf + sb.bytes, sb.len - sb.bytes, 0);
			if (retval == SOCKET_ERROR) {
				if (WSAGetLastError() != WSAEWOULDBLOCK) {
					err_display("send()");
					break;
				}
			}
			else {
				sb.bytes += retval;
				if (sb.bytes == sb.len) sb.len = sb.bytes = 0;   // 다 보냄
			}
		}
	}

	closesocket(sock);
	PushEvent(ch, NET_DISCONNECTED);
	net::Log("TCP 클라", "소켓 정리 완료, 스레드 종료");
	return 0;
}