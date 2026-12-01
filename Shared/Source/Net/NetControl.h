#pragma once
#include <cstdint>
#include "Game/GameTypes.h"     // InputBit, PlayerPose, PoseSnapshot

// =============================================================================
// 연결 제어·위치 메시지 본문 (모두 네트워크 바이트 순서, ByteWriter/ByteReader 사용)
//   WELCOME     (TCP) : [u32 playerId][u64 token]  12바이트
//   UDP_BIND    (UDP) : [u32 playerId]              4바이트 (token 은 UDP 헤더에 있음)
//   UDP_BIND_ACK(UDP) : 본문 없음 (BIND의 seq·token을 UDP 헤더에 담아 응답)
//   INPUT       (UDP) : [u8 keyBits]                1바이트 (seq 는 UDP 헤더에 있음)
//   POSE        (UDP 서버→클라, msg_PlayerPose)
//                     : [u32 serverTick][u8 count]
//                       + count × [u32 playerId][f32 x][f32 y][f32 z][f32 yaw][u32 lastInputSeq]
// 나중에 TcpCodec / UdpCodec 으로 옮길 수 있게 필드 단위로만 변환한다.
// =============================================================================
constexpr int WELCOME_LEN = 12;
constexpr int UDPBIND_LEN = 4;
constexpr int INPUT_LEN = 1;
constexpr int POSE_HEADER_LEN = 5;
constexpr int POSE_ENTRY_LEN = 24;
constexpr int POSE_MAX_PLAYERS = GAME_MAX_PLAYERS;

int  EncodeWelcome(int playerId, uint64_t token, char* out);                  // 반환: 12
bool DecodeWelcome(const char* in, int len, int& playerId, uint64_t& token);  // 길이 틀리면 false

int  EncodeUdpBind(int playerId, char* out);                                  // 반환: 4
bool DecodeUdpBind(const char* in, int len, int& playerId);

int  EncodeInput(uint8_t keyBits, char* out);                                 // 반환: 1
bool DecodeInput(const char* in, int len, uint8_t& keyBits);                  // 쓰지 않는 비트가 켜져 있으면 false

// 성공: 본문 길이, 실패(인원 수 범위 밖·버퍼 부족): -1
int  EncodePose(const PoseSnapshot& snap, char* out, int outCap);
// 길이·인원 수가 맞지 않으면 false (out 은 성공했을 때만 채워진다)
bool DecodePose(const char* in, int len, PoseSnapshot& out);
