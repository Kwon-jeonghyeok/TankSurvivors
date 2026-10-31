// =============================================================================
//  1. 윈속 초기화
//  2. 종료 신호 생성 → TCP 스레드 시작 (인자로 종료 신호 전달)
//  3. 게임 루프 30Hz + 콘솔 'q' 입력 확인
//  4. 종료 순서: 종료 신호 → 스레드 종료 대기 → 핸들 정리 → WSACleanup
// =============================================================================
#include "Net/WinsockContext.h"
#include "Net/NetError.h"
#include "Net/StopSignal.h"
#include "TcpThread.h"
#include <conio.h>                    // _kbhit, _getch : 키 입력을 "기다리지 않고" 확인

int main(int argc, char* argv[])
{
	// 1. 윈속 초기화
	net::WinsockContext winsock;
	if (!winsock.Ok())
		return 1;

	// 2. 종료 신호 → TCP 스레드 시작
	//    stop 은 main 의 지역 변수: TCP 스레드가 끝날 때까지 살아 있어야 한다 (아래 4번에서 대기)
	StopSignal stop;
	HANDLE hTcpThread = CreateThread(NULL, 0, TcpThreadProc, &stop, 0, NULL);
	if (hTcpThread == NULL) {
		net::Log("Main", "TCP 스레드 생성 실패: %lu", GetLastError());
		return 1;
	}

	net::Log("Main", "서버 실행 중. 종료하려면 q 를 누르세요.");

	// 3. 게임 루프 (30Hz)
	const DWORD TICK_MS = 1000 / 30;
	int tick = 0;
	while (!stop.IsRequested()) {         // TCP 스레드가 치명적 오류로 종료를 요청해도 빠져나옴
		// 콘솔 키 입력 확인 (입력이 없으면 바로 넘어감 → 게임 루프가 멈추지 않음)
		if (_kbhit()) {
			int ch = _getch();
			if (ch == 'q' || ch == 'Q') {
				net::Log("Main", "종료 요청 (q 입력)");
				stop.Request();
				break;
			}
		}

		Sleep(TICK_MS);
		++tick;
		if (tick % 150 == 0)              // 5초에 한 번만 출력 (로그가 너무 많아서 줄임)
			net::Log("Main", "게임 루프 동작 중 (tick %d)", tick);
	}

	// 4. 종료 순서
	//    (1) 종료 신호는 위에서 이미 전달됨
	//    (2) TCP 스레드가 소켓을 정리하고 끝날 때까지 최대 3초 대기
	DWORD result = WaitForSingleObject(hTcpThread, 3000);
	if (result == WAIT_OBJECT_0) {
		DWORD exitCode = 0;
		GetExitCodeThread(hTcpThread, &exitCode);
		net::Log("Main", "TCP 스레드 종료 확인 (종료 코드 %lu)", exitCode);
	}
	else {
		net::Log("Main", "TCP 스레드 종료 대기 시간 초과");
	}
	//    (3) 핸들 정리
	CloseHandle(hTcpThread);

	net::Log("Main", "서버 종료");
	return 0;                             // (4) winsock 소멸자 → WSACleanup
}                                         //     stop 소멸자 → DeleteCriticalSection