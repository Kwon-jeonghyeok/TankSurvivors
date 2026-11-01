/*
* 임시로 만들어놓은 코덱용 클래스들.
* 
* 이후 서버/클라이언트에서 사용하는 클래스에 맞게 수정하거나,
* 서로 변환하는 함수를 추가하거나,
* 입력값을 해당 클래스의 것으로 대체 등 예정.
*/

#ifndef INCLUDE_CSTDINT
#include <cstdint>		//cstdint 관련 오류 생길 시 확인 
#define INCLUDE_CSTDINT
#endif
#ifndef INCLUDE_CSTDDEF
#include <cstddef>		//cstddef 관련 오류 생길 시 확인 
#define INCLUDE_CSTDDEF
#endif

enum MessageType{
msg_InputCmd, msg_PlayerState, msg_MonsterState, msg_BossState, msg_ProjectileState, msg_DropState, msg_GameEvent
};

struct MesssageHeaderFront				//현재 총 8byte, 공용 사용
{
	MessageType pType;				//4byte
	std::uint32_t pOtherTime;		//4byte			변수 이름 편의에 따라 바꿔야 함
	//int pMsgLen;					//4byte			pType에 따라 MessageHeaderFront 직후 제공하는 추가 정보로 크기 별도로 계산
};

struct SceneHeader	//현재 총 8byte, 서버->클라, 플레이어/보스/적/투사체(/아이템)은 배열의 형태로 전달 예정.
{
	std::int8_t playerNum;
	std::int8_t bossNum;
	std::int16_t enemyNum;
	std::int16_t projectileNum;
	std::int16_t dropNum;		//당장은 경험치 구슬 외의 특수 아이템만을 보여준다고 가정하고, 만일을 대비해 넣어둘 예정. 추후 제거될 가능성 높음
};

struct MsgUserInput						//현재 총 5byte 클라->서버
{
	std::uint32_t pSequenceNumber;	//	4byte		입력 순서.
	std::byte keys[1];				//	1byte		전후좌우/점프 입력 여부당 1비트로 총 5비트만 사용 중. 산술연산 지원하지 않으니 비트 연산자만 사용할 것.	
};

struct MsgPlayerDisp					//현재 총 20byte 서버->클라
{
	std::uint32_t pId;				//4바이트
	float pPos[3];					//12바이트		플레이어 좌표
	float pRot;						//4바이트
	float pTurretRot;				//4바이트		플레이어 터렛의 회전방향
	//이외에 회전방패 강화 관련해서 방패의 회전 정도를 전송해야 할지도
};

struct MsgMonsterDisp					//현재 총 16바이트 서버->클라
{
	std::uint32_t pId;				//4바이트		ID
	std::uint8_t pType;				//1바이트		종류, 이후 enum으로 바꿀 필요.
	float pPos[3];					//12바이트		좌표
	float pRot;						//4바이트		회전방향
};

struct MsgBossDisp
{
	std::uint32_t pId;				//4바이트		ID
	float pPos[3];					//12바이트		좌표
	float pRot;						//4바이트		회전방향
};

struct MsgProjectileDisp
{
	std::uint32_t pId;				//4바이트		ID
	float pPos[3];					//12바이트		좌표
	float pRot;						//4바이트		회전방향
	std::uint32_t pExpireTime;		//4바이트		예정된 디스폰 시점
};

struct MsgDropState
{
	std::uint32_t pId;				//4바이트		ID
	std::uint8_t pType;				//1바이트		타입, 이후 enum으로 바꿀 필요.
	std::uint32_t pExpireTime;		//4바이트		예정된 디스폰 시점
	float pPos[3];					//12바이트		좌표
};
struct MsgGameEvent
{
	std::uint8_t pType;				//1바이트		타입, 이후 enum으로 바꿀 필요.

};