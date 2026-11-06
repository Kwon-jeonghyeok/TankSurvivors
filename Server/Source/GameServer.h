#pragma once

#include <conio.h>

#include "Net/WinsockContext.h"
#include "Net/NetError.h"
#include "Net/NetInterface.h"
#include "Net/TcpFrame.h"
#include "TcpThread.h"
#include "ServerWorld.h"
#include "SessionManager.h"
#include "UdpThread.h"
#include "Net/UdpPacket.h"

class GameServer
{

public:

	int Run();				// TCP 스레드를 시작하고 메인 루프를 돌린다.


private:

	void UpdateGame();		// 진행 중인 게임을 한 틱만 갱신.
	void RequestShutdown();	// 종료 신호를 설정해 메인 루프와 TCP 스레드에 종료를 요청한다.
	void StopTcpThread();	// TCP 스레드에 종료 신호를 보장하고, 실제 종료를 확인한 뒤 핸들을 닫는다.

	// 메인 → TCP 스레드 송신 요청 만들기
	void SendToClient(TcpChannel& ch, int clientId, const char* data, int len, bool closeAfterSend = false);
	void SendText(TcpChannel& ch, int clientId, const char* text, bool closeAfterSend = false);


	TcpChannel	m_tcpChannel;
	HANDLE		m_hTcpThread;
	UdpChannel	m_udpChannel;
	HANDLE		m_hUdpThread = NULL;
	int			m_lastClientId;

	ServerWorld		m_world;
	SessionManager	m_sessionManager;
};