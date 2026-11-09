#include "Codec/TcpCodec.h"
#include "Codec/UdpCodec.h"
#include <iostream>
#pragma once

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

void TestClass_UInput()
{
	void* input = new MsgUserInput(2, 5);//data
	char* buf = new char[TCP_BUFSIZE];
	UdpCodecEncode(input, msg_UserInput, buf);
	MsgGeneral* output = nullptr;
	UdpCodecTryDecode(msg_UserInput, buf, output);
}

void TestClass_Player()
{
	void* input = new MsgPlayerDisp(2441, 1234, new float[3] {30.6, 15.33, 35.65}, 12.5, 56.1);//data
	char* buf = new char[TCP_BUFSIZE];
	UdpCodecEncode(input, msg_PlayerState, buf);
	MsgGeneral* output = nullptr;
	UdpCodecTryDecode(msg_PlayerState, buf, output);
}
//이제 유사 구조의 나머지 UDP들만 간단하게 테스트하고 MsgEntityQueue/데이터 저장고만 손보면 됨

void TestClass_Monster()
{
	void* input = new MsgMonsterDisp(2441, 1234, new float[3] {30.6, 15.33, 35.65}, 12.5, 1);//data
	char* buf = new char[TCP_BUFSIZE];
	UdpCodecEncode(input, msg_MonsterState, buf);
	MsgGeneral* output = nullptr;
	UdpCodecTryDecode(msg_MonsterState, buf, output);
}
void TestClass_Boss()
{
	void* input = new MsgBossDisp(2441, 1234, new float[3] {30.6, 15.33, 35.65}, 12.5, 1);//data
	char* buf = new char[TCP_BUFSIZE];
	UdpCodecEncode(input, msg_BossState, buf);
	MsgGeneral* output = nullptr;
	UdpCodecTryDecode(msg_BossState, buf, output);
}
void TestClass_Projectile()
{
	void* input = new MsgProjectileDisp(2441, 1234, new float[3] {30.6, 15.33, 35.65}, 12.5, 1);//data
	char* buf = new char[TCP_BUFSIZE];
	UdpCodecEncode(input, msg_ProjectileState, buf);
	MsgGeneral* output = nullptr;
	UdpCodecTryDecode(msg_ProjectileState, buf, output);
}

void TestClass_Welcome()
{
	void* input = new MsgWelcome(41563, 355123);//data
	char* buf = new char[TCP_BUFSIZE];
	TcpCodecEncode(input, msg_Welcome, buf);
	MsgGeneral* output = nullptr;
	TcpCodecTryDecode(msg_Welcome, buf, output);
}

void TestClass_UdpBind()
{
	void* input = new MsgUdpBind(41563);//data
	char* buf = new char[TCP_BUFSIZE];
	TcpCodecEncode(input, msg_UdpBind, buf);
	MsgGeneral* output = nullptr;
	TcpCodecTryDecode(msg_UdpBind, buf, output);
}

int main(int argc, char* argv[])
{
	TestClass_Boss();
	TestClass_Welcome();
	TestClass_UdpBind();
}



//cpp 파일이 빌드 대상에서 제외되어 있거나, 클래스명/네임스페이스/호출 규약 등이 일치하지 않음?