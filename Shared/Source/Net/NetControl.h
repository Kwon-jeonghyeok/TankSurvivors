#pragma once
#include <cstdint>

// =============================================================================
// 연결 제어 메시지 본문 (모두 네트워크 바이트 순서)
//   WELCOME     (TCP) : [u32 playerId][u64 token]  12바이트
//   UDP_BIND    (UDP) : [u32 playerId]              4바이트 (token 은 UDP 헤더에 있음)
//   UDP_BIND_ACK(TCP) : 본문 없음
// 나중에 TcpCodec 으로 옮길 수 있게 필드 단위로만 변환한다.
// =============================================================================
constexpr int WELCOME_LEN = 12;
constexpr int UDPBIND_LEN = 4;

int  EncodeWelcome(int playerId, uint64_t token, char* out);                  // 반환: 12
bool DecodeWelcome(const char* in, int len, int& playerId, uint64_t& token);  // 길이 틀리면 false

int  EncodeUdpBind(int playerId, char* out);                                  // 반환: 4
bool DecodeUdpBind(const char* in, int len, int& playerId);