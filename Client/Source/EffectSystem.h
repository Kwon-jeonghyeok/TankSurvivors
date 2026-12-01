#pragma once
#include <cstdint>
#include <functional>
#include <unordered_map>
#include <vector>
#include <gl/glew.h>
#include <gl/glm/glm.hpp>
#include "Codec/Protocol.h"     // EntityType
#include "Game/GameTypes.h"     // CombatEvent
#include "MyStruct.h"           // [11/24] MaterialRange

struct Model;
class ClientWorld;
class Tank;

// =============================================================================
// EffectSystem - 화면 연출 (계획서 6장 클라이언트 모듈: EffectSystem)
//   [11/20] CombatEffects 에서 이름을 바꾸고, ClientApp 에 흩어져 있던 연출을 모았다
//   - 서버가 판정한 사건(발사·명중·처치·피격·획득·레벨업 ...)을 받아 화면에만 보여 준다. 판정에는 영향 없음
//   - 포탄: 발사 사건 → 쏜 탱크 포구에서 표적 몬스터·보스의 화면 위치로 날아감.
//           명중·소멸 사건(같은 projectileId)이 오거나 표적이 사라지면 지운다 (명중 판정은 서버)
//   - 파티클: 사건 위치에서 작은 조각이 퍼졌다가 사라짐 (사건 종류마다 색·개수·크기가 다름)
//   - 포신 반동: 발사한 탱크의 포신을 뒤로 젖혔다 복원 (모양만, 충돌체와 무관)
//   - [11/24] 포탄은 player_bullet.obj (모델 재질색, 날아가는 방향으로 회전), 파편은 particle.obj (사건별 색)
//     각각 한 번만 읽어 모든 포탄·파편이 같이 쓴다 (예전: bullet.obj 하나를 같이 씀)
//
//   사용: ClientApp 이 매 프레임 ApplyEvents(사건) → Update(dt) → (그리기 때) Draw()
// =============================================================================
class CameraMain;

class EffectSystem
{
public:
	// playerId → 화면에 있는 탱크 (내 탱크·다른 플레이어 탱크, 없으면 nullptr)
	using TankLookup = std::function<Tank*(int playerId)>;

	EffectSystem() = default;
	~EffectSystem();
	EffectSystem(const EffectSystem&) = delete;
	EffectSystem& operator=(const EffectSystem&) = delete;

	bool Init();                    // GL 컨텍스트가 만들어진 뒤 한 번 (모델·버퍼 준비)
	void Clear();                   // 새 판: 진행 중인 연출과 레벨 기록 모두 제거
	void Release();                 // [11/30] 창을 닫을 때 (GL 컨텍스트가 살아 있을 때) 메시의 GPU 버퍼 해제

	// 이번 프레임에 받은 사건을 연출로 바꾼다 (증강 선택지처럼 UI 가 처리할 사건은 무시)
	void ApplyEvents(const std::vector<CombatEvent>& events, int localPlayerId, const TankLookup& findTank);

	void SpawnParticle(const glm::vec3& pos, const glm::vec3& color, int count,
		float speed, float lifeSeconds, float scale);
	void PlayRecoil(Tank* tank);    // 포신 반동 (tank 가 nullptr 이면 무시)
	// [11/24] 아이템·치유·부활 연출용
	//   SpawnRising: pos 둘레(radius) 에서 위로 떠오르는 조각 (중력 없음) - 치유·부활 빛기둥
	//   SpawnRainbow: 무지개색이 섞인 조각 - 별(무적)
	void SpawnRising(const glm::vec3& pos, const glm::vec3& color, int count,
		float radius, float upSpeed, float lifeSeconds, float scale);
	void SpawnRainbow(const glm::vec3& pos, int count, float speed, float lifeSeconds, float scale);

	void Update(float dt, const ClientWorld& world);
	void Draw(GLuint shaderProgramID, const CameraMain& camera,
        const glm::vec3& lightPos, const glm::vec3& lightColor) const;

	std::size_t GetShellCount() const { return m_shells.size(); }
	std::size_t GetParticleCount() const { return m_particles.size(); }   // [11/17] 측정용

private:
	struct Shell
	{
		std::uint32_t projectileId = 0;
		EntityType targetType = EntityType::Monster;
		std::uint32_t targetId = 0;
		glm::vec3     pos{ 0.0f };
		float         speed = 60.0f;
		float         life = 3.0f;          // 안전장치: 사건이 빠져도 3초 뒤 사라짐
		glm::vec3     dir{ 0.0f, 0.0f, 1.0f };   // [11/24] 마지막으로 움직인 방향 (모델 +Z 를 이 방향으로)
	};
	struct Particle
	{
		glm::vec3 pos{ 0.0f };
		glm::vec3 vel{ 0.0f };
		glm::vec3 color{ 1.0f };
		float     life = 0.0f;
		float     maxLife = 1.0f;
		float     scale = 1.0f;
		float     gravity = 1.0f;       // [11/24] 중력 배율 (0 = 떠오르는 빛 조각)
	};

	void OnFire(std::uint32_t projectileId, EntityType targetType, std::uint32_t targetId,
		const glm::vec3& muzzle, float speed);
	void OnProjectileEnd(std::uint32_t projectileId);      // 명중·소멸: 포탄 연출 제거
	// [11/24] 모델 하나의 GPU 버퍼 + 재질색 (CPU 정점은 올린 뒤 바로 해제)
	struct Mesh
	{
		GLuint  vao = 0, positionVbo = 0, normalVbo = 0, ebo = 0;
		GLsizei indexCount = 0;
		std::vector<MaterialRange> materials;   // 비어 있으면 넘겨 받은 한 색으로
	};
	static bool LoadMesh(const char* file, Mesh& mesh);
	static void ReleaseMesh(Mesh& mesh);   // [11/30]
	// useMaterials: true 면 모델 재질색, false 면 color 한 색
	void DrawMesh(const Mesh& mesh, const glm::mat4& modelMat, const glm::vec3& color, float alpha,
        bool useMaterials, GLuint shaderProgramID, const CameraMain& camera,
        const glm::vec3& lightPos, const glm::vec3& lightColor) const;

	std::vector<Shell>    m_shells;
	std::vector<Particle> m_particles;
	std::unordered_map<int, int> m_shownLevel;   // playerId → 연출에 반영한 레벨 (레벨업 순간에만 효과를 내기 위함)
	float         m_bossSize = 1.0f;             // [11/24] 보스 연출 크기 기준 (생성 사건·매 프레임 보스 크기)
	std::uint32_t m_bossDeathShownId = 0;        // [11/24] 처치 폭발을 이미 보여 준 보스 ID (HP 0 사건이 다시 와도 한 번만)

	Mesh m_shellMesh;       // [11/24] player_bullet.obj
	Mesh m_particleMesh;    // [11/24] particle.obj
};
