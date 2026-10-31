#include "WinsockContext.h"
#include <cstdio>

// ws2_32.lib 링크 지시.
// 정적 라이브러리(Shared.lib) 안에 이 지시가 들어 있으면, Shared 를 참조하는
// Server·Client 의 링커가 자동으로 ws2_32.lib 를 함께 링크한다.
#pragma comment(lib, "ws2_32.lib")

namespace net {

    WinsockContext::WinsockContext()
    {
        WSADATA wsa{};
        const int err = WSAStartup(MAKEWORD(2, 2), &wsa);   // 윈속 2.2 요청
        if (err != 0)
        {
            // WSAStartup 은 WSAGetLastError() 가 아니라 "반환값"으로 오류 코드를 준다
            printf("[Winsock] WSAStartup 실패: %d\n", err);
            return;
        }

        // 요청한 버전을 실제로 받았는지 확인
        if (LOBYTE(wsa.wVersion) != 2 || HIBYTE(wsa.wVersion) != 2)
        {
            printf("[Winsock] 윈속 2.2 미지원\n");
            WSACleanup();          // 초기화는 성공했으므로 정리는 해야 함
            return;
        }

        ok_ = true;
        printf("[Winsock] WSAStartup 성공 (윈속 %d.%d)\n",
            LOBYTE(wsa.wVersion), HIBYTE(wsa.wVersion));
    }

    WinsockContext::~WinsockContext()
    {
        if (!ok_) return;          // 초기화 실패했으면 정리할 것도 없음
        WSACleanup();
        printf("[Winsock] WSACleanup 완료\n");
    }

} // namespace net