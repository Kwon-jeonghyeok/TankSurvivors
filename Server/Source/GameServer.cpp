#include "GameServer.h"
#include "Codec/Protocol.h"
#include "Codec/TcpCodec.h"


int GameServer::Run()
{
	// TCP 쓰레드 생성
	m_hTcpThread = CreateThread(NULL, 0, TcpThreadProc, &m_tcpChannel, 0, NULL);
	if (m_hTcpThread == NULL)
	{
		net::Log("GameServer", "TCP 스레드 생성 실패: %lu", GetLastError());
		return 1;
	}

	// UDP 스레드 생성
	m_hUdpThread = CreateThread(NULL, 0, UdpThreadProc, &m_udpChannel, 0, NULL);
	if (m_hUdpThread == NULL)
	{
		net::Log("GameServer", "UDP 스레드 생성 실패: %lu", GetLastError());
		m_tcpChannel.stop.Request();
		StopTcpThread();
		return 1;
	}


	net::Log("GameServer", "서버 실행 중. [s] 세션 조회  [b] 전체 공지  [k] 마지막 접속자 강퇴  [q] 종료");

	const DWORD TICK_MS = 1000 / 30;
	m_lastClientId = 0;

	while (!m_tcpChannel.stop.IsRequested())
	{
		// ---- (1) 콘솔 입력 ----
		if (_kbhit())
		{
			int key = _getch();
			if (key == 'q' || key == 'Q') {
				net::Log("GameServer", "종료 요청 (q 입력) → 클라이언트에 종료 안내");
				char frame[TCP_MAX_FRAME];
				int n = BuildTcpFrame(MSG_SHUTDOWN, nullptr, 0, frame, sizeof(frame));
				SendToClient(m_tcpChannel, NET_ALL_CLIENTS, frame, n, true);   // 보내고 끊기
				m_tcpChannel.stop.Request();
				break;
			}
			else if (key == 's' || key == 'S')
			{
				m_sessionManager.LogSessions();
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
				m_sessionManager.AddSession(ev.clientId);
				net::Log("GameServer", "id %d 접속 (%s:%d)", ev.clientId, ev.addr, ev.port);
				m_lastClientId = ev.clientId;
				break;
			case NET_RECEIVED: {
				if (ev.msgType == MSG_LEAVE) {
					net::Log("GameServer", "id %d 나가기 통지", ev.clientId);
					break;
				}

				if (ev.msgType == msg_Hello)
				{
					MsgGeneral* decoded = nullptr;

					if (ev.len != 17)
					{
						net::Log("GameServer", "HELLO 길이 오류: clientId=%d, len=%d",
							ev.clientId, ev.len);
						break;
					}

					bool decodedOk = TcpCodecTryDecode(msg_Hello, ev.data, decoded);

					std::unique_ptr<MsgGeneral> message(decoded);

					if (!decodedOk)
					{
						net::Log("GameServer", "HELLO 디코딩 실패: clientId=%d", ev.clientId);
						break;
					}

					auto* hello = dynamic_cast<MsgEnterLobby*>(message.get());
					if (hello == nullptr)
						break;

					const char* nameBegin = hello->nickname;
					const char* nameEnd = std::find(
						hello->nickname,
						hello->nickname + sizeof(hello->nickname),
						'\0');

					std::string nickname(nameBegin, nameEnd);

					HelloResult result = m_sessionManager.HandleHello(ev.clientId, hello->protocolVersion, nickname);

					if (result == HelloResult::Accepted)
					{
						net::Log("GameServer", "닉네임 등록: clientId=%d, name=%s",
							ev.clientId, nickname.c_str());
					}
					else
					{
						net::Log("GameServer", "로비 입장 거절: clientId=%d",
							ev.clientId);

						char frame[TCP_MAX_FRAME];
						int n = BuildTcpFrame(
							MSG_SHUTDOWN, nullptr, 0, frame, sizeof(frame));

						if (n > 0)
						{
							m_sessionManager.BeginClosing(ev.clientId);
							SendToClient(m_tcpChannel, ev.clientId, frame, n, true);
						}

						break;
					}

					break;
				}

				net::Log("GameServer", "id %d 메시지(type %u) %d바이트: %s",
					ev.clientId, ev.msgType, ev.len, ev.data);
				char frame[TCP_MAX_FRAME];
				int n = BuildTcpFrame(ev.msgType, ev.data, ev.len, frame, sizeof(frame));
				if (n > 0) SendToClient(m_tcpChannel, ev.clientId, frame, n);
				break;
			}
			case NET_DISCONNECTED:
				m_sessionManager.BeginClosing(ev.clientId);
				m_sessionManager.OnChannelCleaned(ev.clientId, SessionChannel::Tcp);
				net::Log("GameServer", "id %d 연결 종료", ev.clientId);
				if (m_lastClientId == ev.clientId)
					m_lastClientId = 0;
				break;
			}
		}

		// ---- (2-2) UDP 스레드가 보낸 패킷 처리 (임시: 교재 에코 서버처럼 그대로 돌려보냄) ----
		UdpEvent uev;
		int ucount = 0;
		while (ucount < 64 && m_udpChannel.recvQueue.TryPop(uev))
		{
			ucount++;
			char addr[INET_ADDRSTRLEN];
			inet_ntop(AF_INET, &uev.from.sin_addr, addr, sizeof(addr));
			net::Log("GameServer", "UDP 수신 %s:%d type=%u seq=%u token=%llu len=%d",
				addr, ntohs(uev.from.sin_port), uev.type, uev.seq,
				(unsigned long long)uev.token, uev.len);

			UdpSendRequest req;
			memset(&req, 0, sizeof(req));
			req.to = uev.from;                                   // 받은 주소로 답장
			req.len = BuildUdpPacket(uev.type, uev.seq, uev.token,
				uev.payload, uev.len, req.data, sizeof(req.data));
			if (req.len > 0 && !m_udpChannel.sendQueue.Push(req))
				net::Log("GameServer", "UDP 송신 큐가 가득 참");
		}

		// ---- (3) 게임 갱신 자리 ----
		Sleep(TICK_MS);
	}

	// UDP 스레드 종료
	m_udpChannel.stop.Request();
	if (WaitForSingleObject(m_hUdpThread, 3000) != WAIT_OBJECT_0)
		net::Log("GameServer", "UDP 스레드 종료 대기 시간 초과");
	CloseHandle(m_hUdpThread);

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
	if (len > NET_MAX_DATA) {
		net::Log("GameServer", "송신 데이터가 너무 큼 (%d바이트) → 보내지 않음", len);
		return;
	}
	req.len = len;
	memcpy(req.data, data, req.len);
	req.closeAfterSend = closeAfterSend;
	if (!ch.sendQueue.Push(req))
		net::Log("GameServer", "송신 큐가 가득 참: 요청 버림 (id %d)", clientId);
}

void GameServer::SendText(TcpChannel& ch, int clientId, const char* text, bool closeAfterSend)
{
	char frame[TCP_MAX_FRAME];
	int n = BuildTcpFrame(MSG_TEST_TEXT, text, (int)strlen(text), frame, sizeof(frame));
	if (n < 0) { net::Log("GameServer", "프레임 생성 실패 (너무 김)"); return; }
	SendToClient(ch, clientId, frame, n, closeAfterSend);
}