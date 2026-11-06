#include "UdpPacket.h"
#include <cstring>

// ---- 64비트 값은 htonl 을 두 번 (상위 32비트 먼저) ------------------------------
static void PutU64(char* p, uint64_t v)
{
	uint32_t hi = htonl((uint32_t)(v >> 32));
	uint32_t lo = htonl((uint32_t)(v & 0xFFFFFFFF));
	memcpy(p, &hi, 4);
	memcpy(p + 4, &lo, 4);
}

static uint64_t GetU64(const char* p)
{
	uint32_t hi, lo;
	memcpy(&hi, p, 4);
	memcpy(&lo, p + 4, 4);
	return ((uint64_t)ntohl(hi) << 32) | ntohl(lo);
}

int BuildUdpPacket(uint16_t type, uint32_t seq, uint64_t token,
	const void* payload, int payloadLen, char* out, int outCap)
{
	const int size = UDP_HEADER + payloadLen;
	if (payloadLen < 0 || size > UDP_MAX_PACKET || size > outCap) return -1;

	uint16_t ntype = htons(type);
	uint16_t nlen = htons((uint16_t)payloadLen);
	uint32_t nseq = htonl(seq);

	memcpy(out + 0, &ntype, 2);
	memcpy(out + 2, &nlen, 2);
	memcpy(out + 4, &nseq, 4);
	PutU64(out + 8, token);
	if (payloadLen > 0) memcpy(out + UDP_HEADER, payload, payloadLen);
	return size;
}

bool ParseUdpPacket(const char* data, int n, UdpHeader& h)
{
	if (n < UDP_HEADER || n > UDP_MAX_PACKET) return false;   // 헤더도 안 되거나 너무 큼

	uint16_t ntype, nlen;
	uint32_t nseq;
	memcpy(&ntype, data + 0, 2);
	memcpy(&nlen, data + 2, 2);
	memcpy(&nseq, data + 4, 4);

	h.type = ntohs(ntype);
	h.payloadLen = ntohs(nlen);
	h.seq = ntohl(nseq);
	h.token = GetU64(data + 8);

	return (UDP_HEADER + h.payloadLen == n);                  // 받은 크기와 적힌 크기가 같아야 정상
}