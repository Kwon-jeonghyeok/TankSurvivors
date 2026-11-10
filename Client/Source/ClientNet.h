#pragma once

// 게임 코드(MyCallback, main)가 쓰는 통신 창구
bool StartNetwork(const char* serverIp, int port);   // TCP 스레드 시작
void StopNetwork();                                  // 종료 신호 → 스레드 대기 → 핸들 정리
void ProcessNetwork();                               // Timer 에서 매 프레임 호출: 받은 사건 처리
//bool SendTextToServer(const char* text);
bool IsConnected();

//bool SendFrameToServer(unsigned short type, const void* payload, int len);
bool SendFrameToServer(unsigned short type, void* message);

// UDP 로 서버에 보낸다 (헤더의 seq·token 은 ClientNet 이 채움)
bool SendUdpToServer(unsigned short type, const void* payload, int len);

// 게임 코드(키 콜백)가 입력 상태를 알려 준다. 실제 송신은 ProcessNetwork 가 30Hz 로 한다.
void SetNetInput(unsigned char bit, bool down);

class ClientWorld;
// 받은 BASELINE·POSE 를 넘겨줄 대상 (main 에서 StartNetwork 전에 한 번 호출)
void BindClientWorld(ClientWorld* world);