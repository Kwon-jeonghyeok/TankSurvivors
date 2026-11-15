//#include "Codec/TcpCodec.h"
#include "Net/NetCommon.h"       // [11/15] winsock 계열을 먼저
#include "Codec/UdpCodec.h"
#include "SyncTests.h"
#include <iostream>
#include <cstring>
#include <cstdlib>
/*
void TestClass_Ping_Timecheck()
{
	void* input = new Ping_Timecheck();//data
	Codec_TestFunc();
	Ping_Timecheck* pDataDerived = static_cast<Ping_Timecheck*>(input);
	std::cout << "m_Sendertime 입력 : ";
	std::cin >> (pDataDerived->m_Sendertime);
	char* buf = new char[TCP_BUFSIZE];
	TcpCodecEncode(input, msg_Ping_Timecheck, buf);
	std::cout << "Input: msg_Ping_Timecheck: data:(" << pDataDerived->m_Sendertime << ")" << "\n";
	MsgGeneral* output = nullptr;
	TcpCodecTryDecode(msg_Ping_Timecheck, buf, output);

	Ping_Timecheck* outputMain = dynamic_cast<Ping_Timecheck*>(output);
	std::cout << "Output: data:(" << outputMain->m_Sendertime << ")";
}

void TestClass_Hello()
{
	void* input = new MsgEnterLobby();//data
	Codec_TestFunc();
	MsgEnterLobby* pDataDerived = static_cast<MsgEnterLobby*>(input);
	std::cout << "m_nickname 입력 : ";
	std::cin >> (pDataDerived->nickname);
	char* buf = new char[TCP_BUFSIZE];
	TcpCodecEncode(input, msg_Hello, buf);
	std::cout << "Input: msg_Ping_Timecheck: data:(" << pDataDerived->nickname << ")" << "\n";
	MsgGeneral* output = nullptr;
	TcpCodecTryDecode(msg_Hello, buf, output);

	MsgEnterLobby* outputMain = dynamic_cast<MsgEnterLobby*>(output);
	std::cout << "Output: data:(" << outputMain->nickname << ")";
}

void TestClass_GSC()
{
	void* input = new MsgGameStateChange();//data
	Codec_TestFunc();
	MsgGameStateChange* pDataDerived = static_cast<MsgGameStateChange*>(input);
	pDataDerived->m_Desc = state_gameover;
	char* buf = new char[TCP_BUFSIZE];
	TcpCodecEncode(input, msg_Gamestatechange, buf);
	std::cout << "Input: msg_Gamestatechange: data:(" << "gameover" << ")" << "\n";
	MsgGeneral* output = nullptr;
	TcpCodecTryDecode(msg_Gamestatechange, buf, output);

	MsgGameStateChange* outputMain = dynamic_cast<MsgGameStateChange*>(output);
	if (outputMain->m_Desc == state_gameover) std::cout << "success";
	else std::cout << "fail";
}


void TestClass_ACRQ()
{
	MsgActionRequest* input=new MsgActionRequest(action_shoot,permit_request);//data
	char* buf = new char[TCP_BUFSIZE];
	int strsize=TcpCodecEncode(input, msg_ActionRequest, buf);
	std::cout << "Input: msg_Ping_Timecheck: data:(action_shoot,permit_request)" << "\n";
	MsgGeneral* output = nullptr;
	TcpCodecTryDecode(msg_ActionRequest, buf, output);

	MsgActionRequest* outputMain = dynamic_cast<MsgActionRequest*>(output);
	std::cout << "Output: data:(" << outputMain->m_Type << ","<<outputMain->permit << ")";
}

void TestClass_Particle()
{
	float pos[3] = { 5,6,7 };
	float vel[3] = { 2,3,4 };
	void* input = new MsgParticle(pos, vel, 3213, 2, 6);//data
	char* buf = new char[TCP_BUFSIZE];
	TcpCodecEncode(input, msg_Particle, buf);
	std::cout << "Input: msg_Particle: data:((5,6,7),(2,3,4),3213,2,6)" << "\n";
	MsgGeneral* output = nullptr;
	TcpCodecTryDecode(msg_Particle, buf, output);

	MsgParticle* outputMain = dynamic_cast<MsgParticle*>(output);
	std::cout << "Output: pos:(" << outputMain->m_Pos[0] << "," << outputMain->m_Pos[1] << "," << outputMain->m_Pos[2] << ")";
	std::cout << " vel:(" << outputMain->m_Vel[0] << "," << outputMain->m_Vel[1] << "," << outputMain->m_Vel[2] << ")";
}


void TestClass_PU()
{
	void* input = new MsgPickedUp(1, 2, 3);//data
	char* buf = new char[TCP_BUFSIZE];
	TcpCodecEncode(input, msg_Pickedup, buf);
	MsgGeneral* output = nullptr;
	TcpCodecTryDecode(msg_Pickedup, buf, output);

	MsgPickedUp* outputMain = dynamic_cast<MsgPickedUp*>(output);
}

void TestClass_HP()
{
	void* input = new MsgHpChange(3124, 15.0, true);//data
	char* buf = new char[TCP_BUFSIZE];
	TcpCodecEncode(input, msg_HpChange, buf);
	MsgGeneral* output = nullptr;
	TcpCodecTryDecode(msg_HpChange, buf, output);

	MsgHpChange* outputMain = dynamic_cast<MsgHpChange*>(output);
}

void TestClass_EXP()
{
	void* input = new MsgExpChange(3124, 15.21356, 3);//data
	char* buf = new char[TCP_BUFSIZE];
	TcpCodecEncode(input, msg_ExpChange, buf);
	MsgGeneral* output = nullptr;
	TcpCodecTryDecode(msg_ExpChange, buf, output);

	MsgExpChange* outputMain = dynamic_cast<MsgExpChange*>(output);
}

void TestClass_Upgrade()
{
	void* input = new MsgUpgrade(upgr_Attack,upgr_Dash,upgr_Shield);//data
	char* buf = new char[TCP_BUFSIZE];
	TcpCodecEncode(input, msg_Upgrade,buf);
	MsgGeneral* output = nullptr;
	TcpCodecTryDecode(msg_Upgrade, buf, output);
}


void TestClass_UpgrSel()
{
	void* input = new MsgUpgradeSelect(2);//data
	char* buf = new char[TCP_BUFSIZE];
	TcpCodecEncode(input, msg_UpgradeSelect, buf);
	MsgGeneral* output = nullptr;
	TcpCodecTryDecode(msg_UpgradeSelect, buf, output);
}
*/

void TestClass_Input()
{
	uint8_t temp = 13;
	char* encoded;
	UdpCodecEncode(&temp, msg_UserInput, encoded);
	uint8_t output;
	UdpCodecTryDecode(msg_UserInput, encoded, &output);
}

void TestClass_SnapShot()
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
	char* encoded;
	/*
	UdpCodecEncode(&temp, msg_PlayerPose, encoded);
	void* Output;
	UdpCodecTryDecode(msg_PlayerPose, encoded, Output);
	PoseSnapshot* downCastMain = static_cast<PoseSnapshot*>(Output);
	*/
	UdpCodecEncode(&temp, encoded);
	PoseSnapshot* output;
	UdpCodecTryDecode(encoded, output);
}

// [11/15] 실행 방법
//   TankSurvivorsTestLib.exe                       : 동기화 검증 자동 시험 (서버 필요 없음)
//   TankSurvivorsTestLib.exe spoof [ip] [port]     : 실행 중인 서버에 잘못된 UDP 를 보내 버려지는지 확인
//   TankSurvivorsTestLib.exe codec                 : 기존 코덱 시험 (신승민)
int main(int argc, char* argv[])
{
	if (argc > 1 && std::strcmp(argv[1], "spoof") == 0)
		return RunSpoofTest(argc > 2 ? argv[2] : "127.0.0.1", argc > 3 ? std::atoi(argv[3]) : 9000);

	if (argc > 1 && std::strcmp(argv[1], "codec") == 0) {
		//TestClass_Input();
		TestClass_SnapShot();
		return 0;
	}

	const int failed = RunSyncTests();
	std::cout << "\n엔터를 누르면 종료합니다.";
	std::cin.get();
	return failed;
}

//cpp 파일이 빌드 대상에서 제외되어 있거나, 클래스명/네임스페이스/호출 규약 등이 일치하지 않음?