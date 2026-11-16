#include "Net/NetError.h"          // winsock 계열을 먼저 (ClientWorld → Monster → glew 순서 문제 방지)
#include "CombatEffects.h"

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

namespace
{
	constexpr float SHELL_SCALE = 5.0f;          // 기존 Bullet 과 같은 크기
	constexpr float GRAVITY = -25.0f;            // 파티클 낙하
	constexpr float MONSTER_CENTER_HEIGHT = 0.5f;

	float Rand01() { return static_cast<float>(std::rand()) / static_cast<float>(RAND_MAX); }
}

CombatEffects::~CombatEffects()
{
	// 종료 시점에는 GL 컨텍스트가 이미 닫혔을 수 있어 GL 해제는 하지 않는다 (기존 myTank 와 같은 정책)
	if (m_model != nullptr) {
		if (m_model->vertices) free(m_model->vertices);
		if (m_model->normals)  free(m_model->normals);
		if (m_model->faces)    free(m_model->faces);
		delete m_model;
	}
}

bool CombatEffects::Init()
{
	if (m_model != nullptr)
		return true;

	m_model = new Model{};
	read_obj_file("bullet.obj", m_model);
	if (!m_model->normals || m_model->normal_count == 0) {
		net::Log("CombatEffects", "bullet.obj 를 읽지 못함 - 전투 연출 꺼짐");
		return false;
	}

	InitBuffers(m_vao, m_positionVbo, m_normalVbo, m_ebo,
		m_model->vertices, m_model->normals, m_model->faces,
		m_model->vertex_count, m_model->face_count, m_model->normal_count);
	m_indexCount = static_cast<GLsizei>(m_model->face_count * 3);
	return true;
}

void CombatEffects::Clear()
{
	m_shells.clear();
	m_particles.clear();
}

void CombatEffects::OnFire(std::uint32_t projectileId, std::uint32_t targetMonsterId,
	const glm::vec3& muzzle, float speed)
{
	Shell s;
	s.projectileId = projectileId;
	s.targetMonsterId = targetMonsterId;
	s.pos = muzzle;
	s.speed = speed > 0.0f ? speed : 60.0f;
	m_shells.push_back(s);

	SpawnBurst(muzzle, glm::vec3(1.0f, 0.85f, 0.4f), 5, 6.0f, 0.15f, 0.8f);   // 포구 섬광
}

void CombatEffects::OnProjectileEnd(std::uint32_t projectileId)
{
	m_shells.erase(std::remove_if(m_shells.begin(), m_shells.end(),
		[&](const Shell& s) { return s.projectileId == projectileId; }), m_shells.end());
}

void CombatEffects::SpawnBurst(const glm::vec3& pos, const glm::vec3& color, int count,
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

void CombatEffects::Update(float dt, const ClientWorld& world)
{
	if (dt <= 0.0f)
		return;

	// 포탄: 표적 몬스터의 현재 화면 위치를 따라감 (서버 유도탄과 같은 방식)
	for (auto it = m_shells.begin(); it != m_shells.end();) {
		it->life -= dt;
		const Monster* target = world.FindMonster(it->targetMonsterId);
		if (target == nullptr || it->life <= 0.0f) {
			it = m_shells.erase(it);
			continue;
		}
		const glm::vec3 goal = target->GetRenderPosition() + glm::vec3(0.0f, MONSTER_CENTER_HEIGHT, 0.0f);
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

void CombatEffects::Draw() const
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

void CombatEffects::DrawMesh(const glm::mat4& modelMat, const glm::vec3& color, float alpha) const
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
