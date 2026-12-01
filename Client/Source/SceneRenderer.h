#pragma once
#include <cstddef>
#include <memory>
#include <unordered_map>
#include <gl/glew.h>
#include <gl/glm/glm.hpp>
#include "RangedBulletRenderer.h"
#include "BossRenderer.h"
#include "CageRenderer.h"
#include "ShieldRenderer.h"
#include "ItemRenderer.h"
#include "TerrainRenderer.h"

class ClientWorld;
class EffectSystem;
class Tank;
class Terrain;
class CameraMain;

// =============================================================================
// SceneRenderer - 3D 월드 그리기 (계획서 6장 클라이언트 모듈: SceneRenderer)
//   [11/20] ClientApp::DrawPlay 에 섞여 있던 3D 그리기를 모았다. 그리는 순서·값은 그대로
//   - 시간에 따른 조명·하늘색 → 지형 → 탱크·방패 → 몬스터 → 원거리 탄·경험치구 → 포탄·파티클
//     → 보스·스테이지·얼음 → 하늘(스카이박스)
//   - 여러 개를 같이 쓰는 모델(원거리 탄·경험치구 bullet.obj, 방패 shield.obj)을 한 번만 읽어 가진다
//   - 구간별 그리기 시간을 재서 5초마다 [그리기] 로그 (끊김 원인 찾기용)
//   - 모든 플레이어 탱크를 만들고·따라가게 하고·포탑을 조준시킨다 ([11/20] 계획서 TankView 역할)
//   - UI(HP 바·경험치 바·증강 선택지)와 화면 교체(glutSwapBuffers)는 ClientApp 이 한다
// =============================================================================
class SceneRenderer
{
public:
	SceneRenderer();
	~SceneRenderer();
	SceneRenderer(const SceneRenderer&) = delete;
	SceneRenderer& operator=(const SceneRenderer&) = delete;

	// GL 준비 직후, 모델을 초기화하기 전에 공용 셰이더를 만든다.
	bool InitShader();
	void RebuildTerrain(const Terrain& terrain);
	bool Init();                    // GL 컨텍스트가 만들어진 뒤 한 번 (모델 읽기). 하나라도 실패하면 false
	void Release();                 // 창이 닫힐 때 (GL 컨텍스트가 살아 있을 때)

	// 판 시작 뒤 지난 시간(초)으로 조명·하늘을 정하고 3D 월드를 그린다 (화면 지우기 ~ 하늘까지)
	//   [11/20] 계획서 이름 Draw (기존 DrawWorld). 다른 플레이어 탱크도 여기서 그린다
	void Draw(float inGameTime, const ClientWorld& world, const EffectSystem& effects,
		const CameraMain& camera, int windowWidth, int windowHeight);

	// UI 그리기에 걸린 시간(마지막 구간)을 넘겨 받아 기록하고, 5초마다 [그리기] 로그
	void NoteUiTime(double ms, const ClientWorld& world, const EffectSystem& effects);

	// 내 탱크와 원격 탱크를 playerId로 함께 관리한다.
	void CreateTanks(const ClientWorld& world);
	void ClearTanks(); // GL 컨텍스트가 살아 있을 때 해제한다.
	void UpdateTurretAims(const ClientWorld& world);
	void UpdateTanks(const ClientWorld& world);
	// 반환 포인터는 조회용이며 탱크 삭제·라운드 교체 후에는 사용하지 않는다.
	Tank* FindTank(int playerId) const;

private:
	bool InitSkybox();
	void DrawXpOrbs(const ClientWorld& world, const CameraMain& camera) const;    // [11/17] 경험치구 (위아래로 둥둥 + 천천히 회전)
	int DrawItems(const ClientWorld& world, const CameraMain& camera) const;		// [11/21] 아이템 ()
	void NoteDrawSection(int index, double ms);         // 구간별 최대 시간 기록

	// 렌더러가 모든 화면용 탱크의 수명을 책임진다.
	std::unordered_map<int, std::unique_ptr<Tank>> m_tanks;

	// 씬 전체에 적용할 조명. 그리기 전에 갱신해 각 객체에 전달한다.
	glm::vec3 m_lightPos{ 500.0f, 500.0f, 500.0f };
	glm::vec3 m_lightColor{ 1.0f, 1.0f, 1.0f };

	GLuint m_shaderProgram = 0; // 공용 모델 셰이더의 생성과 해제는 씬 렌더러가 담당한다.

    TerrainRenderer m_terrainRenderer;
    GLuint m_skyboxShader = 0;
    GLuint m_skyboxTexture = 0;
    GLuint m_skyboxVao = 0;
    GLuint m_skyboxVbo = 0;

	RangedBulletRenderer m_rangedBulletRenderer;        // 원거리 탄 ([11/24] enemy_bullet.obj)
	RangedBulletRenderer m_xpOrbRenderer;               // [11/24] 경험치 결정 (xp_orb.obj, 예전에는 원거리 탄 모델을 같이 씀)
	ShieldRenderer       m_shieldRenderer;
	BossRenderer         m_bossRenderer;
	CageRenderer         m_cageRenderer;
	ItemRenderer		 m_ItemRenderer[3];

	// [11/17] 구간별 그리기 시간 측정 (지형·탱크·몬스터·탄·구슬·포탄·파티클·보스·스테이지·하늘·UI)
	static constexpr int DRAW_SECTION_COUNT = 8;
	double m_drawSectionMax[DRAW_SECTION_COUNT] = {};
	double m_drawSectionLogMs = 0.0;
};
