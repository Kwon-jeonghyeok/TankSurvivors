#pragma once
#include "NetCommon.h"
#include "NetInterface.h"      // NET_MAX_DATA
#include <cstdint>

// =============================================================================
// UDP 패킷: [u16 type][u16 payloadLen][u32 seq][u64 token][payload]
//   헤더 16바이트는 모두 네트워크 바이트 순서
//   UDP 는 데이터그램이라 recvfrom 1번 = 패킷 1개 (TCP 처럼 자를 필요 없음)
// =============================================================================
constexpr int UDP_HEADER = 16;
constexpr int UDP_MAX_PACKET = NET_MAX_DATA;                   // 512
constexpr int UDP_MAX_PAYLOAD = UDP_MAX_PACKET - UDP_HEADER;    // 496

struct UdpHeader
{
	uint16_t type;          // 메시지 종류 (Protocol.h 의 MessageType)
	uint16_t payloadLen;    // 본문 길이 (받은 크기와 맞는지 검증용)
	uint32_t seq;           // 보낸 쪽이 1씩 늘리는 순번 (늦게 온 패킷 버리기용)
	uint64_t token;         // HELLO 승인 때 받은 토큰 (누가 보냈는지 확인용)
};

// 헤더 + payload 를 out 에 쓴다. 성공: 패킷 전체 길이, 실패: -1
int BuildUdpPacket(uint16_t type, uint32_t seq, uint64_t token,
	const void* payload, int payloadLen, char* out, int outCap);

// 받은 n 바이트에서 헤더를 읽는다. 형식이 틀리면 false
// 성공하면 payload 는 data + UDP_HEADER 부터 h.payloadLen 바이트
bool ParseUdpPacket(const char* data, int n, UdpHeader& h);

// 64비트 값을 네트워크 바이트 순서로 쓰기/읽기 (htonl 2번, 상위 32비트 먼저)
void     PutU64(char* p, uint64_t v);
uint64_t GetU64(const char* p);