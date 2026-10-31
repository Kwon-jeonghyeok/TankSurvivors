#pragma once
#include "NetCommon.h"
#include <string>

namespace net {

	// 마지막 소켓 오류 코드 (WSAGetLastError)
	int LastError();

	// 넌블로킹 소켓에서 "지금은 처리할 것이 없음" → 오류가 아니라 정상 상황
	bool IsWouldBlock(int err);

	// 오류 코드 → 윈도우가 제공하는 설명 문장 (예: 10061 → "대상 컴퓨터에서 연결을 거부했으므로...")
	std::string ErrorText(int err);

	// "[tag] 내용" 한 줄 출력. printf 처럼 사용: Log("TCP 서버", "포트 %d 대기", port);
	void Log(const char* tag, const char* fmt, ...);

	// "[tag] what 실패: (코드) 설명" 한 줄 출력
	void LogError(const char* tag, const char* what, int err);

} // namespace net

void err_quit(const char* msg);       // 오류 출력 후 프로그램 종료 (시작 단계 오류용)
void err_display(const char* msg);    // 오류 출력 (WSAGetLastError 기준)
void err_display(int errcode);        // 오류 출력 (오류 코드를 직접 받음)