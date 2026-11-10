#include "NetControl.h"
#include "UdpPacket.h"      // PutU64 / GetU64 (+ NetCommon.h 를 통해 htonl)
#include <cstring>

int EncodeWelcome(int playerId, uint64_t token, char* out)
{
	uint32_t nid = htonl((uint32_t)playerId);
	memcpy(out, &nid, 4);
	PutU64(out + 4, token);
	return WELCOME_LEN;
}

bool DecodeWelcome(const char* in, int len, int& playerId, uint64_t& token)
{
	if (len != WELCOME_LEN) return false;
	uint32_t nid;
	memcpy(&nid, in, 4);
	playerId = (int)ntohl(nid);
	token = GetU64(in + 4);
	return true;
}

int EncodeUdpBind(int playerId, char* out)
{
	uint32_t nid = htonl((uint32_t)playerId);
	memcpy(out, &nid, 4);
	return UDPBIND_LEN;
}

bool DecodeUdpBind(const char* in, int len, int& playerId)
{
	if (len != UDPBIND_LEN) return false;
	uint32_t nid;
	memcpy(&nid, in, 4);
	playerId = (int)ntohl(nid);
	return true;
}

int EncodeInput(uint8_t keyBits, char* out)
{
	out[0] = (char)keyBits;      // 1바이트는 바이트 순서 변환이 필요 없다
	return INPUT_LEN;
}

bool DecodeInput(const char* in, int len, uint8_t& keyBits)
{
	if (len != INPUT_LEN) return false;
	keyBits = (uint8_t)in[0];
	return (keyBits & ~0x1F) == 0;   // 쓰지 않는 상위 3비트가 켜져 있으면 잘못된 패킷
}

// ---- 4바이트 정수 / float 를 네트워크 바이트 순서로 쓰기·읽기 ------------------------
static void PutU32(char* p, uint32_t v)
{
	uint32_t n = htonl(v);
	memcpy(p, &n, 4);
}

static uint32_t GetU32(const char* p)
{
	uint32_t n;
	memcpy(&n, p, 4);
	return ntohl(n);
}

// float 는 비트를 그대로 u32 로 옮긴 뒤 htonl (IEEE 754 비트 배치는 같고 바이트 순서만 다르다)
static void PutF32(char* p, float v)
{
	uint32_t bits;
	memcpy(&bits, &v, 4);
	PutU32(p, bits);
}

static float GetF32(const char* p)
{
	uint32_t bits = GetU32(p);
	float v;
	memcpy(&v, &bits, 4);
	return v;
}

int EncodePose(uint32_t serverTick, const PoseEntry* entries, int count, char* out, int outCap)
{
	if (count < 0 || count > POSE_MAX_PLAYERS) return -1;
	const int len = POSE_HEADER_LEN + POSE_ENTRY_LEN * count;
	if (len > outCap) return -1;

	PutU32(out, serverTick);
	out[4] = (char)count;                       // 1바이트는 순서 변환 불필요

	char* p = out + POSE_HEADER_LEN;
	for (int i = 0; i < count; i++, p += POSE_ENTRY_LEN)
	{
		PutU32(p + 0, (uint32_t)entries[i].playerId);
		PutF32(p + 4, entries[i].pos[0]);
		PutF32(p + 8, entries[i].pos[1]);
		PutF32(p + 12, entries[i].pos[2]);
		PutF32(p + 16, entries[i].yaw);
		PutU32(p + 20, entries[i].lastInputSeq);
	}
	return len;
}

bool DecodePose(const char* in, int len, uint32_t& serverTick, PoseEntry* entries, int& count)
{
	if (len < POSE_HEADER_LEN) return false;
	const int n = (uint8_t)in[4];
	if (n > POSE_MAX_PLAYERS || len != POSE_HEADER_LEN + POSE_ENTRY_LEN * n)
		return false;                           // 적힌 인원 수와 실제 길이가 다르면 버림

	serverTick = GetU32(in);
	const char* p = in + POSE_HEADER_LEN;
	for (int i = 0; i < n; i++, p += POSE_ENTRY_LEN)
	{
		entries[i].playerId = (int)GetU32(p + 0);
		entries[i].pos[0] = GetF32(p + 4);
		entries[i].pos[1] = GetF32(p + 8);
		entries[i].pos[2] = GetF32(p + 12);
		entries[i].yaw = GetF32(p + 16);
		entries[i].lastInputSeq = GetU32(p + 20);
	}
	count = n;
	return true;
}