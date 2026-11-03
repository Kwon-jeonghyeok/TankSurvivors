#include "GameServer.h"

int GameServer::Run()
{
	// TCP 쓰레드 생성
	m_hTcpThread = CreateThread(NULL, 0, TcpThreadProc, &m_tcpChannel, 0, NULL);
	if (m_hTcpThread == NULL)
	{
		net::Log("GameServer", "TCP 스레드 생성 실패: %lu", GetLastError());
		return 1;
	}

	net::Log("GameServer", "서버 실행 중. [b] 전체 공지  [k] 마지막 접속자 강퇴  [q] 종료");

	const DWORD TICK_MS = 1000 / 30;
	m_lastClientId = 0;

	while (!m_tcpChannel.stop.IsRequested())
	{
		// ---- (1) 콘솔 입력 ----
		if (_kbhit())
		{
			int key = _getch();
			if (key == 'q' || key == 'Q')
			{
				net::Log("GameServer", "종료 요청 (q 입력)");
				m_tcpChannel.stop.Request();
				break;
			}
			else if (key == 'b' || key == 'B')
			{
				SendText(m_tcpChannel, NET_ALL_CLIENTS, "[서버 공지] 전체 메시지 시험\r\n");
				net::Log("GameServer", "전체 공지 요청");
			}
			else if ((key == 'k' || key == 'K') && m_lastClientId > 0)
			{
				SendText(m_tcpChannel, m_lastClientId, "bye\r\n", true);
				net::Log("GameServer", "id %d 강퇴 요청", m_lastClientId);
			}
		}

		// ---- (2) TCP 스레드가 보낸 사건 처리 (한 틱에 최대 64개) ----
		NetEvent ev;
		int count = 0;
		while (count < 64 && m_tcpChannel.recvQueue.TryPop(ev))
		{
			count++;
			switch (ev.type)
			{
			case NET_CONNECTED:
				net::Log("GameServer", "id %d 접속 (%s:%d)", ev.clientId, ev.addr, ev.port);
				m_lastClientId = ev.clientId;
				break;
			case NET_RECEIVED:
				net::Log("GameServer", "id %d 에서 %d 바이트 수신: %s", ev.clientId, ev.len, ev.data);
				// 지금은 받은 그대로 돌려준다 (나중에: 요청 판정 → 결과 전송)
				SendToClient(m_tcpChannel, ev.clientId, ev.data, ev.len);
				break;
			case NET_DISCONNECTED:
				net::Log("GameServer", "id %d 연결 종료", ev.clientId);
				if (m_lastClientId == ev.clientId)
					m_lastClientId = 0;
				break;
			}
		}

		// ---- (3) 게임 갱신 자리 ----
		Sleep(TICK_MS);
	}

	StopTcpThread();
	net::Log("GameServer", "서버 종료");
	return 0;
}

void GameServer::UpdateGame()
{

}

void GameServer::RequestShutdown()
{

}

void GameServer::StopTcpThread()
{
	DWORD result = WaitForSingleObject(m_hTcpThread, 3000);
	if (result == WAIT_OBJECT_0)
	{
		DWORD exitCode = 0;
		GetExitCodeThread(m_hTcpThread, &exitCode);
		net::Log("GameServer", "TCP 스레드 종료 확인 (종료 코드 %lu)", exitCode);
	}
	else
	{
		net::Log("GameServer", "TCP 스레드 종료 대기 시간 초과");
	}
	CloseHandle(m_hTcpThread);
}

void GameServer::SendToClient(TcpChannel& ch, int clientId, const char* data, int len, bool closeAfterSend)
{
	NetSendRequest req;
	memset(&req, 0, sizeof(req));
	req.clientId = clientId;
	req.len = (len > NET_MAX_DATA) ? NET_MAX_DATA : len;
	memcpy(req.data, data, req.len);
	req.closeAfterSend = closeAfterSend;
	if (!ch.sendQueue.Push(req))
		net::Log("GameServer", "송신 큐가 가득 참: 요청 버림 (id %d)", clientId);
}

void GameServer::SendText(TcpChannel& ch, int clientId, const char* text, bool closeAfterSend)
{
	SendToClient(ch, clientId, text, (int)strlen(text), closeAfterSend);
}