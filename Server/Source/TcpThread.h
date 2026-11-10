#pragma once
#include "Net/NetCommon.h"   // DWORD, WINAPI, LPVOID
#include "Net/NetInterface.h"  // TcpChannel

// =============================================================================
// TCP 스레드 진입 함수
// - GameServer::Run() 에서 CreateThread(NULL, 0, TcpThreadProc, &m_tcpChannel, 0, NULL) 로 시작한다.
// =============================================================================
struct SOCKETINFO;                  // TcpThread.cpp (교재 구조체 + 송수신 버퍼)

// TCP 통신 객체 (계획서: TCPNetwork). 스레드 함수 안에서 지역 변수로 만들어 Run() 을 호출한다.
//   - listen·접속 소켓과 소켓별 버퍼는 이 객체만 소유한다. 메인과는 TcpChannel 의 큐로만 대화한다.
//   - Run() 의 select 루프와 소켓 정보 관리 함수는 교재 Select 모델 예제 구조 그대로다.
class TcpNetwork
{
public:
	explicit TcpNetwork(TcpChannel* channel) : ch(channel) {}
	~TcpNetwork();
	int Run();                        // socket·bind·listen → select 루프 → 정리. 반환값 = 스레드 종료 코드

private:
	// 소켓 정보 관리 함수 (교재)
	bool AddSocketInfo(SOCKET sock, struct sockaddr_in* clientaddr);
	void RemoveSocketInfo(int nIndex);
	// 추가 함수
	void DrainSendRequests();         // 메인의 송신 요청 → 각 소켓의 sendbuf
	void QueueSend(SOCKETINFO* ptr, const NetSendRequest* req);
	void RemoveClosingSockets();      // closing 표시된 소켓 정리
	void FlushBeforeClose();          // 종료 직전 남은 송신을 최대 1초 동안 보냄

	TcpChannel* ch;                                   // 메인과 공유하는 큐·종료 신호
	int         nTotalSockets = 0;
	SOCKETINFO* SocketInfoArray[FD_SETSIZE] = {};
	int         nNextClientId = 1;                    // 클라이언트 번호 발급용
};

DWORD WINAPI TcpThreadProc(LPVOID arg);
