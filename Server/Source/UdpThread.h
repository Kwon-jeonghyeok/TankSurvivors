#pragma once
#include "Net/NetCommon.h"   // DWORD, WINAPI, LPVOID
#include "Net/NetInterface.h"  // UdpChannel

// =============================================================================
// UDP 스레드 진입 함수
// - GameServer::Run() 에서 CreateThread(NULL, 0, UdpThreadProc, &m_udpChannel, 0, NULL) 로 시작한다.
// =============================================================================
// UDP 통신 객체 (계획서: UDPNetwork). 스레드 함수 안에서 지역 변수로 만들어 Run() 을 호출한다.
//   - 소켓은 이 객체만 소유한다. 메인과는 UdpChannel 의 큐로만 대화한다.
class UdpNetwork
{
public:
	explicit UdpNetwork(UdpChannel* channel) : ch(channel) {}
	int Run();                        // socket·bind → select 루프 → 정리. 반환값 = 스레드 종료 코드

private:
	void DrainSendRequests();         // 메인의 송신 요청을 꺼내 바로 sendto
	void ReceivePackets();            // 도착한 데이터그램을 꺼내 메인에 전달

	UdpChannel* ch;                   // 메인과 공유하는 큐·종료 신호
	SOCKET      sock = INVALID_SOCKET;
};

DWORD WINAPI UdpThreadProc(LPVOID arg);
