#pragma once
#include "Net/NetCommon.h"   // DWORD, WINAPI, LPVOID

// =============================================================================
// TCP 스레드 진입 함수
//   - 메인에서 CreateThread(NULL, 0, TcpThreadProc, NULL, 0, NULL) 로 시작한다.
// =============================================================================
DWORD WINAPI TcpThreadProc(LPVOID arg);