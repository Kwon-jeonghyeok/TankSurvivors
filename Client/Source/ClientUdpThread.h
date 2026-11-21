#pragma once
#include "Net/NetCommon.h"
#include "Net/NetInterface.h"
#include <vector>

// 클라 UDP 통신 객체 (계획서: UDPNetwork). 스레드 함수 안에서 지역 변수로 만들어 Run() 을 호출한다.
//   - UDP 소켓과 서버 주소는 이 객체만 소유한다. 메인과는 UdpChannel 의 큐로만 대화한다.
class ClientUdpNetwork
{
public:
	ClientUdpNetwork(UdpChannel* channel, const char* serverIp, int port);
	int Run();                        // socket·bind(포트 0) → select 루프 → 정리. 반환값 = 스레드 종료 코드

private:
	void DrainSendRequests();         // 메인의 송신 요청(제어 큐 → 상태 보관함)을 서버 주소로 sendto
	void SendOne(const UdpSendRequest& req);   // [11/20] 서버 주소로 sendto 1번
	void ReceivePackets();            // 서버에서 온 데이터그램만 메인에 전달

	UdpChannel* ch;                                // 메인과 공유하는 큐·종료 신호
	SOCKET      sock = INVALID_SOCKET;
	char        serverIp[INET_ADDRSTRLEN] = {};
	int         serverPort = 0;
	sockaddr_in serveraddr = {};                   // sendto 대상 + 받은 패킷 검사용
	std::vector<UdpSendRequest> stateSendBuf;      // [11/20] 송신 보관함에서 꺼낸 상태 패킷 (재사용)
};

// 서버 주소를 저장하고 클라 UDP 스레드를 시작한다. 실패하면 NULL.
HANDLE StartClientUdp(UdpChannel* ch, const char* serverIp, int port);
