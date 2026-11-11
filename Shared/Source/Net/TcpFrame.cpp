#include "TcpFrame.h"
#include "ByteStream.h"
#include <cstring>

int BuildTcpFrame(uint16_t type, const void* payload, int payloadLen, char* out, int outCap)
{
	const int size = TCP_FRAME_HEADER + payloadLen;
	if (payloadLen < 0 || size > TCP_MAX_FRAME || size > outCap) return -1;

	ByteWriter w(out, outCap);
	w.WriteU16((uint16_t)size);
	w.WriteU16(type);
	w.WriteBytes(payload, payloadLen);
	return w.Ok() ? w.Size() : -1;
}


bool RecvBuffer::Append(const char* data, int n)
{
	if (len + n > CAPACITY) return false;
	memcpy(buf + len, data, n);
	len += n;
	return true;
}

FrameResult RecvBuffer::TryPopFrame(uint16_t& type, char* payload, int& payloadLen)
{
	if (len < TCP_FRAME_HEADER) return FrameResult::NeedMore;           // 헤더도 아직 덜 옴

	ByteReader r(buf, TCP_FRAME_HEADER);
	uint16_t size16 = 0, ftype = 0;
	r.ReadU16(size16);
	r.ReadU16(ftype);
	const int size = size16;

	if (size < TCP_FRAME_HEADER || size > TCP_MAX_FRAME)
		return FrameResult::Error;                                      // 말이 안 되는 길이
	if (len < size) return FrameResult::NeedMore;                       // 본문이 아직 덜 옴

	type = ftype;
	payloadLen = size - TCP_FRAME_HEADER;
	memcpy(payload, buf + TCP_FRAME_HEADER, payloadLen);

	memmove(buf, buf + size, len - size);                               // 꺼낸 만큼 앞으로 당김
	len -= size;
	return FrameResult::Ok;
}