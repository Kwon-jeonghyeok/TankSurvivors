// =============================================================================
//  - TCP 스레드와는 TcpChannel(종료 신호 + 수신 큐 + 송신 큐)로만 대화한다.
// =============================================================================

#include <cstring>
#include "GameServer.h"
#include "Net/NetClock.h"      // [11/17] TimerPrecisionScope

int main(int argc, char* argv[])
{
	net::WinsockContext winsock;
	if (!winsock.Ok())
		return 1;

	TimerPrecisionScope timerPrecision;   // [11/17] Sleep 정밀도 15.6ms → 1ms (서버 틱이 33ms 에 맞게 깨어남)

	GameServer server;
	server.Run();

	return 0;
}