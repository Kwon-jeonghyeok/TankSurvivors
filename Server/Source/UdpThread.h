#pragma once
#include "Net/NetCommon.h"   // DWORD, WINAPI, LPVOID
#include "Net/NetInterface.h"  // UdpChannel
#include <vector>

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
	void DrainSendRequests();         // 메인의 송신 요청(제어 큐 → 상태 보관함)을 꺼내 바로 sendto
	void SendOne(const UdpSendRequest& req);   // [11/20] sendto 1번 (버퍼가 가득 찬 경우는 버림)
	void ReceivePackets();            // 도착한 데이터그램을 꺼내 메인에 전달

	UdpChannel* ch;                   // 메인과 공유하는 큐·종료 신호
	SOCKET      sock = INVALID_SOCKET;
	std::vector<UdpSendRequest> stateSendBuf;   // [11/20] 송신 보관함에서 꺼낸 상태 패킷 (매번 새로 할당하지 않도록 재사용)
};

DWORD WINAPI UdpThreadProc(LPVOID arg);
