// =============================================================================
// Server/Source/main.cpp — 서버 메인 스레드
//  1. 윈속 초기화
//  2. TCP 스레드 시작
//  3. 게임 루프 (초당 30회) 
// =============================================================================
#include "Net/WinsockContext.h"
#include "Net/NetError.h"
#include "TcpThread.h"

int main(int argc, char* argv[])
{
	// 1. 윈속 초기화 (프로세스에서 한 번)
	net::WinsockContext winsock;
	if (!winsock.Ok())
		return 1;

	// 2. TCP 스레드 시작
	HANDLE hTcpThread = CreateThread(NULL, 0, TcpThreadProc, NULL, 0, NULL);
	if (hTcpThread == NULL) {
		net::Log("Main", "TCP 스레드 생성 실패: %lu", GetLastError());
		return 1;
	}

	// 3. 게임 루프 (계획서: 서버 메인 30Hz)
	const DWORD TICK_MS = 1000 / 30;   // 약 33ms
	int tick = 0;
	while (1) {
		Sleep(TICK_MS);                // 지금은 대기만. 나중에 GameServer::DrainCommands, ServerWorld::Tick ...
		++tick;
		if (tick % 30 == 0)            // 1초에 한 번만 출력
			net::Log("Main", "게임 루프 동작 중 (tick %d)", tick);
	}


	return 0;
}