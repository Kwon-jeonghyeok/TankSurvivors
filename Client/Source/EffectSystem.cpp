#include "Net/NetError.h"          // winsock 계열을 먼저 (ClientWorld → Monster → glew 순서 문제 방지)
#include "EffectSystem.h"

#include <cstdlib>
#include <cmath>
#include <algorithm>
#include <cstdio>
#include <gl/glm/gtc/matrix_transform.hpp>
#include <gl/glm/gtc/type_ptr.hpp>

#include "ClientWorld.h"
#include "CameraMain.h"
#include "MyStruct.h"
#include "MyUtils.h"
#include "Tank.h"                // [11/20] 포구 위치·포신 반동·탱크 중심
#include "Codec/Protocol.h"      // EntityType

namespace
{
	constexpr float SHELL_SCALE = 5.0f;          // 기존 Bullet 과 같은 크기 ([11/24] player_bullet 길이 0.12 → 약 0.6)
	constexpr float GRAVITY = -25.0f;            // 파티클 낙하
	constexpr float PARTICLE_SIZE = 1.6f;        // [11/24] 모든 파편 크기 배율 (작아서 잘 안 보여 1.0 → 1.6). 여기만 바꾸면 전체가 같이 바뀜
	constexpr float MONSTER_CENTER_HEIGHT = 0.5f;

	float Rand01() { return static_cast<float>(std::rand()) / static_cast<float>(RAND_MAX); }
}

EffectSystem::~EffectSystem()
{
	// 종료 시점에는 GL 컨텍스트가 이미 닫혔을 수 있어 GL 해제는 하지 않는다 → [11/30] 창을 닫을 때 Release()
	// [11/24] CPU 쪽 정점은 LoadMesh 에서 GPU 에 올린 뒤 바로 해제하므로 여기서 지울 것이 없다
}

// [11/30] 창을 닫을 때 (ClientApp::OnClose, GL 컨텍스트가 살아 있을 때)
void EffectSystem::Release()
{
	Clear();
	ReleaseMesh(m_shellMesh);
	ReleaseMesh(m_particleMesh);
}

void EffectSystem::ReleaseMesh(Mesh& mesh)
{
	if (mesh.vao) glDeleteVertexArrays(1, &mesh.vao);
	const GLuint buffers[] = { mesh.positionVbo, mesh.normalVbo, mesh.ebo };
	glDeleteBuffers(3, buffers);            // 0 은 무시된다
	mesh = Mesh{};
}

// [11/24] OBJ 하나를 GPU 에 올리고 같은 이름의 재질색(.materials.json)을 읽는다
bool EffectSystem::LoadMesh(const char* file, Mesh& mesh)
{
	if (mesh.indexCount != 0)
		return true;

	std::FILE* f = nullptr;                      // read_obj_file 은 파일이 없으면 프로그램을 끝내므로 먼저 확인
	if (fopen_s(&f, file, "r") != 0 || f == nullptr) {
		net::Log("EffectSystem", "%s 를 찾지 못함 - 이 연출은 꺼짐", file);
		return false;
	}
	std::fclose(f);

	Model model{};
	read_obj_file(file, &model);
	bool ok = (model.normals != nullptr && model.normal_count > 0 && model.face_count > 0);
	if (ok) {
		InitBuffers(mesh.vao, mesh.positionVbo, mesh.normalVbo, mesh.ebo,
			model.vertices, model.normals, model.faces,
			model.vertex_count, model.face_count, model.normal_count);
		mesh.indexCount = static_cast<GLsizei>(model.face_count * 3);
		LoadMaterialRanges(file, mesh.indexCount, mesh.materials);
	}
	else {
		net::Log("EffectSystem", "%s 를 읽지 못함 - 이 연출은 꺼짐", file);
	}
	if (model.vertices) free(model.vertices);
	if (model.normals)  free(model.normals);
	if (model.faces)    free(model.faces);
	return ok;
}

bool EffectSystem::Init()
{
	const bool shellOk = LoadMesh("player_bullet.obj", m_shellMesh);     // [11/24] 포탄 (예전 bullet.obj)
	const bool particleOk = LoadMesh("particle.obj", m_particleMesh);    // [11/24] 파편 (예전 bullet.obj)
	return shellOk && particleOk;
}

void EffectSystem::Clear()
{
	m_shells.clear();
	m_particles.clear();
	m_shownLevel.clear();                   // 새 판은 모두 1레벨부터
	m_bossSize = 1.0f;                      // [11/24]
	m_bossDeathShownId = 0;
}

// [11/20] ClientApp::ProcessCombatEffects 에서 옮겨 옴 (사건 종류별 연출. 색·개수·크기 값은 그대로)
void EffectSystem::ApplyEvents(const std::vector<CombatEvent>& events, int localPlayerId, const TankLookup& findTank)
{
	for (const CombatEvent& e : events) {
		const glm::vec3 at(e.pos[0], e.pos[1], e.pos[2]);
		switch (e.kind) {
		case CombatEventKind::Fire: {
			Tank* shooter = findTank(static_cast<int>(e.sourceId));
			glm::vec3 muzzle = at;
			if (shooter)
				muzzle = shooter->GetBulletInitLoc();   // 화면상 포구 위치에서 출발
			PlayRecoil(shooter);                       // 포신 반동
			OnFire(e.projectileId, static_cast<EntityType>(e.targetType), e.targetId, muzzle, e.value);
			break;
		}
		case CombatEventKind::MonsterHit:
			OnProjectileEnd(e.projectileId);
			if (e.targetType == static_cast<std::uint8_t>(EntityType::Boss)) {
				// [11/24] 보스 명중: 큰 몸에 묻히지 않게 더 많이·크게, 보라 조각을 섞음
				SpawnParticle(at, glm::vec3(1.0f, 0.55f, 0.1f), 16, 14.0f, 0.45f, 1.8f);
				SpawnParticle(at, glm::vec3(0.8f, 0.4f, 1.0f), 8, 10.0f, 0.4f, 1.4f);
			}
			else {
				SpawnParticle(at, glm::vec3(1.0f, 0.55f, 0.1f), 8, 10.0f, 0.35f, 1.2f);    // 명중: 주황
			}
			break;
		// ---- [11/24] 보스 ----
		case CombatEventKind::BossSpawn: {
			// 등장: 보라 폭발 + 보라 빛이 솟아오름 (보스 크기에 맞춰)
			m_bossSize = (std::max)(1.0f, e.bossSpawn.size);
			m_bossDeathShownId = 0;
			const float s = (std::max)(1.0f, m_bossSize * 0.5f);
			SpawnParticle(at + glm::vec3(0, 0.5f * s, 0), glm::vec3(0.7f, 0.3f, 1.0f), 60, 16.0f * s, 1.0f, 2.2f * s);
			SpawnRising(at, glm::vec3(0.85f, 0.5f, 1.0f), 40, 1.5f * s, 9.0f, 1.4f, 1.8f * s);
			break;
		}
		case CombatEventKind::BossHp: {
			// 처치: HP 0 이 처음 온 순간 큰 폭발 (주황 불꽃 + 노란 섬광 + 회색 연기). 승리 화면 전환은 별도 작업(11/26)
			if (e.value > 0.0f || e.targetId == 0 || m_bossDeathShownId == e.targetId)
				break;
			m_bossDeathShownId = e.targetId;
			const float s = (std::max)(1.0f, m_bossSize * 0.5f);
			const glm::vec3 c = at + glm::vec3(0, 0.5f * s, 0);
			SpawnParticle(c, glm::vec3(1.0f, 0.95f, 0.6f), 50, 26.0f * s, 0.6f, 2.4f * s);   // 노란 섬광
			SpawnParticle(c, glm::vec3(1.0f, 0.5f, 0.1f), 90, 20.0f * s, 1.2f, 2.2f * s);    // 주황 불꽃
			SpawnParticle(c, glm::vec3(0.75f, 0.35f, 1.0f), 40, 14.0f * s, 1.0f, 1.8f * s);  // 보라 파편
			SpawnRising(at, glm::vec3(0.35f, 0.33f, 0.33f), 60, 2.0f * s, 4.0f, 2.5f, 2.6f * s);   // 회색 연기
			break;
		}
		case CombatEventKind::MonsterKill:
			SpawnParticle(at + glm::vec3(0, 0.5f, 0), glm::vec3(1.0f, 0.9f, 0.2f), 20, 14.0f, 0.6f, 1.8f);   // 처치: 노랑, 크게
			break;
		case CombatEventKind::MonsterSpawn:
			SpawnParticle(at, glm::vec3(0.7f, 0.3f, 1.0f), 10, 6.0f, 0.5f, 1.2f);     // 생성: 보라
			break;
		case CombatEventKind::PlayerHit:
			SpawnParticle(at + glm::vec3(0, 1.0f, 0), glm::vec3(1.0f, 0.1f, 0.1f), 6, 8.0f, 0.3f, 1.0f);   // 피격: 빨강
			break;
		case CombatEventKind::PlayerDead:
			SpawnParticle(at + glm::vec3(0, 1.0f, 0), glm::vec3(0.3f, 0.3f, 0.3f), 30, 12.0f, 1.0f, 2.0f); // 사망: 회색 연기
			break;
		case CombatEventKind::Despawn:
			if (e.targetType == static_cast<std::uint8_t>(EntityType::Projectile))
				OnProjectileEnd(e.targetId);
			break;
		// ---- [11/17] 경험치 ----
		case CombatEventKind::DropPickup: {
			// 구슬이 있던 자리에서 하늘색 조각. 내가 주웠으면 더 크게
			const bool mine = (static_cast<int>(e.sourceId) == localPlayerId);
			SpawnParticle(at + glm::vec3(0, 0.8f, 0), glm::vec3(0.3f, 0.9f, 1.0f),
				mine ? 14 : 6, mine ? 9.0f : 6.0f, 0.4f, mine ? 1.4f : 1.0f);
			break;
		}
		case CombatEventKind::PlayerXp: {
			// 레벨이 오른 순간에만 탱크 위에서 금색 효과 (경험치만 오를 때는 없음)
			const int playerId = static_cast<int>(e.targetId);
			const int level = static_cast<int>(e.sourceId);
			auto it = m_shownLevel.try_emplace(playerId, 1).first;
			if (level > it->second) {
				glm::vec3 p = at;
				if (Tank* tank = findTank(playerId))
					p = tank->GetCenter();
				SpawnParticle(p + glm::vec3(0, 1.5f, 0), glm::vec3(1.0f, 0.85f, 0.2f), 30, 10.0f, 0.8f, 1.6f);
				it->second = level;
			}
			break;
		}
		// ---- [11/24] 아이템·치유·부활·별: 종류마다 색을 달리해 한눈에 구분되게 ----
		//   치유는 탱크(청록·녹색)와 겹치지 않게 분홍, 부활은 흰·금색, 별은 무지개
		case CombatEventKind::ItemPickup: {
			const ItemType type = (ItemType)static_cast<std::uint8_t>(e.value);
			const int playerId = static_cast<int>(e.sourceId);
			glm::vec3 p = at;
			if (Tank* tank = findTank(playerId))
				p = tank->GetCenter();
			SpawnParticle(p + glm::vec3(0, 1.0f, 0), glm::vec3(1.0f, 1.0f, 1.0f), 12, 9.0f, 0.4f, 1.6f);   // 획득 순간 흰 반짝임
			switch (type)
			{
			case ItemType::item_heal:      // 하트: 분홍
				SpawnParticle(p + glm::vec3(0, 1.2f, 0), glm::vec3(1.0f, 0.35f, 0.6f), 24, 12.0f, 0.8f, 1.6f);
				break;
			case ItemType::item_revive:    // 앙크: 금색
				SpawnParticle(p + glm::vec3(0, 1.2f, 0), glm::vec3(1.0f, 0.85f, 0.3f), 24, 12.0f, 0.8f, 1.6f);
				break;
			case ItemType::item_star:      // 별: 무지개
				SpawnRainbow(p + glm::vec3(0, 1.2f, 0), 30, 13.0f, 0.8f, 1.6f);
				break;
			default:
				break;
			}
			break;
		}
		case CombatEventKind::PlayerHeal: {
			// 치유받은 탱크 둘레에서 분홍 빛이 떠오름. 다른 사람이 발동했으면 발동한 사람에게도 작게
			const int playerId = static_cast<int>(e.targetId);
			glm::vec3 p = at;
			if (Tank* tank = findTank(playerId))
				p = tank->GetCenter();
			SpawnRising(p, glm::vec3(1.0f, 0.35f, 0.6f), 32, 1.6f, 4.5f, 1.3f, 1.4f);
			SpawnParticle(p + glm::vec3(0, 1.0f, 0), glm::vec3(1.0f, 0.7f, 0.85f), 14, 7.0f, 0.5f, 1.2f);
			const int healerId = static_cast<int>(e.sourceId);
			if (healerId != 0 && healerId != playerId) {
				if (Tank* healer = findTank(healerId))
					SpawnParticle(healer->GetCenter() + glm::vec3(0, 1.2f, 0), glm::vec3(1.0f, 0.35f, 0.6f), 10, 7.0f, 0.5f, 1.2f);
			}
			break;
		}
		case CombatEventKind::PlayerRevive: {
			// 부활: 잔해 자리에 흰·금색 빛기둥 + 바닥에 금색 고리
			const int playerId = static_cast<int>(e.targetId);
			glm::vec3 p = at;
			if (Tank* tank = findTank(playerId))
				p = tank->GetCenter();
			SpawnRising(p, glm::vec3(1.0f, 1.0f, 0.9f), 40, 0.5f, 12.0f, 1.5f, 1.6f);   // 가운데 흰 기둥
			SpawnRising(p, glm::vec3(1.0f, 0.8f, 0.25f), 50, 1.8f, 6.5f, 1.8f, 1.8f);   // 둘레 금색
			SpawnParticle(p + glm::vec3(0, 0.4f, 0), glm::vec3(1.0f, 0.85f, 0.3f), 40, 16.0f, 0.6f, 1.6f);
			break;
		}
		case CombatEventKind::PlayerBuff: {
			// 별 무적 시작: 무지개 조각 / 끝: 회색 연기 (탱크 무지개색은 Tank 가 따로 표시)
			const int playerId = static_cast<int>(e.targetId);
			glm::vec3 p = at;
			if (Tank* tank = findTank(playerId))
				p = tank->GetCenter();
			if (e.value > 0.0f)
				SpawnRainbow(p + glm::vec3(0, 1.0f, 0), 48, 15.0f, 1.0f, 1.8f);
			else
				SpawnParticle(p + glm::vec3(0, 1.0f, 0), glm::vec3(0.7f, 0.7f, 0.75f), 18, 7.0f, 0.7f, 1.4f);
			break;
		}
		case CombatEventKind::PlayerFreeze: {
			// [11/24] 빙결: 하늘색 얼음 조각이 튀고 흰 서리가 탱크 둘레에서 솟음 (탱크 얼음색은 Tank 가 표시)
			const int playerId = static_cast<int>(e.targetId);
			glm::vec3 p = at;
			if (Tank* tank = findTank(playerId))
				p = tank->GetCenter();
			SpawnParticle(p + glm::vec3(0, 0.8f, 0), glm::vec3(0.55f, 0.85f, 1.0f), 36, 12.0f, 0.7f, 1.6f);   // 얼음 조각
			SpawnRising(p, glm::vec3(0.9f, 0.97f, 1.0f), 40, 1.7f, 3.5f, 1.4f, 1.5f);                         // 흰 서리
			break;
		}
		default:                            // 증강 선택지·적용은 UI (ClientApp) 가 처리
			break;
		}
	}
}

void EffectSystem::PlayRecoil(Tank* tank)
{
	if (tank)
		tank->PlayRecoil();
}

void EffectSystem::OnFire(std::uint32_t projectileId, EntityType targetType, std::uint32_t targetId,
	const glm::vec3& muzzle, float speed)
{
	if (targetId == 0 || (targetType != EntityType::Monster && targetType != EntityType::Boss))
		return;

	Shell s;
	s.projectileId = projectileId;
	s.targetType = targetType;
	s.targetId = targetId;
	s.pos = muzzle;
	s.speed = speed > 0.0f ? speed : 60.0f;
	m_shells.push_back(s);

	SpawnParticle(muzzle, glm::vec3(1.0f, 0.85f, 0.4f), 5, 6.0f, 0.15f, 0.8f);   // 포구 섬광
}

void EffectSystem::OnProjectileEnd(std::uint32_t projectileId)
{
	m_shells.erase(std::remove_if(m_shells.begin(), m_shells.end(),
		[&](const Shell& s) { return s.projectileId == projectileId; }), m_shells.end());
}

void EffectSystem::SpawnParticle(const glm::vec3& pos, const glm::vec3& color, int count,
	float speed, float lifeSeconds, float scale)
{
	for (int i = 0; i < count; i++) {
		Particle p;
		p.pos = pos;
		// 위쪽 반구로 무작위 방향
		glm::vec3 dir(Rand01() * 2.0f - 1.0f, Rand01() * 0.8f + 0.2f, Rand01() * 2.0f - 1.0f);
		p.vel = glm::normalize(dir) * speed * (0.5f + Rand01() * 0.5f);
		p.color = color;
		p.maxLife = lifeSeconds * (0.7f + Rand01() * 0.6f);
		p.life = p.maxLife;
		p.scale = scale;
		m_particles.push_back(p);
	}
}

// [11/24] 둘레에서 위로 떠오르는 조각 (중력 없음, 살짝 퍼짐)
void EffectSystem::SpawnRising(const glm::vec3& pos, const glm::vec3& color, int count,
	float radius, float upSpeed, float lifeSeconds, float scale)
{
	constexpr float TWO_PI = 6.2831853f;
	for (int i = 0; i < count; i++) {
		const float a = Rand01() * TWO_PI;
		const float r = radius * (0.3f + Rand01() * 0.7f);
		Particle p;
		p.pos = pos + glm::vec3(std::cos(a) * r, Rand01() * 0.4f, std::sin(a) * r);
		p.vel = glm::vec3(std::cos(a) * 0.4f, upSpeed * (0.6f + Rand01() * 0.4f), std::sin(a) * 0.4f);
		p.color = color;
		p.maxLife = lifeSeconds * (0.7f + Rand01() * 0.6f);
		p.life = p.maxLife;
		p.scale = scale;
		p.gravity = 0.0f;
		m_particles.push_back(p);
	}
}

// [11/24] 무지개색 조각: 색상환을 고르게 나눠 섞는다
void EffectSystem::SpawnRainbow(const glm::vec3& pos, int count, float speed, float lifeSeconds, float scale)
{
	static const glm::vec3 RAINBOW[6] = {
		{ 1.0f, 0.25f, 0.25f }, { 1.0f, 0.65f, 0.2f }, { 1.0f, 1.0f, 0.3f },
		{ 0.3f, 1.0f, 0.4f },  { 0.3f, 0.6f, 1.0f },  { 0.75f, 0.35f, 1.0f },
	};
	for (int i = 0; i < count; i++)
		SpawnParticle(pos, RAINBOW[i % 6], 1, speed, lifeSeconds, scale);
}

void EffectSystem::Update(float dt, const ClientWorld& world)
{
	if (const Boss* boss = world.GetBoss())        // [11/24] 보스가 흡수로 커지면 처치 폭발도 그 크기로
		m_bossSize = (std::max)(1.0f, boss->GetSize());

	if (dt <= 0.0f)
		return;

	// 포탄은 사건의 대상 종류·ID로 찾은 표적을 추적한다. 명중·소멸은 서버 사건이 결정한다.
	for (auto it = m_shells.begin(); it != m_shells.end();) {
		it->life -= dt;
		glm::vec3 goal{ 0.0f };
		bool hasTarget = false;
		switch (it->targetType)
		{
		case EntityType::Monster:
		{
			const Monster* target = world.FindMonster(it->targetId);
			if (target != nullptr)
			{
				goal = target->GetRenderPosition() + glm::vec3(0.0f, MONSTER_CENTER_HEIGHT, 0.0f);
				hasTarget = true;
			}
			break;
		}
		case EntityType::Boss:
		{
			const Boss* target = world.GetBoss();
			if (target != nullptr && target->GetBossId() == it->targetId && target->IsAlive())
			{
				const auto& pos = target->GetRenderPosition();
				goal = glm::vec3(pos[0], pos[1] + target->GetSize() * 0.5f, pos[2]);
				hasTarget = true;
			}
			break;
		}
		default:
			break;
		}
		if (!hasTarget || it->life <= 0.0f)
		{
			it = m_shells.erase(it);
			continue;
		}
		const glm::vec3 d = goal - it->pos;
		const float dist = glm::length(d);
		const float step = it->speed * dt;
		if (dist > 1e-4f)
			it->dir = d / dist;    // [11/24] 모델 앞(+Z)을 날아가는 방향으로
		if (dist <= step) {
			it->pos = goal;        // 도착: 명중 사건이 오면 지워진다 (오기 전까지 표적에 붙어 있음)
		}
		else {
			it->pos += d / dist * step;
		}
		++it;
	}

	for (auto it = m_particles.begin(); it != m_particles.end();) {
		it->life -= dt;
		if (it->life <= 0.0f) {
			it = m_particles.erase(it);
			continue;
		}
		it->vel.y += GRAVITY * it->gravity * dt;   // [11/24] 떠오르는 조각은 gravity 0
		it->pos += it->vel * dt;
		++it;
	}
}

void EffectSystem::Draw(GLuint shaderProgramID, const CameraMain& camera,
        const glm::vec3& lightPos, const glm::vec3& lightColor) const
{
	// [11/24] 포탄: player_bullet 의 +Z 를 진행 방향으로 (yaw = 수평 방향, pitch = 위아래)
	if (m_shellMesh.indexCount != 0) {
		for (const Shell& s : m_shells) {
			const float yaw = std::atan2(s.dir.x, s.dir.z);
			const float pitch = -std::asin(std::clamp(s.dir.y, -1.0f, 1.0f));
			const glm::mat4 m = glm::translate(glm::mat4(1.0f), s.pos) *
				glm::rotate(glm::mat4(1.0f), yaw, glm::vec3(0.0f, 1.0f, 0.0f)) *
				glm::rotate(glm::mat4(1.0f), pitch, glm::vec3(1.0f, 0.0f, 0.0f)) *
				glm::scale(glm::mat4(1.0f), glm::vec3(SHELL_SCALE));
			DrawMesh(m_shellMesh, m, glm::vec3(0.2f, 0.2f, 0.2f), 1.0f, true, shaderProgramID, camera, lightPos, lightColor);   // 모델 재질색 (파일이 없으면 기존 회색)
		}
	}
	// 파편: particle.obj 모양, 색은 사건별 색 그대로 (명중 주황·처치 노랑·피격 빨강 ...)
	if (m_particleMesh.indexCount != 0) {
		for (const Particle& p : m_particles) {
			const float k = p.life / p.maxLife;                  // 1 → 0 으로 줄어들며 사라짐
			const glm::mat4 m = glm::translate(glm::mat4(1.0f), p.pos) *
				glm::scale(glm::mat4(1.0f), glm::vec3(PARTICLE_SIZE * p.scale * (0.4f + 0.6f * k)));
			DrawMesh(m_particleMesh, m, p.color, k, false, shaderProgramID, camera, lightPos, lightColor);
		}
	}
}

void EffectSystem::DrawMesh(const Mesh& mesh, const glm::mat4& modelMat, const glm::vec3& color, float alpha,
	bool useMaterials, GLuint shaderProgramID, const CameraMain& camera,
        const glm::vec3& lightPos, const glm::vec3& lightColor) const
{
	glUseProgram(shaderProgramID);
	glBindVertexArray(mesh.vao);

	glUniform3fv(glGetUniformLocation(shaderProgramID, "lightPos"), 1, glm::value_ptr(lightPos));
	glUniform3fv(glGetUniformLocation(shaderProgramID, "lightColor"), 1, glm::value_ptr(lightColor));
	glUniformMatrix4fv(glGetUniformLocation(shaderProgramID, "model"), 1, GL_FALSE, glm::value_ptr(modelMat));
	glUniformMatrix4fv(glGetUniformLocation(shaderProgramID, "view"), 1, GL_FALSE, glm::value_ptr(camera.GetViewMatrix()));
	glUniformMatrix4fv(glGetUniformLocation(shaderProgramID, "projection"), 1, GL_FALSE, glm::value_ptr(camera.GetProjectionMatrix()));

	const glm::vec3& cameraPos = camera.GetEye();
	glUniform3fv(glGetUniformLocation(shaderProgramID, "viewPos"), 1, glm::value_ptr(cameraPos));
	glUniform1f(glGetUniformLocation(shaderProgramID, "alpha"), alpha);

	const GLint colorLoc = glGetUniformLocation(shaderProgramID, "objectColor");
	if (useMaterials && !mesh.materials.empty()) {
		DrawMaterialRanges(mesh.materials, colorLoc);      // [11/24] 모델 재질색
	}
	else {
		glUniform3fv(colorLoc, 1, glm::value_ptr(color));
		glDrawElements(GL_TRIANGLES, mesh.indexCount, GL_UNSIGNED_INT, nullptr);
	}
	glBindVertexArray(0);
}
