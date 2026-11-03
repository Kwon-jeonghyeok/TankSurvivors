#include "TcpFrame.h"
#include <cstring>

int BuildTcpFrame(uint16_t type, const void* payload, int payloadLen, char* out, int outCap)
{
	const int size = TCP_FRAME_HEADER + payloadLen;
	if (payloadLen < 0 || size > TCP_MAX_FRAME || size > outCap) return -1;

	uint16_t nsize = htons((uint16_t)size);
	uint16_t ntype = htons(type);
	memcpy(out, &nsize, 2);              // 구조체 캐스팅 대신 memcpy: 정렬·패딩 문제 없음
	memcpy(out + 2, &ntype, 2);
	if (payloadLen > 0) memcpy(out + TCP_FRAME_HEADER, payload, payloadLen);
	return size;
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

	uint16_t nsize, ntype;
	memcpy(&nsize, buf, 2);
	memcpy(&ntype, buf + 2, 2);
	const int size = ntohs(nsize);

	if (size < TCP_FRAME_HEADER || size > TCP_MAX_FRAME)
		return FrameResult::Error;                                      // 말이 안 되는 길이
	if (len < size) return FrameResult::NeedMore;                       // 본문이 아직 덜 옴

	type = ntohs(ntype);
	payloadLen = size - TCP_FRAME_HEADER;
	memcpy(payload, buf + TCP_FRAME_HEADER, payloadLen);

	memmove(buf, buf + size, len - size);                               // 꺼낸 만큼 앞으로 당김
	len -= size;
	return FrameResult::Ok;
}