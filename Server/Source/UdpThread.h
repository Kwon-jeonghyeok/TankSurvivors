#pragma once
#include "Net/NetCommon.h"   // DWORD, WINAPI, LPVOID

// =============================================================================
// UDP 스레드 진입 함수
// - GameServer::Run() 에서 CreateThread(NULL, 0, UdpThreadProc, &m_udpChannel, 0, NULL) 로 시작한다.
// =============================================================================
DWORD WINAPI UdpThreadProc(LPVOID arg);