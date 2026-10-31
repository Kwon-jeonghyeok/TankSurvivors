#include <cstdio>
#include "Net/WinsockContext.h"   // Shared\Source 가 포함 경로라 "Net/..." 로 찾음
#include "SharedInfo.h"

int main()
{
    // 1. 서버 실행 준비: 네트워크 기능 준비
    net::WinsockContext winsock;
    if (!winsock.Ok())
        return 1;              // ← 실패해도 winsock 소멸자가 불림 (ok_=false 라 Cleanup 생략)

    printf("[Server] Tank Survivors 서버 시작\n");
    printf("[Server] %s\n", GetSharedBuildInfo());
    printf("엔터를 누르면 종료합니다.\n");
    getchar();

    printf("[Server] 종료\n");
    return 0;                  // ← main 이 끝나며 winsock 소멸 → WSACleanup
}