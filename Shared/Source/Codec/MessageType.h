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
*/

#include <stack>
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
msg_InputCmd, msg_PlayerState, msg_MonsterState, msg_BossState, msg_ProjectileState, msg_DropState, msg_GameEvent
};

struct MessageStruct
{
	MsgHeaderFront headerA;
	MsgMain Main;
};

struct MsgHeaderFront				//현재 총 8byte, 공용 사용
{
	MessageType pType;				//4byte
	std::uint32_t pOtherTime;		//4byte			변수 이름 편의에 따라 바꿔야 함
	//int pMsgLen;					//4byte			pType에 따라 MessageHeaderFront 직후 제공하는 추가 정보로 크기 별도로 계산
};

struct MsgMain{};

struct MsgSceneScreenshot: public MsgMain	//현재 총 8byte, 서버->클라, 플레이어/보스/적/투사체(/아이템)은 배열의 형태로 전달 예정.
{
	std::uint8_t playerNum;
	std::uint8_t bossNum;
	std::uint16_t enemyNum;
	std::uint16_t projectileNum;
	std::uint16_t dropNum;		//당장은 경험치 구슬 외의 특수 아이템만을 보여준다고 가정하고, 만일을 대비해 넣어둘 예정. 추후 제거될 가능성 높음
	std::stack<MsgEntityDisp> entityList;	//codex로 생성 시 반드시 playerNum~dropNum의 합이 entityList의 길이와 일치해야 함.
	//stack를 굳이 사용하는 이유는 없고, queue 사용 시 생각하지 않고 짜면 최적화 이슈가 생겨서 그럼.
};

struct MsgUserInput : public MsgMain				//현재 총 26byte 클라->서버
{
	std::uint32_t pSequenceNumber;	//	4byte		입력 순서.
	std::byte keys[1];				//	1byte		전후좌우/점프 입력 여부당 1비트로 총 5비트만 사용 중. 산술연산 지원하지 않으니 비트 연산자만 사용할 것.	
};

//MsgEntityDisp와 그 자식들은 Codec에 직접 입력되지 않음
struct MsgEntityDisp				//총 21바이트
{
	std::uint32_t pId;				//4바이트
	float pPos[3];					//12바이트		좌표
	float pRot;						//4바이트		회전방향
	std::uint8_t pType;				//1바이트		플레이어/적/보스/투사체/아이템을 총망라하는 개체의 타입, 이후 enum 등으로 바꿀 필요.
};
//codec 인코딩 과정에선 필요없는 정보를 굳이 같이 보내지는 않을 예정

struct MsgPlayerDisp:public MsgEntityDisp		//현재 총 25byte 서버->클라
{
	float pTurretRot;				//4바이트		플레이어 터렛의 회전방향
	//이외에 회전방패 강화 관련해서 방패의 회전 정도를 전송해야 할지도
};

struct MsgMonsterDisp :public MsgEntityDisp					//현재 총 21byte, 아직까진 추가할 만한 정보 없음, 서버->클라
{
};

struct MsgBossDisp :public MsgEntityDisp						//현재 총 21byte, 아직까진 추가할 만한 정보 없음, 서버->클라
{
};

struct MsgProjectileDisp :public MsgEntityDisp				//현재 총 28byte 서버->클라
{
	std::uint32_t pExpireTime;		//4바이트		예정된 디스폰 시점
};

struct MsgDropDisp :public MsgEntityDisp						//현재 총 25byte 서버->클라
{
	std::uint32_t pExpireTime;		//4바이트		예정된 디스폰 시점
};

struct MsgGameEvent : public MsgMain	//현재 그 자체로썬 1byte
{
	std::uint8_t pType;				//1바이트		이벤트 타입
};

struct MsgParticle : public MsgGameEvent	//30byte. 크기 줄이는 것 필요?
{
	float pPos[3];					//12바이트		좌표
	float pVel[3];					//12바이트		속도
	//std::uint32_t pSpawnTime;		//생성된 시점, MsgHeaderFront의 pOtherTime과 중복되어 제거됨.
	std::uint32_t pExpireTime;		//4바이트		예정된 디스폰 시점
	std::uint8_t pType;				//1바이트		파티클 타입. 이벤트 타입과 합치는 것 고려.
	std::uint8_t extraInfo;			//1바이트		추가적 정보.
};

struct MsginLobby : public MsgGameEvent
{
	//Type으로 전부 처리될 듯?
};

struct MsgPickUp : public MsgGameEvent	//6byte, 개체를 획득 시 획득한 플레이어의 클라이언트에게 송신.
{
	std::uint32_t pId;				//4byte, 획득한 개체의 ID.
	std::uint8_t pType;				//1byte, 획득한 개체의 종류.
};

struct MsgDelObj : public MsgGameEvent //5byte, 개체 하나가 삭제될 때 획득한 플레이어 이외의 모두에게 전송됨.
{
	std::uint32_t pId;				//4byte, 삭제할 개체의 ID.
};

struct MsgEnterLobby : public MsgGameEvent //5byte, 개체 하나가 삭제될 때 실행.
{
	char nickname[16];				//16byte, 플레이어의 닉네임.
	//미래에 추가 필요...
};

struct PlayerStatusChange : public MsgGameEvent	//14byte, 개체의 체력/경험치가 변동될 경우(피해 입음/치유됨) 실행. 사망/부활/버프 등을 겸함
{
	std::uint32_t pId;			//4byte, 변동 있는 대상의 ID.
	float Health;		//4byte, 변동 이후 대상의 체력. 체력 변화량이 아님을 유의.
	float Exp;		//4byte, 변동 이후 대상의 경험치. 변화량이 아님을 유의.
	std::uint8_t extraBools;	//1byte, 전체 치유/부활/돌진 등을 여기의 값으로 처리할 예정.
};

struct PlayerUpgrade : public MsgGameEvent
{
	std::uint8_t Choice[3];	//코덱에선 1~2byte 안에 선택지 3개를 모두 집어넣을 예정
};

struct PlayerSelect : public MsgGameEvent
{
	//MsgGameEvent의 pType가 결정에 대한 정보를 내포.
};

struct GameStatusChange : public MsgGameEvent
{
	//MsgGameEvent의 pType가 결정에 대한 정보를 내포.
};