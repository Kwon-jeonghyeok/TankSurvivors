// =============================================================================
//  - TCP 스레드와는 TcpChannel(종료 신호 + 수신 큐 + 송신 큐)로만 대화한다.
// =============================================================================
#include "Net/WinsockContext.h"
#include "Net/NetError.h"
#include "Net/NetInterface.h"
#include "TcpThread.h"
#include <conio.h>
#include <cstring>

// 메인 → TCP 스레드 송신 요청 만들기
static void SendToClient(TcpChannel& ch, int clientId, const char* data, int len, bool closeAfterSend = false)
{
	NetSendRequest req;
	memset(&req, 0, sizeof(req));
	req.clientId = clientId;
	req.len = (len > NET_MAX_DATA) ? NET_MAX_DATA : len;
	memcpy(req.data, data, req.len);
	req.closeAfterSend = closeAfterSend;
	if (!ch.sendQueue.Push(req))
		net::Log("Main", "송신 큐가 가득 참: 요청 버림 (id %d)", clientId);
}

static void SendText(TcpChannel& ch, int clientId, const char* text, bool closeAfterSend = false)
{
	SendToClient(ch, clientId, text, (int)strlen(text), closeAfterSend);
}

int main(int argc, char* argv[])
{
	net::WinsockContext winsock;
	if (!winsock.Ok())
		return 1;

	// 메인과 TCP 스레드가 공유하는 것 (스레드가 끝날 때까지 살아 있어야 함)
	TcpChannel channel;
	HANDLE hTcpThread = CreateThread(NULL, 0, TcpThreadProc, &channel, 0, NULL);
	if (hTcpThread == NULL) {
		net::Log("Main", "TCP 스레드 생성 실패: %lu", GetLastError());
		return 1;
	}

	net::Log("Main", "서버 실행 중. [b] 전체 공지  [k] 마지막 접속자 강퇴  [q] 종료");

	const DWORD TICK_MS = 1000 / 30;
	int lastClientId = 0;

	while (!channel.stop.IsRequested()) {
		// ---- (1) 콘솔 입력 ----
		if (_kbhit()) {
			int key = _getch();
			if (key == 'q' || key == 'Q') {
				net::Log("Main", "종료 요청 (q 입력)");
				channel.stop.Request();
				break;
			}
			else if (key == 'b' || key == 'B') {
				SendText(channel, NET_ALL_CLIENTS, "[서버 공지] 전체 메시지 시험\r\n");
				net::Log("Main", "전체 공지 요청");
			}
			else if ((key == 'k' || key == 'K') && lastClientId > 0) {
				SendText(channel, lastClientId, "bye\r\n", true);
				net::Log("Main", "id %d 강퇴 요청", lastClientId);
			}
		}

		// ---- (2) TCP 스레드가 보낸 사건 처리 (한 틱에 최대 64개) ----
		NetEvent ev;
		int count = 0;
		while (count < 64 && channel.recvQueue.TryPop(ev)) {
			count++;
			switch (ev.type) {
			case NET_CONNECTED:
				net::Log("Main", "id %d 접속 (%s:%d)", ev.clientId, ev.addr, ev.port);
				lastClientId = ev.clientId;
				break;
			case NET_RECEIVED:
				net::Log("Main", "id %d 에서 %d 바이트 수신: %s", ev.clientId, ev.len, ev.data);
				// 지금은 받은 그대로 돌려준다 (나중에: 요청 판정 → 결과 전송)
				SendToClient(channel, ev.clientId, ev.data, ev.len);
				break;
			case NET_DISCONNECTED:
				net::Log("Main", "id %d 연결 종료", ev.clientId);
				if (lastClientId == ev.clientId) lastClientId = 0;
				break;
			}
		}

		// ---- (3) 게임 갱신 자리 ----
		Sleep(TICK_MS);
	}

	// 종료 순서 (7단계와 동일)
	DWORD result = WaitForSingleObject(hTcpThread, 3000);
	if (result == WAIT_OBJECT_0) {
		DWORD exitCode = 0;
		GetExitCodeThread(hTcpThread, &exitCode);
		net::Log("Main", "TCP 스레드 종료 확인 (종료 코드 %lu)", exitCode);
	}
	else {
		net::Log("Main", "TCP 스레드 종료 대기 시간 초과");
	}
	CloseHandle(hTcpThread);

	net::Log("Main", "서버 종료");
	return 0;
}