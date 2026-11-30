// =============================================================================
//  - TCP 스레드와는 TcpChannel(종료 신호 + 수신 큐 + 송신 큐)로만 대화한다.
// =============================================================================

#include <cstring>
#include "GameServer.h"
#include "Net/NetClock.h"      // [11/17] TimerPrecisionScope

#ifdef _DEBUG
#include <crtdbg.h>                // [11/30] 누수 검사
#endif

int main(int argc, char* argv[])
{
#ifdef _DEBUG
	// [11/30] Debug 실행이 끝날 때 해제되지 않은 메모리를 VS 출력 창에 "Detected memory leaks!" 로 알려 준다
	_CrtSetDbgFlag(_CrtSetDbgFlag(_CRTDBG_REPORT_FLAG) | _CRTDBG_ALLOC_MEM_DF | _CRTDBG_LEAK_CHECK_DF);
#endif
	net::WinsockContext winsock;
	if (!winsock.Ok())
		return 1;

	TimerPrecisionScope timerPrecision;   // [11/17] Sleep 정밀도 15.6ms → 1ms (서버 틱이 33ms 에 맞게 깨어남)

	GameServer server;
	server.Run();

	return 0;
}