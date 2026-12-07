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
#include <cstdint>

#include "Game/GameTypes.h"

#pragma once

// 현재 코드가 사용하는 통신 규약 버전
// 메시지 형식이나 전송·처리 규칙이 달라지면 교체
inline constexpr std::uint8_t PROTOCOL_VERSION = 9;   // 미사용 메시지 삭제 및 메시지 열거 순서 변경

enum MessageType : std::uint16_t
{
	// TcpFrame.h의 고정 MSG_*와 통신 방향이 충돌하지 않도록 첫 네 항목의 순서를 유지한다.
	msg_Hello,                       // TCP 클라 -> 서버: 이름과 버전
	msg_Ping,                        // TCP 클라 -> 서버: 연결 확인
	msg_Pong,                        // TCP 서버 -> 클라: 송신 시각 반환
	msg_UpgradeSelect,               // TCP 클라 -> 서버: 증강 선택

	msg_Gamestatechange,             // TCP 서버 -> 클라: 게임 시작과 결과
	msg_ActionRequest,               // TCP 클라 요청 / 서버 거절: 발사와 대시

	msg_UserInput,                   // UDP 클라 -> 서버: 이동과 점프 입력
	msg_PlayerPose,                  // UDP 서버 -> 클라: 플레이어 위치
	msg_MonsterState,
	msg_BossState,
	msg_ProjectileState,
	msg_ShieldState,

	msg_Welcome,                     // TCP 서버 -> 클라: ID와 토큰
	msg_UdpBind,                     // UDP 클라 -> 서버: 주소 등록 요청
	msg_UdpBindAck,                  // UDP 서버 -> 클라: 양방향 연결 확인
	msg_Ready,                       // TCP 클라 -> 서버: 준비, 혼자 플레이, 재접속
	msg_Baseline,                    // TCP 서버 -> 클라: 초기 상태
	msg_BaselineAck,                 // TCP 클라 -> 서버: 초기 상태 적용 완료
	msg_CombatEvent,                 // TCP 서버 -> 클라: 전투와 상태 변경 사건 묶음
	msg_LobbyState,                  // TCP 서버 -> 클라: 참가자 목록과 상태
	msg_Error                       // TCP 서버 -> 클라: 요청 거절 사유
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

// HELLO 거절 사유. DuplicateName은 연결을 유지하고, 나머지는 ERROR 전송 후 연결을 종료한다.
enum class MsgErrorCode : std::uint8_t
{
    None = 0,
    DuplicateName = 1,		// 중복된 닉네임을 입력했을 때
    VersionMismatch = 2,	// 서버와 클라이언트의 프로토콜 버전이 다를 때
    LobbyFull = 3,			// 로비가 가득 찼을 때
    InvalidName = 4,		// 서버의 빈 이름 검사 (이미 클라에서 먼저 검사를 하고 있긴함.)
    InternalError = 5,		// 서버에서 토큰 생성에 실패했을 때
    InvalidSession = 6		// 해당 클라이언트 ID 의 세션이 없거나 connected 가 아닐 때
};

inline constexpr int ERROR_PAYLOAD_SIZE = 1;

struct MsgError : public MsgGameEvent
{
    MsgErrorCode code = MsgErrorCode::None;
};

// [11/30] 단절 감지 (계획서: PING 1초, 시간 초과 시 끊음)
//   클라가 TCP 로 PING(본문 4바이트 = 보낸 시각 ms)을 1초마다, 서버는 같은 본문으로 PONG 응답 → 클라가 왕복 시간 측정
//   서로 PING_TIMEOUT_MS 동안 TCP 로 아무것도 못 받으면 연결이 끊긴 것으로 보고 정리한다 (재접속 흐름으로 이어짐)
inline constexpr int PING_INTERVAL_MS = 1000;
inline constexpr int PING_TIMEOUT_MS  = 5000;
inline constexpr int PING_PAYLOAD_LEN = 4;

// [11/30] READY 값: 로비 준비 토글에 더해 '혼자 플레이'(서버 1인 판 바로 시작)
inline constexpr std::uint8_t READY_CANCEL = 0;   // 준비 취소
inline constexpr std::uint8_t READY_ON     = 1;   // 준비 완료 (2~3명 전원 준비 시 출격)
inline constexpr std::uint8_t READY_SOLO   = 2;   // 혼자 시작: 보낸 사람 1명으로 바로 판을 연다
inline constexpr std::uint8_t READY_REJOIN = 3;   // [11/30] 재접속: 진행 중인 판의 내 탱크로 돌아간다
inline constexpr std::uint8_t READY_MAX    = READY_REJOIN;

struct MsgReady : public MsgGameEvent
{
	std::uint8_t ready = 0; // READY_CANCEL / READY_ON / READY_SOLO
};
// 월드 초기 상태
inline constexpr int BASELINE_MAX_PLAYERS = 3;
inline constexpr int BASELINE_HEADER_SIZE = 13; // baselineId + terrainSeed + startServerTick + playerCount
inline constexpr int BASELINE_PLAYER_SIZE = 24;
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
	std::uint32_t m_startServerTick = 0; // 이 틱보다 오래된 UDP는 이전 판의 상태로 거절한다.
	std::uint8_t m_playerCount = 0;
	BaselinePlayer m_players[BASELINE_MAX_PLAYERS]{};
};
struct MsgBaselineAck : public MsgGameEvent
{
	std::uint32_t m_baselineId = 0;
};

enum msgEnum_GameState : std::uint8_t
{
	state_null,
	state_gamestart,
	state_gameover,
	state_gameclear,
	state_rejoinable,		// [11/30] 서버→클라: 진행 중인 판에 재접속할 수 있음 (로비 '재접속' 버튼)
	state_rejoin_closed		// [11/30] 서버→클라: 그 판이 끝나 재접속할 수 없음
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
	action_jump,
	action_dash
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



class MsgUpgradeSelect : public MsgGameEvent
	//6byte, 플레이어의 선택지 번호.
	//선택 제한시간은 클라이언트/서버 중 어느 쪽에서 처리 예정?
{
public:
	MsgUpgradeSelect(std::uint32_t id = 0, std::uint8_t level=0, std::uint8_t num=0, std::uint8_t type=0) { this->id = id; ulevel = level; Choice = num; Type = type; };
	std::uint32_t id;
	std::uint8_t ulevel;
	std::uint8_t Choice;
	std::uint8_t Type;
};

//여기서부턴 UDP

enum class EntityType : std::uint8_t
{
	Player,
	Monster,
	Boss,
	Projectile,
	Drop,
	Item,
	Cage
};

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
	EntityType m_Type;					//1바이트		플레이어/적/보스/투사체/아이템을 총망라하는 개체의 타입, 이후 enum 등으로 바꿀 필요. -> 변경 완
};

constexpr int MONSTER_STATE_PAYLOAD_SIZE = 27;

class MsgMonsterDisp : public MsgEntityDisp					//현재 총 27byte 서버->클라
{
public:
	MonsterType m_MonsterType = MonsterType::Melee;
	DashPhase m_DashPhase = DashPhase::None;
};

// [u32 tick][u32 bossId][f32 x/y/z][f32 yaw][u8 EntityType][f32 size]
constexpr int BOSS_STATE_PAYLOAD_SIZE = 29;

class MsgBossDisp : public MsgEntityDisp // 서버 → 클라이언트, 본문 29바이트
{
public:
    float m_Size = 1.0f;
};

class MsgProjectileDisp :public MsgEntityDisp				//현재 총 21byte, 아직까진 추가할 만한 정보 없음, 서버->클라
{
};

#endif