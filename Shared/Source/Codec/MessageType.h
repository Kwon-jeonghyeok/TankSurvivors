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
#ifndef INCLUDE_CSTDINT
#include <cstdint>		//cstdint 관련 오류 생길 시 확인 
#define INCLUDE_CSTDINT
#endif
#ifndef INCLUDE_CSTDDEF
#include <cstddef>		//cstddef 관련 오류 생길 시 확인 
#define INCLUDE_CSTDDEF
#endif

enum MessageType{
msg_Null,msg_InputCmd, msg_PlayerState, msg_MonsterState, msg_BossState, msg_ProjectileState, msg_DropState,
msg_GameEvent, msg_Particle, msg_PickedUp, msg_DelObj, msg_EnterLobby, msg_Upgrade, msg_PlayerSelect,
msg_GameStateChange, msg_MsginLobby, msg_Pingpong
};//현재 개수 19개

class MsgGeneral
{
public:
	virtual ~MsgGeneral() {};
};

class MsgHeaderFront				//현재 총 12byte, 공용 사용, 반환용? 추후 생략될 수도 있음
{
public:
	MessageType msgType;			//4byte			EntityDisp 객체의 변수와의 이름 중복 때문에 변수 이름 바꿈
	std::uint32_t m_OtherTime=0;		//4byte			변수 이름 편의에 따라 바꿔야 함
	std::uint32_t m_Size=0;			//4byte			기본=0,크기 송신용, 자동 생성이 목표

	MsgHeaderFront() { msgType = msg_Null; };
	MsgHeaderFront(MessageType msgType, std::uint32_t m_OtherTime) { this->msgType = msgType; this->m_OtherTime = m_OtherTime; };
};

class MessageStruct		//현재 codec에서 입력용으로는 사용하지 않을 예정
{
public:
	MsgHeaderFront Head;
	MsgGeneral* Main = NULL;
	MessageStruct() {};
	MessageStruct(MsgHeaderFront Head) { this->Head = Head; };
};

class MsgUserInput : public MsgGeneral				//현재 총 26byte 클라->서버
{
public:
	std::uint32_t m_SequenceNumber;	//	4byte		입력 순서.
	std::byte keys[1];				//	1byte		전후좌우/점프 입력 여부당 1비트로 총 5비트만 사용 중. 산술연산 지원하지 않으니 비트 연산자만 사용할 것.	
};
//MsgEntityDisp를 상속받은 클래스들은 모두 클라이언트에게 보내는 개체의 정보이다.
//UDP 통신 제작 때 추가적인 개체 생성할지 결정 가능할 듯 
class MsgEntityDisp : public MsgGeneral			//총 21바이트
{
public:
	virtual ~MsgEntityDisp() {};
	std::uint32_t m_Id;				//4바이트
	float m_Pos[3];					//12바이트		좌표
	float m_Rot;						//4바이트		회전방향
	std::uint8_t m_Type;				//1바이트		플레이어/적/보스/투사체/아이템을 총망라하는 개체의 타입, 이후 enum 등으로 바꿀 필요.
};
//codec 인코딩 과정에선 필요없는 정보를 굳이 같이 보내지는 않을 예정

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

struct MsgProjectileDisp :public MsgEntityDisp				//현재 총 28byte 서버->클라
{
public:
	std::uint32_t m_ExpireTime;		//4바이트		예정된 디스폰 시점
};

struct MsgDropDisp :public MsgEntityDisp						//현재 총 25byte 서버->클라
{
public:
	std::uint32_t m_ExpireTime;		//4바이트		예정된 디스폰 시점
};

struct MsgGameEvent : public MsgGeneral	//현재 그 자체로썬 1byte
{
public:
	std::uint8_t m_Type=0;				//1바이트		이벤트 타입
};

struct MsgParticle : public MsgGameEvent	//30byte. 크기 줄이는 것 필요?
{
public:
	float m_Pos[3];					//12바이트		좌표
	float m_Vel[3];					//12바이트		속도
	std::uint32_t m_ExpireTime;		//4바이트		예정된 디스폰 시점
	std::uint8_t m_Type;				//1바이트		파티클 타입. 이벤트 타입과 합치는 것 고려.
	std::uint8_t m_ExtraInfo;			//1바이트		추가적 정보.
};

struct MsgPickedUp : public MsgGameEvent	//6byte, 개체를 획득 시 획득한 플레이어의 클라이언트에게 송신.
{
public:
	std::uint32_t m_Id;				//4byte, 획득한 개체의 ID.
	std::uint8_t m_Type;				//1byte, 획득한 개체의 종류.
};

struct MsgDelObj : public MsgGameEvent //5byte, 개체 하나가 삭제될 때 획득한 플레이어 이외의 모두에게 전송됨.
{
public:
	std::uint32_t m_Id;				//4byte, 삭제할 개체의 ID.
};

struct MsgEnterLobby : public MsgGameEvent //17byte, 플레이어가 들어올 때 닉네임.
{
public:
	char nickname[16];				//16byte, 플레이어의 닉네임.
	//미래에 추가 필요...
};

struct MsgStatusChange : public MsgGameEvent	//14byte, 개체의 체력/경험치가 변동될 경우(피해 입음/치유됨) 실행. 사망/부활/버프 등을 겸함
{
public:
	std::uint32_t m_Id;			//4byte, 변동 있는 대상의 ID.
	float Health;		//4byte, 변동 이후 대상의 체력. 체력 변화량이 아님을 유의.
	float Exp;		//4byte, 변동 이후 대상의 경험치. 변화량이 아님을 유의.
	std::uint8_t m_Desc;	//1byte, 전체 치유/부활/돌진 등을 여기의 값으로 처리할 예정.
};

struct MsgUpgrade : public MsgGameEvent //4byte
{
public:
	std::uint8_t Choice[3];	//종류의 개수에 따라 코덱에서 2byte 안에 선택지 3개를 모두 집어넣어볼 예정
};

struct MsgPlayerSelect : public MsgGameEvent {};

struct MsgGameStateChange : public MsgGameEvent		//2byte
{
public:
	std::uint8_t m_Desc;		//1byte, 이후 관련 enum을 추가 예정; 
};
struct MsginLobby : public MsgGameEvent {};

struct PingPong : public MsgGameEvent	//5byte
{
public:
	float m_Sendertime=0;	//4byte.
	PingPong() {};
	PingPong(uint8_t m_Type, float m_Sendertime) { this->m_Type = m_Type; this->m_Sendertime = m_Sendertime;};
};
#endif