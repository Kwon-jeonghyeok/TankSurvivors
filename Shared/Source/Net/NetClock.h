#pragma once
// =============================================================================
// NetClock.h - 정밀 시계·타이머 정밀도 (11/17 권정혁, 움직임 끊김 수정)
//
// [왜 필요한가]
//   - GetTickCount64() 는 값이 10~16ms 단위로만 바뀐다 → 33ms 간격 패킷이 16·31·47ms 로 재진다
//   - Windows 기본 타이머 정밀도는 약 15.6ms → Sleep(33)·glutTimerFunc(16) 이 31~47ms 로 흔들린다
//   → 보간·틱 간격 계산에는 steady_clock(NetNowMs) 을 쓰고,
//     서버·클라 시작 때 TimerPrecisionScope 로 타이머 정밀도를 1ms 로 올린다
// =============================================================================
#include "Net/NetCommon.h"      // winsock2.h → windows.h 순서 유지
#include <mmsystem.h>           // timeBeginPeriod / timeEndPeriod
#include <chrono>
#include <thread>

#pragma comment(lib, "winmm.lib")

// 프로그램 시작부터 흐른 시간 (ms, 소수점까지). 시스템 시각 변경에 영향받지 않음
inline double NetNowMs()
{
	using namespace std::chrono;
	static const steady_clock::time_point s_start = steady_clock::now();
	return duration<double, std::milli>(steady_clock::now() - s_start).count();
}

// 살아 있는 동안 Windows 타이머 정밀도를 1ms 로 (Sleep·select·GLUT 타이머가 정확해짐)
class TimerPrecisionScope
{
public:
	TimerPrecisionScope() { m_ok = (timeBeginPeriod(1) == TIMERR_NOERROR); }
	~TimerPrecisionScope() { if (m_ok) timeEndPeriod(1); }
	TimerPrecisionScope(const TimerPrecisionScope&) = delete;
	TimerPrecisionScope& operator=(const TimerPrecisionScope&) = delete;
	bool Ok() const { return m_ok; }
private:
	bool m_ok = false;
};

// [11/17] 정해 둔 시각까지 정확하게 잔다 (서버 틱용)
//   - Windows 10 1803 이후: 고정밀 대기 타이머 (timeBeginPeriod 와 관계없이 1ms 이내로 깸)
//     → timeBeginPeriod(1) 만으로는 창 상태·전원 설정에 따라 가끔 15.6ms 늦게 깨던 문제(틱 최대 47ms) 대응
//   - 지원하지 않는 Windows: std::this_thread::sleep_until (기존 방식)
#ifndef CREATE_WAITABLE_TIMER_HIGH_RESOLUTION
#define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 0x00000002
#endif
class PreciseSleeper
{
public:
	PreciseSleeper()
	{
		m_timer = CreateWaitableTimerExW(nullptr, nullptr,
			CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
	}
	~PreciseSleeper() { if (m_timer) CloseHandle(m_timer); }
	PreciseSleeper(const PreciseSleeper&) = delete;
	PreciseSleeper& operator=(const PreciseSleeper&) = delete;

	bool IsHighResolution() const { return m_timer != nullptr; }

	void SleepUntil(std::chrono::steady_clock::time_point deadline)
	{
		using namespace std::chrono;
		const auto remain = deadline - steady_clock::now();
		if (remain <= steady_clock::duration::zero())
			return;
		if (m_timer)
		{
			LARGE_INTEGER due;
			due.QuadPart = -static_cast<LONGLONG>(duration_cast<nanoseconds>(remain).count() / 100);   // 음수 = 지금부터 상대 시간 (100ns 단위)
			if (SetWaitableTimer(m_timer, &due, 0, nullptr, nullptr, FALSE))
			{
				WaitForSingleObject(m_timer, INFINITE);
				return;
			}
		}
		std::this_thread::sleep_until(deadline);
	}

private:
	HANDLE m_timer = nullptr;
};
