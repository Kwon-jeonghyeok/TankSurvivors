#include "TcpThread.h"
#include "Net/NetError.h"
#include "Net/NetInterface.h"
#include "Net/TcpFrame.h"
#include "Codec/Protocol.h"     // [12/05] msg_Ping·msg_Pong·PING_PAYLOAD_LEN
#include <cstdio>
#include <cstring>

#define SERVERPORT  9000
#define BUFSIZE     NET_MAX_DATA  // 인터페이스의 데이터 크기와 맞춤
#define SENDBUFSIZE 8192          // 소켓당 미전송 데이터 상한 (넘으면 느린 수신자로 보고 연결 종료)

// 소켓 정보 저장을 위한 구조체와 변수
struct SOCKETINFO
{
	SOCKET sock;
	char   buf[BUFSIZE + 1];          // 받기용 버퍼
	int    id;                        // 메인과 대화할 때 쓰는 클라이언트 번호
	char   addr[INET_ADDRSTRLEN];     //  접속 시 한 번 저장 (로그용)
	int    port;                      
	char   sendbuf[SENDBUFSIZE];      // 메인이 요청한 보낼 데이터를 쌓아 두는 곳
	int    sendlen;                   // sendbuf 에 쌓인 길이
	int    sendbytes;                 // 그중 이미 보낸 길이
	bool   closeAfterSend;            // 다 보내면 끊기
	bool   closing;                   // 이번 루프 끝에 정리할 소켓
	RecvBuffer recvbuf;                // 받은 조각을 모아 프레임으로 자르는 곳
};

// 스레드 진입 함수: 통신 객체를 지역 변수로 만들고 Run() (계획서 5장)
DWORD WINAPI TcpThreadProc(LPVOID arg)
{
	TcpNetwork net((TcpChannel*)arg);
	return (DWORD)net.Run();
}

// 남은 소켓 정보가 있으면 해제 (정상 종료라면 Run() 끝에서 이미 0개)
TcpNetwork::~TcpNetwork()
{
	for (int i = 0; i < nTotalSockets; i++)
	{
		closesocket(SocketInfoArray[i]->sock);
		delete SocketInfoArray[i];
	}
	nTotalSockets = 0;
}

int TcpNetwork::Run()
{
	int retval;

	// 소켓 생성
	SOCKET listen_sock = socket(AF_INET, SOCK_STREAM, 0);
	if (listen_sock == INVALID_SOCKET)
	{
		err_display("socket()");
		ch->stop.Request();
		return 1;
	}

	// bind()
	struct sockaddr_in serveraddr;
	memset(&serveraddr, 0, sizeof(serveraddr));
	serveraddr.sin_family = AF_INET;
	serveraddr.sin_addr.s_addr = htonl(INADDR_ANY);
	serveraddr.sin_port = htons(SERVERPORT);
	retval = bind(listen_sock, (struct sockaddr*)&serveraddr, sizeof(serveraddr));
	if (retval == SOCKET_ERROR)
	{
		err_display("bind()");
		closesocket(listen_sock);
		ch->stop.Request();
		return 1;
	}

	// listen()
	retval = listen(listen_sock, SOMAXCONN);
	if (retval == SOCKET_ERROR)
	{
		err_display("listen()");
		closesocket(listen_sock);
		ch->stop.Request();
		return 1;
	}

	// 넌블로킹 소켓으로 전환
	u_long on = 1;
	retval = ioctlsocket(listen_sock, FIONBIO, &on);
	if (retval == SOCKET_ERROR)
		err_display("ioctlsocket()");

	printf("[TCP 서버] 포트 %d 에서 접속 대기 시작 (select)\n", SERVERPORT);

	// 데이터 통신에 사용할 변수
	fd_set rset, wset;
	int nready, addrlen;
	SOCKET client_sock;
	struct sockaddr_in clientaddr;

	while (!ch->stop.IsRequested())
	{
		// 메인이 넣은 송신 요청을 꺼내 각 소켓의 sendbuf 에 붙인다
		DrainSendRequests();
		RemoveClosingSockets();

		// 소켓 셋 초기화
		FD_ZERO(&rset);
		FD_ZERO(&wset);
		FD_SET(listen_sock, &rset);
		for (int i = 0; i < nTotalSockets; i++)
		{
			//  항상 rset(받기) + 보낼 게 있으면 wset 에도. 게임은 받는 중에도 보낼 게 생기기 때문
			FD_SET(SocketInfoArray[i]->sock, &rset);
			if (SocketInfoArray[i]->sendlen > SocketInfoArray[i]->sendbytes)
				FD_SET(SocketInfoArray[i]->sock, &wset);
		}

		// select() — 최대 10ms 대기
		timeval timeout;
		timeout.tv_sec = 0;
		timeout.tv_usec = 10 * 1000;
		nready = select(0, &rset, &wset, NULL, &timeout);
		if (nready == SOCKET_ERROR)
		{
			err_display("select()");
			ch->stop.Request();
			break;
		}
		if (nready == 0)
			continue;

		// 소켓 셋 검사(1): 클라이언트 접속 수용
		if (FD_ISSET(listen_sock, &rset))
		{
			addrlen = sizeof(clientaddr);
			client_sock = accept(listen_sock, (struct sockaddr*)&clientaddr, &addrlen);
			if (client_sock == INVALID_SOCKET)
			{
				err_display("accept()");
			}
			else if (!AddSocketInfo(client_sock, &clientaddr))
			{
				closesocket(client_sock);
			}
			else
			{
				// 접속 사실을 메인에 알린다
				SOCKETINFO* ptr = SocketInfoArray[nTotalSockets - 1];
				printf("\n[TCP 서버] 클라이언트 접속: IP 주소=%s, 포트 번호=%d (id %d)\n",
					ptr->addr, ptr->port, ptr->id);

				NetEvent ev;
				memset(&ev, 0, sizeof(ev));
				ev.type = NET_CONNECTED;
				ev.clientId = ptr->id;
				strcpy(ev.addr, ptr->addr);
				ev.port = ptr->port;
				ch->recvQueue.PushForce(ev);    // [11/30] 접속 통지는 버리지 않는다 (이 연결의 메시지보다 앞에 있어야 해서 같은 큐에)
			}
			if (--nready <= 0)
				continue;
		}

		// 소켓 셋 검사(2): 데이터 통신
		for (int i = 0; i < nTotalSockets; i++)
		{
			SOCKETINFO* ptr = SocketInfoArray[i];
			if (ptr->closing)
				continue;

			if (FD_ISSET(ptr->sock, &rset))
			{
				// 데이터 받기
				retval = recv(ptr->sock, ptr->buf, BUFSIZE, 0);
				if (retval == SOCKET_ERROR)
				{
					if (WSAGetLastError() != WSAECONNRESET)   // 상대가 강제로 끊은 경우는 흔하므로 로그 생략
						err_display("recv()");
					ptr->closing = true; 
				}
				else if (retval == 0)
				{
					ptr->closing = true;                       //정상 종료
				}
				else {
					// 받은 조각을 이어 붙이고, 완성된 프레임만 하나씩 메인에 넘긴다
					if (!ptr->recvbuf.Append(ptr->buf, retval)) {
						printf("[TCP 서버] id %d 수신 버퍼 초과 → 연결 종료\n", ptr->id);
						ptr->closing = true;
					}
					else {
						NetEvent ev;
						FrameResult fr;
						while (true) {
							memset(&ev, 0, sizeof(ev));
							int plen = 0;
							fr = ptr->recvbuf.TryPopFrame(ev.msgType, ev.data, plen);
							if (fr != FrameResult::Ok) break;           // NeedMore 또는 Error

							// [12/05] PING 은 통신 스레드가 바로 PONG 으로 돌려준다
							//   예전: 메인 틱(33ms)을 기다렸다가 응답 → 왕복 시간에 0~33ms 가 더해져 33~70ms 로 흔들렸다
							//   메인에도 그대로 넘겨 '살아 있음'(PING 시간 초과 기준)은 지금처럼 메인이 판단한다
							if (ev.msgType == msg_Ping && plen == PING_PAYLOAD_LEN) {
								NetSendRequest pong;
								memset(&pong, 0, sizeof(pong));
								pong.clientId = ptr->id;
								pong.len = BuildTcpFrame(msg_Pong, ev.data, plen, pong.data, sizeof(pong.data));
								if (pong.len > 0)
									QueueSend(ptr, &pong);
							}

							ev.type = NET_RECEIVED;
							ev.clientId = ptr->id;
							strcpy(ev.addr, ptr->addr);
							ev.port = ptr->port;
							ev.len = plen;
							ev.data[plen] = '\0';                       // 로그 출력용
							if (!ch->recvQueue.Push(ev))
								printf("[TCP 서버] 수신 큐가 가득 참: 메시지 버림 (id %d)\n", ptr->id);
						}
						if (fr == FrameResult::Error) {
							printf("[TCP 서버] id %d 잘못된 프레임 → 연결 종료\n", ptr->id);
							ptr->closing = true;
						}
					}
				}
			}

			//같은 차례에 받기와 보내기를 모두 할 수 있다.
			if (!ptr->closing && FD_ISSET(ptr->sock, &wset))
			{
				// 데이터 보내기 (보낸 위치 sendbytes 부터 남은 만큼)
				retval = send(ptr->sock, ptr->sendbuf + ptr->sendbytes,
					ptr->sendlen - ptr->sendbytes, 0);
				if (retval == SOCKET_ERROR)
				{
					if (WSAGetLastError() != WSAEWOULDBLOCK)
					{
						err_display("send()");
						ptr->closing = true;
					}
				}
				else
				{
					ptr->sendbytes += retval;
					// 쌓인 데이터를 모두 보냈는지 체크
					if (ptr->sendlen == ptr->sendbytes)
					{
						ptr->sendlen = ptr->sendbytes = 0;
						if (ptr->closeAfterSend)
							ptr->closing = true;               // 마지막 안내까지 보냈으면 끊기
					}
				}
			}
		} /* end of for */

		RemoveClosingSockets();                              // 끊을 소켓 정리
	} /* end of while */

	// 종료 요청: 메인이 마지막으로 넣은 안내(SHUTDOWN)를 제한 시간 안에 보내고 정리
	FlushBeforeClose();
	while (nTotalSockets > 0) {
		shutdown(SocketInfoArray[nTotalSockets - 1]->sock, SD_SEND);   // FIN: 정상 종료 알림
		RemoveSocketInfo(nTotalSockets - 1);
	}

	closesocket(listen_sock);
	printf("[TCP 서버] 소켓 정리 완료, 스레드 종료\n");
	return 0;
}

// 소켓 정보 추가
bool TcpNetwork::AddSocketInfo(SOCKET sock, struct sockaddr_in* clientaddr)
{
	if (nTotalSockets >= FD_SETSIZE - 1)
	{                    // listen 소켓 자리 1개를 남김
		printf("[오류] 소켓 정보를 추가할 수 없습니다!\n");
		return false;
	}
	SOCKETINFO* ptr = new SOCKETINFO;
	if (ptr == NULL)
	{
		printf("[오류] 메모리가 부족합니다!\n");
		return false;
	}
	ptr->sock = sock;
	// [12/05] Nagle 끄기: 작은 응답(PONG·사건)을 ACK 기다리며 모으지 않고 바로 보냄
	//   켜져 있으면 클라의 지연 ACK(최대 약 200ms)와 겹쳐 PING 이 가끔 크게 튄다 (클라는 이미 끄고 있었음)
	BOOL nodelay = TRUE;
	setsockopt(sock, IPPROTO_TCP, TCP_NODELAY, (const char*)&nodelay, sizeof(nodelay));
	ptr->id = nNextClientId++;
	inet_ntop(AF_INET, &clientaddr->sin_addr, ptr->addr, sizeof(ptr->addr));
	ptr->port = ntohs(clientaddr->sin_port);
	ptr->sendlen = 0;
	ptr->sendbytes = 0;
	ptr->closeAfterSend = false;
	ptr->closing = false;
	SocketInfoArray[nTotalSockets++] = ptr;
	return true;
}

// 소켓 정보 삭제
void TcpNetwork::RemoveSocketInfo(int nIndex)
{
	SOCKETINFO* ptr = SocketInfoArray[nIndex];

	printf("[TCP 서버] 클라이언트 종료: IP 주소=%s, 포트 번호=%d (id %d)\n",
		ptr->addr, ptr->port, ptr->id);

	// 소켓 닫기
	closesocket(ptr->sock);

	// 연결이 끝났음을 메인에 알린다 (메인은 이 통지를 받고 세션을 정리)
	NetEvent ev;
	memset(&ev, 0, sizeof(ev));
	ev.type = NET_DISCONNECTED;
	ev.clientId = ptr->id;
	strcpy(ev.addr, ptr->addr);
	ev.port = ptr->port;
	ch->closeBox.Push(ev);           // [11/30] 단절 통지는 별도 보관함 (예전: 수신 큐가 가득 차면 버려짐)

	delete ptr;

	// 배열 정리: 마지막 원소를 지운 자리로 옮긴다 (교재)
	if (nIndex != (nTotalSockets - 1))
		SocketInfoArray[nIndex] = SocketInfoArray[nTotalSockets - 1];
	--nTotalSockets;
}

// closing 표시된 소켓을 뒤에서부터 지운다 (앞으로 지우면 옮겨 온 원소를 건너뜀)
void TcpNetwork::RemoveClosingSockets()
{
	for (int i = nTotalSockets - 1; i >= 0; i--)
	{
		if (SocketInfoArray[i]->closing)
			RemoveSocketInfo(i);
	}
}

// 메인의 송신 요청을 꺼내 해당 소켓의 sendbuf 에 붙인다 (실제 send 는 select 루프에서)
void TcpNetwork::DrainSendRequests()
{
	NetSendRequest req;
	int count = 0;
	while (count < 64 && ch->sendQueue.TryPop(req))
	{          // 한 번에 너무 많이 꺼내지 않도록 제한
		count++;
		for (int i = 0; i < nTotalSockets; i++)
		{
			SOCKETINFO* ptr = SocketInfoArray[i];
			if (ptr->closing)
				continue;
			if (req.clientId == NET_ALL_CLIENTS || req.clientId == ptr->id)
				QueueSend(ptr, &req);
		}
		// 대상 id 가 없으면(이미 끊긴 클라이언트) 아무것도 하지 않고 버린다
	}
}

void TcpNetwork::QueueSend(SOCKETINFO* ptr, const NetSendRequest* req)
{
	// [11/30] 본문 없는 닫기 요청 = 즉시 끊기 (PING 시간 초과: 상대가 멈춰 밀린 데이터가 영영 안 빠질 수 있음)
	if (req->len == 0 && req->closeAfterSend)
	{
		printf("[TCP 서버] id %d 응답 없음 → 즉시 연결 종료\n", ptr->id);
		ptr->closing = true;
		return;
	}

	// 이미 보낸 앞부분은 버리고 남은 데이터를 앞으로 당긴다
	if (ptr->sendbytes > 0)
	{
		memmove(ptr->sendbuf, ptr->sendbuf + ptr->sendbytes, ptr->sendlen - ptr->sendbytes);
		ptr->sendlen -= ptr->sendbytes;
		ptr->sendbytes = 0;
	}

	// 상한 초과: 상대가 받지 못하고 있음 → 연결 종료 (계획서: 미전송 데이터 누적량 제한)
	if (ptr->sendlen + req->len > SENDBUFSIZE)
	{
		printf("[TCP 서버] id %d 미전송 데이터 상한 초과 → 연결 종료\n", ptr->id);
		ptr->closing = true;
		return;
	}

	memcpy(ptr->sendbuf + ptr->sendlen, req->data, req->len);
	ptr->sendlen += req->len;

	if (req->closeAfterSend)
	{
		ptr->closeAfterSend = true;
		if (ptr->sendlen == 0)            // 보낼 것 없이 끊기만 요청한 경우
			ptr->closing = true;
	}
}

// 종료 직전: 쌓인 송신 데이터를 최대 1초 동안 보낸다
void TcpNetwork::FlushBeforeClose()
{
	DrainSendRequests();                                // 메인이 넣은 마지막 요청까지
	const ULONGLONG deadline = GetTickCount64() + 1000;

	while (GetTickCount64() < deadline) {
		fd_set wset;
		FD_ZERO(&wset);
		int pending = 0;
		for (int i = 0; i < nTotalSockets; i++) {
			SOCKETINFO* ptr = SocketInfoArray[i];
			if (!ptr->closing && ptr->sendlen > ptr->sendbytes) {
				FD_SET(ptr->sock, &wset);
				pending++;
			}
		}
		if (pending == 0) break;                          // 모두 보냄

		timeval tv = { 0, 10 * 1000 };
		if (select(0, NULL, &wset, NULL, &tv) <= 0) continue;

		for (int i = 0; i < nTotalSockets; i++) {
			SOCKETINFO* ptr = SocketInfoArray[i];
			if (ptr->closing || !FD_ISSET(ptr->sock, &wset)) continue;
			int r = send(ptr->sock, ptr->sendbuf + ptr->sendbytes, ptr->sendlen - ptr->sendbytes, 0);
			if (r == SOCKET_ERROR) {
				if (WSAGetLastError() != WSAEWOULDBLOCK) ptr->closing = true;
				continue;
			}
			ptr->sendbytes += r;
			if (ptr->sendbytes == ptr->sendlen) ptr->sendlen = ptr->sendbytes = 0;
		}
	}
}