#include "Net/WinsockContext.h"     // winsock2.h 가 windows.h 보다 먼저 와야 해서 맨 위에
#include "ClientApp.h"
#include "Net/NetClock.h"         // [11/17] TimerPrecisionScope

#ifdef _DEBUG
#include <crtdbg.h>                // [11/30] 누수 검사
#endif

int main(int argc, char** argv)
{
#ifdef _DEBUG
	// [11/30] Debug 실행이 끝날 때 해제되지 않은 메모리를 VS 출력 창에 "Detected memory leaks!" 로 알려 준다
	_CrtSetDbgFlag(_CrtSetDbgFlag(_CRTDBG_REPORT_FLAG) | _CRTDBG_ALLOC_MEM_DF | _CRTDBG_LEAK_CHECK_DF);
#endif
	net::WinsockContext winsock;
	if (!winsock.Ok()) return 1;

	// [11/17] 타이머 정밀도 1ms: glutTimerFunc(16) 이 31ms 로 늘어나 화면이 30fps 처럼 끊기던 문제
	TimerPrecisionScope timerPrecision;

	ClientApp app;
	if (!app.Init(argc, argv)) return 1;
	return app.Run();
}
