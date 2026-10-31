#pragma once
#include "NetCommon.h"

namespace net {

    // =============================================================================
    // WinsockContext — 생성자에서 WSAStartup, 소멸자에서 WSACleanup (RAII)
    //
    // main() 에서 지역 변수로 하나 만든다.
    // main 이 어떤 경로로 끝나든(중간 return 포함) 소멸자가 불려 WSACleanup이 보장된다.
    // =============================================================================
    class WinsockContext
    {
    public:
        WinsockContext();
        ~WinsockContext();

        // 복사하면 소멸자가 두 번 불려 WSACleanup 도 두 번 → 복사 금지
        WinsockContext(const WinsockContext&) = delete;
        WinsockContext& operator=(const WinsockContext&) = delete;

        bool Ok() const { return ok_; }

    private:
        bool ok_ = false;
    };

} // namespace net