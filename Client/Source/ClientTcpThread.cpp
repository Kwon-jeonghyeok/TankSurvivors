#include "ClientTcpThread.h"
#include "Net/NetError.h"
#include "Net/TcpFrame.h"
#include "Net/NetClock.h"       // [12/05] NetNowMs (PING 시각)
#include "Codec/Protocol.h"     // [12/05] msg_Ping·msg_Pong·PING_PAYLOAD_LEN
#include <cstring>

#define BUFSIZE NET_MAX_DATA

#define SENDBUFSIZE 8192   // 미전송 데이터 상한 (서버와 동일)

// [12/03] 접속 대기 시간 제한 (계획서 5장: 넌블로킹 I/O + 대기 시간 제한)
//   예전: 블로킹 connect() 라 응답 없는 주소면 OS 기본값(약 21초) 동안 멈추고 '뒤로'로 취소도 안 됐다
constexpr int CONNECT_TIMEOUT_MS = 3000;   // 이 시간 안에 연결되지 않으면 실패
constexpr int CONNECT_SLICE_MS = 100;      // select 한 번에 기다리는 시간 (사이사이 종료 요청 확인)

// 보낼 데이터를 쌓아 두는 곳 (교재 SOCKETINFO 의 sendbytes 개념)
struct SendBuffer
{
	char buf[SENDBUFSIZE];
	int  len = 0;      // 쌓인 길이
	int  bytes = 0;    // 그중 이미 보낸 길이
};

// 메인의 송신 요청을 꺼내 sendbuf 뒤에 붙인다. 상한을 넘으면 false
bool ClientTcpNetwork::DrainSendRequests(SendBuffer* sb)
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
		// [12/05] PING 은 실제로 보내기 직전 시각으로 다시 찍는다
		//   메인이 큐에 넣은 뒤 이 스레드가 select(최대 10ms)에서 깨어나기까지 기다린 시간은 네트워크 지연이 아님
		if (req.len == TCP_FRAME_HEADER + PING_PAYLOAD_LEN) {
			char* f = sb->buf + sb->len;
			const uint16_t type = static_cast<uint16_t>((static_cast<unsigned char>(f[2]) << 8) | static_cast<unsigned char>(f[3]));
			if (type == msg_Ping) {
				const uint32_t sentMs = static_cast<uint32_t>(NetNowMs());
				memcpy(f + TCP_FRAME_HEADER, &sentMs, sizeof(sentMs));
			}
		}
		sb->len += req.len;
	}
	return true;
}

// 스레드 시작 전에 한 번만 쓰고, 스레드가 시작할 때 통신 객체로 복사한다
static char s_startIp[INET_ADDRSTRLEN];
static int  s_startPort;

static DWORD WINAPI ClientTcpThreadProc(LPVOID arg);

HANDLE StartClientTcp(TcpChannel* ch, const char* serverIp, int port)
{
	strncpy(s_startIp, serverIp, sizeof(s_startIp) - 1);
	s_startPort = port;
	return CreateThread(NULL, 0, ClientTcpThreadProc, ch, 0, NULL);
}

// 스레드 진입 함수: 통신 객체를 지역 변수로 만들고 Run() (계획서 5장)
static DWORD WINAPI ClientTcpThreadProc(LPVOID arg)
{
	ClientTcpNetwork net((TcpChannel*)arg, s_startIp, s_startPort);
	return (DWORD)net.Run();
}

ClientTcpNetwork::ClientTcpNetwork(TcpChannel* channel, const char* ip, int port)
	: ch(channel), serverPort(port)
{
	strncpy(serverIp, ip, sizeof(serverIp) - 1);
}

// 메인에 사건을 알린다 (서버의 NetEvent 와 같은 형식, 클라는 clientId = 0)
void ClientTcpNetwork::PushEvent(NetEventType type, const char* data, int len, unsigned short msgType)
{
	NetEvent ev;
	memset(&ev, 0, sizeof(ev));
	ev.msgType = msgType;
	ev.type = type;
	strcpy(ev.addr, serverIp);
	ev.port = serverPort;
	if (data && len > 0) {
		memcpy(ev.data, data, len);
		ev.len = len;
	}
	// [11/30] 단절은 별도 보관함, 접속은 버리지 않음 (수신 프레임만 큐가 가득 차면 버려짐)
	if (type == NET_DISCONNECTED)
		ch->closeBox.Push(ev);
	else if (type == NET_CONNECTED)
		ch->recvQueue.PushForce(ev);
	else if (!ch->recvQueue.Push(ev))
		net::Log("TCP 클라", "수신 큐가 가득 참: 사건 버림");
}

// 종료 요청으로 끝날 때만 호출: 남은 송신(LEAVE 포함)을 보내고 FIN → 서버가 닫을 때까지 잠깐 대기
void ClientTcpNetwork::GracefulClose(SendBuffer* sb)
{
	const ULONGLONG deadline = GetTickCount64() + 500;    // 최대 0.5초만 기다림 (창 닫기가 늦어지지 않게)
	DrainSendRequests(sb);                            // 메인이 마지막에 넣은 LEAVE 까지 가져오기

	// (1) 남은 데이터 보내기
	while (sb->len > sb->bytes && GetTickCount64() < deadline) {
		fd_set wset;
		FD_ZERO(&wset);
		FD_SET(sock, &wset);
		timeval tv = { 0, 10 * 1000 };
		if (select(0, NULL, &wset, NULL, &tv) <= 0) continue;

		int r = send(sock, sb->buf + sb->bytes, sb->len - sb->bytes, 0);
		if (r == SOCKET_ERROR) {
			if (WSAGetLastError() == WSAEWOULDBLOCK) continue;
			return;                                       // 이미 끊김 → 바로 정리
		}
		sb->bytes += r;
	}

	// (2) "더 보낼 것 없음"(FIN) 알리기. 받기는 계속 가능
	shutdown(sock, SD_SEND);

	// (3) 서버가 연결을 닫을 때까지(recv == 0) 대기. 그 사이 온 데이터는 버림
	char tmp[256];
	while (GetTickCount64() < deadline) {
		fd_set rset;
		FD_ZERO(&rset);
		FD_SET(sock, &rset);
		timeval tv = { 0, 10 * 1000 };
		if (select(0, &rset, NULL, NULL, &tv) <= 0) continue;

		int r = recv(sock, tmp, sizeof(tmp), 0);
		if (r == 0) {
			net::Log("TCP 클라", "서버도 연결을 닫음 (정상 종료 완료)");
			return;
		}
		if (r == SOCKET_ERROR && WSAGetLastError() != WSAEWOULDBLOCK) return;
	}
	net::Log("TCP 클라", "정상 종료 대기 시간 초과 → 그대로 닫음");
}

int ClientTcpNetwork::Run()
{
	int retval;

	// 소켓 생성
	sock = socket(AF_INET, SOCK_STREAM, 0);
	if (sock == INVALID_SOCKET) {
		err_display("socket()");
		PushEvent(NET_DISCONNECTED);
		return 1;
	}

	// connect()
	struct sockaddr_in serveraddr;
	memset(&serveraddr, 0, sizeof(serveraddr));
	serveraddr.sin_family = AF_INET;
	inet_pton(AF_INET, serverIp, &serveraddr.sin_addr);
	serveraddr.sin_port = htons(serverPort);

	// [12/03] 넌블로킹으로 바꾼 뒤 connect → 바로 WSAEWOULDBLOCK 이 돌아오고 연결은 뒤에서 진행된다
	u_long on = 1;
	ioctlsocket(sock, FIONBIO, &on);

	retval = connect(sock, (struct sockaddr*)&serveraddr, sizeof(serveraddr));
	if (retval == SOCKET_ERROR && WSAGetLastError() != WSAEWOULDBLOCK) {
		err_display("connect()");
		closesocket(sock);
		PushEvent(NET_DISCONNECTED);       // 메인이 "접속 실패"를 알 수 있게
		return 1;
	}

	// 연결 완료 기다리기: 쓰기 가능 = 성공, 예외 = 실패 (Windows 의 select 규칙)
	//   100ms 씩 나눠 기다리며 종료 요청(타이틀로 돌아가기·창 닫기)을 확인 → 접속 중에도 바로 취소된다
	if (retval == SOCKET_ERROR) {
		bool connected = false;
		int waitedMs = 0;
		while (waitedMs < CONNECT_TIMEOUT_MS && !ch->stop.IsRequested()) {
			fd_set cset, eset;
			FD_ZERO(&cset);
			FD_ZERO(&eset);
			FD_SET(sock, &cset);
			FD_SET(sock, &eset);
			timeval slice = { 0, CONNECT_SLICE_MS * 1000 };
			retval = select(0, NULL, &cset, &eset, &slice);
			if (retval == SOCKET_ERROR) {
				err_display("select(connect)");
				break;
			}
			if (retval > 0) {
				int soError = 0;
				int soLen = sizeof(soError);
				getsockopt(sock, SOL_SOCKET, SO_ERROR, (char*)&soError, &soLen);
				if (FD_ISSET(sock, &cset) && soError == 0)
					connected = true;
				else
					net::Log("TCP 클라", "서버 접속 실패 (%s:%d, 오류 %d)", serverIp, serverPort, soError);
				break;
			}
			waitedMs += CONNECT_SLICE_MS;
		}
		if (!connected) {
			if (ch->stop.IsRequested())
				net::Log("TCP 클라", "접속 취소 (%s:%d)", serverIp, serverPort);
			else if (waitedMs >= CONNECT_TIMEOUT_MS)
				net::Log("TCP 클라", "접속 시간 초과 (%s:%d, %d초 동안 응답 없음)", serverIp, serverPort, CONNECT_TIMEOUT_MS / 1000);
			closesocket(sock);
			PushEvent(NET_DISCONNECTED);   // 메인은 '서버에 연결되지 않았습니다.' 로 안내
			return 1;
		}
	}

	// Nagle 끄기: 작은 메시지를 모으지 않고 바로 보냄
	BOOL optval = TRUE;
	setsockopt(sock, IPPROTO_TCP, TCP_NODELAY, (const char*)&optval, sizeof(optval));

	net::Log("TCP 클라", "서버 접속 성공 (%s:%d)", serverIp, serverPort);
	PushEvent(NET_CONNECTED);

	char buf[BUFSIZE + 1];
	SendBuffer sb;
	RecvBuffer rb;
	fd_set rset, wset;
	
	while (!ch->stop.IsRequested()) {
		// (1) 메인이 넣은 송신 요청을 sendbuf 에 쌓는다
		if (!DrainSendRequests(&sb)) break;

		// (2) 받기는 항상, 보내기는 쌓인 게 있을 때만 감시
		FD_ZERO(&rset);
		FD_ZERO(&wset);
		const bool pauseRecv = ch->testPauseRecv.load();   // [11/30] 느린 수신자 시험 (클라 F8): 받기를 멈춤
		if (!pauseRecv) FD_SET(sock, &rset);
		if (sb.len > sb.bytes) FD_SET(sock, &wset);
		if (pauseRecv && !(sb.len > sb.bytes)) {          // 감시할 것이 없으면 select 가 오류이므로 잠깐 쉰다
			Sleep(10);
			continue;
		}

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
					// [12/05] PONG 은 받은 즉시 왕복 시간 계산 (메인이 다음 프레임에 꺼낼 때까지의 대기는 빼고)
					if (type == msg_Pong && plen == PING_PAYLOAD_LEN) {
						uint32_t sentMs = 0;
						memcpy(&sentMs, payload, sizeof(sentMs));
						const uint32_t nowMs = static_cast<uint32_t>(NetNowMs());
						ch->lastRttMs.store(static_cast<double>(nowMs - sentMs));
					}
					payload[plen] = '\0';
					PushEvent(NET_RECEIVED, payload, plen, type);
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
	// 종료 신호 때문에 루프를 빠져나온 경우만 정상 종료 절차 (오류·서버 종료로 끝난 경우는 바로 닫음)
	if (ch->stop.IsRequested())
		GracefulClose(&sb);

	closesocket(sock);
	PushEvent(NET_DISCONNECTED);
	net::Log("TCP 클라", "소켓 정리 완료, 스레드 종료");
	return 0;
}