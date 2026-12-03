#pragma once
#include "NetCommon.h"          // CRITICAL_SECTION (winsock2.h 를 windows.h 보다 먼저)

// =============================================================================
// [12/03] 임계영역 래퍼 + 잠금 객체 (계획서 5장 동기화 방법)
//
//   CriticalSection : 생성자에서 InitializeCriticalSection, 소멸자에서 DeleteCriticalSection
//   CsLock          : 만들 때 Enter, 블록을 벗어날 때(return·예외 포함) 소멸자에서 Leave
//
//   예전에는 각 큐·보관함이 Enter/LeaveCriticalSection 을 직접 짝지어 불렀다.
//   중간에 return 을 추가하거나 예외(push_back 의 메모리 부족 등)가 나면 Leave 가 빠져
//   다른 스레드가 영원히 멈출 수 있었다 → 잠금 해제를 소멸자에 맡긴다.
//
//   사용:  void Push(const T& item) { CsLock lock(cs); q.push(item); }
//   규칙:  잠금 범위 안에서는 컨테이너 조작만 (소켓 호출·로그·다른 잠금 금지 → 교착 방지)
// =============================================================================
class CriticalSection
{
public:
	CriticalSection() { InitializeCriticalSection(&cs); }
	~CriticalSection() { DeleteCriticalSection(&cs); }

	CriticalSection(const CriticalSection&) = delete;             // CRITICAL_SECTION 은 복사하면 안 된다
	CriticalSection& operator=(const CriticalSection&) = delete;

	void Enter() { EnterCriticalSection(&cs); }
	void Leave() { LeaveCriticalSection(&cs); }

private:
	CRITICAL_SECTION cs;
};

class CsLock
{
public:
	explicit CsLock(CriticalSection& section) : m_section(section) { m_section.Enter(); }
	~CsLock() { m_section.Leave(); }

	CsLock(const CsLock&) = delete;
	CsLock& operator=(const CsLock&) = delete;

private:
	CriticalSection& m_section;
};
