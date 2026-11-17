#pragma once
#include <cstdint>
#include <vector>
#include <gl/glew.h>
#include <gl/glm/glm.hpp>

struct Model;
class ClientWorld;

// =============================================================================
// CombatEffects - 전투 사건 연출 (계획서 EffectSystem, 11/15 권정혁·11/14 신승민 일정)
//   - 서버가 판정한 사건(Fire·MonsterHit·MonsterKill·PlayerHit ...)을 받아 화면에만 보여 준다
//   - 포탄: Fire 사건 → 쏜 탱크 포구에서 표적 몬스터의 화면 위치로 날아감.
//           명중·소멸 사건(같은 projectileId)이 오거나 표적이 사라지면 지운다 (명중 판정은 서버)
//   - 파티클: 명중·처치·피격·생성 위치에서 작은 조각이 퍼졌다가 사라짐
//   - 포탄 모델(bullet.obj)을 한 번만 읽어 모든 포탄·파티클이 같이 쓴다
// =============================================================================
class CombatEffects
{
public:
	CombatEffects() = default;
	~CombatEffects();
	CombatEffects(const CombatEffects&) = delete;
	CombatEffects& operator=(const CombatEffects&) = delete;

	bool Init();                    // GL 컨텍스트가 만들어진 뒤 한 번 (모델·버퍼 준비)
	void Clear();                   // 새 판: 진행 중인 연출 모두 제거

	void OnFire(std::uint32_t projectileId, std::uint32_t targetMonsterId,
		const glm::vec3& muzzle, float speed);
	void OnProjectileEnd(std::uint32_t projectileId);      // 명중·소멸: 포탄 연출 제거
	void SpawnBurst(const glm::vec3& pos, const glm::vec3& color, int count,
		float speed, float lifeSeconds, float scale);

	void Update(float dt, const ClientWorld& world);
	void Draw() const;

	std::size_t GetShellCount() const { return m_shells.size(); }
	std::size_t GetParticleCount() const { return m_particles.size(); }   // [11/17] 측정용

private:
	struct Shell
	{
		std::uint32_t projectileId = 0;
		std::uint32_t targetMonsterId = 0;
		glm::vec3     pos{ 0.0f };
		float         speed = 60.0f;
		float         life = 3.0f;          // 안전장치: 사건이 빠져도 3초 뒤 사라짐
	};
	struct Particle
	{
		glm::vec3 pos{ 0.0f };
		glm::vec3 vel{ 0.0f };
		glm::vec3 color{ 1.0f };
		float     life = 0.0f;
		float     maxLife = 1.0f;
		float     scale = 1.0f;
	};

	void DrawMesh(const glm::mat4& modelMat, const glm::vec3& color, float alpha) const;

	std::vector<Shell>    m_shells;
	std::vector<Particle> m_particles;

	Model*  m_model = nullptr;
	GLuint  m_vao = 0, m_positionVbo = 0, m_normalVbo = 0, m_ebo = 0;
	GLsizei m_indexCount = 0;
};
