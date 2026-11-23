#include "Net/NetError.h"          // winsock 계열을 먼저 (ClientWorld → Monster → glew 순서 문제 방지)
#include "EffectSystem.h"

#include <cstdlib>
#include <cmath>
#include <algorithm>
#include <gl/glm/gtc/matrix_transform.hpp>
#include <gl/glm/gtc/type_ptr.hpp>

#include "ClientWorld.h"
#include "CameraMain.h"
#include "MyStruct.h"
#include "MyUtils.h"
#include "MyExtern.h"
#include "Tank.h"                // [11/20] 포구 위치·포신 반동·탱크 중심
#include "Codec/Protocol.h"      // EntityType

namespace
{
	constexpr float SHELL_SCALE = 5.0f;          // 기존 Bullet 과 같은 크기
	constexpr float GRAVITY = -25.0f;            // 파티클 낙하
	constexpr float MONSTER_CENTER_HEIGHT = 0.5f;

	float Rand01() { return static_cast<float>(std::rand()) / static_cast<float>(RAND_MAX); }
}

EffectSystem::~EffectSystem()
{
	// 종료 시점에는 GL 컨텍스트가 이미 닫혔을 수 있어 GL 해제는 하지 않는다 (기존 myTank 와 같은 정책)
	if (m_model != nullptr) {
		if (m_model->vertices) free(m_model->vertices);
		if (m_model->normals)  free(m_model->normals);
		if (m_model->faces)    free(m_model->faces);
		delete m_model;
	}
}

bool EffectSystem::Init()
{
	if (m_model != nullptr)
		return true;

	m_model = new Model{};
	read_obj_file("bullet.obj", m_model);
	if (!m_model->normals || m_model->normal_count == 0) {
		net::Log("EffectSystem", "bullet.obj 를 읽지 못함 - 전투 연출 꺼짐");
		return false;
	}

	InitBuffers(m_vao, m_positionVbo, m_normalVbo, m_ebo,
		m_model->vertices, m_model->normals, m_model->faces,
		m_model->vertex_count, m_model->face_count, m_model->normal_count);
	m_indexCount = static_cast<GLsizei>(m_model->face_count * 3);
	return true;
}

void EffectSystem::Clear()
{
	m_shells.clear();
	m_particles.clear();
	m_shownLevel.clear();                   // 새 판은 모두 1레벨부터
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
			SpawnParticle(at, glm::vec3(1.0f, 0.55f, 0.1f), 8, 10.0f, 0.35f, 1.2f);    // 명중: 주황
			break;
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
		case CombatEventKind::ItemPickup: {
			const ItemType type = (ItemType)static_cast<std::uint8_t>(e.value);
			const int playerId = static_cast<int>(e.sourceId);
			glm::vec3 p = at;
			if (Tank* tank = findTank(playerId))
				p = tank->GetCenter();
			SpawnParticle(p + glm::vec3(0, 0.5f, 0), glm::vec3(1.0f, 1.0f, 1.0f), 5, 8.0f, 1.3f, 3.0f);
			switch (type)
			{
			case ItemType::item_heal:
				SpawnParticle(p + glm::vec3(0, 1.0f, 0), glm::vec3(1.0f, 0.5f, 0.5f), 15, 12.0f, 1.3f, 1.0f);
				break;
			case ItemType::item_revive:
				SpawnParticle(p + glm::vec3(0, 1.0f, 0), glm::vec3(1.0f, 0.5f, 0.5f), 15, 12.0f, 1.3f, 1.0f);
				break;
			case ItemType::item_star:
				SpawnParticle(p + glm::vec3(0, 1.0f, 0), glm::vec3(1.0f, 0.5f, 0.5f), 5, 12.0f, 1.3f, 1.0f);
				SpawnParticle(p + glm::vec3(0, 1.0f, 0), glm::vec3(0.5f, 1.0f, 0.5f), 5, 12.0f, 1.3f, 1.0f);
				SpawnParticle(p + glm::vec3(0, 1.0f, 0), glm::vec3(0.5f, 0.5f, 1.0f), 5, 12.0f, 1.3f, 1.0f);
				break;
			}
			break;
		}
		case CombatEventKind::PlayerHeal: {
			const int playerId = static_cast<int>(e.targetId);
			glm::vec3 p = at;
			if (Tank* tank = findTank(playerId))
				p = tank->GetCenter();
			SpawnParticle(p + glm::vec3(0, 0.5f, 0), glm::vec3(1.0f, 0.5f, 0.5f), 10, 12.0f, 1.3f, 2.0f);
			break;
		}
		case CombatEventKind::PlayerRevive: {
			const int playerId = static_cast<int>(e.targetId);
			glm::vec3 p = at;
			if (Tank* tank = findTank(playerId))
				p = tank->GetCenter();
			SpawnParticle(p + glm::vec3(0, 0.5f, 0), glm::vec3(0.3f, 0.5f, 0.4f), 20, 30.0f, 3.0f, 4.0f);
			SpawnParticle(p + glm::vec3(0, 0.5f, 0), glm::vec3(0.3f, 0.5f, 0.4f), 20, 40.0f, 3.0f, 4.0f);
			SpawnParticle(p + glm::vec3(0, 0.5f, 0), glm::vec3(0.3f, 0.5f, 0.4f), 20, 50.0f, 3.0f, 4.0f);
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

void EffectSystem::Update(float dt, const ClientWorld& world)
{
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
		it->vel.y += GRAVITY * dt;
		it->pos += it->vel * dt;
		++it;
	}
}

void EffectSystem::Draw() const
{
	if (m_indexCount == 0)
		return;

	for (const Shell& s : m_shells) {
		const glm::mat4 m = glm::translate(glm::mat4(1.0f), s.pos) *
			glm::scale(glm::mat4(1.0f), glm::vec3(SHELL_SCALE));
		DrawMesh(m, glm::vec3(0.2f, 0.2f, 0.2f), 1.0f);
	}
	for (const Particle& p : m_particles) {
		const float k = p.life / p.maxLife;                  // 1 → 0 으로 줄어들며 사라짐
		const glm::mat4 m = glm::translate(glm::mat4(1.0f), p.pos) *
			glm::scale(glm::mat4(1.0f), glm::vec3(p.scale * (0.4f + 0.6f * k)));
		DrawMesh(m, p.color, k);
	}
}

void EffectSystem::DrawMesh(const glm::mat4& modelMat, const glm::vec3& color, float alpha) const
{
	glUseProgram(shaderProgramID);
	glBindVertexArray(m_vao);

	glUniform3fv(glGetUniformLocation(shaderProgramID, "lightPos"), 1, glm::value_ptr(lightPos));
	glUniform3fv(glGetUniformLocation(shaderProgramID, "lightColor"), 1, glm::value_ptr(lightColor));
	glUniformMatrix4fv(glGetUniformLocation(shaderProgramID, "model"), 1, GL_FALSE, glm::value_ptr(modelMat));
	glUniformMatrix4fv(glGetUniformLocation(shaderProgramID, "view"), 1, GL_FALSE, glm::value_ptr(gViewMat));
	glUniformMatrix4fv(glGetUniformLocation(shaderProgramID, "projection"), 1, GL_FALSE, glm::value_ptr(gProjMat));

	glm::vec3 cameraPos(0.0f);
	if (myMainCamera)
		cameraPos = myMainCamera->GetEye();
	glUniform3fv(glGetUniformLocation(shaderProgramID, "viewPos"), 1, glm::value_ptr(cameraPos));
	glUniform3fv(glGetUniformLocation(shaderProgramID, "objectColor"), 1, glm::value_ptr(color));
	glUniform1f(glGetUniformLocation(shaderProgramID, "alpha"), alpha);

	glDrawElements(GL_TRIANGLES, m_indexCount, GL_UNSIGNED_INT, nullptr);
	glBindVertexArray(0);
}
