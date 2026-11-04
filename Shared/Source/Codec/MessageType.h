/*
* 임시로 만들어놓은 코덱용 구조체들.
* 
* 이후 서버/클라이언트에서 사용하는 구조체에 맞게 수정하거나,
* 서로 변환하는 함수를 추가하거나,
* 입력값을 해당 구조체의 것으로 대체 등 예정.
* 
* 각 구조체에 대응되는 함수로 데이터 불러오기? 코덱 만들 때 고려 필요할 듯.
* 생성자 필요...
* 
* 위치 좌표로 glm::vec3 또는 float[3]?
* 시간 단위로 float 혹은 std::uint32_t?
* 
* 현재 TCP/UDP 상관없이, 송신 측에서 대상의 IP를 기반으로 플레이어를 판단한다 가정 중
*/
#ifndef MSGTYPE_H
#define MSGTYPE_H

#include <queue>
#include <cstdint>
#include <cstddef>
#pragma once

enum MessageType : uint16_t
{
	msg_Null,
	msg_Pingpong,					//
	msg_Pingpong_Timecheck,			//단순 접속 확인 이외에 클라이언트에게 서버와의 딜레이를 알려줄 수 있다.
	msg_Hello,					//TCP: 플레이어가 로비 입장시 클라이언트에서 서버로 닉네임 전달.
	msg_Gamestatechange,			//TCP: 게임 시작/종료
	//msg_PlayerAction,				//TCP? 클라이언트가 특수행동을 서버에 요청 시
	//msg_PlayerActionConfirm		//TCP: MSG_PLAYERACTION의 승인/거절 여부
	msg_Particle,					//TCP? 파티클만 생성
	msg_Pickedup, msg_Delobj,		//TCP: 플레이어의 개체 획득/삭제(UDP로 전환될 수도 있음)
	msg_Upgrade, msg_PlayerSelect,	//TCP: 각각 플레이어 업그레이드 시 서버->클라로 강화 선택지 전달,플레이어 강화 선택 시 클라->서버로 선택 번호를 전달

	msg_UserInput,					//UDP: 클라이언트에서 받은 플레이어의 입력
	msg_PlayerState,				//UDP: 한 장면을 이루는 개체 개개를 나타내는 구조체들
	msg_MonsterState,
	msg_BossState,
	msg_ProjectileState,
	msg_DropState,					
	//장면에 새로운 ID의 개체가 있다면 해당 개체가 소환된 취급을 받지만 개체가 다음 장면에서 등장하지 않는다면 이동/행동을 하지 않은 것으로 취급한다.
};
//main에서 pull할 경우 충돌 발생 가능, 대비할 것.

class MsgGeneral
{
public:
	virtual ~MsgGeneral() {};
};

struct MsgGameEvent : public MsgGeneral	//가상 클래스
{
public:
	virtual ~MsgGameEvent() {};
};

struct PingPong_Timecheck : public MsgGameEvent
	//4byte, payload 사용시에만 존재 예정.
{
public:
	std::uint32_t m_Sendertime = 0;	//4byte.
	PingPong_Timecheck() {};
};

struct MsgEnterLobby : public MsgGameEvent
//16byte, 플레이어가 들어올 때 닉네임.
{
public:
	char nickname[16];				//16byte, 플레이어의 닉네임.
	//미래에 추가 필요...
};

struct MsgGameStateChange : public MsgGameEvent
//1byte, 게임 시작/게임 오버(전원 사망)/게임 클리어 등의 여부
{
public:
	std::uint8_t m_Desc;		//1byte, 이후 관련 enum을 추가 예정; 
};

class MsgUserInput : public MsgGeneral
//현재 총 5byte, MSG_USERINPUT, 클라->서버. 플레이어의 Input를 전달한다.
{
public:
	std::uint32_t m_SequenceNumber;	//	4byte		입력 순서.
	bool forward, backward, left, right, jump;				//	1byte		전후좌우/점프 입력 여부당 1비트로 8비트 중 5비트만 사용 중.
};

struct MsgParticle : public MsgGameEvent
	//31byte. 크기 줄이는 것 필요?	Server에서 임의로 파티클만을 생성시 Client에 보낼 이벤트.
{
public:
	std::uint8_t m_Type = 0;		//1바이트		파티클 타입
	float m_Pos[3];					//12바이트		좌표
	float m_Vel[3];					//12바이트		속도
	std::uint32_t m_ExpireTime;		//4바이트		예정된 디스폰 시점
	std::uint8_t m_ParticleType;				//1바이트		파티클 타입. 이벤트 타입과 합치는 것 고려.
	std::uint8_t m_ExtraInfo;			//1바이트		추가적 정보.
};

struct MsgPickedUp : public MsgGameEvent
	//9byte, 아이템 개체을 획득 시 획득한 플레이어의 클라이언트에게 송신. 개체의 타입에 따라 효과가 정해지며 이외엔 삭제 이벤트와 동일하게 작동.
{
public:
	std::uint8_t m_Type = 0;		//1바이트		아이템 개체의 타입
	std::uint32_t m_Id;				//4byte, 획득한 아이템 개체의 ID.
	std::uint32_t m_Time;		//4바이트		획득 시점. 제거 필요?
};

struct MsgDelObj : public MsgGameEvent
	//8byte, 개체 하나가 삭제될 때 획득한 플레이어 이외의 모두에게 전송됨. 
{
public:
	std::uint32_t m_Id;				//4byte, 삭제할 개체의 ID.
	std::uint32_t m_Time;		//4byte	개체가 삭제된 시점.
};

struct MsgHpChange : public MsgGameEvent
	//9byte, 개체의 체력이 변동될 경우(피해 입음/치유됨) 모든 플레이어에게 전송하여 자신이나 아군의 상태를 업데이트. 사망/부활을 겸함
{
public:
	std::uint32_t m_Id;			//4byte, 변동 있는 대상의 ID.
	float Health;		//4byte, 변동 이후 대상의 체력. 체력 변화량이 아님을 유의.
	std::uint8_t m_Desc;	//1byte, 사망/부활 여부.
};

struct MsgExpChange : public MsgGameEvent
	//9byte, 개체의 경험치/레벨이 변동될 경우(피해 입음/치유됨) 모든 플레이어에게 전송하여 자신이나 아군의 상태를 업데이트.
{
public:
	std::uint32_t m_Id;			//4byte, 변동 있는 대상의 ID.
	float Exp;		//4byte, 변동 이후 대상의 경험치. 경험치 변화량이 아님을 유의.
	std::uint8_t Level;		//1byte, 변동 이후 대상의 레벨.
};

struct MsgEffect : public MsgGameEvent
	//5byte, 개체가 특수효과를 얻을 경우 종료 시점과 함께 전달.
	//돌진 아이템 효과만을 처리한다면 특수효과 타입은 삭제될 수 있음.
{
public:
	std::uint32_t m_expireTime;	//4byte, 종료 시점.
	std::uint8_t m_effectType;	//1byte, 특수효과 타입?
};

struct MsgUpgrade : public MsgGameEvent
	//4byte, 플레이어 레벨업 시 강화 옵션 제공.
{
public:
	std::uint8_t Choice[3];	//종류의 개수에 따라 코덱에서 2byte 안에 선택지 3개를 모두 집어넣는 시도를 할 예정.
};

struct MsgPlayerSelect : public MsgGameEvent
	//1byte, 플레이어의 선택지 번호.
	//선택 제한시간은 클라이언트/서버 중 어느 쪽에서 처리 예정?
{
	std::uint8_t Choice;
};

//여기서부턴 UDP

class MsgEntityDisp : public MsgGeneral			
//총 21바이트
//MsgEntityDisp를 상속받은 클래스들은 모두 클라이언트에게 보내는 개체의 정보이다.
//UDP 통신 제작 때 추가적인 개체 생성할지 결정 가능할 듯 
{
public:
	virtual ~MsgEntityDisp() {};
	std::uint32_t m_Time;				//4바이트		시간
	std::uint32_t m_Id;					//4바이트		개체 ID
	float m_Pos[3];						//12바이트		좌표
	float m_Rot;						//4바이트		회전방향
	std::uint8_t m_Type;				//1바이트		플레이어/적/보스/투사체/아이템을 총망라하는 개체의 타입, 이후 enum 등으로 바꿀 필요.
};

class MsgPlayerDisp:public MsgEntityDisp		//현재 총 25byte 서버->클라
{
public:
	float m_TurretRot;				//4바이트		플레이어 터렛의 회전방향
	//이외에 회전방패 강화 관련해서 방패의 회전 정도를 전송해야 할지도
};

class MsgMonsterDisp :public MsgEntityDisp					//현재 총 21byte, 아직까진 추가할 만한 정보 없음, 서버->클라
{
};

struct MsgBossDisp :public MsgEntityDisp						//현재 총 21byte, 아직까진 추가할 만한 정보 없음, 서버->클라
{
};

struct MsgProjectileDisp :public MsgEntityDisp				//현재 총 21byte, 아직까진 추가할 만한 정보 없음, 서버->클라
{
};

struct MsgDropDisp :public MsgEntityDisp						//현재 총 25byte 서버->클라
{
public:
	std::uint32_t m_ExpireTime;		//4바이트		예정된 디스폰 시점
};

#endif