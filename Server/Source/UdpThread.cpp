#include "UdpThread.h"
#include "Net/NetError.h"
#include "Net/NetInterface.h"
#include "Net/UdpPacket.h"
#include "Codec/Protocol.h"     // 메시지 종류 (보관함 키)
#include <cstdio>
#include <cstring>

#define SERVERPORT  9000           // TCP 와 같은 번호를 써도 된다 (프로토콜이 다르면 별개의 포트)
#define BUFSIZE     NET_MAX_DATA   // 512: 이보다 큰 데이터그램은 받지 않는다
#ifndef SIO_UDP_CONNRESET
#define SIO_UDP_CONNRESET _WSAIOW(IOC_VENDOR, 12)
#endif

// 스레드 진입 함수: 통신 객체를 지역 변수로 만들고 Run() (계획서 5장)
DWORD WINAPI UdpThreadProc(LPVOID arg)
{
	UdpNetwork net((UdpChannel*)arg);
	return (DWORD)net.Run();
}

int UdpNetwork::Run()
{
	int retval;

	// 소켓 생성 (SOCK_DGRAM = UDP)
	sock = socket(AF_INET, SOCK_DGRAM, 0);
	if (sock == INVALID_SOCKET)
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
	retval = bind(sock, (struct sockaddr*)&serveraddr, sizeof(serveraddr));
	if (retval == SOCKET_ERROR)
	{
		err_display("bind()");
		closesocket(sock);
		ch->stop.Request();
		return 1;
	}

	// 윈도우 전용: 보낸 곳의 포트가 닫혀 있으면 다음 recvfrom 이 WSAECONNRESET 으로 실패하는 동작을 끈다
	BOOL reportReset = FALSE;
	DWORD bytes = 0;
	WSAIoctl(sock, SIO_UDP_CONNRESET, &reportReset, sizeof(reportReset), NULL, 0, &bytes, NULL, NULL);

	// 넌블로킹 소켓으로 전환
	u_long on = 1;
	retval = ioctlsocket(sock, FIONBIO, &on);
	if (retval == SOCKET_ERROR)
		err_display("ioctlsocket()");

	printf("[UDP 서버] 포트 %d 에서 수신 시작 (select)\n", SERVERPORT);

	fd_set rset;
	while (!ch->stop.IsRequested())
	{
		// 메인이 넣은 송신 요청을 바로 sendto 한다
		DrainSendRequests();

		// 소켓 셋 초기화 (UDP 소켓은 하나뿐)
		FD_ZERO(&rset);
		FD_SET(sock, &rset);

		// select() — 최대 1ms 대기
		timeval timeout;
		timeout.tv_sec = 0;
		timeout.tv_usec = 1 * 1000;      // [11/17] 10ms → 1ms: 메인이 넣은 송신 요청을 늦게 보내지 않도록 (최대 10ms 지연 → 1ms)
		retval = select(0, &rset, NULL, NULL, &timeout);
		if (retval == SOCKET_ERROR)
		{
			err_display("select()");
			ch->stop.Request();
			break;
		}
		if (retval == 0)
			continue;                      // 1ms 동안 도착한 패킷 없음

		if (FD_ISSET(sock, &rset))
			ReceivePackets();
	}

	// 남은 송신 요청은 버린다 (UDP 는 원래 손실을 허용, 종료 안내는 TCP 가 담당)
	closesocket(sock);
	sock = INVALID_SOCKET;
	printf("[UDP 서버] 소켓 정리 완료, 스레드 종료\n");
	return 0;
}

// 메인의 송신 요청을 꺼내 sendto (UDP 는 부분 송신이 없으므로 바로 보낸다)
//   [11/20] ① 제어 큐(UDP_BIND 응답 등, 하나도 빠지면 안 됨) → ② 상태 보관함(받는 사람·개체별 최신 1개)
void UdpNetwork::DrainSendRequests()
{
	UdpSendRequest req;
	int count = 0;
	while (count < 64 && ch->sendQueue.TryPop(req))
	{
		count++;
		SendOne(req);
	}

	stateSendBuf.clear();
	ch->sendBox.TakeAll(stateSendBuf);           // 잠금은 꺼내는 동안만. sendto 는 잠금 밖에서
	for (const UdpSendRequest& state : stateSendBuf)
		SendOne(state);
}

void UdpNetwork::SendOne(const UdpSendRequest& req)
{
	if (NetTestShouldDrop(ch->testLossPercent.load()))    // [11/30] 손실 시험 (서버 콘솔 l)
	{
		ch->testDropped.fetch_add(1);
		return;
	}
	int retval = sendto(sock, req.data, req.len, 0,
		(struct sockaddr*)&req.to, sizeof(req.to));
	if (retval == SOCKET_ERROR)
	{
		if (WSAGetLastError() != WSAEWOULDBLOCK)  // 소켓 버퍼가 가득 찬 경우는 그냥 버림
			err_display("sendto()");
	}
}

// 도착한 데이터그램을 한 번에 여러 개 꺼낸다 (select 1번에 1개만 받으면 밀린다)
void UdpNetwork::ReceivePackets()
{
	char buf[BUFSIZE];
	struct sockaddr_in clientaddr;
	int addrlen;

	for (int count = 0; count < 64; count++)
	{
		addrlen = sizeof(clientaddr);
		int retval = recvfrom(sock, buf, BUFSIZE, 0,
			(struct sockaddr*)&clientaddr, &addrlen);
		if (retval == SOCKET_ERROR)
		{
			int err = WSAGetLastError();
			if (err == WSAEWOULDBLOCK)
				break;                             // 더 받을 패킷 없음 (정상)
			if (err == WSAEMSGSIZE)
				continue;                          // 512 보다 큰 패킷: 잘린 채 도착 → 버림
			err_display("recvfrom()");
			break;
		}

		// 헤더 읽기 + 크기 검증. 형식이 틀리면 버린다
		UdpHeader h;
		if (!ParseUdpPacket(buf, retval, h))
		{
			char addr[INET_ADDRSTRLEN];
			inet_ntop(AF_INET, &clientaddr.sin_addr, addr, sizeof(addr));
			printf("[UDP 서버] 잘못된 패킷 버림 (%s:%d, %d바이트)\n",
				addr, ntohs(clientaddr.sin_port), retval);
			continue;
		}

		// 메인에 넘긴다 (세션 판단은 메인이 token 으로 한다)
		UdpEvent ev;
		memset(&ev, 0, sizeof(ev));
		ev.from = clientaddr;
		ev.type = h.type;
		ev.seq = h.seq;
		ev.token = h.token;
		ev.len = h.payloadLen;
		memcpy(ev.payload, buf + UDP_HEADER, h.payloadLen);

		// [11/15] INPUT(지금 눌린 키 = 상태)은 송신자 주소별 최신값 보관함에 덮어쓰기
		//   UDP_BIND 같은 제어 패킷은 하나도 빠지면 안 되므로 큐로
		if (h.type == msg_UserInput)
		{
			const uint64_t sender = (static_cast<uint64_t>(clientaddr.sin_addr.s_addr) << 16) | clientaddr.sin_port;
			ch->stateBox.Replace(UdpStateKey(h.type, sender), ev, h.seq);
			continue;
		}
		if (!ch->recvQueue.Push(ev))
			printf("[UDP 서버] 수신 큐가 가득 참: 패킷 버림\n");
	}
}