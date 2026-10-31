#include <cstdio>
#include "Net/WinsockContext.h"   // Shared\Source 가 포함 경로라 "Net/..." 로 찾음
#include "SharedInfo.h"
#include "Net/NetError.h"

int main()
{
    // 1. 서버 실행 준비: 네트워크 기능 준비
    net::WinsockContext winsock;
    if (!winsock.Ok())
        return 1;              // ← 실패해도 winsock 소멸자가 불림 (ok_=false 라 Cleanup 생략)

    // ---- 3단계 확인용 (확인 후 삭제) ----
// 존재하지 않는 소켓을 닫으려고 하면 WSAENOTSOCK(10038) 이 나야 한다
    if (closesocket(INVALID_SOCKET) == SOCKET_ERROR)
    {
        int err = net::LastError();
        net::LogError("Test", "closesocket", err);
        net::Log("Test", "LogError 후 LastError() = %d (같은 값이어야 함)", net::LastError());
        net::Log("Test", "10035 는 WouldBlock? %s", net::IsWouldBlock(10035) ? "예" : "아니요");
    }
    // ---------------------------------

    printf("[Server] Tank Survivors 서버 시작\n");
    printf("[Server] %s\n", GetSharedBuildInfo());
    printf("엔터를 누르면 종료합니다.\n");
    getchar();

    printf("[Server] 종료\n");
    return 0;                  // ← main 이 끝나며 winsock 소멸 → WSACleanup
}