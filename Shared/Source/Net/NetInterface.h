#pragma once
#include "NetCommon.h"
#include "StopSignal.h"
#include <queue>

// =============================================================================
// NetInterface.h — 통신 스레드 ↔ 메인 스레드 사이의 약속 (통신 인터페이스)
//
// 규칙 (계획서 5장)
//  - 통신 스레드는 게임 객체를 모른다. 아래 큐로만 메인과 대화한다.
//  - 큐에는 포인터가 아니라 "값"을 넣는다 (복사해서 전달).
//  - 큐 잠금은 넣고 꺼낼 때만 짧게. 잠금 안에서 소켓 함수·다른 큐를 호출하지 않는다.
//
// 11/1 이후: NetQueue → BoundedQueue, TcpChannel → ServerChannels 로 교체 예정
// =============================================================================

#define NET_MAX_DATA     512     // 한 번에 주고받는 데이터 최대 크기 (교재 BUFSIZE 와 같게)
#define NET_ALL_CLIENTS  (-1)    // 송신 대상: 접속한 모든 클라이언트

// ---- TCP 스레드 → 메인 : 무슨 일이 있었는가 --------------------------------------
enum NetEventType
{
	NET_CONNECTED,       // 클라이언트 접속
	NET_RECEIVED,        // 데이터 수신 (TCP 는 바이트 스트림: 메시지 경계는 보장 안 됨)
	NET_DISCONNECTED,    // 연결 종료 (정상 종료·오류·강제 종료 모두)
};

struct NetEvent
{
	NetEventType type;
	int  clientId;                     // 소켓 대신 쓰는 클라이언트 번호 (1, 2, 3, ...)
	char addr[INET_ADDRSTRLEN];        // 접속 IP (로그용)
	int  port;                         // 접속 포트 (로그용)
	char data[NET_MAX_DATA + 1];       // NET_RECEIVED 일 때 받은 데이터
	int  len;                          // data 길이
};

// ---- 메인 → TCP 스레드 : 누구에게 무엇을 보내라 ----------------------------------
struct NetSendRequest
{
	int  clientId;                     // 대상 번호, NET_ALL_CLIENTS 면 전체
	char data[NET_MAX_DATA];
	int  len;
	bool closeAfterSend;               // true: 이 데이터까지 보낸 뒤 연결을 끊음 (강퇴·오류 안내용)
};

// ---- 임계영역으로 보호하는 큐 --------------------------------
template <typename T>
class NetQueue
{
public:
	explicit NetQueue(size_t capacity = 256) : capacity(capacity) { InitializeCriticalSection(&cs); }
	~NetQueue() { DeleteCriticalSection(&cs); }

	NetQueue(const NetQueue&) = delete;
	NetQueue& operator=(const NetQueue&) = delete;

	// 넣기: 가득 차 있으면 false (계획서: 큐 용량 제한)
	bool Push(const T& item)
	{
		EnterCriticalSection(&cs);
		bool ok = (q.size() < capacity);
		if (ok) q.push(item);
		LeaveCriticalSection(&cs);
		return ok;
	}

	// 꺼내기: 비어 있으면 false (기다리지 않음)
	bool TryPop(T& out)
	{
		EnterCriticalSection(&cs);
		bool ok = !q.empty();
		if (ok) {
			out = q.front();
			q.pop();
		}
		LeaveCriticalSection(&cs);
		return ok;
	}

private:
	CRITICAL_SECTION cs;
	std::queue<T>    q;
	size_t           capacity;
};

// ---- 메인과 TCP 스레드가 공유하는 것 전부 (CreateThread 인자로 주소 전달) ------------
struct TcpChannel
{
	StopSignal               stop;        // 종료 신호
	NetQueue<NetEvent>       recvQueue;   // TCP 스레드 → 메인
	NetQueue<NetSendRequest> sendQueue;   // 메인 → TCP 스레드
};