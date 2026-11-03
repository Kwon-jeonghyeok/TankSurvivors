#include "ClientNet.h"
#include "ClientTcpThread.h"
#include "Net/NetError.h"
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
			net::Log("ClientNet", "%d바이트 처리: %s", ev.len, ev.data);
			// 나중에: 메시지 종류에 따라 ClientWorld 에 반영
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

bool SendTextToServer(const char* text)
{
	return SendToServer(text, (int)strlen(text));
}

bool IsConnected()
{
	return g_connected;
}