#include "Net/WinsockContext.h"     // winsock2.h 가 windows.h 보다 먼저 와야 해서 맨 위에
#include "ClientApp.h"
#include "Net/NetClock.h"         // [11/17] TimerPrecisionScope

int main(int argc, char** argv)
{
	net::WinsockContext winsock;
	if (!winsock.Ok()) return 1;

	// [11/17] 타이머 정밀도 1ms: glutTimerFunc(16) 이 31ms 로 늘어나 화면이 30fps 처럼 끊기던 문제
	TimerPrecisionScope timerPrecision;

	ClientApp app;
	if (!app.Init(argc, argv)) return 1;
	return app.Run();
}
