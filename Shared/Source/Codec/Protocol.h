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
#include <unordered_map>
#include <cstdint>
#include <cstddef>
#include <cstdint>

#pragma once

// 현재 코드가 사용하는 통신 규약 버전
inline constexpr std::uint8_t PROTOCOL_VERSION = 1;

enum MessageType : std::uint16_t
{
	msg_Null,
	msg_Ping,
	msg_Pong,						//단순 Pingpong의 경우엔 payload 필요 없음.
	msg_Ping_Timecheck,				//클라이언트에게 서버와의 딜레이를 알려줄 수 있는 Pingpong.
	msg_Hello,						//TCP: 플레이어가 로비 입장시 클라이언트에서 서버로 닉네임 전달.
	//msg_KeepAlive,				//TCP: ?
	msg_Leave,						//TCP: ?
	msg_Gamestatechange,			//TCP: 게임 시작/종료
	msg_ActionRequest,				//TCP: 클라이언트가 특수행동을 서버에 요청/서버에서 이를 허용/거부
	msg_Particle,					//TCP? 파티클만 생성
	msg_Pickedup,					//TCP: 플레이어의 개체 획득
	msg_HpChange, msg_ExpChange, msg_PlayerEffect,	//TCP: 플레이어 체력 변경/경험치 변경/효과 획득을 모두에게 알림.
	//탱크의 ID가 자신이 조종하는 개체와 일치하면 정보를 별도로 업데이트한다 가정,
	//토큰 사용 등 다른 형태로 구현될 경우 구조체 변경 필요
	msg_Upgrade, msg_UpgradeSelect,	//TCP: 각각 플레이어 업그레이드 시 서버->클라로 강화 선택지 전달,플레이어 강화 선택 시 클라->서버로 선택 번호를 전달

	msg_UserInput,					//UDP: 클라이언트에서 받은 플레이어의 입력
	msg_PlayerState,				//UDP: 한 장면을 이루는 개체 개개를 나타내는 구조체들
	msg_Pose,						//터렛 방향/발사 등 보정.
	msg_MonsterState,
	msg_BossState,
	msg_ProjectileState,
	msg_DropState,					//TCP?:아이템 생성 시에만 호출
	msg_Delobj,						//TCP?: 특정 개체 삭제
	//장면에 새로운 ID의 개체가 있다면 해당 개체가 소환된 취급을 받지만 개체가 다음 장면에서 등장하지 않는다면 이동/행동을 하지 않은 것으로 취급한다.
		// ---- 연결 제어 (권정혁, 11/6) ----
	msg_Welcome,					//TCP 서버→클라: HELLO 승인, playerId·token 전달
	msg_UdpBind,					//UDP 클라→서버: 이 UDP 주소가 token 의 주인임을 알림
	msg_UdpBindAck,					//TCP 서버→클라: UDP_BIND 확인 (UDP 경로 열림)

	// ---- 연결 제어 (이재민, 11/9) ----
	msg_Ready,						//TCP 클라->서버: session.m_ready 변경 (모든 플레이어가 준비완료되면 게임 시작)
	msg_Baseline					//TCP 서버->클라: 월드의 초기 상태 전달 (맵 생성을 위한 시드, 플레이어 초기 위치.회전 정보 등)
};
//main에서 pull할 경우 충돌 발생 가능, 대비할 것.

enum MsgPermitStatus : std::uint8_t
{
	permit_request,
	permit_accept,
	permit_deny,
	permit_pending
};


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

class Ping_Timecheck : public MsgGameEvent
	//4byte, payload 사용시에만 존재 예정.
{
public:
	Ping_Timecheck() {};
	Ping_Timecheck(std::uint32_t time) { m_Sendertime = time; };
	std::uint32_t m_Sendertime = 0;	//4byte.
};

struct MsgEnterLobby : public MsgGameEvent
//16byte, 플레이어가 들어올 때 닉네임.
{
public:
	MsgEnterLobby() {};
	MsgEnterLobby(const char* nick, std::uint8_t version=0)
	{
		for (int i=0;i<16;i++) 
			nickname[i] = nick[i];

		protocolVersion = version;
	};
	char nickname[16];				//16byte,	플레이어의 닉네임.
	std::uint8_t protocolVersion=0;	//1byte,	프로그램 버전.
};

struct MsgReady : public MsgGameEvent
{
	std::uint8_t ready = 0; // 0 = 준비 취소, 1 = 준비 완료
};
// 월드 초기 상태
inline constexpr int BASELINE_MAX_PLAYERS = 3;
struct BaselinePlayer
{
	std::uint32_t playerId = 0;
	float pos[3]{};
	float yaw = 0.0f; // 도 단위. 0도는 +Z 방향
	float hp = 0.0f;
};
struct MsgBaseline : public MsgGameEvent
{
	std::uint32_t m_baselineId = 0;
	std::uint32_t m_terrainSeed = 0;
	std::uint8_t m_playerCount = 0;
	BaselinePlayer m_players[BASELINE_MAX_PLAYERS]{};
};

enum msgEnum_GameState : std::uint8_t
{
	state_null,
	state_gamestart,
	state_gameover,
	state_gameclear
};

class MsgGameStateChange : public MsgGameEvent
//1byte, 게임 시작/게임 오버(전원 사망)/게임 클리어 등의 여부
{
public:
	MsgGameStateChange(msgEnum_GameState desc = state_null) { m_Desc = desc; };
	msgEnum_GameState m_Desc;		//1byte, 이후 관련 enum을 추가 예정
};

enum msgEnum_PlayerAction : std::uint8_t
{
	action_null,
	action_shoot,
	action_jump
};

class MsgActionRequest : public MsgGameEvent
//2byte, 발포/점프 등의 특수 행동의 요청/허가/거부
//enum이 둘 다 16종류 이하로 유지된다면 1byte로 압축 가능
{
public:
	MsgActionRequest(msgEnum_PlayerAction Type=action_null, MsgPermitStatus perm=permit_request) { m_Type = Type; permit = perm; };//permit 설정 없이 보내면 기본적으로 제안으로 전송됨
	std::uint8_t m_Type;		//1byte, 이후 관련 enum으로 바꿔야 함
	std::uint8_t permit;		//1byte
};

class MsgUserInput : public MsgGeneral
//현재 총 5byte, MSG_USERINPUT, 클라->서버. 플레이어의 Input를 전달한다.
{
public:
	MsgUserInput(std::uint32_t seqnum=0,
		std::uint8_t mergedcontrol=0)
	{
		m_SequenceNumber = seqnum;
		m_MergedControl = mergedcontrol;
	};
	std::uint32_t m_SequenceNumber;	//	4byte		입력 순서.
	std::uint8_t m_MergedControl;
	std::uint8_t mergebools(bool f, bool b, bool l, bool r, bool j)
	{
		std::uint8_t mergedControl = 
		(std::uint8_t)(f 
			+ (b * 0x02) 
			+ (l * 0x04) 
			+ (r * 0x08) 
			+ (j * 0x10));
		return mergedControl;
	};
};

class MsgParticle : public MsgGameEvent
//30byte. 크기 줄이는 것 필요?	Server에서 임의로 파티클만을 생성하는 경우가 생길 때, Client에 보낼 이벤트.
{
public:
	MsgParticle() {};
	MsgParticle(float* pos, float* vel, std::uint32_t expiretime, uint8_t type = 0, uint8_t extra = 0)
	{
		for (int i=0;i<3;i++)
		{
			m_Pos[i] = pos[i];
			m_Vel[i] = vel[i];
		}
		m_ExpireTime = expiretime; m_ParticleType = type; m_ExtraInfo = extra;
	};
	float m_Pos[3];						//12바이트		좌표
	float m_Vel[3];						//12바이트		속도
	std::uint32_t m_ExpireTime;			//4바이트		예정된 디스폰 시점
	std::uint8_t m_ParticleType;		//1바이트		파티클 발생 이벤트 타입, enum 필요.
	std::uint8_t m_ExtraInfo;			//1바이트		추가적 정보.
};

class MsgPickedUp : public MsgGameEvent
	//9byte, 아이템 개체을 획득 시 획득한 플레이어의 클라이언트에게 송신. 개체의 타입에 따라 효과가 정해지며 이외엔 삭제 이벤트와 동일하게 작동.
{
public:
	MsgPickedUp() {};
	MsgPickedUp(std::uint32_t id, std::uint32_t time, std::uint8_t type)
	{
		m_Id = id;
		m_Time = time;
		m_Type = type;
	};
	std::uint32_t m_Id;				//4byte, 획득한 아이템 개체의 ID.
	std::uint32_t m_Time;		//4바이트		획득 시점. 제거 필요?
	std::uint8_t m_Type;		//1바이트		아이템 개체의 타입
};

class MsgDelObj : public MsgGameEvent
	//8byte, 개체 하나가 삭제될 때 획득한 플레이어 이외의 모두에게 전송됨. 
{
public:
	std::uint32_t m_Id;				//4byte, 삭제할 개체의 ID.
	std::uint32_t m_Time;		//4byte	개체가 삭제된 시점.
};

class MsgHpChange : public MsgGameEvent
	//9byte, 개체의 체력이 변동될 경우(피해 입음/치유됨) 모든 플레이어에게 전송하여 자신이나 아군의 상태를 업데이트. 사망/부활을 겸함
{
public:
	MsgHpChange() {};
	MsgHpChange(std::uint32_t Id,float Health,bool alive)
	{
		m_Id = Id; m_Health = Health; m_Alive = alive;
	}
	MsgHpChange(std::uint32_t Id, float Health)
	{
		m_Id = Id; m_Health = Health;
		if (Health <= 0) m_Alive = false; else m_Alive=true;
	}
	std::uint32_t m_Id;			//4byte, 변동 있는 대상의 ID.
	float m_Health;		//4byte, 변동 이후 대상의 체력. 체력 변화량이 아님을 유의.
	bool m_Alive;	//1byte, 사망/부활 여부.
};
class MsgExpChange : public MsgGameEvent
	//9byte, 개체의 경험치/레벨이 변동될 경우(피해 입음/치유됨) 모든 플레이어에게 전송하여 자신이나 아군의 상태를 업데이트.
{
public:
	MsgExpChange() { m_Level = 0; };
	MsgExpChange(std::uint32_t id, float exp, std::uint8_t level = 0) { m_Id = id; m_Exp = exp; m_Level = level; };
	std::uint32_t m_Id;			//4byte, 변동 있는 대상의 ID.
	float m_Exp;		//4byte, 변동 이후 대상의 경험치. 경험치 변화량이 아님을 유의.
	std::uint8_t m_Level;		//1byte, 변동 이후 대상의 레벨.
};

class MsgEffect : public MsgGameEvent
	//5byte, 개체가 특수효과를 얻을 경우 종료 시점과 함께 전달.
	//돌진 아이템 효과만을 처리한다면 특수효과 타입은 삭제될 수 있음.
{
public:
	std::uint32_t m_expireTime;	//4byte, 종료 시점.
	std::uint8_t m_effectType;	//1byte, 특수효과 타입?
};

enum MsgEnum_UpgradeChoice : std::uint8_t	//입시 enum, 서버에서 사용하는 enum으로 교체 필요.
{
	upgr_Null,
	upgr_Multishot,
	upgr_Shield,
	upgr_Dash,
	upgr_Attack,
	upgr_Health,
	upgr_Speed
};

class MsgUpgrade : public MsgGameEvent
	//4byte, 플레이어 레벨업 시 강화 옵션 제공.
{
public:
	MsgUpgrade(MsgEnum_UpgradeChoice choice1=upgr_Null, MsgEnum_UpgradeChoice choice2=upgr_Null, MsgEnum_UpgradeChoice choice3=upgr_Null)
	{ Choice[0] = choice1; Choice[1] = choice2; Choice[2] = choice3; };
	MsgEnum_UpgradeChoice Choice[3];	//종류의 개수에 따라 코덱에서 2byte 안에 선택지 3개를 모두 집어넣는 시도를 할 예정.
};

class MsgUpgradeSelect : public MsgGameEvent
	//1byte, 플레이어의 선택지 번호.
	//선택 제한시간은 클라이언트/서버 중 어느 쪽에서 처리 예정?
{
public:
	MsgUpgradeSelect() {};
	MsgUpgradeSelect(std::uint8_t num) { Choice = num; };
	std::uint8_t Choice;
};

//여기서부턴 UDP

class MsgEntityDisp : public MsgGeneral			
//총 25바이트
//MsgEntityDisp를 상속받은 클래스들은 모두 클라이언트에게 보내는 개체의 정보이다.
//UDP 통신 제작 때 추가적인 개체 생성할지 결정 가능할 듯 
{
public:
	MsgEntityDisp()
	{
	};
	MsgEntityDisp(std::uint32_t time, std::uint32_t id, float* pos, float rot, std::uint32_t type)
	{
		m_Time = time;
		m_Id = id;
		for (int i = 0; i < 3; i++) m_Pos[i] = pos[i];
		m_Yaw = rot;
		m_Type = type;
	};
	virtual ~MsgEntityDisp() {};
	std::uint32_t m_Time;				//4바이트		시간
	std::uint32_t m_Id;					//4바이트		개체 ID
	float m_Pos[3];						//12바이트		좌표
	float m_Yaw;						//4바이트		회전방향
	std::uint8_t m_Type;				//1바이트		플레이어/적/보스/투사체/아이템을 총망라하는 개체의 타입, 이후 enum 등으로 바꿀 필요.
};

//개체 일반화 가능할까?
class MsgUnified :public MsgGeneral
{
	std::unordered_map<std::string, std::string> data;
	~MsgUnified()
	{
		data.clear();
	}
	bool add(std::string varname, std::string vardata)
	{
		data.emplace(varname, vardata);
	}
	bool erase(std::string varname)
	{
		if (data.count(varname) > 0) data.erase(varname);
	}
	bool clear()
	{
		data.clear();
	}
	std::string search(std::string varname)
	{
		std::unordered_map<std::string, std::string>::const_iterator result = data.find(varname);
	}
};

class MsgPlayerDisp :public MsgEntityDisp		//현재 총 25byte 서버->클라
{
public:
	MsgPlayerDisp() {};
	MsgPlayerDisp(std::uint32_t time, std::uint32_t id, float* pos, float yaw)
	{

		m_Time = time;
		m_Id = id;
		for (int i = 0; i < 3; i++) m_Pos[i] = pos[i];
		m_Yaw = yaw;
		m_Type = 0;
	};
};

class MsgPose : public MsgGeneral
{
public:
	MsgPose() {};
	MsgPose(float TurretYaw, float TimeNewShoot)
	{
		m_TurretYaw = TurretYaw;
		m_TimeNewShoot = TimeNewShoot;
	};
	float m_TurretYaw;
	float m_TimeNewShoot;				//마지막으로 발사한 시점: 클라이언트에 저장되며, 이를 기반으로 발사 시 모델 변형 계산
	//m_ShieldRot; 회전방패 강화 관련해서 방패의 회전 정도를 전송해야 할지도
};

class MsgMonsterDisp :public MsgEntityDisp					//현재 총 21byte, 아직까진 추가할 만한 정보 없음, 서버->클라
{
public:
	MsgMonsterDisp() {};
	MsgMonsterDisp(std::uint32_t time, std::uint32_t id, float* pos, float yaw, std::uint32_t type=0)
	{
		m_Time = time;
		m_Id = id;
		for (int i = 0; i < 3; i++) m_Pos[i] = pos[i];
		m_Yaw = yaw;
		m_Type = type;
	};
};

class MsgBossDisp :public MsgEntityDisp						//현재 총 21byte, 아직까진 추가할 만한 정보 없음, 서버->클라
{
public:
	MsgBossDisp() {};
	MsgBossDisp(std::uint32_t time, std::uint32_t id, float* pos, float yaw, std::uint32_t type=0)
	{
		m_Time = time;
		m_Id = id;
		for (int i = 0; i < 3; i++) m_Pos[i] = pos[i];
		m_Yaw = yaw;
		m_Type = type;
	};
};

class MsgProjectileDisp :public MsgEntityDisp				//현재 총 21byte, 아직까진 추가할 만한 정보 없음, 서버->클라
{
public:
	MsgProjectileDisp() {};
	MsgProjectileDisp(std::uint32_t time, std::uint32_t id, float* pos, float yaw, std::uint32_t type)
	{
		m_Time = time;
		m_Id = id;
		for (int i = 0; i < 3; i++) m_Pos[i] = pos[i];
		m_Yaw = yaw;
		m_Type = type;
	};
	//m_ExpireTime			예정된 디스폰 시점
};

class MsgDropDisp :public MsgEntityDisp						//현재 총 29byte 서버->클라
{

public:
	MsgDropDisp() {};
	MsgDropDisp(std::uint32_t time, std::uint32_t Expiretime, std::uint32_t id, float* pos, float yaw=0, std::uint32_t type=0)
	{
		m_Time = time;
		m_ExpireTime = Expiretime;
		m_Id = id;
		for (int i = 0; i < 3; i++) m_Pos[i] = pos[i];
		m_Yaw = yaw;
		m_Type = type;
	};
	std::uint32_t m_ExpireTime;		//4바이트		예정된 디스폰 시점
};

class MsgWelcome :public MsgGeneral
{
public:
	MsgWelcome() {};
	MsgWelcome(uint32_t id,uint64_t tok) { m_userId = id, token = tok; };
	MsgWelcome(uint32_t id, uint32_t tok_hi, uint32_t tok_lo) { m_userId = id, token = tok_hi<<32+tok_lo; };
	uint32_t m_userId;
	uint64_t token;
};

class MsgUdpBind :public MsgGeneral
{
public:
	MsgUdpBind() {};
	MsgUdpBind(uint32_t UserId) { m_UserId = UserId; };
	uint32_t m_UserId;
};

#endif