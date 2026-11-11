#include "UdpPacket.h"
#include "ByteStream.h"

int BuildUdpPacket(uint16_t type, uint32_t seq, uint64_t token,
	const void* payload, int payloadLen, char* out, int outCap)
{
	const int size = UDP_HEADER + payloadLen;
	if (payloadLen < 0 || size > UDP_MAX_PACKET || size > outCap) return -1;

	ByteWriter w(out, outCap);
	w.WriteU16(type);
	w.WriteU16((uint16_t)payloadLen);
	w.WriteU32(seq);
	w.WriteU64(token);
	w.WriteBytes(payload, payloadLen);
	return w.Ok() ? w.Size() : -1;
}

bool ParseUdpPacket(const char* data, int n, UdpHeader& h)
{
	if (n < UDP_HEADER || n > UDP_MAX_PACKET) return false;   // 헤더도 안 되거나 너무 큼

	ByteReader r(data, n);
	UdpHeader tmp;
	if (!r.ReadU16(tmp.type) || !r.ReadU16(tmp.payloadLen) ||
		!r.ReadU32(tmp.seq) || !r.ReadU64(tmp.token))
		return false;

	if (UDP_HEADER + tmp.payloadLen != n) return false;       // 받은 크기와 적힌 크기가 같아야 정상
	h = tmp;
	return true;
}
