#include "Net/NetCommon.h"       // [11/15] winsock 계열을 먼저
#include "Net/NetControl.h"
#include "SyncTests.h"
#include <iostream>
#include <cstring>
#include <cstdlib>

int TestClass_SnapShot()
{
	PoseSnapshot temp;
	int count = 0;
	{
		PlayerPose& e = temp.players[count++];
		e.playerId = 1;
		e.pos[0] = 1.1;
		e.pos[1] = 1.2;
		e.pos[2] = 1.3;
		e.yaw = 1.4;
		e.lastInputSeq = 15000;
	}
	{
		PlayerPose& e = temp.players[count++];
		e.playerId = 2;
		e.pos[0] = 2.1;
		e.pos[1] = 2.2;
		e.pos[2] = 2.3;
		e.yaw = 2.4;
		e.lastInputSeq = 25000;
	}
	temp.count = count;
	char encoded[POSE_HEADER_LEN + POSE_ENTRY_LEN * POSE_MAX_PLAYERS]{};
	const int size = EncodePose(temp, encoded, sizeof(encoded));
	PoseSnapshot output{};
	return size > 0 && DecodePose(encoded, size, output) ? 0 : 1;
}

// [11/15] 실행 방법
//   TankSurvivorsTestLib.exe                       : 동기화 검증 자동 시험 (서버 필요 없음)
//   TankSurvivorsTestLib.exe spoof [ip] [port]     : 실행 중인 서버에 잘못된 UDP 를 보내 버려지는지 확인
//   TankSurvivorsTestLib.exe codec                 : POSE 본문 코덱 시험 (NetControl)
int main(int argc, char* argv[])
{
	if (argc > 1 && std::strcmp(argv[1], "spoof") == 0)
		return RunSpoofTest(argc > 2 ? argv[2] : "127.0.0.1", argc > 3 ? std::atoi(argv[3]) : 9000);

	if (argc > 1 && std::strcmp(argv[1], "codec") == 0) {
		return TestClass_SnapShot();
	}

	const int failed = RunSyncTests();
	std::cout << "\n엔터를 누르면 종료합니다.";
	std::cin.get();
	return failed;
}

//cpp 파일이 빌드 대상에서 제외되어 있거나, 클래스명/네임스페이스/호출 규약 등이 일치하지 않음?