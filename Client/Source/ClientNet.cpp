#include "ClientNet.h"
#include "ClientTcpThread.h"
#include "Net/NetError.h"
#include "Net/TcpFrame.h"
#include <cstring>

static TcpChannel g_tcp;                 // 메인 ↔ TCP 스레드 (main.cpp 에서 이쪽으로 옮김)
static HANDLE     g_hTcpThread = NULL;
static bool       g_connected = false;   // 메인 스레드만 읽고 씀

bool StartNetwork(const char* serverIp, int port)
{
	g_hTcpThread = StartClientTcp(&g_tcp, serverIp, port);
	if (g_hTcpThread == NULL) {
		net::Log("ClientNet", "TCP 스레드 생성 실패: %lu", GetLastError());
		return false;
	}
	return true;
}

void StopNetwork()
{
	if (g_hTcpThread == NULL) return;
	if (g_connected)
		SendFrameToServer(MSG_LEAVE, nullptr, 0);   // 나가기 통지 (GracefulClose 가 보내 줌)
	g_tcp.stop.Request();
	if (WaitForSingleObject(g_hTcpThread, 3000) != WAIT_OBJECT_0)
		net::Log("ClientNet", "TCP 스레드 종료 대기 시간 초과");
	CloseHandle(g_hTcpThread);
	g_hTcpThread = NULL;
}

void ProcessNetwork()
{
	NetEvent ev;
	int count = 0;
	while (count < 64 && g_tcp.recvQueue.TryPop(ev)) {   // 한 프레임에 너무 많이 처리하지 않게
		count++;
		switch (ev.type) {
		case NET_CONNECTED:
			g_connected = true;
			net::Log("ClientNet", "서버 접속됨 (%s:%d)", ev.addr, ev.port);
			break;
		case NET_RECEIVED:
			if (ev.msgType == MSG_SHUTDOWN) {
				net::Log("ClientNet", "서버가 종료를 알림");
				break;
			}
			net::Log("ClientNet", "메시지(type %u) %d바이트: %s", ev.msgType, ev.len, ev.data);
			break;
		case NET_DISCONNECTED:
			g_connected = false;
			net::Log("ClientNet", "서버와 연결 끊김");
			break;
		}
	}
}

bool SendToServer(const char* data, int len)
{
	if (!g_connected) {
		net::Log("ClientNet", "연결되지 않아 보내지 않음");
		return false;
	}
	NetSendRequest req;
	memset(&req, 0, sizeof(req));
	req.clientId = 0;                                     // 클라는 대상이 서버 하나뿐
	req.len = (len > NET_MAX_DATA) ? NET_MAX_DATA : len;
	memcpy(req.data, data, req.len);
	if (!g_tcp.sendQueue.Push(req)) {
		net::Log("ClientNet", "송신 큐가 가득 참: 요청 버림");
		return false;
	}
	return true;
}
bool SendFrameToServer(unsigned short type, const void* payload, int len)
{
	char frame[TCP_MAX_FRAME];
	int n = BuildTcpFrame(type, payload, len, frame, sizeof(frame));
	if (n < 0) { net::Log("ClientNet", "프레임 생성 실패"); return false; }
	return SendToServer(frame, n);
}


bool SendTextToServer(const char* text)
{
	return SendFrameToServer(MSG_TEST_TEXT, text, (int)strlen(text));
}

void TestSendSplit(int part)
{
	static char frame[TCP_MAX_FRAME];
	static int  frameLen = 0;
	if (part == 1) {
		const char* text = "split frame test";
		frameLen = BuildTcpFrame(MSG_TEST_TEXT, text, (int)strlen(text), frame, sizeof(frame));
		SendToServer(frame, 3);                                  // 헤더 4바이트도 다 안 보냄
		net::Log("ClientNet", "[시험] 앞 3바이트만 보냄");
	}
	else if (frameLen > 3) {
		SendToServer(frame + 3, frameLen - 3);
		net::Log("ClientNet", "[시험] 나머지 %d바이트 보냄", frameLen - 3);
		frameLen = 0;
	}
}


void TestSendTwoFrames()
{
	char buf[TCP_MAX_FRAME];
	int n1 = BuildTcpFrame(MSG_TEST_TEXT, "first", 5, buf, sizeof(buf));
	int n2 = BuildTcpFrame(MSG_TEST_TEXT, "second", 6, buf + n1, sizeof(buf) - n1);
	SendToServer(buf, n1 + n2);                                  // 한 번의 send 로 두 프레임
	net::Log("ClientNet", "[시험] 프레임 2개를 붙여서 보냄");
}


bool IsConnected()
{
	return g_connected;
}