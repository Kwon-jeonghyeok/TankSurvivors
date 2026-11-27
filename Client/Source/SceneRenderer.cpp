#include "Net/NetError.h"          // winsock 계열을 먼저 (ClientWorld → Monster → glew 순서 문제 방지)
#include "SceneRenderer.h"
#include "Net/NetClock.h"          // NetNowMs (구간별 그리기 시간)

#include <cmath>
#include <vector>
#include <gl/glew.h>
#include <gl/freeglut.h>
#include <gl/glm/glm.hpp>
#include <gl/glm/ext.hpp>
#include <gl/glm/gtc/matrix_transform.hpp>

#include "ClientWorld.h"
#include "EffectSystem.h"
#include "MyExtern.h"
#include "MyStruct.h"
#include "MyUtils.h"
#include "Tank.h"
#include "CameraMain.h"
#include "Bullet.h"
#include "LocalMonster.h"
#include "LocalBoss.h"
#include "Stage.h"
#include "Ice.h"
#include "Monster.h"
#include <iostream>

namespace
{
	constexpr float TURRET_AIM_RANGE = 80.0f;   // [11/15] 포탑 표시 조준 거리 (서버 CombatSystem::FIRE_RANGE 와 같게)
}

// =============================================================================
// [11/20] ClientApp::DrawPlay 의 3D 그리기 부분을 그대로 옮겨 옴 (그리는 순서·값 변경 없음)
// =============================================================================
bool SceneRenderer::Init()
{
	bool ok = true;
	if (!m_rangedBulletRenderer.Init("enemy_bullet.obj")) {	// [11/24] 원거리 탄 (예전 bullet.obj 를 두 번 초기화하던 것을 정리)
		net::Log("SceneRenderer", "RangedBullet renderer initialization failed");
		ok = false;
	}
	if (!m_xpOrbRenderer.Init("xp_orb.obj")) {			// [11/24] 경험치 결정
		net::Log("SceneRenderer", "XpOrb renderer initialization failed");
		ok = false;
	}
	if (!m_cageRenderer.Init("stage.obj"))
	{
		net::Log("SceneRenderer", "Cage renderer initialization failed");
		ok = false;
	}
	if (!m_bossRenderer.Init("boss.obj"))
	{
		net::Log("SceneRenderer", "Boss renderer initialization failed");
		ok = false;
	}
	if (!m_shieldRenderer.Init("shield.obj")) {
		net::Log("SceneRenderer", "Shield renderer initialization failed");
		ok = false;
	}
	if (!m_ItemRenderer[0].Init("heart.obj")) {
		net::Log("SceneRenderer", "Item renderer(1) initialization failed");
		ok = false;
	}
	if (!m_ItemRenderer[1].Init("ankh.obj")) {
		net::Log("SceneRenderer", "Item renderer(2) initialization failed");
		ok = false;
	}
	if (!m_ItemRenderer[2].Init("star.obj")) {
		net::Log("SceneRenderer", "Item renderer(3) initialization failed");
		ok = false;
	}
	return ok;
}

void SceneRenderer::Release()
{
	m_bossRenderer.Release();
	m_cageRenderer.Release();
	m_shieldRenderer.Release();               // GL 컨텍스트가 살아 있을 때 해제한다.
	m_rangedBulletRenderer.Release();         // [11/24] 원거리 탄·경험치 결정도 각각 해제
	m_xpOrbRenderer.Release();
	for (int i = 0; i < 3; i++) m_ItemRenderer[i].Release();   // [11/24] [0] 만 세 번 해제하던 것 수정
}

void SceneRenderer::Draw(float inGameTime, const ClientWorld& world, const EffectSystem& effects)
{
	// 1. 시간 흐름 계산 (3분 = 180초)
	float maxTime = boss_time;
	float ratio = inGameTime / maxTime;

	if (ratio > 1.0f) ratio = 1.0f;

	// 2. 조명 색상 (지형용)
	glm::vec3 dayLight(1.0f, 1.0f, 1.0f);       // 흰색 빛
	glm::vec3 sunsetLight(1.0f, 0.85f, 0.7f);    // 붉은 빛
	lightColor = glm::mix(dayLight, sunsetLight, ratio);

	// 3. 조명 위치 (해가 떨어짐)
	float sunHeight = glm::mix(500.0f, 100.0f, ratio); // 500에서 지평선 아래(-100)까지
	lightPos = glm::vec3(500.0f, sunHeight, 500.0f);

	// 4. [추가] 하늘 색상 (배경용)
	// 낮: 밝은 하늘색 (Sky Blue)
	glm::vec3 daySky(0.53f, 0.81f, 0.92f);
	// 노을: 진한 주황/보라색 (Sunset)
	glm::vec3 sunsetSky(0.7f, 0.3f, 0.1f);

	glm::vec3 currentSkyColor = glm::mix(daySky, sunsetSky, ratio);


	// --- 렌더링 시작 ---
	glClearColor(currentSkyColor.r, currentSkyColor.g, currentSkyColor.b, 1.0f); // 배경 초기화색도 맞춤
	glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
	glViewport(0, 0, SCR_WIDTH, SCR_HEIGHT);
	// change view & projection matrix
	// draw main screen
	if (myMainCamera) {
		myMainCamera->ChangeViewMat();
		SetProjMatMain();
	}

	// [11/17] 구간별 그리기 시간 측정 (끊김 원인 찾기용, 5초마다 [그리기] 로그)
	double secT = NetNowMs();
	auto lap = [&](int i) { const double t = NetNowMs(); NoteDrawSection(i, t - secT); secT = t; };

	// 1. 지형 및 객체 렌더링
	glUseProgram(mainShader);
	glUniformMatrix4fv(glGetUniformLocation(mainShader, "view"), 1, GL_FALSE, glm::value_ptr(gViewMat));
	glUniformMatrix4fv(glGetUniformLocation(mainShader, "projection"), 1, GL_FALSE, glm::value_ptr(gProjMat));
	glUniform3fv(glGetUniformLocation(mainShader, "lightPos"), 1, glm::value_ptr(lightPos));
	glm::vec3 cameraPos = myMainCamera->GetEye();
	glUniform3fv(glGetUniformLocation(mainShader, "viewPos"), 1, glm::value_ptr(cameraPos));
	glUniform3fv(glGetUniformLocation(mainShader, "lightColor"), 1, glm::value_ptr(lightColor));

	glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, grassTexture);

	GLint modelLoc = glGetUniformLocation(mainShader, "model");
	GLint uvScaleLoc = glGetUniformLocation(mainShader, "uvScale");

	if (terrainVertexCount > 0) {
		// [11/17] 합친 지형 메시: 위치·UV 가 정점에 이미 적용돼 있어 모델 행렬·uvScale 은 기본값으로 한 번만 그림
		const glm::mat4 identity(1.0f);
		glUniformMatrix4fv(modelLoc, 1, GL_FALSE, glm::value_ptr(identity));
		glUniform2f(uvScaleLoc, 1.0f, 1.0f);
		glBindVertexArray(terrainVAO);
		glDrawArrays(GL_TRIANGLES, 0, terrainVertexCount);
	}
	else {
	glBindVertexArray(cubeVAO);
	for (const auto& chunk : renderList) {
		glm::mat4 model = glm::mat4(1.0f);
		float h = (float)chunk.height;
		float totalH = h + 1.0f;
		float centerY = (h / 2.0f) - 0.5f;

		model = glm::translate(model, glm::vec3(chunk.x, centerY, chunk.z));
		model = glm::scale(model, glm::vec3(chunk.w * BLOCK_SIZE, totalH, chunk.d * BLOCK_SIZE));

		glUniformMatrix4fv(modelLoc, 1, GL_FALSE, glm::value_ptr(model));
		glUniform2f(uvScaleLoc, chunk.w * 0.5f, chunk.d * 0.5f);
		glDrawArrays(GL_TRIANGLES, 0, 36);
	}
	}
	lap(0);                                  // 지형

	if (myTank) {
		myTank->DrawAllPart("main");
		for (RemoteTank& rt : m_remoteTanks) {  // 다른 플레이어 탱크
			if (world.FindPlayer(rt.playerId) == nullptr)
				continue;                    // 목록에 없음 (연결 끊김 등) → 그리지 않음
			rt.tank->DrawAllPart("main");
		}
	}
	for (const auto& entry : world.GetShields()) {
		const Shield& shield = entry.second;
		const auto& pos = shield.GetRenderPosition();
		m_shieldRenderer.Draw(glm::vec3(pos[0], pos[1], pos[2]), shield.GetRenderYaw(), "main");
	}
	lap(1);                                  // 탱크
	if (!myBullets.empty()) {
		for (auto r : myBullets) {
			r->Draw("main");
		}
	}
	if (!world.HasRound()) {               // 혼자 시작: 로컬 몬스터
		for (auto r : myMonsters) {
			r->Draw("main");
		}
	}
	for (const auto& entry : world.GetMonsters()) {   // 판 진행 중: 서버 몬스터
		entry.second.Draw("main");
	}
	lap(2);                                  // 몬스터
	for (const auto& entry : world.GetRangedBullets()) {
		const auto& pos = entry.second.GetRenderPosition();
		if (entry.second.IsIce()) {          // [11/24] 보스 얼음탄, 흰빛 하늘색, 빙글빙글
			const float spin = static_cast<float>(GetTickCount64() % 1800) * 0.2f;
			m_rangedBulletRenderer.DrawMesh(glm::vec3(pos[0], pos[1], pos[2]),
				glm::vec3(0.7f, 0.92f, 1.0f), 5.0f, spin, "main");
		}
		else
			m_rangedBulletRenderer.Draw(glm::vec3(pos[0], pos[1], pos[2]), "main");
	}
	int RenderFaliCount_items = DrawItems(world);                            // [11/21] 아이템
	if (RenderFaliCount_items != 0) net::Log("SceneRenderer","render fails:%d",RenderFaliCount_items);
	DrawXpOrbs(world);                            // [11/17] 경험치구
	lap(3);                                  // 원거리 탄·구슬
	effects.Draw();                        // [11/15] 포탄·파티클
	lap(4);                                  // 포탄·파티클

	if (const Boss* boss = world.GetBoss())
	{
		if (boss->IsAlive())
		{
			const auto& pos = boss->GetRenderPosition();
			m_bossRenderer.Draw(glm::vec3(pos[0], pos[1], pos[2]),
				boss->GetRenderYaw(), boss->GetSize(), "main");
		}
	}
	if (!world.HasRound() && myBoss)
		myBoss->Draw("main");
	if (myStage) {
		myStage->DrawStage("main");
	}
	if (!myIces.empty()) {
		for (auto r : myIces) {
			r->Draw("main");
		}
	}

	lap(5);                                  // 보스·스테이지·얼음

	// 2. 스카이박스 렌더링
	glDepthFunc(GL_LEQUAL);
	glUseProgram(skyboxShader);

	// [핵심] 계산된 하늘 색상을 셰이더로 전달
	glUniform3fv(glGetUniformLocation(skyboxShader, "skyColor"), 1, glm::value_ptr(currentSkyColor));

	glm::mat4 viewSky = glm::mat4(glm::mat3(gViewMat));
	glUniformMatrix4fv(glGetUniformLocation(skyboxShader, "view"), 1, GL_FALSE, glm::value_ptr(viewSky));
	glUniformMatrix4fv(glGetUniformLocation(skyboxShader, "projection"), 1, GL_FALSE, glm::value_ptr(gProjMat));

	glBindVertexArray(skyboxVAO);
	glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_CUBE_MAP, skyboxTexture);
	glDrawArrays(GL_TRIANGLES, 0, 36);
	glDepthFunc(GL_LESS);

	// 반투명한 감금 벽은 하늘까지 그린 뒤에 겹친다. TCP 삭제 사건을 받으면 더 이상 그리지 않는다.
	if (const WorldCage* cage = world.GetCage())
	{
		m_cageRenderer.Draw(
			glm::vec3(cage->center[0], cage->center[1], cage->center[2]),
			glm::vec3(cage->size[0], cage->size[1], cage->size[2]), "main");
	}

	lap(7);                                  // 하늘
}

// =============================================================================
// [11/17] 경험치구: 서버가 정한 위치(바닥) 위에서 위아래로 둥둥 + 천천히 회전
//   - 위치는 움직이지 않으므로(정적 드롭) 화면 효과만 클라가 계산한다. 판정에는 영향 없음
// =============================================================================
void SceneRenderer::DrawXpOrbs(const ClientWorld& world) const
{
	constexpr float BASE_HEIGHT = 0.95f;     // 바닥에서 띄우는 높이 ([11/24] 결정 모델은 중심이 원점 → 큰 결정이 바닥에 닿지 않게 0.8 → 0.95)
	constexpr float BOB_HEIGHT  = 0.3f;      // 위아래 폭 (+-)
	constexpr float BOB_PERIOD  = 1.6f;      // 한 번 오르내리는 시간(초)
	constexpr float SPIN_SPEED  = 90.0f;     // 초당 회전(도)
	constexpr float TWO_PI = 6.2831853f;

	const std::uint64_t nowMs = GetTickCount64();
	for (const auto& entry : world.GetXpOrbs()) {
		const XpOrb& orb = entry.second;
		const float t = (float)(nowMs - orb.spawnMs) / 1000.0f;
		const float phase = (float)(entry.first % 8) * (TWO_PI / 8.0f);   // 구슬마다 박자를 조금씩 다르게
		const float bob = BOB_HEIGHT * std::sin(TWO_PI * t / BOB_PERIOD + phase);

		// 경험치가 많은 구슬일수록 조금 크고 진한 색 (1 ~ 4)
		const float scale = 5.5f + 1.0f * (float)(orb.xp > 4 ? 4 : orb.xp);
		const glm::vec3 color = (orb.xp >= 3) ? glm::vec3(0.2f, 1.0f, 0.6f) : glm::vec3(0.4f, 0.95f, 1.0f);

		// [11/24] 모양은 xp_orb 모델, 색은 기존 경험치별 색 (1~2 하늘색, 3 이상 녹색)
		m_xpOrbRenderer.DrawMesh(glm::vec3(orb.pos[0], orb.pos[1] + BASE_HEIGHT + bob, orb.pos[2]),
			color, scale, t * SPIN_SPEED, "main");
	}
}
// [11/21] 아이템 렌더링:일단은 경험치구와 같은 식으로
int SceneRenderer::DrawItems(const ClientWorld& world) const
{
	constexpr float BASE_HEIGHT = 1.0f;
	constexpr float BOB_HEIGHT = 0.4f;
	constexpr float BOB_PERIOD = 3.0f;
	constexpr float SPIN_SPEED = -60.0f;
	constexpr float TWO_PI = 6.2831853f;
	int renderFailCount = 0;
	for (const auto& entry : world.GetItems()) {
		const ItemDrop& item = entry.second;
		const float t = (float)(GetTickCount64() - item.spawnMs) / 1000.0f;
		const float phase_rotate = (float)(entry.first % 12) * (TWO_PI / 12.0f);
		const float colorblink = (float)fmodf(t, 0.8) * (TWO_PI / 0.8f);
		const float bob = BOB_HEIGHT * std::sin(TWO_PI * t / BOB_PERIOD + phase_rotate);
		glm::vec3 color = {0,0,0};
		m_rangedBulletRenderer.DrawMesh(glm::vec3(item.pos[0], item.pos[1] + BASE_HEIGHT + bob, item.pos[2]),
			color, 1.0f, t * SPIN_SPEED, "main");
		switch (item.type)
		{
		case ItemType::item_heal:
			{
				glm::vec3 color = { 1,1 - sin(colorblink),1 - sin(colorblink) };
				if (!m_ItemRenderer[0].DrawMesh(glm::vec3(item.pos[0], item.pos[1] + BASE_HEIGHT + bob, item.pos[2]),
					color, 1.0f, t * SPIN_SPEED, "main")) renderFailCount++;
				break;
			}
		case ItemType::item_revive:
			{
				glm::vec3 color = { 1,1 - 0.1*sin(colorblink),1 - sin(colorblink) };
				if (!m_ItemRenderer[1].DrawMesh(glm::vec3(item.pos[0], item.pos[1] + BASE_HEIGHT + bob, item.pos[2]),
					color, 1.0f, t * SPIN_SPEED, "main")) renderFailCount++;
				break;
			}
		case ItemType::item_star:
			{
				glm::vec3 color = { 0.3 + 0.7 * sin(colorblink), 0.3 + 0.7 * sin(colorblink + TWO_PI * 0.33), 0.3 + 0.7 * sin(colorblink + TWO_PI * 0.66) };
				if (!m_ItemRenderer[2].DrawMesh(glm::vec3(item.pos[0], item.pos[1] + BASE_HEIGHT + bob, item.pos[2]),
					color, 1.0f, t * SPIN_SPEED, "main")) renderFailCount;
				break;
			}
		default:	break;
		}
	}
	return renderFailCount;
}

// [11/17] 구간별 그리기 시간: 5초 동안 구간마다 최대값을 모아 한 줄로 출력
void SceneRenderer::NoteDrawSection(int index, double ms)
{
	if (index < 0 || index >= DRAW_SECTION_COUNT)
		return;
	if (ms > m_drawSectionMax[index])
		m_drawSectionMax[index] = ms;
}

// [11/20] UI 그리기 시간(마지막 구간)을 기록하고, 5초마다 [그리기] 로그 한 줄 (ClientApp 이 UI 를 그린 뒤 부름)
void SceneRenderer::NoteUiTime(double ms, const ClientWorld& world, const EffectSystem& effects)
{
	NoteDrawSection(DRAW_SECTION_COUNT - 1, ms);

	const double now = NetNowMs();
	if (m_drawSectionLogMs == 0.0)
		m_drawSectionLogMs = now;
	if (now - m_drawSectionLogMs < 5000.0)
		return;

	const double* m = m_drawSectionMax;
	net::Log("SceneRenderer", "[그리기] 최대 ms - 지형 %.1f / 탱크 %.1f / 몬스터 %.1f / 탄·구슬+아이템 %.1f / 포탄·파티클 %.1f / 보스·스테이지 %.1f / 하늘 %.1f / UI %.1f | 개수: 몬스터 %zu, 원거리 탄 %zu, 구슬 %zu, 아이템 %zu, 포탄 %zu, 파티클 %zu",
		m[0], m[1], m[2], m[3], m[4], m[5], m[6], m[7],
		world.GetMonsters().size(), world.GetRangedBullets().size(), world.GetXpOrbs().size(), world.GetItems().size(),
		effects.GetShellCount(), effects.GetParticleCount());
	for (int i = 0; i < DRAW_SECTION_COUNT; ++i) m_drawSectionMax[i] = 0.0;
	m_drawSectionLogMs = now;
}

// =============================================================================
// [11/20] 다른 플레이어 탱크 · 포탑 조준 (ClientApp 에서 옮겨 옴, 내용 그대로)
// =============================================================================
void SceneRenderer::CreateRemoteTanks(const ClientWorld& world)
{
	DestroyRemoteTanks();                    // 이전 판 탱크 정리

	for (const WorldPlayer& p : world.GetPlayers()) {
		if (p.isLocal)
			continue;                        // 나는 myTank

		RemoteTank rt;
		rt.playerId = p.playerId;
		rt.tank = CreateTankObject(false);   // 카메라를 만들지 않는 탱크
		rt.tank->SetNetTarget(glm::vec3(p.renderPos[0], p.renderPos[1], p.renderPos[2]), p.renderYaw);
		m_remoteTanks.push_back(rt);
	}
	std::cout << "[SceneRenderer] 다른 플레이어 탱크 " << m_remoteTanks.size() << "대 생성" << std::endl;
}

void SceneRenderer::DestroyRemoteTanks()
{
	for (RemoteTank& rt : m_remoteTanks)
		delete rt.tank;
	m_remoteTanks.clear();
}

void SceneRenderer::UpdateRemoteTanks(const ClientWorld& world)
{
	for (auto it = m_remoteTanks.begin(); it != m_remoteTanks.end();)
	{
		const WorldPlayer* player = world.FindPlayer(it->playerId);

		// 월드에서 제거된 플레이어의 화면 객체도 해제한다.
		if (player == nullptr)
		{
			delete it->tank;
			it = m_remoteTanks.erase(it);
			continue;
		}

		it->tank->SetNetTarget(glm::vec3(
				player->renderPos[0],
				player->renderPos[1],
				player->renderPos[2]),
			player->renderYaw);

		it->tank->Update();
		++it;
	}
}

Tank* SceneRenderer::FindTank(int playerId, int localPlayerId)
{
	if (playerId == localPlayerId)
		return myTank;
	for (RemoteTank& rt : m_remoteTanks)
		if (rt.playerId == playerId)
			return rt.tank;
	return nullptr;
}

// 가장 가까운 몬스터·보스를 후보로 골라 포탑 방향만 맞춘다. 실제 발사 표적은 서버가 결정한다.
void SceneRenderer::UpdateTurretAims(const ClientWorld& world, int localPlayerId)
{
	if (!world.HasRound())
		return;

	for (const WorldPlayer& player : world.GetPlayers())
	{
		Tank* tank = FindTank(player.playerId, localPlayerId);
		if (tank == nullptr)
			continue;

		const glm::vec3 me(player.renderPos[0], player.renderPos[1], player.renderPos[2]);
		glm::vec3 aimPoint{ 0.0f };
		bool hasTarget = false;
		float bestSquared = TURRET_AIM_RANGE * TURRET_AIM_RANGE;
		for (const auto& entry : world.GetMonsters())
		{
			const glm::vec3 pos = entry.second.GetRenderPosition();
			const glm::vec3 difference = pos - me;
			const float squared = glm::dot(difference, difference);
			if (squared <= bestSquared)
			{
				bestSquared = squared;
				aimPoint = pos;
				hasTarget = true;
			}
		}

		const Boss* boss = world.GetBoss();
		if (boss != nullptr && boss->IsAlive())
		{
			const auto& pos = boss->GetRenderPosition();
			const glm::vec3 feet(pos[0], pos[1], pos[2]);
			const glm::vec3 difference = feet - me;
			const float squared = glm::dot(difference, difference);
			if (squared <= bestSquared)
			{
				aimPoint = feet + glm::vec3(0.0f, boss->GetSize() * 0.5f, 0.0f);
				hasTarget = true;
			}
		}
		if (hasTarget)
			tank->SetAimPoint(aimPoint);
		else
			tank->ClearAimPoint();
	}
}
