#include "NetCommon.h"     // htons / htonl (winsock2.h 를 windows.h 보다 먼저)
#include "ByteStream.h"
#include <cstring>

// ---- ByteWriter ------------------------------------------------------------------
bool ByteWriter::Reserve(int len)
{
	if (!m_ok || len < 0 || m_pos + len > m_cap)
		m_ok = false;
	return m_ok;
}

bool ByteWriter::WriteU8(uint8_t v)
{
	if (!Reserve(1)) return false;
	m_buf[m_pos++] = (char)v;              // 1바이트는 순서 변환이 필요 없다
	return true;
}

bool ByteWriter::WriteU16(uint16_t v)
{
	if (!Reserve(2)) return false;
	uint16_t n = htons(v);
	memcpy(m_buf + m_pos, &n, 2);
	m_pos += 2;
	return true;
}

bool ByteWriter::WriteU32(uint32_t v)
{
	if (!Reserve(4)) return false;
	uint32_t n = htonl(v);
	memcpy(m_buf + m_pos, &n, 4);
	m_pos += 4;
	return true;
}

bool ByteWriter::WriteU64(uint64_t v)
{
	// 상위 32비트 먼저 → 전체가 빅 엔디언
	return WriteU32((uint32_t)(v >> 32)) && WriteU32((uint32_t)(v & 0xFFFFFFFF));
}

bool ByteWriter::WriteF32(float v)
{
	uint32_t bits;
	memcpy(&bits, &v, 4);                  // 값 변환 없이 비트만 옮김
	return WriteU32(bits);
}

bool ByteWriter::WriteBytes(const void* src, int len)
{
	if (!Reserve(len)) return false;
	if (len > 0) memcpy(m_buf + m_pos, src, len);
	m_pos += len;
	return true;
}

// ---- ByteReader ------------------------------------------------------------------
bool ByteReader::Has(int len)
{
	if (!m_ok || len < 0 || m_pos + len > m_len)
		m_ok = false;
	return m_ok;
}

bool ByteReader::ReadU8(uint8_t& v)
{
	if (!Has(1)) return false;
	v = (uint8_t)m_buf[m_pos++];
	return true;
}

bool ByteReader::ReadU16(uint16_t& v)
{
	if (!Has(2)) return false;
	uint16_t n;
	memcpy(&n, m_buf + m_pos, 2);
	m_pos += 2;
	v = ntohs(n);
	return true;
}

bool ByteReader::ReadU32(uint32_t& v)
{
	if (!Has(4)) return false;
	uint32_t n;
	memcpy(&n, m_buf + m_pos, 4);
	m_pos += 4;
	v = ntohl(n);
	return true;
}

bool ByteReader::ReadU64(uint64_t& v)
{
	uint32_t hi = 0, lo = 0;
	if (!ReadU32(hi) || !ReadU32(lo)) return false;
	v = ((uint64_t)hi << 32) | lo;
	return true;
}

bool ByteReader::ReadF32(float& v)
{
	uint32_t bits = 0;
	if (!ReadU32(bits)) return false;
	memcpy(&v, &bits, 4);
	return true;
}

bool ByteReader::ReadBytes(void* dst, int len)
{
	if (!Has(len)) return false;
	if (len > 0) memcpy(dst, m_buf + m_pos, len);
	m_pos += len;
	return true;
}
