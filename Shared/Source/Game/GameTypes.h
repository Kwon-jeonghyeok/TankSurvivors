#pragma once
#include <cstdint>

// =============================================================================
// GameTypes.h — 서버와 클라이언트가 함께 쓰는 게임 값 형식 (계획서 6장 공용 모듈)
//   - 네트워크(바이트)를 모른다. 코덱은 이 값을 바이트로, 바이트를 이 값으로 바꾼다.
//   - 계획서의 MonsterState·BossState·ProjectileState 등은 해당 기능을 만들 때 여기에 추가한다.
// =============================================================================

constexpr int GAME_MAX_PLAYERS = 3;

// [11/17] 서버 틱 속도 (POSE·몬스터 상태 송신, 클라 입력 송신, 클라 보간 기준이 모두 이 값을 쓴다)
//   계획서 30Hz. 올리려면 몬스터 상태 묶음 전송 이후에 측정하고 바꿀 것 (지금은 몬스터 1마리 = UDP 1패킷)
constexpr int    GAME_TICK_HZ = 30;
constexpr double GAME_TICK_MS = 1000.0 / GAME_TICK_HZ;

// ---- 입력 (InputCmd) : 지금 눌려 있는 키 = 상태 (사건이 아님) -------------------------
enum InputBit : uint8_t
{
	INPUT_FORWARD  = 1 << 0,   // w
	INPUT_BACKWARD = 1 << 1,   // s
	INPUT_LEFT     = 1 << 2,   // a
	INPUT_RIGHT    = 1 << 3,   // d
	INPUT_JUMP     = 1 << 4,   // space
};
constexpr uint8_t INPUT_VALID_MASK = 0x1F;   // 쓰는 5비트

// ---- 플레이어 위치 1명분 (POSE 의 한 항목) -------------------------------------------
struct PlayerPose
{
	int      playerId = 0;
	float    pos[3]{};            // BASELINE 과 같은 좌표계
	float    yaw = 0.0f;          // 도 단위, 0도 = +Z
	uint32_t lastInputSeq = 0;    // 서버가 마지막으로 반영한 이 플레이어의 INPUT seq
};

// ---- 한 시점의 플레이어 위치 묶음 (POSE 1개 = 이것 1개) -------------------------------
struct PoseSnapshot
{
	uint32_t   serverTick = 0;
	int        count = 0;
	PlayerPose players[GAME_MAX_PLAYERS]{};
};

// One snapshot contains the shields of every player at the same server tick.
constexpr int GAME_MAX_SHIELDS_PER_PLAYER = 4;
constexpr int GAME_MAX_SHIELDS = GAME_MAX_PLAYERS * GAME_MAX_SHIELDS_PER_PLAYER;

struct ShieldPose
{
	std::uint32_t ownerPlayerId = 0;
	std::uint8_t shieldIndex = 0;
	float pos[3]{};
	float yaw = 0.0f;            // Degrees around +Y, 0 degrees = +Z.
};

struct ShieldSnapshot
{
	std::uint32_t serverTick = 0;
	int count = 0;
	ShieldPose shields[GAME_MAX_SHIELDS]{};
};

// ---- 몬스터 상태 1마리분 -------------------------------------------------------------
enum class MonsterType : std::uint8_t
{
	Melee,
	Ranged,
	HeavyMelee,
	Dash
};

enum class DashPhase : std::uint8_t
{
	None = 0,
	Windup,
	Dashing,
	Recovery
};

struct MonsterPose
{
	std::uint32_t monsterId = 0;
	std::uint32_t serverTick = 0;
	std::uint8_t type = 0;
	float pos[3]{};
	float yaw = 0.0f;
	DashPhase dashPhase = DashPhase::None;
};

struct BossPose
{
	std::uint32_t bossId = 0;
	std::uint32_t serverTick = 0;
	float pos[3]{};
	float yaw = 0.0f;
	float size = 1.0f;
};

// ---- 전투·생성·삭제 사건 (계획서 GameEvent, 11/15 권정혁) ------------------------------
//   - 서버 ServerWorld 가 틱마다 모아서 TCP msg_CombatEvent 로 묶어 보낸다 (반드시 도착해야 하는 사건)
//   - 위치처럼 계속 바뀌는 "상태"는 UDP, 한 번 일어나는 "사건"은 이 이벤트로 보낸다
enum class CombatEventKind : std::uint8_t
{
	None = 0,
	MonsterSpawn,    // target=몬스터 ID, pos=생성 위치, value=MonsterType
	BossSpawn,        // target=보스 ID, pos=생성 위치, bossSpawn=크기·현재/최대 HP
	Fire,            // source=쏜 playerId, target=표적 몬스터 ID, projectileId, pos=발사 위치, value=포탄 속도
	MonsterHit,      // source=쏜 playerId, target=몬스터 ID, projectileId, pos=명중 위치, value=남은 HP
	MonsterKill,     // source=처치한 playerId, target=몬스터 ID, pos=위치 → 클라는 몬스터 삭제 + 처치 효과
	PlayerHit,       // source=공격한 몬스터 ID, target=playerId, pos=위치, value=남은 HP
	PlayerDead,      // target=playerId, pos=위치
	Despawn,          // targetType 의 개체를 효과 없이 삭제 (포탄 소멸, 판 정리 등). target=ID
	EnemyFire,        // sourceId=몬스터 ID, projectileId=탄 ID, pos=발사 위치, value=탄 종류 ([11/24] 0 일반, 1 얼음탄)
		// ---- 경험치 (11/17 권정혁) ----
	DropSpawn,       // targetType=Drop, target=경험치구 ID, source=처치된 몬스터 ID, value=경험치량, pos=구슬 위치
	DropPickup,      // targetType=Drop, target=경험치구 ID, source=획득한 playerId, value=경험치량 → 전 클라에서 구슬 삭제
	PlayerXp,         // targetType=Player, target=playerId, value=누적 경험치, source=레벨 (1~10)
		// ---- 증강 (11/18 신승민) ----
	PlayerSelection,	//targetType=Player, target=playerId, value=증강선택의 레벨 - 선택지 3개의 복합값
	PlayerUpgrade,		//targetType=Player, target=playerId, value=증강선택의 레벨 - 선택지의 복합값
		// ---- [11/20] 상태 표시 (권정혁) : 값이 바뀐 틱에만 보낸다 ----
	PlayerHp,           // targetType=Player, target=playerId, value=현재 HP, sourceId=최대 HP (체력 강화로 최대 HP 가 바뀔 때)
	PlayerDash,          // targetType=Player, target=playerId, value=남은 대시 충전 수, sourceId=최대 충전 수 (사용·회복·대시 증강 때)
		// ---- 아이템 (11/21 신승민) ----
	ItemSpawn,			// targetType=Item, target=아이템 ID, source=처치된 몬스터 ID, value=아이템 종류, pos=아이템 위치
	ItemPickup,			// targetType=Item, target=아이템 ID, source=획득한 playerId, value=아이템 종류 → 전 클라에서 아이템 삭제
	PlayerHeal,			// targetType=Player, target=playerId, source=치유를 발동시킨 플레이어 ID, value=현재 HP
	PlayerRevive,		// targetType=Player, target=playerId, value=현재 HP
	PlayerBuff,			// targetType=Player, target=playerId, value=버프 지속시간

	CageSpawn,           // target=Cage ID, source=Boss ID, pos=중심, value=지속 시간, cageSpawn=대상·크기
	BossHp,             // target=보스 ID, value=현재 HP, bossHp=최대 HP
		// ---- [11/24] 빙결 표시 (권정혁) ----
	PlayerFreeze,       // targetType=Player, target=playerId, source=얼음탄을 쏜 보스 ID, value=빙결 시간(초), pos=탱크 위치
		// ---- [11/27] 결과 통계 (권정혁) : 판이 끝날 때 GAME_STATE_CHANGE(결과) 바로 앞에 플레이어마다 1개 ----
	PlayerResult,       // targetType=Player, target=playerId, value=판 진행 시간(초), playerResult=처치·경험치·레벨 등
		// ---- [11/30] 재접속 따라잡기 (권정혁) : 다시 들어온 사람에게만, 게임 시작 통지 바로 뒤에 ----
	RoundClock,         // value=판 진행 시간(초) → 클라 타이머·하늘·보스 시간 맞춤
	PlayerUpgradeLevels // targetType=Player, target=playerId, value=증강 단계 6개 (단계마다 3비트, 멀티샷이 가장 낮은 자리)
};

// [11/20] 코덱이 받는 마지막 사건 종류. 사건 종류를 끝에 추가하면 이것도 같이 바꾼다 (EventCodec 의 "모르는 종류" 검사)
constexpr CombatEventKind COMBAT_EVENT_KIND_LAST = CombatEventKind::PlayerUpgradeLevels;   // [11/30]

// BossSpawn에만 덧붙이는 생성 정보. 기본 사건의 ID·틱·위치와 함께 사용한다.
struct BossSpawnData
{
	float size = 1.0f;
	float hp = 0.0f;
	float maxHp = 0.0f;
};

// CageSpawn의 추가 본문. 위치는 기본 pos, 지속 시간은 value에 담는다.
struct CageSpawnData
{
	std::uint32_t targetPlayerId = 0;
	float size[3]{}; // 전체 폭·높이·깊이
};

// BossHp의 추가 본문. 현재 HP는 기본 value에 담는다.
struct BossHpData
{
	float maxHp = 0.0f;
};

// [11/27] PlayerResult의 추가 본문. 서버가 판 동안 사건으로 센 플레이어별 기록 (결과 화면 표시용)
struct PlayerResultData
{
	std::uint32_t kills = 0;        // 처치한 몬스터 수 (MonsterKill 의 sourceId)
	std::uint32_t xp = 0;           // 마지막 누적 경험치 (PlayerXp 의 value)
	std::uint32_t orbs = 0;         // 주운 경험치구 수 (DropPickup)
	std::uint8_t  level = 1;        // 마지막 레벨 (PlayerXp 의 sourceId)
	std::uint8_t  deaths = 0;       // 사망 횟수 (PlayerDead)
	std::uint8_t  items = 0;        // 주운 아이템 수 (ItemPickup)
	float         damageTaken = 0;  // 받은 피해 합 (PlayerHit 직전 HP - 남은 HP)
};

struct CombatEvent
{
	CombatEventKind kind = CombatEventKind::None;
	std::uint8_t    targetType = 0;      // 대상 분류: EntityType (Codec/Protocol.h) 값. 플레이어와 몬스터 ID 가 겹치므로 필요
	std::uint32_t   serverTick = 0;      // 사건이 일어난 서버 틱
	std::uint32_t   sourceId = 0;        // 일으킨 쪽 (playerId 또는 몬스터 ID, 없으면 0)
	std::uint32_t   targetId = 0;        // 대상 ID
	std::uint32_t   projectileId = 0;    // 포탄 사건이면 포탄 ID, 아니면 0
	float           value = 0.0f;        // 종류별 값 (남은 HP, 속도, 몬스터 종류)
	float           pos[3]{};            // 사건 위치
	BossSpawnData   bossSpawn{};         // BossSpawn일 때만 직렬화
	CageSpawnData   cageSpawn{};         // CageSpawn일 때만 직렬화
	BossHpData      bossHp{};            // BossHp일 때만 직렬화
	PlayerResultData playerResult{};     // [11/27] PlayerResult일 때만 직렬화
};

enum UpgradeType : std::uint8_t
{
	upgr_Null,
	upgr_Multishot,
	upgr_Shield,
	upgr_Dash,
	upgr_Attack,
	upgr_Health,
	upgr_Speed
};

enum ItemType : std::uint8_t
{
	Item_null,
	item_heal,		//획득 대상 치유
	item_revive,	//무작위 사망자 부활 혹은 전체 치유.
	item_star,		//잠시 동안 무적, 이동속도 증가, 접촉 피해(얼마로?)
	item_invalid	//편의상 만듬. 사용 불가, enum의 마지막에 둘 것.
};