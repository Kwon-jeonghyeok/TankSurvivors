#include "NetControl.h"
#include "UdpPacket.h"      // PutU64 / GetU64 (+ NetCommon.h ∏¶ ≈Î«ÿ htonl)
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