#pragma once
#include "NetCommon.h"
#include "StopSignal.h"
#include "LatestMailbox.h"
#include <queue>
#include <vector>
#include <cstdint>
#include <atomic>

// =============================================================================
// NetInterface.h — 통신 스레드 ↔ 메인 스레드 사이의 약속 (통신 인터페이스)
//
// 규칙 (계획서 5장)
//  - 통신 스레드는 게임 객체를 모른다. 아래 큐로만 메인과 대화한다.
//  - 큐에는 포인터가 아니라 "값"을 넣는다 (복사해서 전달).
//  - 큐 잠금은 넣고 꺼낼 때만 짧게. 잠금 안에서 소켓 함수·다른 큐를 호출하지 않는다.
//
// 계획서의 ServerChannels / ClientChannels = 맨 아래 NetChannels (TCP 채널 + UDP 채널)
// =============================================================================

#define NET_MAX_DATA     512     // 한 번에 주고받는 데이터 최대 크기 (교재 BUFSIZE 와 같게)
#define NET_ALL_CLIENTS  (-1)    // 송신 대상: 접속한 모든 클라이언트

// ---- TCP 스레드 → 메인 : 무슨 일이 있었는가 --------------------------------------
enum NetEventType
{
	NET_CONNECTED,       // 클라이언트 접속
	NET_RECEIVED,        // 프레임 1개 수신 (type 은 msgType, 내용은 data/len)
	NET_DISCONNECTED,    // 연결 종료 (정상 종료·오류·강제 종료 모두)
};

struct NetEvent
{
	NetEventType type;
	int  clientId;
	char addr[INET_ADDRSTRLEN];
	int  port;
	unsigned short msgType;            // 프레임의 type (NET_RECEIVED 일 때)
	char data[NET_MAX_DATA + 1];       // 프레임 1개의 payload (+ 로그용 '\0')
	int  len;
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

	// [11/30] 용량과 상관없이 넣기: 빠지면 안 되는 사건(접속 통지)용. 소켓 수만큼만 생기므로 무한히 늘지 않는다
	void PushForce(const T& item)
	{
		EnterCriticalSection(&cs);
		q.push(item);
		LeaveCriticalSection(&cs);
	}

	bool Empty()
	{
		EnterCriticalSection(&cs);
		bool empty = q.empty();
		LeaveCriticalSection(&cs);
		return empty;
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

// ---- [11/30] 단절 통지 보관함 (계획서: 단절 통지는 유실되지 않도록 별도로 보관) ----------
//   예전: NET_DISCONNECTED 도 수신 큐(256개)에 넣어서, 큐가 가득 차면 버려졌다
//         → 메인이 단절을 모름 → 세션·월드의 플레이어가 정리되지 않음
//   지금: 용량 제한 없는 별도 보관함. 연결 하나당 한 번만 생기므로 접속 수 이상으로 늘지 않는다
//   메인은 매 틱 이것을 일반 수신 사건보다 먼저 꺼낸다 (서버) / 수신 큐를 다 읽은 뒤 처리한다 (클라)
class NetCloseBox
{
public:
	NetCloseBox() { InitializeCriticalSection(&cs); }
	~NetCloseBox() { DeleteCriticalSection(&cs); }
	NetCloseBox(const NetCloseBox&) = delete;
	NetCloseBox& operator=(const NetCloseBox&) = delete;

	void Push(const NetEvent& ev)
	{
		EnterCriticalSection(&cs);
		items.push_back(ev);
		LeaveCriticalSection(&cs);
	}

	// 쌓인 통지를 out 뒤에 모두 옮긴다 (보관함은 비워짐)
	void TakeAll(std::vector<NetEvent>& out)
	{
		EnterCriticalSection(&cs);
		out.insert(out.end(), items.begin(), items.end());
		items.clear();
		LeaveCriticalSection(&cs);
	}

private:
	CRITICAL_SECTION      cs;
	std::vector<NetEvent> items;
};

// ---- 메인과 TCP 스레드가 공유하는 것 전부 (CreateThread 인자로 주소 전달) ------------
struct TcpChannel
{
	StopSignal               stop;        // 종료 신호
	NetQueue<NetEvent>       recvQueue;   // TCP 스레드 → 메인 (접속 통지·수신 프레임)
	NetQueue<NetSendRequest> sendQueue;   // 메인 → TCP 스레드
	NetCloseBox              closeBox;    // [11/30] TCP 스레드 → 메인: 단절 통지 (NET_DISCONNECTED) 전용, 유실 없음

	// [11/30] 느린 수신자 시험: true 면 TCP 스레드가 recv 를 멈춘다 (상대의 미전송 데이터가 쌓여 상한 초과 → 끊김 확인)
	std::atomic<bool>        testPauseRecv{ false };
};

// =============================================================================
// UDP 스레드 ↔ 메인 (TCP 와 같은 규칙: 큐에는 값을 넣는다)
//   TCP 는 clientId 로 상대를 구분하지만, UDP 는 연결이 없으므로
//   recvfrom 이 알려 준 "주소"를 그대로 메인에 넘긴다.
// =============================================================================

// ---- UDP 스레드 → 메인 : 패킷 1개 도착 --------------------------------------------
struct UdpEvent
{
	SOCKADDR_IN from;                  // 보낸 쪽 주소 (recvfrom 의 출력 인자)
	uint16_t    type;                  // 헤더의 메시지 종류
	uint32_t    seq;                   // 헤더의 순번
	uint64_t    token;                 // 헤더의 토큰
	char        payload[NET_MAX_DATA]; // 헤더를 뗀 본문
	int         len;                   // 본문 길이
	double      recvMs;                // [11/17] UDP 스레드가 받은 순간 (NetNowMs). 보간 시계 기준 (메인이 꺼낸 시각이 아님)
};

// ---- 메인 → UDP 스레드 : 이 주소로 이 패킷을 보내라 ------------------------------
struct UdpSendRequest
{
	SOCKADDR_IN to;                    // 받을 쪽 주소 (서버: 세션에 저장한 주소 / 클라: 서버 주소)
	char        data[NET_MAX_DATA];    // BuildUdpPacket 으로 만든 패킷 전체
	int         len;
};

// ---- 메인과 UDP 스레드가 공유하는 것 (CreateThread 인자로 주소 전달) --------------
struct UdpChannel
{
	StopSignal               stop;        // 종료 신호
	NetQueue<UdpEvent>       recvQueue;   // UDP 스레드 → 메인: 하나도 빠지면 안 되는 제어 패킷 (UDP_BIND 등)
	NetQueue<UdpSendRequest> sendQueue;   // 메인 → UDP 스레드: 하나도 빠지면 안 되는 제어 패킷 (UDP_BIND 등)

	// [11/15] 최신값 보관함: UDP 스레드 → 메인. 상태 패킷(POSE·몬스터 상태·INPUT)은 키별 최신 1개만 보관
	//   키는 UdpStateKey() 로 만든다 (종류 + 개체/송신자)
	LatestMailbox<uint64_t, UdpEvent> stateBox;

	// [11/20] 송신 보관함: 메인 → UDP 스레드. 상태 패킷(INPUT·POSE·몬스터·투사체·방패)은 키별 최신 1개만 보관
	//   UDP 스레드가 잠깐 늦어도 지난 상태가 쌓이지 않고, 보낼 때는 항상 마지막 상태만 나간다
	//   키: UdpStateKey(종류, UdpTargetDiscriminator(받는 사람, 개체 ID))
	LatestMailbox<uint64_t, UdpSendRequest> sendBox;

	// [11/30] 손실 시험: 보내는 UDP 를 이 확률(%)로 버린다 (0 = 끔). 버린 개수는 testDropped
	std::atomic<int>         testLossPercent{ 0 };
	std::atomic<unsigned>    testDropped{ 0 };
};

// [11/30] 손실 시험용 난수: 통신 스레드마다 따로 (rand() 는 스레드 사이에 상태를 공유)
inline bool NetTestShouldDrop(int percent)
{
	if (percent <= 0)
		return false;
	thread_local uint32_t state = 0x9E3779B9u ^ static_cast<uint32_t>(GetCurrentThreadId());
	state ^= state << 13; state ^= state >> 17; state ^= state << 5;   // xorshift32
	return static_cast<int>(state % 100u) < percent;
}

// 보관함 키: 상위 16비트 = 메시지 종류, 하위 48비트 = 구분값 (몬스터 ID, 송신자 주소 등. 없으면 0)
inline uint64_t UdpStateKey(uint16_t type, uint64_t discriminator)
{
	return (static_cast<uint64_t>(type) << 48) | (discriminator & 0xFFFFFFFFFFFFull);
}

// [11/20] 송신 보관함 구분값: 상위 16비트 = 받는 사람 clientId (클라는 0), 하위 32비트 = 개체 ID (없으면 0)
//   같은 몬스터라도 받는 사람마다 칸이 따로 있어야 한 사람 몫이 다른 사람 몫을 덮어쓰지 않는다
inline uint64_t UdpTargetDiscriminator(int clientId, uint32_t entityId)
{
	return (static_cast<uint64_t>(static_cast<uint16_t>(clientId)) << 32) | entityId;
}

// =============================================================================
// NetChannels — 메인이 소유하는 통신 공유 공간 전체 (계획서: ServerChannels / ClientChannels)
//   - 서버: GameServer 가, 클라: ClientNet(→ ClientApp) 이 하나씩 가진다.
//   - 각 스레드에는 자기 채널의 주소만 넘긴다 (TCP 스레드 ← &tcp, UDP 스레드 ← &udp).
//   - 채널마다 종료 신호가 따로 있어, 한 스레드가 스스로 멈춘 것을 메인이 구분할 수 있다.
// =============================================================================
struct NetChannels
{
	TcpChannel tcp;
	UdpChannel udp;

	void RequestStopAll() { udp.stop.Request(); tcp.stop.Request(); }
	bool AnyStopRequested() { return tcp.stop.IsRequested() || udp.stop.IsRequested(); }
};
