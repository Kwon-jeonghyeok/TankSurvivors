#pragma once
#include "Net/NetCommon.h"
#include "Net/NetInterface.h"

struct SendBuffer;                    // ClientTcpThread.cpp (교재 sendbytes 개념의 송신 버퍼)

// 클라 TCP 통신 객체 (계획서: TCPNetwork). 스레드 함수 안에서 지역 변수로 만들어 Run() 을 호출한다.
//   - 접속 소켓과 송수신 버퍼는 이 객체만 소유한다. 메인과는 TcpChannel 의 큐로만 대화한다.
class ClientTcpNetwork
{
public:
	ClientTcpNetwork(TcpChannel* channel, const char* serverIp, int port);
	int Run();                        // socket·connect → select 루프 → 정상 종료. 반환값 = 스레드 종료 코드

private:
	bool DrainSendRequests(SendBuffer* sb);        // 메인의 송신 요청 → sendbuf. 상한 초과면 false
	void PushEvent(NetEventType type, const char* data = nullptr, int len = 0, unsigned short msgType = 0);
	void GracefulClose(SendBuffer* sb);            // 남은 송신 → FIN → 서버가 닫을 때까지 대기

	TcpChannel* ch;                                // 메인과 공유하는 큐·종료 신호
	SOCKET      sock = INVALID_SOCKET;
	char        serverIp[INET_ADDRSTRLEN] = {};
	int         serverPort = 0;
};

// 서버 주소를 저장하고 클라 TCP 스레드를 시작한다. 실패하면 NULL.
HANDLE StartClientTcp(TcpChannel* ch, const char* serverIp, int port);
