#pragma once
#include "Net/NetCommon.h"   // DWORD, WINAPI, LPVOID

// =============================================================================
// TCP 스레드 진입 함수
// - GameServer::Run() 에서 CreateThread(NULL, 0, TcpThreadProc, &m_tcpChannel, 0, NULL) 로 시작한다.
// =============================================================================
DWORD WINAPI TcpThreadProc(LPVOID arg);