#pragma once
#include <cstddef>
#include <vector>
#include <gl/glew.h>
#include <gl/glm/glm.hpp>
#include "RangedBulletRenderer.h"
#include "ShieldRenderer.h"

class ClientWorld;
class EffectSystem;
class Tank;

// =============================================================================
// SceneRenderer - 3D 월드 그리기 (계획서 6장 클라이언트 모듈: SceneRenderer)
//   [11/20] ClientApp::DrawPlay 에 섞여 있던 3D 그리기를 모았다. 그리는 순서·값은 그대로
//   - 시간에 따른 조명·하늘색 → 지형 → 탱크·방패 → 몬스터 → 원거리 탄·경험치구 → 포탄·파티클
//     → 보스·스테이지·얼음 → 하늘(스카이박스)
//   - 여러 개를 같이 쓰는 모델(원거리 탄·경험치구 bullet.obj, 방패 shield.obj)을 한 번만 읽어 가진다
//   - 구간별 그리기 시간을 재서 5초마다 [그리기] 로그 (끊김 원인 찾기용)
//   - UI(HP 바·경험치 바·증강 선택지)와 화면 교체(glutSwapBuffers)는 ClientApp 이 한다
// =============================================================================
class SceneRenderer
{
public:
	SceneRenderer() = default;
	SceneRenderer(const SceneRenderer&) = delete;
	SceneRenderer& operator=(const SceneRenderer&) = delete;

	bool Init();                    // GL 컨텍스트가 만들어진 뒤 한 번 (모델 읽기). 하나라도 실패하면 false
	void Release();                 // 창이 닫힐 때 (GL 컨텍스트가 살아 있을 때)

	// 판 시작 뒤 지난 시간(초)으로 조명·하늘을 정하고 3D 월드를 그린다 (화면 지우기 ~ 하늘까지)
	//   otherTanks: 그릴 다른 플레이어 탱크 (내 탱크는 전역 myTank)
	void DrawWorld(float inGameTime, const ClientWorld& world, const EffectSystem& effects,
		const std::vector<Tank*>& otherTanks);

	// UI 그리기에 걸린 시간(마지막 구간)을 넘겨 받아 기록하고, 5초마다 [그리기] 로그
	void NoteUiTime(double ms, const ClientWorld& world, const EffectSystem& effects);

private:
	void DrawXpOrbs(const ClientWorld& world) const;    // [11/17] 경험치구 (위아래로 둥둥 + 천천히 회전)
	void NoteDrawSection(int index, double ms);         // 구간별 최대 시간 기록

	RangedBulletRenderer m_rangedBulletRenderer;        // 원거리 탄 + 경험치구 (같은 모델)
	ShieldRenderer       m_shieldRenderer;

	// [11/17] 구간별 그리기 시간 측정 (지형·탱크·몬스터·탄·구슬·포탄·파티클·보스·스테이지·하늘·UI)
	static constexpr int DRAW_SECTION_COUNT = 8;
	double m_drawSectionMax[DRAW_SECTION_COUNT] = {};
	double m_drawSectionLogMs = 0.0;
};
