#include <cstdio>
#include "SharedInfo.h"

int main()
{
    printf("[Server] Tank Survivors 서버 시작\n");
    printf("[Server] %s\n", GetSharedBuildInfo());
    printf("엔터를 누르면 종료합니다.\n");
    getchar();
    return 0;
}