#pragma once
#include "NetCommon.h"

// =============================================================================
// StopSignal — 메인·통신 스레드가 공유하는 "종료 요청" 플래그
//
//   InitializeCriticalSection / EnterCriticalSection / LeaveCriticalSection / DeleteCriticalSection
// 계획서 5장: "임계영역은 생성자에서 Initialize, 소멸자에서 Delete 하는 래퍼 클래스로 관리"
//
// 11/1 이후 Channels::stopRequested 로 옮겨 갈 예정.
// =============================================================================
class StopSignal
{
public:
    StopSignal() { InitializeCriticalSection(&cs); }
    ~StopSignal() { DeleteCriticalSection(&cs); }

    // 복사 금지 (CRITICAL_SECTION 은 복사하면 안 되는 객체)
    StopSignal(const StopSignal&) = delete;
    StopSignal& operator=(const StopSignal&) = delete;

    // 종료 요청 (메인: q 입력 / 통신 스레드: 치명적 오류)
    void Request()
    {
        EnterCriticalSection(&cs);
        stopRequested = true;
        LeaveCriticalSection(&cs);
    }

    // 종료 요청이 있었는가 (매 루프 확인)
    bool IsRequested()
    {
        EnterCriticalSection(&cs);
        bool result = stopRequested;
        LeaveCriticalSection(&cs);
        return result;
    }

private:
    CRITICAL_SECTION cs;
    bool stopRequested = false;
};