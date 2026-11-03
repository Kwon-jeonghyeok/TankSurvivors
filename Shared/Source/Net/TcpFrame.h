#pragma once
#include "NetCommon.h"
#include "NetInterface.h"      // NET_MAX_DATA
#include <cstdint>

// =============================================================================
// TCP 프레임: [u16 size][u16 type][payload]
//   size = 헤더 4바이트 + payload 길이 (네트워크 바이트 순서)
// =============================================================================
constexpr int TCP_FRAME_HEADER = 4;
constexpr int TCP_MAX_FRAME = NET_MAX_DATA;                    // 512
constexpr int TCP_MAX_PAYLOAD = TCP_MAX_FRAME - TCP_FRAME_HEADER;

// 임시 시험용 메시지 종류 (신승민 Protocol.h 가 들어오면 그쪽으로 옮김)
enum : uint16_t
{
	MSG_TEST_TEXT = 1,
	MSG_LEAVE = 2,    // 클라 → 서버: 나간다 (내용 없음)
	MSG_SHUTDOWN = 3,    // 서버 → 클라: 서버가 종료한다 (내용 없음)
};

// payload 앞에 헤더를 붙여 out 에 쓴다. 성공: 프레임 전체 길이, 실패: -1
int BuildTcpFrame(uint16_t type, const void* payload, int payloadLen, char* out, int outCap);

enum class FrameResult { Ok, NeedMore, Error };

// 소켓마다 하나: recv 로 받은 조각을 이어 붙이고 완성된 프레임만 꺼낸다
class RecvBuffer
{
public:
	bool        Append(const char* data, int n);                               // 넘치면 false
	FrameResult TryPopFrame(uint16_t& type, char* payload, int& payloadLen);   // 프레임 1개 꺼내기

private:
	static constexpr int CAPACITY = TCP_MAX_FRAME * 4;
	char buf[CAPACITY];
	int  len = 0;
};