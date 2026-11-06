#pragma once
#include "Net/NetCommon.h"
#include "Net/NetInterface.h"

// 서버 주소를 저장하고 클라 UDP 스레드를 시작한다. 실패하면 NULL.
HANDLE StartClientUdp(UdpChannel* ch, const char* serverIp, int port);