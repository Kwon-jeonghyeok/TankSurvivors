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

	auto [it, inserted] = m_monsters.try_emplace(pose.monsterId);
	WorldMonster& monster = it->second;

	if (!inserted && pose.serverTick <= monster.latest.serverTick)
		return false;

	monster.type = pose.type;
	monster.latest.serverTick = pose.serverTick;
	monster.latest.recvMs = recvMs;
	monster.latest.yaw = pose.yaw;

	for (int i = 0; i < 3; ++i)
		monster.latest.pos[i] = pose.pos[i];

	const glm::vec3 pos{ pose.pos[0], pose.pos[1], pose.pos[2] };

	if (inserted) {
		auto* model = new Model{};
		read_obj_file("monster.obj", model);
		monster.renderObject = std::make_unique<Monster>(
			model, pose.monsterId, pose.type, pos, pose.yaw);
	}
	else {
		monster.renderObject->ApplyPose(pos, pose.yaw, recvMs);
	}

	return true;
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
}

void ClientWorld::Clear()
{
	m_players.clear();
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
		const PoseSample& pose = monster.latest;

		net::Log("ClientWorld",
			"monsterId=%u type=%u tick=%u pos=(%.2f, %.2f, %.2f) yaw=%.1f",
			static_cast<unsigned int>(id),
			static_cast<unsigned int>(monster.type),
			static_cast<unsigned int>(pose.serverTick),
			pose.pos[0], pose.pos[1], pose.pos[2], pose.yaw);
	}
}