#include "NetError.h"
#include <cstdarg>
#include <cstdio>
#include <cstdlib>

namespace net {

    int LastError()
    {
        return WSAGetLastError();
    }

    bool IsWouldBlock(int err)
    {
        return err == WSAEWOULDBLOCK;   // 10035
    }

    std::string ErrorText(int err)
    {
        char* msg = nullptr;

        // FORMAT_MESSAGE_ALLOCATE_BUFFER: 윈도우가 메모리를 할당해서 msg 에 넣어 줌 → LocalFree 로 해제
        // FORMAT_MESSAGE_FROM_SYSTEM    : 시스템 오류 메시지 표에서 찾음 (윈속 오류도 포함)
        const DWORD len = FormatMessageA(
            FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
            nullptr, static_cast<DWORD>(err),
            MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
            reinterpret_cast<LPSTR>(&msg), 0, nullptr);

        std::string text = (len > 0 && msg) ? std::string(msg, len) : std::string("알 수 없는 오류");
        if (msg) LocalFree(msg);

        // 시스템 메시지 끝에 붙은 "\r\n" 제거
        while (!text.empty() && (text.back() == '\n' || text.back() == '\r' || text.back() == ' '))
            text.pop_back();
        return text;
    }

    void Log(const char* tag, const char* fmt, ...)
    {
        // 1) 가변 인자를 본문 문자열로 만든다
        char body[1024];
        va_list args;
        va_start(args, fmt);
        vsnprintf(body, sizeof(body), fmt, args);
        va_end(args);

        // 2) "[tag] 본문\n" 을 완성한 뒤 한 번에 출력
        //    → 여러 스레드가 동시에 찍어도 한 줄 안에서 글자가 섞이지 않는다
        char line[1100];
        snprintf(line, sizeof(line), "[%s] %s\n", tag, body);
        fputs(line, stdout);
        fflush(stdout);
    }

    void LogError(const char* tag, const char* what, int err)
    {
        Log(tag, "%s 실패: (%d) %s", what, err, ErrorText(err).c_str());

        // FormatMessage·출력 과정에서 "마지막 오류" 값이 바뀔 수 있으므로 원래 값으로 되돌린다.
        // (호출한 쪽이 로그를 찍은 뒤 LastError() 로 같은 코드를 다시 읽을 수 있게)
        WSASetLastError(err);
    }

} // namespace net

void err_quit(const char* msg)
{
    //콘솔 출력 후 exit(1)
    net::Log(msg, "%s", net::ErrorText(net::LastError()).c_str());
    exit(1);
}

void err_display(const char* msg)
{
    // "[msg] 오류 설명"
    net::Log(msg, "%s", net::ErrorText(net::LastError()).c_str());
}

void err_display(int errcode)
{
    // "[오류] 오류 설명"
    net::Log("오류", "%s", net::ErrorText(errcode).c_str());
}