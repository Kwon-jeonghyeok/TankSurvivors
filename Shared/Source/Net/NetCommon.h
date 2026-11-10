#pragma once
// =============================================================================
// NetCommon.h — 모든 네트워크 파일이 "가장 먼저" include 하는 헤더
//
// winsock2.h 는 windows.h 보다 먼저 와야 한다.
// windows.h 가 먼저 오면 구버전 winsock.h(1.x)가 같이 들어와 재정의 오류가 난다.
// 그래서 각 파일이 winsock2.h 를 직접 include 하지 않고 이 파일만 include 한다.
// =============================================================================
#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif
#ifndef _WINSOCK_DEPRECATED_NO_WARNINGS
#define _WINSOCK_DEPRECATED_NO_WARNINGS
#endif

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN   // 프로젝트 설정에도 있지만, 이 헤더만 따로 쓰일 때를 대비
#endif
#include <winsock2.h>
#include <ws2tcpip.h>         // inet_pton, getaddrinfo 등 (뒤 단계에서 사용)
#include <windows.h>

#pragma comment(lib, "ws2_32.lib")