#include <algorithm>
#include <cmath>                 // std::fmod

#include "Net/NetError.h"        // net::Log (winsock 헤더를 먼저 오게)
#include "ClientWorld.h"
#include "Codec/Protocol.h"      // MsgBaseline
#include "MyStruct.h"
#include "MyUtils.h"
#include "Net/NetClock.h"       // [11/17] NetNowMs

void ClientWorld::SetLocalPlayerId(int playerId)
{
	m_localPlayerId = playerId;
}

void ClientWorld::ApplyInitialState(const MsgBaseline& baseline)
{
	m_terrain.Generate(baseline.m_terrainSeed);
	// 새 판: 플레이어 목록을 BASELINE 기준으로 다시 만든다
	m_players.clear();
	m_monsters.clear();
	m_boss.reset();
	m_cage = {};
	m_removedMonsterIds.clear();
	m_shields.clear();
	m_lastShieldTick.reset();
	m_rangedBullets.clear();               // [11/17] 이전 판에 날아가던 원거리 탄
	m_xpOrbs.clear();                      // [11/17] 이전 판 경험치구
	m_removedDropIds.clear();
	m_items.clear();					   // [11/21] 이전 판 아이템
	m_removedItemIds.clear();
	m_starbuff.clear();					   // [11/21] 이전 판 버프
	m_freezeEndMs.clear();                 // [11/24] 이전 판 빙결
	m_results.clear();                     // [11/27] 이전 판 결과 통계
	m_resultSeconds = 0.0f;
	m_pendingEffects.clear();
	m_baselineId = baseline.m_baselineId;
	m_roundStartTick = baseline.m_startServerTick;
	m_lastServerTick = 0;
	m_clock.Reset();                       // 새 판의 수신 시간으로 시계를 다시 맞춘다.
	m_stats = InterpStats{};

	for (int i = 0; i < baseline.m_playerCount; i++)
	{
		const BaselinePlayer& src = baseline.m_players[i];

		WorldPlayer p;
		p.playerId = (int)src.playerId;
		p.isLocal = (p.playerId == m_localPlayerId);
		p.hp = src.hp;
		p.maxHp = src.hp;                      // [11/20] 시작 HP = 최대 HP (체력 강화 뒤에는 PlayerHp 사건으로 갱신)
		for (int k = 0; k < 3; k++) p.latest.pos[k] = src.pos[k];   // 시작 위치를 첫 POSE 로 취급
		p.latest.yaw = src.yaw;
		interp::Snap seed;
		for (int k = 0; k < 3; k++) seed.pos[k] = src.pos[k];
		seed.yawDeg = src.yaw;
		p.poses.Seed(seed);                  // 첫 POSE 가 오면 버려지는 임시 값
		for (int k = 0; k < 3; k++) p.renderPos[k] = p.latest.pos[k];
		p.renderYaw = p.latest.yaw;

		// 화면 탱크는 ClientApp 이 게임 시작(StartPlay) 때 playerId 별로 만들어 이 값을 따라가게 한다
		m_players.push_back(p);
	}

	net::Log("ClientWorld", "판 시작: baselineId=%u 인원=%zu 나=playerId %d",
		m_baselineId, m_players.size(), m_localPlayerId);
}

bool ClientWorld::IsCurrentRoundTick(std::uint32_t serverTick) const
{
	return HasRound() && serverTick >= m_roundStartTick;
}

bool ClientWorld::ApplyPose(const PoseSnapshot& snap, double recvMs)
{
	if (!IsCurrentRoundTick(snap.serverTick))
		return false;
	if (snap.serverTick <= m_lastServerTick)
		return false;                        // 이미 반영한 시점보다 과거

	m_lastServerTick = snap.serverTick;
	m_clock.OnSample(snap.serverTick, recvMs);   // [11/17] 서버 틱 ↔ 내 시계
	OnPoseArrivalStats(snap.serverTick, recvMs);

	for (int i = 0; i < snap.count; i++)
	{
		const PlayerPose& e = snap.players[i];
		WorldPlayer* p = FindPlayerMutable(e.playerId);
		if (p == nullptr)
			continue;                        // 이번 판 목록에 없는 ID (무시)

		p->latest.serverTick = snap.serverTick;
		for (int k = 0; k < 3; k++) p->latest.pos[k] = e.pos[k];
		p->latest.yaw = e.yaw;
		p->latest.recvMs = recvMs;

		interp::Snap s;                      // [11/17] 버퍼에 쌓기 (틱 오름차순, 오래된 것부터 밀려남)
		s.tick = snap.serverTick;
		for (int k = 0; k < 3; k++) s.pos[k] = e.pos[k];
		s.yawDeg = e.yaw;
		p->poses.Push(s);
		p->lastInputSeq = e.lastInputSeq;
	}
	return true;
}

bool ClientWorld::ApplyMonsterPose(
	const MonsterPose& pose)
{
	if (!IsCurrentRoundTick(pose.serverTick))
		return false;

	const auto it = m_monsters.find(pose.monsterId);
	if (it != m_monsters.end())
		return it->second.ApplyPose(pose);

	// [11/15] 이미 삭제(처치)된 몬스터의 늦은 UDP 상태 → 되살리지 않음
	if (m_removedMonsterIds.count(pose.monsterId))
		return false;

	return CreateMonster(pose) != nullptr;
}

bool ClientWorld::ApplyBossPose(const BossPose& pose)
{
	if (!IsCurrentRoundTick(pose.serverTick) || !m_boss || m_boss->GetBossId() != pose.bossId)
		return false;

	return m_boss->ApplyPose(pose);
}

void ClientWorld::ApplyProjectilePose(std::uint32_t projectileId, std::uint32_t serverTick,
	const std::array<float, 3>& pos)
{
	if (!IsCurrentRoundTick(serverTick))
		return;

	auto it = m_rangedBullets.find(projectileId);
	if (it == m_rangedBullets.end())
		return;

	it->second.ApplyPose(serverTick, pos);
}

void ClientWorld::ApplyShieldSnapshot(const ShieldSnapshot& snapshot)
{
	if (!IsCurrentRoundTick(snapshot.serverTick) ||
		(m_lastShieldTick && snapshot.serverTick <= *m_lastShieldTick) ||
		snapshot.count < 0 || snapshot.count > GAME_MAX_SHIELDS)
		return;

	// 방패를 추가하거나 제거하기 전에 전체 목록을 검증한다.
	std::array<std::uint64_t, GAME_MAX_SHIELDS> keys{};
	for (int i = 0; i < snapshot.count; ++i)
	{
		const ShieldPose& pose = snapshot.shields[i];
		const std::uint64_t key =
			(static_cast<std::uint64_t>(pose.ownerPlayerId) << 8) | pose.shieldIndex;
		const auto end = keys.begin() + i;
		if (pose.shieldIndex >= GAME_MAX_SHIELDS_PER_PLAYER ||
			std::find(keys.begin(), end, key) != end)
			return;

		keys[i] = key;
	}

	for (int i = 0; i < snapshot.count; ++i)
	{
		const ShieldPose& pose = snapshot.shields[i];
		// 퇴장(Despawn)한 플레이어의 늦은 UDP 상태면 방패를 다시 만들지 않는다.
		if (!FindPlayer(static_cast<int>(pose.ownerPlayerId)))
			continue;
		auto [it, inserted] = m_shields.try_emplace(keys[i], snapshot.serverTick, pose);
		if (!inserted)
			it->second.ApplyPose(snapshot.serverTick, pose);
	}

	const auto end = keys.begin() + snapshot.count;
	for (auto it = m_shields.begin(); it != m_shields.end();)
	{
		if (std::find(keys.begin(), end, it->first) == end ||
			!FindPlayer(static_cast<int>(it->first >> 8)))
			it = m_shields.erase(it);
		else
			++it;
	}

	m_lastShieldTick = snapshot.serverTick;
}

Monster* ClientWorld::CreateMonster(const MonsterPose& pose)
{
	// [11/17] 모델은 Monster 가 공유 메시로 한 번만 읽는다 (예전: 생성마다 monster.obj 읽기 + 이미 있는 ID 면 Model 누수)
	auto result = m_monsters.try_emplace(pose.monsterId, pose);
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
	const bool aboutCage = (e.targetType == static_cast<std::uint8_t>(EntityType::Cage));
	const bool aboutBoss = (e.targetType == static_cast<std::uint8_t>(EntityType::Boss));
	const bool aboutMonster = (e.targetType == static_cast<std::uint8_t>(EntityType::Monster));
	const bool aboutPlayer = (e.targetType == static_cast<std::uint8_t>(EntityType::Player));
	const bool aboutProjectile = (e.targetType == static_cast<std::uint8_t>(EntityType::Projectile));
	const bool aboutDrop = (e.targetType == static_cast<std::uint8_t>(EntityType::Drop));
	const bool aboutItem = (e.targetType == static_cast<std::uint8_t>(EntityType::Item));

	switch (e.kind)
	{
	case CombatEventKind::MonsterSpawn:
		if (aboutMonster && !m_monsters.count(e.targetId) && !m_removedMonsterIds.count(e.targetId)) {
			MonsterPose pose;
			pose.monsterId = e.targetId;
			pose.serverTick = e.serverTick;
			pose.type = static_cast<std::uint8_t>(e.value);
			for (int k = 0; k < 3; k++) pose.pos[k] = e.pos[k];
			CreateMonster(pose);
		}
		break;

	case CombatEventKind::BossSpawn:
	{
		// 동일한 생성 사건을 다시 받아도 이후의 상태를 초기값으로 되돌리지 않는다.
		if (!aboutBoss || e.targetId == 0 || (m_boss && m_boss->GetBossId() == e.targetId))
			break;

		const std::array<float, 3> spawnPos{ e.pos[0], e.pos[1], e.pos[2] };
		m_boss = std::make_unique<Boss>(e.targetId, e.serverTick, spawnPos, e.bossSpawn);
		net::Log("ClientWorld", "보스 생성 수신: bossId=%u pos=(%.2f, %.2f, %.2f) size=%.2f hp=%.0f/%.0f",
			m_boss->GetBossId(), spawnPos[0], spawnPos[1], spawnPos[2],
			m_boss->GetSize(), m_boss->GetHp(), m_boss->GetMaxHp());
		break;

	}

	case CombatEventKind::BossHp:
		if (aboutBoss && m_boss && m_boss->GetBossId() == e.targetId)
		{
			// 증가한 HP가 기존 상한에 잘리지 않도록 최대 HP를 먼저 반영한다.
			m_boss->SetMaxHp(e.bossHp.maxHp);
			m_boss->SetHp(e.value);
		}
		break;

	case CombatEventKind::CageSpawn:
	{
		if (!aboutCage || e.targetId == 0 || m_cage.cageId == e.targetId)
			break;

		WorldCage cage{};
		cage.cageId = e.targetId;
		cage.ownerBossId = e.sourceId;
		cage.targetPlayerId = e.cageSpawn.targetPlayerId;
		cage.serverTick = e.serverTick;
		for (int i = 0; i < 3; ++i)
		{
			cage.center[i] = e.pos[i];
			cage.size[i] = e.cageSpawn.size[i];
		}
		cage.durationSeconds = e.value;
		m_cage = cage;
		net::Log("ClientWorld", "케이지 생성 수신: cageId=%u targetPlayerId=%u duration=%.1f",
			cage.cageId, cage.targetPlayerId, cage.durationSeconds);
		break;
	}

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
			auto added = m_rangedBullets.try_emplace(e.projectileId, e.serverTick, spawnPos);
			if (added.second)
				added.first->second.SetIce(e.value > 0.5f);   // [11/24] 1 = 보스 얼음탄
		}
		break;

	case CombatEventKind::MonsterKill:
	case CombatEventKind::Despawn:
		if (aboutMonster) {
			m_monsters.erase(e.targetId);               // Monster 소멸자가 모델·GL 자원 해제
			m_removedMonsterIds.insert(e.targetId);
		}
		else if (e.kind == CombatEventKind::Despawn && aboutCage && m_cage.cageId == e.targetId)
		{
			m_cage = {};
			net::Log("ClientWorld", "케이지 삭제 수신: cageId=%u", e.targetId);
		}
		else if (e.kind == CombatEventKind::Despawn && aboutProjectile) {
			m_rangedBullets.erase(e.targetId);
		}
		else if (e.kind == CombatEventKind::Despawn && aboutDrop) {
			m_xpOrbs.erase(e.targetId);
			m_removedDropIds.insert(e.targetId);
		}
		else if (e.kind == CombatEventKind::Despawn && aboutItem) {
			m_items.erase(e.targetId);
			m_removedItemIds.insert(e.targetId);
		}
		else if (e.kind == CombatEventKind::Despawn && aboutPlayer)
		{
			m_players.erase(
				std::remove_if(m_players.begin(), m_players.end(),
					[&e](const WorldPlayer& player)
					{
						return static_cast<std::uint32_t>(player.playerId)
							== e.targetId;
					}),
				m_players.end());

			// 퇴장한 플레이어의 부가 상태 정리
			m_freezeEndMs.erase(e.targetId);
			m_starbuff.erase(e.targetId);

			// 방패 키는 [ownerPlayerId << 8 | shieldIndex] 형태다.
			for (auto it = m_shields.begin(); it != m_shields.end();)
			{
				if ((it->first >> 8) == e.targetId)
					it = m_shields.erase(it);
				else
					++it;
			}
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

	case CombatEventKind::PlayerHp:              // [11/20] value = 현재 HP, sourceId = 최대 HP (체력 강화)
		if (aboutPlayer) {
			if (WorldPlayer* p = FindPlayerMutable(static_cast<int>(e.targetId))) {
				p->hp = e.value;
				p->maxHp = static_cast<float>(e.sourceId);
			}
		}
		break;

	case CombatEventKind::PlayerDash:            // [11/20] value = 남은 충전 수, sourceId = 최대 충전 수
		if (aboutPlayer) {
			if (WorldPlayer* p = FindPlayerMutable(static_cast<int>(e.targetId))) {
				p->dashCharges = static_cast<int>(e.value);
				p->dashMaxCharges = static_cast<int>(e.sourceId);
			}
		}
		break;
	//[11/21]
	case CombatEventKind::ItemSpawn:
		if (aboutItem && !m_removedItemIds.count(e.targetId)) {
			ItemDrop item;
			for (int k = 0; k < 3; k++) item.pos[k] = e.pos[k];
			item.type = static_cast<ItemType>(e.value);
			item.spawnMs = now;
			m_items.try_emplace(e.targetId, item);
		}
		break;
	case CombatEventKind::ItemPickup:
		if (aboutItem && !m_removedItemIds.count(e.targetId)) {
			m_items.erase(e.targetId);
			m_removedItemIds.insert(e.targetId);
		}
		break;

	case CombatEventKind::PlayerHeal:              // [11/20] value = 현재 HP
		if (aboutPlayer) {
			if (WorldPlayer* p = FindPlayerMutable(static_cast<int>(e.targetId))) {
				p->hp = e.value;
				//파티클/메세지 추가
			}
		}
		break;
	case CombatEventKind::PlayerRevive:              // [11/20] value = 현재 HP
		if (aboutPlayer) {
			if (WorldPlayer* p = FindPlayerMutable(static_cast<int>(e.targetId))) {
				p->hp = e.value;
				m_freezeEndMs.erase(e.targetId);     // [11/24] 부활하면 빙결도 풀린 상태로
				p->alive = (p->hp > 0.0f);           // [11/24] 부활: 다시 살아 있는 사람으로 (전원 사망 판정·잔해 표시가 이 값을 씀)
				//파티클/메세지 추가
			}
		}
		break;

	case CombatEventKind::PlayerResult:            // [11/27] 결과 통계: 결과 화면이 읽는다
		if (aboutPlayer) {
			m_results[e.targetId] = e.playerResult;
			m_resultSeconds = e.value;
		}
		break;

	case CombatEventKind::PlayerFreeze:            // [11/24] value = 빙결 시간(초). 서버는 끝 사건을 따로 보내지 않으므로 끝나는 시각을 저장
		if (aboutPlayer && e.value > 0.0f) {
			const std::uint64_t endMs = now + static_cast<std::uint64_t>(e.value * 1000.0f);
			std::uint64_t& slot = m_freezeEndMs[e.targetId];
			if (endMs > slot)
				slot = endMs;
		}
		break;

	case CombatEventKind::PlayerBuff:              // [11/20] value = true/false
		if (aboutPlayer) {
			if (WorldPlayer* p = FindPlayerMutable(static_cast<int>(e.targetId))) {
				if (e.value > 0)
				{
					m_starbuff.insert_or_assign(e.targetId, true);
				}
				else
				{
					m_starbuff.insert_or_assign(e.targetId, false);
				}
			}
		}
		break;
	default:
		break;   // Fire: 상태 변화 없음 (연출만)
	}

	m_pendingEffects.push_back(e);
	if (e.kind == CombatEventKind::MonsterKill || e.kind == CombatEventKind::PlayerHit ||
		e.kind == CombatEventKind::PlayerDead || e.kind == CombatEventKind::PlayerXp ||
		e.kind == CombatEventKind::PlayerHp || e.kind == CombatEventKind::PlayerDash ||   // [11/20]
		e.kind == CombatEventKind::PlayerRevive || e.kind == CombatEventKind::PlayerFreeze ||   // [11/24]
		e.kind == CombatEventKind::PlayerResult)                                               // [11/27]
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

void ClientWorld::Interpolate()
{
	// [11/17] RENDER_DELAY_MS 만큼 과거의 서버 틱을 그린다 (아직 패킷이 없으면 가장 새 값)
	const double nowMs = NetNowMs();
	const double renderTick = m_clock.Valid() ? m_clock.RenderTick(nowMs) : 1e12;
	const std::uint64_t flashNowMs = GetTickCount64();     // 피격 깜빡임은 기존 시계 그대로

	bool localStarved = false;
	for (WorldPlayer& p : m_players)
	{
		std::array<float, 3> pos{ p.renderPos[0], p.renderPos[1], p.renderPos[2] };
		float yaw = p.renderYaw;
		const bool ok = p.poses.Sample(renderTick, pos, yaw);
		for (int k = 0; k < 3; k++) p.renderPos[k] = pos[k];
		p.renderYaw = yaw;
		if (p.isLocal && !ok) localStarved = true;
	}

	for (auto& entry : m_monsters)
		entry.second.Interpolate(renderTick, flashNowMs);

	for (auto& entry : m_rangedBullets)
		entry.second.Interpolate(renderTick);

	for (auto& entry : m_shields)
		entry.second.Interpolate(renderTick);

	if (m_boss)
		m_boss->Interpolate(renderTick);

	if (HasRound() && m_clock.Valid())
		OnFrameStats(nowMs, localStarved);
}

// [11/17] 측정: POSE 도착 간격 (UDP 스레드가 받은 순간 기준)
void ClientWorld::OnPoseArrivalStats(std::uint32_t serverTick, double recvMs)
{
	InterpStats& s = m_stats;
	if (s.lastPoseRecvMs > 0.0)
	{
		const double gap = recvMs - s.lastPoseRecvMs;
		s.sumGap += gap;
		if (gap < s.minGap) s.minGap = gap;
		if (gap > s.maxGap) s.maxGap = gap;
		++s.poseCount;
		const std::uint32_t tickGap = serverTick - s.lastPoseTick;
		if (tickGap > s.maxTickGap) s.maxTickGap = tickGap;   // 2 이상 = 중간 POSE 손실
	}
	s.lastPoseRecvMs = recvMs;
	s.lastPoseTick = serverTick;
}

// [11/17] 측정: 5초마다 로그. "버퍼 부족" 이 0 에 가까우면 끊김 없음
void ClientWorld::OnFrameStats(double nowMs, bool starved)
{
	InterpStats& s = m_stats;
	if (s.windowStartMs == 0.0) s.windowStartMs = nowMs;
	++s.frames;
	if (starved) ++s.starvedFrames;
	if (s.lastFrameMs > 0.0)
	{
		const double frameGap = nowMs - s.lastFrameMs;
		s.sumFrame += frameGap;
		if (frameGap > s.maxFrame) s.maxFrame = frameGap;
		if (frameGap > 25.0) ++s.longFrames;
	}
	s.lastFrameMs = nowMs;

	if (nowMs - s.windowStartMs < 5000.0)
		return;

	if (s.poseCount > 0)
		net::Log("ClientWorld", "[보간] POSE 도착 간격 평균 %.1f / 최소 %.1f / 최대 %.1f ms (%d개, 최대 틱 간격 %u) | 버퍼 부족 %d / %d 프레임 (지연 %.0fms)",
			s.sumGap / s.poseCount, s.minGap, s.maxGap, s.poseCount, s.maxTickGap,
			s.starvedFrames, s.frames, interp::RENDER_DELAY_MS);
	if (s.frames > 1)
		net::Log("ClientWorld", "[프레임] 간격 평균 %.1f / 최대 %.1f ms, 25ms 넘은 프레임 %d개 | 갱신 최대 %.1f ms, 그리기 최대 %.1f ms (그중 화면 교체 %.1f ms)",
			s.sumFrame / (s.frames - 1), s.maxFrame, s.longFrames, s.maxUpdateMs, s.maxDrawMs, s.maxSwapMs);

	const double lastRecv = s.lastPoseRecvMs;
	const std::uint32_t lastTick = s.lastPoseTick;
	const double lastFrame = s.lastFrameMs;
	s = InterpStats{};
	s.lastPoseRecvMs = lastRecv;           // 간격 측정은 이어서
	s.lastPoseTick = lastTick;
	s.lastFrameMs = lastFrame;
	s.windowStartMs = nowMs;
}

// [11/27] 결과 통계
const PlayerResultData* ClientWorld::FindResult(int playerId) const
{
	auto it = m_results.find(static_cast<std::uint32_t>(playerId));
	return it != m_results.end() ? &it->second : nullptr;
}

// [11/24] 빙결 표시: 받은 시각 + 빙결 시간이 아직 안 지났으면 true
bool ClientWorld::IsPlayerFrozen(std::uint32_t playerId) const
{
	auto it = m_freezeEndMs.find(playerId);
	return it != m_freezeEndMs.end() && GetTickCount64() < it->second;
}

void ClientWorld::Clear()
{
	m_terrain.Clear();
	net::Log("[ClientWorld]", "Clear(): xporbs: %d, items: %d", m_xpOrbs.size(), m_items.size());
	m_players.clear();
	m_monsters.clear();
	m_boss.reset();
	m_cage = {};
	m_removedMonsterIds.clear();
	m_shields.clear();
	m_lastShieldTick.reset();
	m_rangedBullets.clear();               // [11/17]
	m_xpOrbs.clear();                      // [11/17]
	m_removedDropIds.clear();
	m_items.clear();                      // [11/21]
	m_removedItemIds.clear();
	m_starbuff.clear();
	m_freezeEndMs.clear();                 // [11/24]
	m_results.clear();                     // [11/27]
	m_resultSeconds = 0.0f;
	m_pendingEffects.clear();
	m_lobby.clear();
	m_baselineId = 0;
	m_roundStartTick = 0;
	m_lastServerTick = 0;
	m_clock.Reset();                       // [11/17]
	m_stats = InterpStats{};
	m_localPlayerId = 0;                  // 다음 접속의 WELCOME에서 다시 설정한다.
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