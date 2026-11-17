#include <cmath>                 // std::fmod

#include "Net/NetError.h"        // net::Log (winsock 헤더를 먼저 오게)
#include "ClientWorld.h"
#include "Codec/Protocol.h"      // MsgBaseline
#include "MyStruct.h"
#include "MyUtils.h"

void ClientWorld::SetLocalPlayerId(int playerId)
{
	m_localPlayerId = playerId;
}

void ClientWorld::ApplyInitialState(const MsgBaseline& baseline)
{
	// 새 판: 플레이어 목록을 BASELINE 기준으로 다시 만든다
	m_players.clear();
	m_monsters.clear();
	m_removedMonsterIds.clear();
	m_rangedBullets.clear();               // [11/17] 이전 판에 날아가던 원거리 탄
	m_xpOrbs.clear();                      // [11/17] 이전 판 경험치구
	m_removedDropIds.clear();
	m_pendingEffects.clear();
	m_baselineId = baseline.m_baselineId;
	m_lastServerTick = 0;

	for (int i = 0; i < baseline.m_playerCount; i++)
	{
		const BaselinePlayer& src = baseline.m_players[i];

		WorldPlayer p;
		p.playerId = (int)src.playerId;
		p.isLocal = (p.playerId == m_localPlayerId);
		p.hp = src.hp;
		for (int k = 0; k < 3; k++) p.latest.pos[k] = src.pos[k];   // 시작 위치를 첫 POSE 로 취급
		p.latest.yaw = src.yaw;
		p.prev = p.latest;
		for (int k = 0; k < 3; k++) p.renderPos[k] = p.latest.pos[k];
		p.renderYaw = p.latest.yaw;

		// 화면 탱크는 ClientApp 이 게임 시작(StartPlay) 때 playerId 별로 만들어 이 값을 따라가게 한다
		m_players.push_back(p);
	}

	net::Log("ClientWorld", "판 시작: baselineId=%u 인원=%zu 나=playerId %d",
		m_baselineId, m_players.size(), m_localPlayerId);
}

bool ClientWorld::ApplyPose(const PoseSnapshot& snap, std::uint64_t recvMs)
{
	if (m_baselineId == 0)
		return false;                        // BASELINE(TCP)보다 POSE(UDP)가 먼저 온 경우
	if (snap.serverTick <= m_lastServerTick)
		return false;                        // 이미 반영한 시점보다 과거

	m_lastServerTick = snap.serverTick;

	for (int i = 0; i < snap.count; i++)
	{
		const PlayerPose& e = snap.players[i];
		WorldPlayer* p = FindPlayerMutable(e.playerId);
		if (p == nullptr)
			continue;                        // 이번 판 목록에 없는 ID (무시)

		p->prev = p->latest;                 // 한 칸씩 밀기: prev ← latest ← 새 값
		p->latest.serverTick = snap.serverTick;
		for (int k = 0; k < 3; k++) p->latest.pos[k] = e.pos[k];
		p->latest.yaw = e.yaw;
		p->latest.recvMs = recvMs;           // 보간 진행률 계산용
		p->lastInputSeq = e.lastInputSeq;
	}
	return true;
}

bool ClientWorld::ApplyMonsterPose(
	const MonsterPose& pose, std::uint64_t recvMs)
{
	if (!HasRound())
		return false;

	const auto it = m_monsters.find(pose.monsterId);
	if (it != m_monsters.end())
		return it->second.ApplyPose(pose, recvMs);

	// [11/15] 이미 삭제(처치)된 몬스터의 늦은 UDP 상태 → 되살리지 않음
	if (m_removedMonsterIds.count(pose.monsterId))
		return false;

	return CreateMonster(pose, recvMs) != nullptr;
}

void ClientWorld::ApplyProjectilePose(std::uint32_t projectileId, std::uint32_t serverTick,
	const std::array<float, 3>& pos, std::uint64_t recvMs)
{
	auto it = m_rangedBullets.find(projectileId);
	if (it == m_rangedBullets.end())
		return;

	it->second.ApplyPose(serverTick, pos, recvMs);
}

Monster* ClientWorld::CreateMonster(const MonsterPose& pose, std::uint64_t recvMs)
{
	auto* model = new Model{};
	read_obj_file("monster.obj", model);
	auto result = m_monsters.try_emplace(pose.monsterId, model, pose, recvMs);
	return result.second ? &result.first->second : nullptr;
}

const Monster* ClientWorld::FindMonster(std::uint32_t monsterId) const
{
	const auto it = m_monsters.find(monsterId);
	return it != m_monsters.end() ? &it->second : nullptr;
}

// =============================================================================
// [11/15] 전투·생성·삭제 사건
//   - 서버가 판정한 결과만 반영한다 (클라는 HP 를 계산하지 않음)
//   - 몬스터 생성은 UDP 상태로도 일어나므로 둘 중 먼저 온 쪽이 만든다
// =============================================================================
void ClientWorld::ApplyCombatEvent(const CombatEvent& e)
{
	if (!HasRound())
		return;

	const std::uint64_t now = GetTickCount64();
	const bool aboutMonster = (e.targetType == static_cast<std::uint8_t>(EntityType::Monster));
	const bool aboutPlayer = (e.targetType == static_cast<std::uint8_t>(EntityType::Player));
	const bool aboutProjectile = (e.targetType == static_cast<std::uint8_t>(EntityType::Projectile));
	const bool aboutDrop = (e.targetType == static_cast<std::uint8_t>(EntityType::Drop));

	switch (e.kind)
	{
	case CombatEventKind::MonsterSpawn:
		if (aboutMonster && !m_monsters.count(e.targetId) && !m_removedMonsterIds.count(e.targetId)) {
			MonsterPose pose;
			pose.monsterId = e.targetId;
			pose.serverTick = e.serverTick;
			pose.type = static_cast<std::uint8_t>(e.value);
			for (int k = 0; k < 3; k++) pose.pos[k] = e.pos[k];
			CreateMonster(pose, now);
		}
		break;

	case CombatEventKind::MonsterHit:
		if (aboutMonster) {
			auto it = m_monsters.find(e.targetId);
			if (it != m_monsters.end()) {
				it->second.SetHp(e.value);
				it->second.Flash(now + 120);           // 0.12초 피격 색
			}
		}
		break;

	case CombatEventKind::EnemyFire:
		if (aboutProjectile) {
			const std::array<float, 3> spawnPos{ e.pos[0], e.pos[1], e.pos[2] };
			m_rangedBullets.try_emplace(e.projectileId, e.serverTick, spawnPos, now);
		}
		break;

	case CombatEventKind::MonsterKill:
	case CombatEventKind::Despawn:
		if (aboutMonster) {
			m_monsters.erase(e.targetId);               // Monster 소멸자가 모델·GL 자원 해제
			m_removedMonsterIds.insert(e.targetId);
		}
		else if (e.kind == CombatEventKind::Despawn && aboutProjectile) {
			m_rangedBullets.erase(e.targetId);
		}
		else if (e.kind == CombatEventKind::Despawn && aboutDrop) {
			m_xpOrbs.erase(e.targetId);
			m_removedDropIds.insert(e.targetId);
		}
		break;

	// ---- [11/17] 경험치 ----
	case CombatEventKind::DropSpawn:
		if (aboutDrop && !m_removedDropIds.count(e.targetId)) {
			XpOrb orb;
			for (int k = 0; k < 3; k++) orb.pos[k] = e.pos[k];
			orb.xp = static_cast<int>(e.value);
			orb.spawnMs = now;
			m_xpOrbs.try_emplace(e.targetId, orb);
		}
		break;

	case CombatEventKind::DropPickup:            // 누가 주웠든 모든 클라에서 구슬 삭제 (경험치는 PlayerXp 로 따로 옴)
		if (aboutDrop) {
			m_xpOrbs.erase(e.targetId);
			m_removedDropIds.insert(e.targetId);
		}
		break;

	case CombatEventKind::PlayerXp:              // value = 누적 경험치, sourceId = 레벨 (서버 값으로 덮어쓰기)
		if (aboutPlayer) {
			if (WorldPlayer* p = FindPlayerMutable(static_cast<int>(e.targetId))) {
				p->xp = static_cast<int>(e.value);
				p->level = static_cast<int>(e.sourceId);
			}
		}
		break;

	case CombatEventKind::PlayerHit:
	case CombatEventKind::PlayerDead:
		if (aboutPlayer) {
			if (WorldPlayer* p = FindPlayerMutable(static_cast<int>(e.targetId))) {
				p->hp = (e.kind == CombatEventKind::PlayerDead) ? 0.0f : e.value;
				if (e.kind == CombatEventKind::PlayerDead || p->hp <= 0.0f)
					p->alive = false;
			}
		}
		break;

	default:
		break;   // Fire: 상태 변화 없음 (연출만)
	}

	m_pendingEffects.push_back(e);
	if (e.kind == CombatEventKind::MonsterKill || e.kind == CombatEventKind::PlayerHit ||
		e.kind == CombatEventKind::PlayerDead || e.kind == CombatEventKind::PlayerXp)
	{
		net::Log("ClientWorld", "사건 kind=%d target=%u source=%u value=%.0f",
			static_cast<int>(e.kind), e.targetId, e.sourceId, e.value);
	}
}

void ClientWorld::TakeCombatEvents(std::vector<CombatEvent>& out)
{
	out.insert(out.end(), m_pendingEffects.begin(), m_pendingEffects.end());
	m_pendingEffects.clear();
}

// a → b 로 t(0~1) 만큼 회전한 각도. 각도는 도(0~360)이고 짧은 쪽으로 돈다
static float LerpAngleDeg(float a, float b, float t)
{
	float diff = std::fmod(b - a, 360.0f);   // -360 ~ 360
	if (diff > 180.0f)  diff -= 360.0f;      // 예: 1 - 359 = -358 → +2
	if (diff < -180.0f) diff += 360.0f;

	float r = a + diff * t;
	if (r < 0.0f)    r += 360.0f;             // 다시 0~360 으로
	if (r >= 360.0f) r -= 360.0f;
	return r;
}

void ClientWorld::Interpolate(std::uint64_t nowMs)
{
	for (WorldPlayer& p : m_players)
	{
		const PoseSample& a = p.prev;
		const PoseSample& b = p.latest;

		// t: prev → latest 사이 진행률. 기본은 1 (= latest 그대로)
		float t = 1.0f;
		if (a.recvMs != 0 && b.recvMs > a.recvMs && nowMs >= b.recvMs)
		{
			const float interval = (float)(b.recvMs - a.recvMs);   // 두 POSE 가 도착한 간격
			t = (float)(nowMs - b.recvMs) / interval;              // latest 도착 후 지난 비율
			if (t > 1.0f) t = 1.0f;                                // 다음 POSE 가 늦어도 latest 에서 멈춤
		}

		for (int k = 0; k < 3; k++)
			p.renderPos[k] = a.pos[k] + (b.pos[k] - a.pos[k]) * t;
		p.renderYaw = LerpAngleDeg(a.yaw, b.yaw, t);
	}

	// Monster 위치 보간
	for (auto& entry : m_monsters)
	{
		entry.second.Interpolate(nowMs);
	}

	// 원거리 Monster 의 bullet 위치 보간
	for (auto& entry : m_rangedBullets)
	{
		entry.second.Interpolate(nowMs);
	}
}

void ClientWorld::Clear()
{
	m_players.clear();
	m_monsters.clear();
	m_removedMonsterIds.clear();
	m_rangedBullets.clear();               // [11/17]
	m_xpOrbs.clear();                      // [11/17]
	m_removedDropIds.clear();
	m_pendingEffects.clear();
	m_lobby.clear();
	m_baselineId = 0;
	m_lastServerTick = 0;
	// m_localPlayerId 는 다음 WELCOME 에서 다시 설정된다
}

const WorldPlayer* ClientWorld::FindPlayer(int playerId) const
{
	for (const WorldPlayer& p : m_players)
		if (p.playerId == playerId) return &p;
	return nullptr;
}

WorldPlayer* ClientWorld::FindPlayerMutable(int playerId)
{
	for (WorldPlayer& p : m_players)
		if (p.playerId == playerId) return &p;
	return nullptr;
}

void ClientWorld::LogPlayers() const
{
	if (m_baselineId == 0) {
		net::Log("ClientWorld", "아직 판이 시작되지 않음 (BASELINE 없음)");
		return;
	}
	net::Log("ClientWorld", "baselineId=%u serverTick=%u 인원=%zu",
		m_baselineId, m_lastServerTick, m_players.size());
	for (const WorldPlayer& p : m_players)
		net::Log("ClientWorld", "  playerId=%d%s latest=(%.2f, %.2f, %.2f) yaw=%.1f | render=(%.2f, %.2f, %.2f) yaw=%.1f inputSeq=%u",
			p.playerId, p.isLocal ? "(나)" : "",
			p.latest.pos[0], p.latest.pos[1], p.latest.pos[2], p.latest.yaw,
			p.renderPos[0], p.renderPos[1], p.renderPos[2], p.renderYaw,
			p.lastInputSeq);
}

void ClientWorld::LogMonsters() const
{
	net::Log("ClientWorld", "monsters=%zu", m_monsters.size());

	for (const auto& [id, monster] : m_monsters)
	{
		const glm::vec3& pos = monster.GetLatestPosition();

		net::Log("ClientWorld",
			"monsterId=%u type=%u tick=%u pos=(%.2f, %.2f, %.2f) yaw=%.1f",
			static_cast<unsigned int>(id),
			static_cast<unsigned int>(monster.GetType()),
			static_cast<unsigned int>(monster.GetLastServerTick()),
			pos.x, pos.y, pos.z, monster.GetLatestYaw());
	}
}