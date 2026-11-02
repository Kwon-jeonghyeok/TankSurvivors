// =============================================================================
//  - TCP 스레드와는 TcpChannel(종료 신호 + 수신 큐 + 송신 큐)로만 대화한다.
// =============================================================================

#include <cstring>
#include "GameServer.h"

int main(int argc, char* argv[])
{
	net::WinsockContext winsock;
	if (!winsock.Ok())
		return 1;

	GameServer server;
	server.Run();

	return 0;
}