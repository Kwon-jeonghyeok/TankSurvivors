#pragma once

// 게임 코드(MyCallback, main)가 쓰는 통신 창구
bool StartNetwork(const char* serverIp, int port);   // TCP 스레드 시작
void StopNetwork();                                  // 종료 신호 → 스레드 대기 → 핸들 정리
void ProcessNetwork();                               // Timer 에서 매 프레임 호출: 받은 사건 처리
bool SendToServer(const char* data, int len);        // 송신 요청을 큐에 넣음
bool SendTextToServer(const char* text);
bool IsConnected();

bool SendFrameToServer(unsigned short type, const void* payload, int len);
void TestSendSplit(int part);     // [시험] 프레임을 둘로 나눠 보내기 (1: 앞 3바이트, 2: 나머지)
void TestSendTwoFrames();         // [시험] 프레임 2개를 한 번에 붙여 보내기