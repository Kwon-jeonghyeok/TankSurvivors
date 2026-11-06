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