#pragma once
#include <cstdint>

// =============================================================================
// ByteWriter / ByteReader — 네트워크 바이트 순서 직렬화 (계획서 6장 공용 모듈)
//
//   - 정수는 htons/htonl, 64비트는 상위 32비트 먼저 htonl 2번
//   - float 는 비트를 그대로 u32 로 옮긴 뒤 htonl (IEEE 754 비트 배치는 같고 바이트 순서만 다르다)
//   - 구조체를 memcpy 로 통째로 보내지 않고, 필드 하나씩 정해진 순서로 쓴다
//   - 버퍼를 넘으면 그 뒤의 모든 호출이 false (한 번 실패하면 Ok() == false 유지)
//     → 호출하는 쪽은 여러 필드를 쓴 뒤 마지막에 Ok() 한 번만 확인하면 된다
// =============================================================================
class ByteWriter
{
public:
	ByteWriter(char* buf, int capacity) : m_buf(buf), m_cap(capacity) {}

	bool WriteU8(uint8_t v);
	bool WriteU16(uint16_t v);
	bool WriteU32(uint32_t v);
	bool WriteU64(uint64_t v);
	bool WriteF32(float v);
	bool WriteBytes(const void* src, int len);

	int  Size() const { return m_pos; }    // 지금까지 쓴 바이트 수
	bool Ok() const { return m_ok; }

private:
	bool Reserve(int len);                 // len 바이트를 쓸 자리가 있는지

	char* m_buf;
	int   m_cap;
	int   m_pos = 0;
	bool  m_ok = true;
};

class ByteReader
{
public:
	ByteReader(const char* buf, int len) : m_buf(buf), m_len(len) {}

	bool ReadU8(uint8_t& v);
	bool ReadU16(uint16_t& v);
	bool ReadU32(uint32_t& v);
	bool ReadU64(uint64_t& v);
	bool ReadF32(float& v);
	bool ReadBytes(void* dst, int len);

	int  Remaining() const { return m_len - m_pos; }   // 아직 읽지 않은 바이트 수
	bool Ok() const { return m_ok; }

private:
	bool Has(int len);                     // len 바이트가 남아 있는지

	const char* m_buf;
	int         m_len;
	int         m_pos = 0;
	bool        m_ok = true;
};
