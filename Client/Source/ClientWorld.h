#pragma once
#include <cstdint>
#include <vector>
#include <unordered_map>
#include <unordered_set>
#include <array>
#include <memory>
#include <optional>
#include "Monster.h"
#include "Boss.h"
#include "RangedBullet.h"
#include "Shield.h"
#include "Cage.h"
#include "Game/Terrain.h"
#include "SnapshotBuffer.h"     // [11/17] 서버 틱 기준 보간
#include "Game/GameTypes.h"     // PoseSnapshot, PlayerPose
#include "Codec/EventCodec.h"    // LobbyPlayerInfo

// =============================================================================
// ClientWorld — 클라가 알고 있는 "이번 판" 상태 (메인 스레드 전용)
//   - 소켓·바이트·보관함을 모른다. ClientNet 이 디코딩한 값만 함수 인자로 받는다.
//   - 서버의 ServerWorld 와 짝: 서버가 계산한 결과를 받아 화면에 보여 줄 준비를 한다.
// =============================================================================

struct MsgBaseline;          // Codec/Protocol.h

// 서버가 확정한 한 시점의 위치
struct PoseSample
{
	std::uint32_t serverTick = 0;
	float pos[3]{};
	float yaw = 0.0f;
	double        recvMs = 0.0;    // 이 POSE 를 받은 시각 (NetNowMs). 0 = 시작 위치(BASELINE). 로그·측정용
};

// PoseSnapshot (POSE 1개 분량) 은 Shared/Game/GameTypes.h 에 정의 — 서버와 같은 형식을 쓴다

// 이번 판 플레이어 1명 (나 포함)
struct WorldPlayer
{
	int           playerId = 0;
	bool          isLocal = false;     // WELCOME 으로 받은 내 ID 와 같으면 true
	PoseSample    latest;              // 최신 POSE (로그용)
	interp::SnapshotBuffer poses;      // [11/17] 최근 POSE 8개 (서버 틱 기준 보간)
	float         renderPos[3]{};      // Interpolate 결과: 이번 프레임에 그릴 위치
	float         renderYaw = 0.0f;    // Interpolate 결과: 이번 프레임에 그릴 방향 (도, 0~360)
	std::uint32_t lastInputSeq = 0;    // 서버가 반영한 내 입력 (왕복 확인용)
	float         hp = 0.0f;               // BASELINE 시작 HP → PlayerHit 사건으로 갱신
	bool          alive = true;            // PlayerDead 사건으로 false
	int           xp = 0;                  // [11/17] 누적 경험치 (PlayerXp 사건, 서버 값 그대로)
	int           level = 1;               // [11/17] 1 ~ GAME_MAX_LEVEL
	float         maxHp = 100.0f;          // [11/20] 최대 HP (BASELINE 시작 HP → PlayerHp 사건으로 갱신)
	int           dashCharges = 0;         // [11/20] 남은 대시 충전 수 (PlayerDash 사건)
	int           dashMaxCharges = 0;      // [11/20] 최대 대시 충전 수 (대시 증강 전에는 0)
};

// [11/17] 경험치구 1개. 정적 드롭이라 생성 사건(DropSpawn)의 위치에 그대로 있다 (UDP 위치 없음)
struct XpOrb
{
	std::array<float, 3> pos{};
	int                  xp = 0;
	std::uint64_t        spawnMs = 0;      // 생긴 시각 (둥둥 뜨는 위상을 구슬마다 다르게)
};

struct ItemDrop
{
	std::array<float, 3> pos{};
	ItemType			 type=ItemType::Item_null;
	std::uint64_t        spawnMs = 0;
};

class ClientWorld
{
public:
	void SetLocalPlayerId(int playerId);              // WELCOME
	void ApplyInitialState(const MsgBaseline& baseline);   // 이번 판 플레이어 목록 확정
	// [11/17] recvMs = UDP 스레드가 받은 순간 (UdpEvent::recvMs, NetNowMs 기준). 서버 시계 추정에 쓴다
	bool ApplyPose(const PoseSnapshot& snap, double recvMs);   // POSE 반영. 무시했으면 false
	// [11/17] 몬스터·원거리 탄은 서버 틱만 쓴다 (서버 시계는 POSE 로만 맞춤)
	bool ApplyMonsterPose(const MonsterPose& pose);
	void ApplyProjectilePose(std::uint32_t projectileId, std::uint32_t serverTick,
		const std::array<float, 3>& pos);
	void ApplyShieldSnapshot(const ShieldSnapshot& snapshot);
	// TCP로 생성된 보스와 ID가 같을 때만 최신 UDP 상태를 반영한다.
	bool ApplyBossPose(const BossPose& pose);
	// [11/21] starbuff
	void StarBuffUpdate(uint32_t serverTick);
	// [11/15] 전투·생성·삭제 사건 반영 (TCP msg_CombatEvent). 화면 효과용으로 TakeCombatEvents 에도 쌓는다
	void ApplyCombatEvent(const CombatEvent& e);
	void TakeCombatEvents(std::vector<CombatEvent>& out);   // ClientApp 이 매 프레임 꺼내 연출(포탄·반동·파티클)

	// [11/15] 로비 참가자 목록 (msg_LobbyState). 판 진행 중에도 유지
	void SetLobby(const std::vector<LobbyPlayerInfo>& players) { m_lobby = players; }
	const std::vector<LobbyPlayerInfo>& GetLobby() const { return m_lobby; }
	// [11/17] 서버 틱 기준 보간: RENDER_DELAY_MS 전 시점을 그린다 → renderPos·renderYaw, 몬스터·원거리 탄 화면 위치
	void Interpolate();
	void Clear();                                     // 연결 끊김·판 종료

	const Terrain& GetTerrain() const { return m_terrain; }
	bool HasRound() const { return m_baselineId != 0; }
	const WorldPlayer* FindPlayer(int playerId) const;
	const WorldPlayer* FindLocalPlayer() const { return FindPlayer(m_localPlayerId); }   // 나 (없으면 nullptr)
	int GetLocalPlayerId() const { return m_localPlayerId; }
	const Monster* FindMonster(std::uint32_t monsterId) const;
	const Boss* GetBoss() const { return m_boss.get(); }
	const WorldCage* GetCage() const { return m_cage.cageId != 0 ? &m_cage : nullptr; }
	const std::vector<WorldPlayer>& GetPlayers() const { return m_players; }   // ClientApp 이 화면 탱크와 맞출 때
	const std::unordered_map<std::uint32_t, RangedBullet>& GetRangedBullets() const { return m_rangedBullets; }
	const std::unordered_map<std::uint64_t, Shield>& GetShields() const { return m_shields; }
	const std::unordered_map<std::uint32_t, Monster>& GetMonsters() const { return m_monsters; }
	const std::unordered_map<std::uint32_t, XpOrb>& GetXpOrbs() const { return m_xpOrbs; }   // [11/17]
	const std::unordered_map<std::uint32_t, ItemDrop>& GetItems() const { return m_items; }   // [11/17]
	const std::unordered_map<std::uint32_t, bool>& GetStarbuff() const { return m_starbuff; }   // [11/21]
	bool IsPlayerFrozen(std::uint32_t playerId) const;   // [11/24] PlayerFreeze 로 받은 빙결 시간이 아직 남았는지
	// [11/27] 결과 통계 (PlayerResult, 결과 통지 직전에 도착). 없으면 nullptr
	const PlayerResultData* FindResult(int playerId) const;
	float GetResultSeconds() const { return m_resultSeconds; }   // 판 진행 시간 (서버 기준 팀 시간)
	void LogPlayers() const;                          // 시험용 (p 키)
	void LogMonsters() const;						  // 시험용 (m 키)

	// [11/17] ClientApp 이 갱신·그리기·화면 교체에 걸린 시간을 알려 줌 ([프레임] 로그에 최대값 표시)
	void NoteFrameCost(double updateMs, double drawMs)
	{
		if (updateMs > m_stats.maxUpdateMs) m_stats.maxUpdateMs = updateMs;
		if (drawMs > m_stats.maxDrawMs) m_stats.maxDrawMs = drawMs;
	}
	void NoteSwapCost(double swapMs) { if (swapMs > m_stats.maxSwapMs) m_stats.maxSwapMs = swapMs; }

private:
	// 새 BASELINE 적용 후 늦게 도착한 이전 판 UDP를 거절한다.
	bool IsCurrentRoundTick(std::uint32_t serverTick) const;
	WorldPlayer* FindPlayerMutable(int playerId);

	Terrain m_terrain; // 이번 판의 지형 데이터
	int                      m_localPlayerId = 0;
	std::uint32_t            m_roundStartTick = 0;  // BASELINE이 알려준 이번 판의 첫 틱
	std::uint32_t            m_baselineId = 0;      // 0 = 아직 BASELINE 없음
	std::uint32_t            m_lastServerTick = 0;  // 이보다 오래된 스냅샷은 무시
	std::vector<WorldPlayer> m_players;             // 최대 3명
	std::unordered_map<std::uint32_t, Monster> m_monsters;
	std::unique_ptr<Boss> m_boss; // TCP BossSpawn을 받으면 생성한다.
	WorldCage m_cage{};
	std::unordered_map<std::uint32_t, RangedBullet> m_rangedBullets;
	std::unordered_map<std::uint64_t, Shield> m_shields;
	std::optional<std::uint32_t> m_lastShieldTick;

	// [11/15] 삭제된 몬스터 ID. 삭제(TCP) 직전에 보낸 UDP 상태가 늦게 와도 다시 만들지 않기 위함 (판이 바뀌면 비움)
	std::unordered_set<std::uint32_t> m_removedMonsterIds;
	// [11/17] 경험치구 (dropId → 구슬)와 이미 주워진 구슬 ID (판이 바뀌면 비움)
	std::unordered_map<std::uint32_t, XpOrb> m_xpOrbs;
	std::unordered_set<std::uint32_t>        m_removedDropIds;
	// [11/21] 아이템과 이미 주워진 아이템 ID
	std::unordered_map<std::uint32_t, ItemDrop> m_items;
	std::unordered_set<std::uint32_t>        m_removedItemIds;

	std::unordered_map<std::uint32_t, bool> m_starbuff;
	std::unordered_map<std::uint32_t, PlayerResultData> m_results;   // [11/27] playerId → 결과 통계
	float m_resultSeconds = 0.0f;                                    // [11/27]
	std::unordered_map<std::uint32_t, std::uint64_t> m_freezeEndMs;   // [11/24] playerId → 빙결이 풀리는 시각 (GetTickCount64)
	std::vector<CombatEvent>          m_pendingEffects;   // 화면 연출용 사건 (TakeCombatEvents 로 비움)
	std::vector<LobbyPlayerInfo>      m_lobby;            // 로비 참가자 (Clear 에서 비움)

	Monster* CreateMonster(const MonsterPose& pose);   // 모델 로드 + 목록 추가

	// [11/17] 서버 시계 추정 + 끊김 측정 (5초마다 로그)
	interp::ServerClock m_clock;
	struct InterpStats
	{
		double lastPoseRecvMs = 0.0;
		double sumGap = 0.0, minGap = 1e9, maxGap = 0.0;
		int    poseCount = 0;
		std::uint32_t lastPoseTick = 0, maxTickGap = 0;
		int    frames = 0, starvedFrames = 0;   // 내 탱크가 "다음 POSE 가 아직 없어 멈춘" 프레임
		double lastFrameMs = 0.0;               // [11/17] 프레임 간격 (그리는 쪽이 끊기는지)
		double sumFrame = 0.0, maxFrame = 0.0;
		int    longFrames = 0;                  // 25ms 를 넘은 프레임 (60fps 기준 한 번 이상 건너뜀)
		double maxUpdateMs = 0.0, maxDrawMs = 0.0;   // 갱신(Timer)·그리기(Display, 화면 교체 포함) 최대 시간
		double maxSwapMs = 0.0;                       // 그중 화면 교체(glutSwapBuffers) 최대 시간
		double windowStartMs = 0.0;
	} m_stats;
	void OnPoseArrivalStats(std::uint32_t serverTick, double recvMs);
	void OnFrameStats(double nowMs, bool starved);
};