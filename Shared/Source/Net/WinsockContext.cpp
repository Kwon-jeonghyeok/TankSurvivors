#include "WinsockContext.h"
#include "NetError.h"          // ← <cstdio> 대신

#pragma comment(lib, "ws2_32.lib")

namespace net {

    WinsockContext::WinsockContext()
    {
        WSADATA wsa{};
        const int err = WSAStartup(MAKEWORD(2, 2), &wsa);
        if (err != 0)
        {
            LogError("Winsock", "WSAStartup", err);   // 반환값으로 받은 코드를 그대로 넘김
            return;
        }
        if (LOBYTE(wsa.wVersion) != 2 || HIBYTE(wsa.wVersion) != 2)
        {
            Log("Winsock", "윈속 2.2 미지원");
            WSACleanup();
            return;
        }
        ok_ = true;
        Log("Winsock", "WSAStartup 성공 (윈속 %d.%d)", LOBYTE(wsa.wVersion), HIBYTE(wsa.wVersion));
    }

    WinsockContext::~WinsockContext()
    {
        if (!ok_) return;
        WSACleanup();
        Log("Winsock", "WSACleanup 완료");
    }

} // namespace net