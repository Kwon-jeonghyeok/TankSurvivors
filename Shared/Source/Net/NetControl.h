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

//   INPUT       (UDP) : [u8 keyBits]                1바이트 (seq 는 UDP 헤더에 있음)
constexpr int INPUT_LEN = 1;

// 입력 비트 (지금 눌려 있는 키 = 상태, 사건이 아님)
enum InputBit : uint8_t
{
	INPUT_FORWARD = 1 << 0,   // w
	INPUT_BACKWARD = 1 << 1,   // s
	INPUT_LEFT = 1 << 2,   // a
	INPUT_RIGHT = 1 << 3,   // d
	INPUT_JUMP = 1 << 4,   // space
};

int  EncodeInput(uint8_t keyBits, char* out);                    // 반환: 1

bool DecodeInput(const char* in, int len, uint8_t& keyBits);

//   POSE (UDP 서버→클라, msg_PlayerState)
//     [u32 serverTick][u8 count] + count × [u32 playerId][f32 x][f32 y][f32 z][f32 yaw][u32 lastInputSeq]
constexpr int POSE_HEADER_LEN = 5;
constexpr int POSE_ENTRY_LEN = 24;
constexpr int POSE_MAX_PLAYERS = 3;

struct PoseEntry
{
	int      playerId;
	float    pos[3];          // BASELINE 과 같은 좌표계
	float    yaw;             // 도 단위, 0도 = +Z
	uint32_t lastInputSeq;    // 서버가 마지막으로 반영한 이 플레이어의 INPUT seq
};

// 성공: 본문 길이, 실패(인원 수 범위 밖·버퍼 부족): -1
int  EncodePose(uint32_t serverTick, const PoseEntry* entries, int count, char* out, int outCap);
// 길이·인원 수가 맞지 않으면 false. entries 는 POSE_MAX_PLAYERS 개 이상이어야 한다
bool DecodePose(const char* in, int len, uint32_t& serverTick, PoseEntry* entries, int& count);