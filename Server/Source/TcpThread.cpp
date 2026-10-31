#include "TcpThread.h"
#include "Net/NetError.h"         // err_quit / err_display
#include <cstdio>
#include <cstring>
#include "Net/StopSignal.h"

#define SERVERPORT 9000
#define BUFSIZE    512

// 소켓 정보 저장을 위한 구조체와 변수
struct SOCKETINFO
{
	SOCKET sock;
	char   buf[BUFSIZE + 1];
	int    recvbytes;
	int    sendbytes;
};

//static 으로 이 파일(TCP 스레드)에서만 보이게 한다.
//        계획서 5장: "TCP 스레드가 접속 소켓을 소유한다"
static int nTotalSockets = 0;
static SOCKETINFO* SocketInfoArray[FD_SETSIZE];

// 소켓 정보 관리 함수
static bool AddSocketInfo(SOCKET sock);
static void RemoveSocketInfo(int nIndex);


DWORD WINAPI TcpThreadProc(LPVOID arg)
{
	StopSignal* stop = (StopSignal*)arg;
	int retval;

	// 소켓 생성
	SOCKET listen_sock = socket(AF_INET, SOCK_STREAM, 0);
	if (listen_sock == INVALID_SOCKET) {
		//메인에 종료 요청 후 스레드만 종료
		err_display("socket()");
		stop->Request();
		return 1;
	}

	// bind()
	struct sockaddr_in serveraddr;
	memset(&serveraddr, 0, sizeof(serveraddr));
	serveraddr.sin_family = AF_INET;
	serveraddr.sin_addr.s_addr = htonl(INADDR_ANY);
	serveraddr.sin_port = htons(SERVERPORT);
	retval = bind(listen_sock, (struct sockaddr*)&serveraddr, sizeof(serveraddr));
	if (retval == SOCKET_ERROR) {
		err_display("bind()");
		closesocket(listen_sock);
		stop->Request();
		return 1;
	}

	// listen()
	retval = listen(listen_sock, SOMAXCONN);
	if (retval == SOCKET_ERROR) {
		err_display("listen()");
		closesocket(listen_sock);
		stop->Request();
		return 1;
	}

	// 넌블로킹 소켓으로 전환
	u_long on = 1;
	retval = ioctlsocket(listen_sock, FIONBIO, &on);
	if (retval == SOCKET_ERROR) err_display("ioctlsocket()");

	printf("[TCP 서버] 포트 %d 에서 접속 대기 시작 (select)\n", SERVERPORT);   // 시작 확인용

	// 데이터 통신에 사용할 변수
	fd_set rset, wset;
	int nready, addrlen;
	SOCKET client_sock;
	struct sockaddr_in clientaddr;
	char addr[INET_ADDRSTRLEN];

	while (!stop->IsRequested()) {
		// 소켓 셋 초기화
		FD_ZERO(&rset);
		FD_ZERO(&wset);
		FD_SET(listen_sock, &rset);
		for (int i = 0; i < nTotalSockets; i++) {
			// 아직 다 못 보낸 데이터가 있으면 쓰기 확인, 없으면 읽기 확인
			if (SocketInfoArray[i]->recvbytes > SocketInfoArray[i]->sendbytes)
				FD_SET(SocketInfoArray[i]->sock, &wset);
			else
				FD_SET(SocketInfoArray[i]->sock, &rset);
		}

		// select()
		//  준비된 소켓이 생길 때까지 무한 대기
		//  → 최대 10ms 만 기다리고 돌아온다. 이 틈에 종료 신호를 확인한다.
		timeval timeout;
		timeout.tv_sec = 0;
		timeout.tv_usec = 10 * 1000;
		nready = select(0, &rset, &wset, NULL, &timeout);
		if (nready == SOCKET_ERROR) {
			err_display("select()");
			stop->Request();
			break;
		}
		if (nready == 0) continue;     // 시간 초과: 준비된 소켓 없음 → 다시 루프

		// 소켓 셋 검사(1): 클라이언트 접속 수용
		if (FD_ISSET(listen_sock, &rset)) {
			addrlen = sizeof(clientaddr);
			client_sock = accept(listen_sock, (struct sockaddr*)&clientaddr, &addrlen);
			if (client_sock == INVALID_SOCKET) {
				err_display("accept()");
				//  접속 하나 실패로 서버 전체가 멈추지 않도록 계속 진행
			}
			else {
				// 접속한 클라이언트 정보 출력
				inet_ntop(AF_INET, &clientaddr.sin_addr, addr, sizeof(addr));
				printf("\n[TCP 서버] 클라이언트 접속: IP 주소=%s, 포트 번호=%d\n",
					addr, ntohs(clientaddr.sin_port));
				// 소켓 정보 추가: 실패 시 소켓 닫음
				if (!AddSocketInfo(client_sock))
					closesocket(client_sock);
			}
			if (--nready <= 0)
				continue;
		}

		// 소켓 셋 검사(2): 데이터 통신
		for (int i = 0; i < nTotalSockets; i++) {
			SOCKETINFO* ptr = SocketInfoArray[i];
			if (FD_ISSET(ptr->sock, &rset)) {
				// 데이터 받기
				retval = recv(ptr->sock, ptr->buf, BUFSIZE, 0);
				if (retval == SOCKET_ERROR) {
					err_display("recv()");
					RemoveSocketInfo(i);
				}
				else if (retval == 0) {
					RemoveSocketInfo(i);
				}
				else {
					ptr->recvbytes = retval;
					// 클라이언트 정보 얻기
					addrlen = sizeof(clientaddr);
					getpeername(ptr->sock, (struct sockaddr*)&clientaddr, &addrlen);
					// 받은 데이터 출력
					ptr->buf[ptr->recvbytes] = '\0';
					inet_ntop(AF_INET, &clientaddr.sin_addr, addr, sizeof(addr));
					printf("[TCP/%s:%d] %s\n", addr, ntohs(clientaddr.sin_port), ptr->buf);
				}
			}
			else if (FD_ISSET(ptr->sock, &wset)) {
				// 데이터 보내기 (보낸 위치 sendbytes 부터 남은 만큼)
				retval = send(ptr->sock, ptr->buf + ptr->sendbytes,
					ptr->recvbytes - ptr->sendbytes, 0);
				if (retval == SOCKET_ERROR) {
					err_display("send()");
					RemoveSocketInfo(i);
				}
				else {
					ptr->sendbytes += retval;
					// 받은 데이터를 모두 보냈는지 체크
					if (ptr->recvbytes == ptr->sendbytes) {
						ptr->recvbytes = ptr->sendbytes = 0;
					}
				}
			}
		} /* end of for */
	} /* end of while (1) */
	while (nTotalSockets > 0)
		RemoveSocketInfo(nTotalSockets - 1);
	// 소켓 닫기
	closesocket(listen_sock);
	printf("[TCP 서버] 소켓 정리 완료, 스레드 종료\n");
	return 0;
}

// 소켓 정보 추가
static bool AddSocketInfo(SOCKET sock)
{
	if (nTotalSockets >= FD_SETSIZE) {
		printf("[오류] 소켓 정보를 추가할 수 없습니다!\n");
		return false;
	}
	SOCKETINFO* ptr = new SOCKETINFO;
	if (ptr == NULL) {
		printf("[오류] 메모리가 부족합니다!\n");
		return false;
	}
	ptr->sock = sock;
	ptr->recvbytes = 0;
	ptr->sendbytes = 0;
	SocketInfoArray[nTotalSockets++] = ptr;
	return true;
}

// 소켓 정보 삭제
static void RemoveSocketInfo(int nIndex)
{
	SOCKETINFO* ptr = SocketInfoArray[nIndex];

	// 클라이언트 정보 얻기
	struct sockaddr_in clientaddr;
	int addrlen = sizeof(clientaddr);
	getpeername(ptr->sock, (struct sockaddr*)&clientaddr, &addrlen);

	// 클라이언트 정보 출력
	char addr[INET_ADDRSTRLEN];
	inet_ntop(AF_INET, &clientaddr.sin_addr, addr, sizeof(addr));
	printf("[TCP 서버] 클라이언트 종료: IP 주소=%s, 포트 번호=%d\n",
		addr, ntohs(clientaddr.sin_port));

	// 소켓 닫기
	closesocket(ptr->sock);
	delete ptr;

	// 배열 정리: 마지막 원소를 지운 자리로 옮긴다
	if (nIndex != (nTotalSockets - 1))
		SocketInfoArray[nIndex] = SocketInfoArray[nTotalSockets - 1];
	--nTotalSockets;
}