#include "ClientApp.h"          // winsock 계열을 먼저 (ClientNet.h → NetInterface.h)
#include "Net/NetClock.h"       // [11/17] NetNowMs (프레임 예약)
#include "Net/NetError.h"       // net::Log
#include <iostream>
#include <vector>
#include <string>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <algorithm>
#include <cmath>                // [11/17] std::sin (경험치구 둥둥)
#include <gl/glew.h>
#include <gl/freeglut.h>
#include <gl/freeglut_ext.h>
#include <gl/glm/glm.hpp>
#include <gl/glm/ext.hpp>
#include <gl/glm/gtc/matrix_transform.hpp>
#include "MyExtern.h"
#include "MyStruct.h"
#include "MyUtils.h"
#include "Tank.h"
#include "CameraMain.h"
#include "Bullet.h"
#include "LocalMonster.h"
#include "Boss.h"
#include "Stage.h"
#include "Ice.h"
#include "UserInterface.h"
#include "Codec/Protocol.h"

// MyUtils 등 기존 코드가 extern 으로 쓰는 씬 상태 (MyExtern.h 에 선언)
// TODO: 삭제 int currentScene = STATE_TITLE; -> 멤버 변수로 변경
float gameStartTime = 0.0f;

ClientApp* ClientApp::s_instance = nullptr;

static constexpr float CombatEffectsAimRange = 80.0f;   // [11/15] 포탑 표시 조준 거리 (서버 CombatSystem::FIRE_RANGE 와 같게)

ClientApp::ClientApp()
{
	s_instance = this;
}

ClientApp::~ClientApp()
{
	if (s_instance == this) s_instance = nullptr;
}

// =============================================================================
// 초기화 · 실행 (기존 main 본문)
// =============================================================================
bool ClientApp::Init(int argc, char** argv)
{
	// 서버 주소: 실행 인자로 받고, 없으면 내 컴퓨터 (교재 TCPClient 와 같은 방식)
	if (argc > 1) m_serverIp = argv[1];
	if (argc > 2) m_nickname = std::string(argv[2]).substr(0, 15);   // [11/15] 닉네임 (없으면 타이틀에서 입력)

	srand(static_cast<unsigned int>(time(NULL))); // 시드 초기화
	//--- 윈도우 생성하기
	glutInit(&argc, argv);
	// q 키(glutLeaveMainLoop)나 창 닫기 때 exit() 하지 말고 glutMainLoop 에서 돌아오게 함
	glutSetOption(GLUT_ACTION_ON_WINDOW_CLOSE, GLUT_ACTION_GLUTMAINLOOP_RETURNS);
	glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGBA | GLUT_DEPTH);
	glutInitWindowPosition(0, 0);
	glutInitWindowSize(SCR_WIDTH, SCR_HEIGHT);
	glutCreateWindow("Example1");
	//--- GLEW 초기화하기
	glewExperimental = GL_TRUE;
	glewInit();
	SetupFramePacing();                     // [11/17] 수직 동기화가 되면 모니터 박자로, 안 되면 60fps 타이머로
	//--- 세이더 읽어와서 세이더 프로그램 만들기: 사용자 정의함수 호출
	make_vertexShaders(); //--- 버텍스 세이더 만들기
	make_fragmentShaders(); //--- 프래그먼트 세이더 만들기
	shaderProgramID = make_shaderProgram(); //--- 세이더 프로그램 만들기

	glEnable(GL_DEPTH_TEST);
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

	::Init();       // MyUtils 의 게임 자원 초기화 (전역 함수)
	CreateTank();
	m_effects.Init();   // [11/15] 전투 연출 모델 (GL 컨텍스트 생성 뒤)
	if (m_rangedBulletRenderer.Init("bullet.obj"))	// 임시모델
		net::Log("ClientApp", "RangedBullet renderer initialization failed");
		
	if (!m_shieldRenderer.Init("shield.obj"))
		net::Log("ClientApp", "Shield renderer initialization failed");

	// [11/15] 시작 몬스터 80마리 생성 코드 삭제: 게임 시작(ResetGame)에서 어차피 모두 지워졌음.
	//         판 진행 중에는 서버가 몬스터를 만들고, 혼자 시작하면 StartPlay·UpdatePlay 에서 로컬 몬스터를 만든다

	glutSetCursor(GLUT_CURSOR_NONE); // 커서를 보이지 않게 함
	glutDisplayFunc(OnDisplay); //--- 출력 콜백 함수
	glutReshapeFunc(OnReshape);
	glutKeyboardFunc(OnKeyboard);
	glutKeyboardUpFunc(OnKeyboardUp);
	glutSpecialFunc(OnSpecialKey);
	glutSpecialUpFunc(OnSpecialKeyUp);
	glutMouseFunc(OnMouse);
	glutPassiveMotionFunc(OnPassiveMotion);
	glutMotionFunc(OnPassiveMotion);        // [11/17] 버튼을 누른 채 움직일 때도 같은 처리 (없으면 클릭 중엔 중앙 고정이 안 돼 커서가 창 밖으로 나감)
	glutCloseFunc(OnClose);
	glutTimerFunc(0, OnTimer, 0);
	return true;

	//[11=18] ui 관련 초기화...
	LvlUpUI_Init();
}

int ClientApp::Run()
{
	m_net.BindWorld(&m_world);

	// 콜백 등록
	m_net.SetGameStartHandler([this] {
		StartPlay();
		});

	m_net.Start(m_serverIp, m_serverPort);
	glutMainLoop();
	m_net.Stop();

	glDisable(GL_DEPTH_TEST);
	return 0;
}

// =============================================================================
// GLUT 콜백 진입점
// =============================================================================
void ClientApp::OnDisplay()
{
	if (!s_instance) return;
	const double t0 = NetNowMs();
	s_instance->Display();                  // 그리기 + glutSwapBuffers
	s_instance->m_world.NoteFrameCost(0.0, NetNowMs() - t0);   // [11/17] 측정
}
void ClientApp::OnReshape(int w, int h)                       { SCR_WIDTH = w; SCR_HEIGHT = h; }
void ClientApp::OnKeyboard(unsigned char key, int, int)       { if (s_instance) s_instance->Keyboard(key); }
void ClientApp::OnKeyboardUp(unsigned char key, int, int)     { if (s_instance) s_instance->KeyboardUp(key); }
void ClientApp::OnSpecialKey(int, int, int)                   { glutPostRedisplay(); }
void ClientApp::OnSpecialKeyUp(int, int, int)                 { glutPostRedisplay(); }
void ClientApp::OnMouse(int button, int state, int, int)      { if (s_instance) s_instance->Mouse(button, state); }
void ClientApp::OnPassiveMotion(int x, int y)                 { if (s_instance) s_instance->PassiveMotion(x, y); }
void ClientApp::OnTimer(int)
{
	if (!s_instance) return;
	const double t0 = NetNowMs();
	s_instance->Timer();                    // 네트워크 처리 + 게임 갱신
	s_instance->m_world.NoteFrameCost(NetNowMs() - t0, 0.0);   // [11/17] 측정
}

void ClientApp::OnClose()
{
	if (s_instance) {
		s_instance->m_shieldRenderer.Release();
		s_instance->m_world.Clear();
	}
}

// 사용자 등록 콜백
void ClientApp::StartPlay()
{
	if (m_currentScene != SceneState::Title && m_currentScene != SceneState::Lobby)
		return;

	ResetGame();
	CreateRemoteTanks();                    // ResetGame 이 myTank 를 새로 만든 뒤에 (순서 중요)
	m_effects.Clear();
	m_shownLevel.clear();                   // [11/17] 새 판은 모두 1레벨부터
	if (!m_world.HasRound())
		CreateMonster(GetRandomSpawnPos(), false);   // 혼자 시작: 기존처럼 로컬 몬스터 1마리 (판 진행 중이면 서버가 스폰)

	gameStartTime = static_cast<float>(glutGet(GLUT_ELAPSED_TIME)) / 1000.0f;
	lastFrame = gameStartTime;
	gDeltaTime = 0.0f;

	m_currentScene = SceneState::Play;
	SetMouseLocked(true);                   // 게임 시작은 항상 고정 상태로

	LvlUpUI_Init();	//[11/18] UI 초기화
}

// =============================================================================
// 그리기
// =============================================================================
void ClientApp::Display()
{
	switch (m_currentScene) {
	case SceneState::Title:		DrawTitle();	return;
	case SceneState::Lobby:		DrawLobby();	return;
	case SceneState::Failure:	DrawFailure();	return;
	case SceneState::Clear:		DrawClear();	return;
	case SceneState::Play:		DrawPlay();		return;
	default:	return;
	}
}

void ClientApp::DrawTitle()
{
	glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
	glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

	// 타이틀 그리기
	DrawTitleScreen(titleTexture, SCR_WIDTH, SCR_HEIGHT);

	// [11/15] 입장 패널: 서버 주소·연결 상태, 닉네임 입력
	const bool blink = (glutGet(GLUT_ELAPSED_TIME) / 500) % 2 == 0;
	std::vector<UiLine> lines;
	lines.push_back({ std::string("SERVER  ") + m_serverIp + ":" + std::to_string(m_serverPort) +
		(m_net.IsConnected() ? "   [CONNECTED]" : "   [NOT CONNECTED]"),
		m_net.IsConnected() ? glm::vec3(0.5f, 1.0f, 0.5f) : glm::vec3(1.0f, 0.5f, 0.4f) });
	lines.push_back({ "NICKNAME  " + m_nickname + (blink ? "_" : " "), glm::vec3(1.0f, 1.0f, 0.6f) });
	lines.push_back({ "Type nickname   ENTER: join lobby   SPACE: play alone   ESC: quit", glm::vec3(0.8f, 0.8f, 0.8f) });
	if (!m_statusText.empty())
		lines.push_back({ m_statusText, glm::vec3(1.0f, 0.6f, 0.3f) });
	DrawTextPanel(SCR_WIDTH * 0.5f - 330.0f, SCR_HEIGHT - 230.0f, 660.0f, lines, SCR_WIDTH, SCR_HEIGHT);

	glutSwapBuffers();
}

// [11/15] 로비 화면: 참가자 목록·준비 상태 (msg_LobbyState), 내 연결 단계
void ClientApp::DrawLobby()
{
	if (!m_net.IsConnected()) {             // 입장 거절(인원 초과·버전)·서버 종료 → 타이틀로
		m_currentScene = SceneState::Title;
		m_statusText = "Disconnected from server (lobby full or server closed).";
		return;
	}

	glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
	glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
	DrawTitleScreen(titleTexture, SCR_WIDTH, SCR_HEIGHT);

	const glm::vec3 white(1.0f), gray(0.6f), green(0.5f, 1.0f, 0.5f), yellow(1.0f, 1.0f, 0.6f);
	std::vector<UiLine> lines;
	lines.push_back({ std::string("LOBBY   ") + m_serverIp + ":" + std::to_string(m_serverPort), yellow });

	std::string me = "You: " + m_nickname;
	if (!m_net.HasWelcome())      me += "   joining...";
	else if (!m_net.IsUdpBound()) me += "   (P" + std::to_string(m_net.GetPlayerId()) + ")   UDP connecting...";
	else                          me += "   (P" + std::to_string(m_net.GetPlayerId()) + ")   UDP OK";
	lines.push_back({ me, white });
	lines.push_back({ "", white });

	const auto& lobby = m_world.GetLobby();
	for (int slot = 0; slot < 3; slot++) {
		if (slot < static_cast<int>(lobby.size())) {
			const LobbyPlayerInfo& p = lobby[slot];
			std::string line = "P" + std::to_string(p.playerId) + "   " + p.nickname;
			if (static_cast<int>(p.playerId) == m_net.GetPlayerId()) line += "  (you)";
			line += p.ready ? "   READY" : "   waiting";
			lines.push_back({ line, p.ready ? green : white });
		}
		else {
			lines.push_back({ "--   empty slot", gray });
		}
	}
	lines.push_back({ "", white });
	lines.push_back({ "R / ENTER: ready on/off    Game starts when 2-3 players are all ready    ESC: quit", gray });
	if (!m_statusText.empty())
		lines.push_back({ m_statusText, glm::vec3(1.0f, 0.6f, 0.3f) });

	DrawTextPanel(SCR_WIDTH * 0.5f - 380.0f, SCR_HEIGHT * 0.5f - 160.0f, 760.0f, lines, SCR_WIDTH, SCR_HEIGHT);
	glutSwapBuffers();
}

void ClientApp::DrawFailure()
{
	glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
	glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

	DrawFailScreen(failTexture, SCR_WIDTH, SCR_HEIGHT); // 실패 화면 그리기

	glutSwapBuffers();
}

void ClientApp::DrawClear()
{
	glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
	glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

	DrawClearScreen(clearTexture, SCR_WIDTH, SCR_HEIGHT); // 클리어 화면 그리기

	glutSwapBuffers();
}

void ClientApp::DrawPlay()
{
	float currentTime = (float)glutGet(GLUT_ELAPSED_TIME) / 1000.0f;

	float inGameTime = currentTime - gameStartTime;
	gDeltaTime = currentTime - lastFrame;
	lastFrame = currentTime;

	if (inGameTime > boss_time && !gAssembleTime && !gAssembleActive) {
		gAssembleTime = true;
		gAssembleActive = true;
		for (auto r : myMonsters) {
			r->SpeedUp();
		}
	}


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
		DrawRemoteTanks();
	}
	for (const auto& entry : m_world.GetShields()) {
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
	if (!m_world.HasRound()) {               // 혼자 시작: 로컬 몬스터
		for (auto r : myMonsters) {
			r->Draw("main");
		}
	}
	for (const auto& entry : m_world.GetMonsters()) {   // 판 진행 중: 서버 몬스터
		entry.second.Draw("main");
	}
	lap(2);                                  // 몬스터
	for (const auto& entry : m_world.GetRangedBullets()) {
		const auto& pos = entry.second.GetRenderPosition();
		m_rangedBulletRenderer.Draw(glm::vec3(pos[0], pos[1], pos[2]), "main");
	}
	DrawXpOrbs();                            // [11/17] 경험치구
	lap(3);                                  // 원거리 탄·구슬
	m_effects.Draw();                        // [11/15] 포탄·파티클
	lap(4);                                  // 포탄·파티클

	if (myBoss) {
		myBoss->Draw("main");
	}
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

	lap(6);                                  // 하늘

	// [11/15] 판 진행 중이면 HP·실패 판정은 서버 값(ClientWorld) 기준
	const bool netRound = m_world.HasRound();
	float myHp = myTank ? myTank->GetHP() : 0.0f;
	if (netRound) {
		const WorldPlayer* me = m_world.FindLocalPlayer();
		myHp = me ? me->hp : 0.0f;
	}

	bool failed = false;
	if (netRound) {
		// 계획서: 개인 사망으로는 끝나지 않고 전원 사망이면 실패 (내가 쓰러져도 남은 팀원을 계속 볼 수 있음)
		bool anyAlive = false;
		for (const WorldPlayer& p : m_world.GetPlayers())
			anyAlive = anyAlive || p.alive;
		failed = !m_world.GetPlayers().empty() && !anyAlive;
	}
	else {
		failed = (myTank && myTank->GetHP() <= 0.0f);
	}
	if (failed) {
		m_currentScene = SceneState::Failure;
		glutSetCursor(GLUT_CURSOR_INHERIT);
	}

	// 3. 인게임 UI 그리기
	if (myTank && !myBoss) {
		DrawInGameUI(inGameTime, myHp, 100.0f, 0, 0, SCR_WIDTH, SCR_HEIGHT);
	}
	else if (myTank && myBoss) {
		DrawInGameUI(inGameTime, myHp, 100.0f, myBoss->GetBossHP(), myBoss->GetBossMaxHP(), SCR_WIDTH, SCR_HEIGHT);
	}
	if (netRound && myTank) {                // [11/17] 내 경험치 바 (서버 값)
		if (const WorldPlayer* me = m_world.FindLocalPlayer())
			DrawXpBar(me->level, me->xp, SCR_WIDTH, SCR_HEIGHT);
	}
	if (m_uActive)
	{
		DrawSelection(uIconTexture, m_uSelList, m_uvisualLvl, (SelectionVisualState)m_uVisualType, SCR_WIDTH, SCR_HEIGHT);
	}
	lap(7);                                  // UI (글자·바)
	{
		const double tSwap = NetNowMs();      // [11/17] 화면 교체 시간 (길면 GPU 가 그리기를 못 따라가는 것)
		glutSwapBuffers();
		m_world.NoteSwapCost(NetNowMs() - tSwap);
	}
}

// =============================================================================
// 키보드 · 마우스
// =============================================================================
void ClientApp::Keyboard(unsigned char key)
{
	// 시험 키(p·m)는 닉네임을 입력하는 타이틀 화면에서는 쓰지 않음
	if (m_currentScene != SceneState::Title && HandleTestKeys(key)) return;

	switch (m_currentScene) {
	case SceneState::Title:	KeyTitle(key);    return;
	case SceneState::Lobby:	KeyLobby(key);    return;
	case SceneState::Failure:
	case SceneState::Clear:	KeyResult(key);   return;
	case SceneState::Play:	KeyPlayDown(key); return;
	default:		return;
	}
}

void ClientApp::KeyboardUp(unsigned char key)
{
	KeyPlayUp(key);     // 기존과 같이 씬과 상관없이 처리 (뗀 키는 항상 비트를 끈다)
}

// [임시] 통신 시험 키. protocol 로비 화면이 생기면 삭제
bool ClientApp::HandleTestKeys(unsigned char key)
{
	// [11/15] t(HELLO)·r(READY) 시험 키는 로비 화면(Enter·R)으로 대체
	if (key == 'p') {                       // ClientWorld 상태 출력 (POSE 수신 확인용)
		m_world.LogPlayers();
		return true;
	}
	if (key == 'm') {
		m_world.LogMonsters();
		return true;
	}
	return false;
}

// 타이틀 화면: 스페이스바 → 게임 시작
// [11/15] 타이틀: 닉네임 입력 → Enter 로 로비 입장, Space 는 혼자 하기, Esc 종료
//   (q 는 닉네임 글자로 쓰일 수 있어 종료 키를 Esc 로 바꿈)
void ClientApp::KeyTitle(unsigned char key)
{
	if (key == 27) {                        // Esc
		glutLeaveMainLoop();
		return;
	}
	if (key == ' ') {                       // 혼자 하기 (서버 없이 기존 게임)
		StartPlay();
		return;
	}
	if (key == '\r' || key == '\n') {       // Enter: 로비 입장
		if (!m_net.IsConnected()) {
			m_statusText = "Not connected to server. Start the server, or press SPACE to play alone.";
			return;
		}
		if (m_nickname.empty()) {
			m_statusText = "Enter a nickname first.";
			return;
		}
		if (!m_net.HasWelcome())
			m_net.SendHello(m_nickname.c_str());
		m_statusText.clear();
		m_currentScene = SceneState::Lobby;
		return;
	}
	if (key == 8) {                         // Backspace
		if (!m_nickname.empty()) m_nickname.pop_back();
		return;
	}
	const bool allowed = (key >= 'a' && key <= 'z') || (key >= 'A' && key <= 'Z') ||
		(key >= '0' && key <= '9') || key == '_' || key == '-';
	if (allowed && m_nickname.size() < 15)
		m_nickname.push_back(static_cast<char>(key));
}

// [11/15] 로비: R·Enter·Space 로 준비 전환 (서버가 전원 준비를 확인하면 자동으로 게임 시작)
void ClientApp::KeyLobby(unsigned char key)
{
	if (key == 27) {
		glutLeaveMainLoop();
		return;
	}
	if (key == 'r' || key == 'R' || key == '\r' || key == '\n' || key == ' ') {
		if (!m_net.HasWelcome())
			return;
		bool myReady = false;
		for (const LobbyPlayerInfo& p : m_world.GetLobby())
			if (static_cast<int>(p.playerId) == m_net.GetPlayerId())
				myReady = p.ready;
		if (!myReady && !m_net.IsUdpBound()) {
			m_statusText = "UDP not ready yet. Wait a moment.";
			return;
		}
		m_net.SendReady(!myReady);
		m_statusText.clear();
	}
}

// 실패·클리어 화면: 스페이스바 → 타이틀로
void ClientApp::KeyResult(unsigned char key)
{
	if (key == ' ') {
		m_currentScene = SceneState::Title;
	}
	if (key == 'q') {
		glutLeaveMainLoop();
	}
}

void ClientApp::KeyPlayDown(unsigned char key)
{
	m_input.OnKeyDown(key);                 // 서버로 보낼 INPUT 비트

	switch (key) {                          // 로컬 탱크 조작 (서버 판정 전까지 유지)
	case 'w':
		if (myTank) myTank->SetIsFront(true);
		break;
	case 's':
		if (myTank) myTank->SetIsBack(true);
		break;
	case 'a':
		if (myTank) myTank->SetIsLeft(true);
		break;
	case 'd':
		if (myTank) myTank->SetIsRight(true);
		break;
	case ' ':
		if (myTank) myTank->SetIsJumping(true);
		break;
	case '1':
		if (myTank && m_uInput)
		{
			m_uInput = false;
			m_net.SendUpgradeSelect(m_world.GetLocalPlayerId(), m_uvisualLvl, 1, m_uSelList[0]);
		}
		break;
	case '2':
		if (myTank && m_uInput) {
			m_uInput = false;
			m_net.SendUpgradeSelect(m_world.GetLocalPlayerId(), m_uvisualLvl, 2, m_uSelList[1]);
		}
		break;
	case '3':
		if (myTank && m_uInput) {
			m_uInput = false;
			m_net.SendUpgradeSelect(m_world.GetLocalPlayerId(), m_uvisualLvl, 3, m_uSelList[2]);
		}
		break;
	case 'q':
		glutLeaveMainLoop();
		break;
	}
	glutPostRedisplay();
}

void ClientApp::KeyPlayUp(unsigned char key)
{
	m_input.OnKeyUp(key);                   // 점프 키를 뗀 상태도 보내야 함

	switch (key) {
	case 'w':
		if (myTank) myTank->SetIsFront(false);
		break;
	case 's':
		if (myTank) myTank->SetIsBack(false);
		break;
	case 'a':
		if (myTank) myTank->SetIsLeft(false);
		break;
	case 'd':
		if (myTank) myTank->SetIsRight(false);
		break;
	}
	glutPostRedisplay();
}

void ClientApp::Mouse(int button, int state)
{
	if (button == GLUT_LEFT_BUTTON && state == GLUT_DOWN) {
		// Alt + 왼쪽 클릭: 마우스 고정 켜기/끄기 (클라 여러 개를 띄워 창을 오갈 때)
		if (glutGetModifiers() & GLUT_ACTIVE_ALT) {
			SetMouseLocked(!m_mouseLocked);
		}
		else if (m_mouseLocked && myTank) {   // 고정이 풀린 상태의 클릭은 창 선택용이라 공격하지 않음
			if (m_world.HasRound())
				m_net.RequestFire();        // [11/15] 판 진행 중: 서버에 발사 요청 (판정·포탄은 서버)
			else
				myTank->attack();           // 서버 없이 혼자 시작: 기존 로컬 발사
		}
	}
	glutPostRedisplay();
}

void ClientApp::SetMouseLocked(bool locked)
{
	m_mouseLocked = locked;
	if (locked) {
		glutSetCursor(GLUT_CURSOR_NONE);
		glutWarpPointer(SCR_WIDTH / 2, SCR_HEIGHT / 2);   // 가운데에서 다시 시작 (카메라가 튀지 않게)
	}
	else {
		glutSetCursor(GLUT_CURSOR_INHERIT);
	}
	std::cout << "[ClientApp] 마우스 고정 " << (locked ? "켜짐" : "꺼짐") << " (Alt+클릭으로 전환)" << std::endl;
}

void ClientApp::PassiveMotion(int x, int y)
{
	if (!m_mouseLocked) return;             // 고정이 풀려 있으면 카메라 회전·중앙 이동을 하지 않음
	// 화면 중앙 좌표 계산
	int centerX = SCR_WIDTH / 2;
	int centerY = SCR_HEIGHT / 2;

	// 1. 만약 마우스가 이미 중앙에 있다면 계산할 필요 없음 
	// (glutWarpPointer로 인해 호출된 경우 무시)
	if (x == centerX && y == centerY) return;

	// 2. 중앙을 기준으로 얼마나 움직였는지 차이(Offset) 계산
	float xoffset = (float)(x - centerX);
	float yoffset = (float)(centerY - y); // Y좌표는 위로 갈수록 작아지므로 반대로 계산

	// 3. 감도 적용 및 각도 업데이트
	float sensitivity = 0.1f;
	xoffset *= sensitivity;
	yoffset *= sensitivity;

	// 마우스 움직임 방향대로 카메라 회전 (이전 요청 반영: -= 사용)
	yaw -= xoffset;
	pitch -= yoffset;

	// 각도 제한
	if (pitch > 89.0f) pitch = 89.0f;
	if (pitch < 5.0f) pitch = 5.0f;

	// 4. [핵심] 마우스를 다시 화면 중앙으로 강제 이동
	glutWarpPointer(centerX, centerY);
}

// =============================================================================
// 타이머 (약 60fps)
// =============================================================================
void ClientApp::Timer()
{
	m_net.Process(m_input.BuildInput());    // 받은 사건 처리 + INPUT 30Hz 송신

	if (m_currentScene != SceneState::Play) {
		glutPostRedisplay();
		ScheduleNextFrame();
		return;
	}
	if (gIsRunning) {                       // 기존과 같이 gIsRunning 이 꺼지면 타이머를 다시 걸지 않음
		UpdatePlay();
		glutPostRedisplay();
		ScheduleNextFrame();
	}
}

// [11/17] 다음 프레임 예약: "다음 프레임 예정 시각" 까지 남은 시간만큼만 기다린다
//   예전: glutTimerFunc(16) → 한 프레임 = 갱신·그리기 시간 + 16ms (약 22~26ms)
//         → 수직 동기화(60Hz)에 걸리면 16.7ms·33.3ms 프레임이 섞여 평균 27ms, 화면이 들쭉날쭉 (측정: 25ms 넘은 프레임 87/186)
//   지금: 예정 시각을 16.7ms 씩 더해 가므로 처리 시간과 관계없이 평균 60fps (서버 고정 틱과 같은 방식)
void ClientApp::ScheduleNextFrame()
{
	constexpr double FRAME_MS = 1000.0 / 60.0;
	const double now = NetNowMs();

	// 수직 동기화 중이면 화면 교체(glutSwapBuffers)가 모니터 박자에 맞춰 기다려 주므로 바로 다음 프레임.
	//   타이머로 따로 쉬면 타이머와 모니터 두 박자가 어긋나 가끔 한 프레임씩 밀린다
	//   (측정: 타이머 방식에서 그리기 7.5ms 인데도 25ms 넘은 프레임 47/301, 그중 화면 교체 대기 6.8ms)
	if (m_vsync) {
		// 드라이버 설정으로 실제로는 수직 동기화가 안 걸리면 프레임이 아주 짧아진다 → 타이머 방식으로 전환
		if (m_lastScheduleMs > 0.0 && now - m_lastScheduleMs < 3.0) {
			if (++m_shortFrames > 60) {
				m_vsync = false;
				net::Log("ClientApp", "수직 동기화가 동작하지 않음 (드라이버 설정) → 60fps 타이머로 전환");
			}
		}
		else if (m_shortFrames > 0) {
			--m_shortFrames;
		}
		m_lastScheduleMs = now;
		if (m_vsync) {
			glutTimerFunc(0, OnTimer, 0);
			return;
		}
	}

	if (m_nextFrameMs == 0.0 || now - m_nextFrameMs > FRAME_MS * 3)
		m_nextFrameMs = now;                // 처음이거나 크게 밀렸으면(창 이동 등) 지금부터 다시
	m_nextFrameMs += FRAME_MS;

	const double wait = m_nextFrameMs - now;
	glutTimerFunc(wait > 1.0 ? static_cast<unsigned int>(wait) : 0, OnTimer, 0);
}

void ClientApp::UpdatePlay()
{
	m_world.Interpolate();                   // 서버 위치 → 이번 프레임에 그릴 위치 ([11/17] 서버 틱 기준)
	// 내 탱크: 서버 위치를 따라감 (판이 없으면 = 서버 없이 혼자 시작하면 기존처럼 로컬 이동)
	if (const WorldPlayer* me = m_world.FindLocalPlayer()) {
		if (myTank)
			myTank->SetNetTarget(glm::vec3(me->renderPos[0], me->renderPos[1], me->renderPos[2]), me->renderYaw);
	}
	UpdateTurretAims();                      // [11/15] 포탑 조준 목표를 먼저 정하고 탱크 갱신
	if (myTank) myTank->Update();
	UpdateRemoteTanks();                     // 다른 플레이어 탱크도 서버 위치를 따라감
	ProcessCombatEffects();                  // [11/15] 사건 → 포탄·반동·파티클 (탱크 갱신 뒤: 포구 위치 사용)
	if (!myBullets.empty()) {
		for (auto r : myBullets) {
			r->Update();
		}
	}
	if (!myMonsters.empty()) {
		for (auto r : myMonsters) {
			r->Update();
		}
	}

	if (!m_world.HasRound())
		ManageMonsterSpawning();             // 혼자 시작할 때만 로컬 몬스터 스폰 (판 진행 중이면 서버가 스폰)
	if (myBoss) myBoss->Update();
	if (myStage) {
		float currTime = (float)glutGet(GLUT_ELAPSED_TIME) / 1000.0f;
		if (currTime - gStageStart >= gStageDuration) {
			delete myStage;
			myStage = nullptr;
		}
	}
	if (!myIces.empty()) {
		for (auto r : myIces) {
			r->Update();
		}
	}
	if (myMainCamera) myMainCamera->UpdateVectors();

	if (gAssembleActive && gAssembleTime) {
		for (auto r : myMonsters) {
			if (r->IsAtOrigin()) {
				r->SetDestroyed(true);
				gAssembleCount += 1;
				// 처음으로 기본 몬스터가 원점에 도달한 경우
				// boss 몬스터를 생성
				if (gAssembleCount == 1 && myBoss == nullptr) {
					CreateBoss();
				}
			}
		}

		if (gAssembleCount >= 1 && myBoss != nullptr) {
			myBoss->IncreaseSize(gAssembleCount);
		}

		if (myMonsters.empty()) {
			gAssembleActive = false;
			// std::cout << "### All assembled ###" << std::endl;
			std::cout << "basic monster count : " << gAssembleCount << std::endl;
		}
	}

	RemoveDestroyed(myBullets);
	RemoveDestroyed(myMonsters);
	RemoveDestroyed(myIces);
	if (myBoss) {
		if (myBoss->GetDestroyed()) {
			delete myBoss;
			myBoss = nullptr;
			m_currentScene = SceneState::Clear;
			glutSetCursor(GLUT_CURSOR_INHERIT);
		}
	}
	//[11/18] 선택지 UI 업데이트. 최적화 필요.
	if (myTank&&m_uActive&&m_uVisualType>=selanim_select1)
	{
		LvlUpUIUpdate(GetTickCount64());
	}
}

// =============================================================================
// 다른 플레이어 탱크
// =============================================================================
void ClientApp::CreateRemoteTanks()
{
	DestroyRemoteTanks();                    // 이전 판 탱크 정리

	for (const WorldPlayer& p : m_world.GetPlayers()) {
		if (p.isLocal)
			continue;                        // 나는 myTank

		RemoteTank rt;
		rt.playerId = p.playerId;
		rt.tank = CreateTankObject(false);   // 카메라를 만들지 않는 탱크
		rt.tank->SetNetTarget(glm::vec3(p.renderPos[0], p.renderPos[1], p.renderPos[2]), p.renderYaw);
		m_remoteTanks.push_back(rt);
	}
	std::cout << "[ClientApp] 다른 플레이어 탱크 " << m_remoteTanks.size() << "대 생성" << std::endl;
}

void ClientApp::DestroyRemoteTanks()
{
	for (RemoteTank& rt : m_remoteTanks)
		delete rt.tank;
	m_remoteTanks.clear();
}

void ClientApp::UpdateRemoteTanks()
{
	for (RemoteTank& rt : m_remoteTanks) {
		const WorldPlayer* p = m_world.FindPlayer(rt.playerId);
		if (p == nullptr)
			continue;                        // 목록에 없음 (연결 끊김 등) → 멈춘 채 두고 그리지도 않음

		rt.tank->SetNetTarget(glm::vec3(p->renderPos[0], p->renderPos[1], p->renderPos[2]), p->renderYaw);
		rt.tank->Update();
	}
}

void ClientApp::DrawRemoteTanks()
{
	for (RemoteTank& rt : m_remoteTanks) {
		if (m_world.FindPlayer(rt.playerId) == nullptr)
			continue;
		rt.tank->DrawAllPart("main");
	}
}

// =============================================================================
// [11/15] 전투 표시: 포탑 조준 · 사건 연출
// =============================================================================
Tank* ClientApp::FindTankByPlayer(int playerId)
{
	if (playerId == m_world.GetLocalPlayerId())
		return myTank;
	for (RemoteTank& rt : m_remoteTanks)
		if (rt.playerId == playerId)
			return rt.tank;
	return nullptr;
}

// 서버가 자동 조준할 때와 같은 기준(가장 가까운 몬스터)으로 포탑 방향만 맞춘다 (표시용)
void ClientApp::UpdateTurretAims()
{
	if (!m_world.HasRound())
		return;                              // 혼자 시작: 기존 LocalMonster 조준

	for (const WorldPlayer& p : m_world.GetPlayers()) {
		Tank* tank = FindTankByPlayer(p.playerId);
		if (tank == nullptr)
			continue;

		const glm::vec3 me(p.renderPos[0], p.renderPos[1], p.renderPos[2]);
		const Monster* best = nullptr;
		float bestSq = CombatEffectsAimRange * CombatEffectsAimRange;
		for (const auto& entry : m_world.GetMonsters()) {
			const glm::vec3 d = entry.second.GetRenderPosition() - me;
			const float sq = glm::dot(d, d);
			if (sq < bestSq) {
				bestSq = sq;
				best = &entry.second;
			}
		}
		if (best)
			tank->SetAimPoint(best->GetRenderPosition());
		else
			tank->ClearAimPoint();           // 표적 없음: 차체 앞쪽
	}
}

void ClientApp::ProcessCombatEffects()
{
	std::vector<CombatEvent> events;
	m_world.TakeCombatEvents(events);

	for (const CombatEvent& e : events) {
		const glm::vec3 at(e.pos[0], e.pos[1], e.pos[2]);
		switch (e.kind) {
		case CombatEventKind::Fire: {
			Tank* shooter = FindTankByPlayer(static_cast<int>(e.sourceId));
			glm::vec3 muzzle = at;
			if (shooter) {
				muzzle = shooter->GetBulletInitLoc();   // 화면상 포구 위치에서 출발
				shooter->PlayRecoil();                 // 포신 반동
			}
			m_effects.OnFire(e.projectileId, e.targetId, muzzle, e.value);
			break;
		}
		case CombatEventKind::MonsterHit:
			m_effects.OnProjectileEnd(e.projectileId);
			m_effects.SpawnBurst(at, glm::vec3(1.0f, 0.55f, 0.1f), 8, 10.0f, 0.35f, 1.2f);    // 명중: 주황
			break;
		case CombatEventKind::MonsterKill:
			m_effects.SpawnBurst(at + glm::vec3(0, 0.5f, 0), glm::vec3(1.0f, 0.9f, 0.2f), 20, 14.0f, 0.6f, 1.8f);   // 처치: 노랑, 크게
			break;
		case CombatEventKind::MonsterSpawn:
			m_effects.SpawnBurst(at, glm::vec3(0.7f, 0.3f, 1.0f), 10, 6.0f, 0.5f, 1.2f);     // 생성: 보라
			break;
		case CombatEventKind::PlayerHit:
			m_effects.SpawnBurst(at + glm::vec3(0, 1.0f, 0), glm::vec3(1.0f, 0.1f, 0.1f), 6, 8.0f, 0.3f, 1.0f);   // 피격: 빨강
			break;
		case CombatEventKind::PlayerDead:
			m_effects.SpawnBurst(at + glm::vec3(0, 1.0f, 0), glm::vec3(0.3f, 0.3f, 0.3f), 30, 12.0f, 1.0f, 2.0f); // 사망: 회색 연기
			break;
		case CombatEventKind::Despawn:
			if (e.targetType == static_cast<std::uint8_t>(EntityType::Projectile))
				m_effects.OnProjectileEnd(e.targetId);
			break;
		// ---- [11/17] 경험치 ----
		case CombatEventKind::DropPickup: {
			// 구슬이 있던 자리에서 하늘색 조각. 내가 주웠으면 더 크게
			const bool mine = (static_cast<int>(e.sourceId) == m_world.GetLocalPlayerId());
			m_effects.SpawnBurst(at + glm::vec3(0, 0.8f, 0), glm::vec3(0.3f, 0.9f, 1.0f),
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
				if (Tank* tank = FindTankByPlayer(playerId))
					p = tank->GetCenter();
				m_effects.SpawnBurst(p + glm::vec3(0, 1.5f, 0), glm::vec3(1.0f, 0.85f, 0.2f), 30, 10.0f, 0.8f, 1.6f);
				it->second = level;
			}
			break;
		}
		//  ---- [11/18] 증강 ----
		case CombatEventKind::PlayerSelection:{
			//증강 선택지 디코딩...
			const int playerId = static_cast<int>(e.targetId);
			const std::uint32_t mergedData = static_cast<int>(e.value);
			if (myTank == FindTankByPlayer(playerId))
			{
				if (m_uActive == false)
				{
					m_uActive = true;
					// [기존 코드 보존]
					// m_uvisualLvl = (mergedData / 512) % 8;
					m_uvisualLvl = static_cast<int>(mergedData / 512);
					// [기존 코드 보존]
					// m_uSelList[0] = (mergedData / 64) % 8;
					m_uSelList[0] = static_cast<UpgradeType>((mergedData / 64) % 8);
					// [기존 코드 보존]
					// m_uSelList[1] = (mergedData / 8) % 8;
					m_uSelList[1] = static_cast<UpgradeType>((mergedData / 8) % 8);
					// [기존 코드 보존]
					// m_uSelList[2] = mergedData % 8;
					m_uSelList[2] = static_cast<UpgradeType>(mergedData % 8);
					// [기존 코드 보존]
					// std::cout << "[ClientApp] 업그레이드 목록 수신 성공 : level " << m_uvisualLvl << ", " << "(" << m_uSelList[0] << "," << m_uSelList[1] << "," << m_uSelList[2] << ")\n";
					std::cout << "[ClientApp] 업그레이드 목록 수신 성공 : level " << m_uvisualLvl << ", " << "(" << static_cast<int>(m_uSelList[0]) << "," << static_cast<int>(m_uSelList[1]) << "," << static_cast<int>(m_uSelList[2]) << ")\n";
					m_uVisualType = selanim_idle;
					m_uInput = true;
				}
				else
				{
					// [기존 코드 보존]
					// m_uNextvisualLvl = (mergedData / 512) % 8;
					m_uNextvisualLvl = static_cast<int>(mergedData / 512);
					// [기존 코드 보존]
					// m_uNextSelList[0] = (mergedData / 64) % 8;
					m_uNextSelList[0] = static_cast<UpgradeType>((mergedData / 64) % 8);
					// [기존 코드 보존]
					// m_uNextSelList[1] = (mergedData / 8) % 8;
					m_uNextSelList[1] = static_cast<UpgradeType>((mergedData / 8) % 8);
					// [기존 코드 보존]
					// m_uNextSelList[2] = mergedData % 8;
					m_uNextSelList[2] = static_cast<UpgradeType>(mergedData % 8);
					// [기존 코드 보존]
					// std::cout << "[ClientApp] 업그레이드 목록 수신 성공, 대기 : level " << m_uNextvisualLvl << ", " << "(" << m_uNextSelList[0] << "," << m_uNextSelList[1] << "," << m_uNextSelList[2] << ")\n";
					std::cout << "[ClientApp] 업그레이드 목록 수신 성공, 대기 : level " << m_uNextvisualLvl << ", " << "(" << static_cast<int>(m_uNextSelList[0]) << "," << static_cast<int>(m_uNextSelList[1]) << "," << static_cast<int>(m_uNextSelList[2]) << ")\n";
					m_uStashed = true;
				}
			}
			break;
		}
		case CombatEventKind::PlayerUpgrade: {
			//증강 적용 디코딩...
			const int playerId = static_cast<int>(e.targetId);
			const int mergedData = static_cast<int>(e.value);
			const int num = (mergedData / 8) % 8;
			// [기존 코드 보존]
			// const int type = mergedData % 8;
			const UpgradeType type = static_cast<UpgradeType>(mergedData % 8);
			if (type <= UpgradeType::upgr_Null || type > UpgradeType::upgr_Speed)
				break;
			if (myTank == FindTankByPlayer(playerId))
			{
				//m_uvisualLvl= (mergedData / 64) % 8;
				m_uActive = true;
				m_uVisualType = selanim_select1+(num-1)%3;
				// [기존 코드 보존]
				// std::cout << "[ClientApp] 업그레이드 적용 수신 성공 : level " << m_uvisualLvl << ", " << "num:" << num << ",type:" << type << "\n";
				std::cout << "[ClientApp] 업그레이드 적용 수신 성공 : level " << m_uvisualLvl << ", " << "num:" << num << ",type:" << static_cast<int>(type) << "\n";
				myTank->ApplyUpgrade(type);
				m_uInput = false;					//입력 불가 상태
				m_uTimestamp = GetTickCount64() + 1500;	//1.5s
			}
			break;
		}
		default:
			break;
		}
	}

	m_effects.Update(gDeltaTime, m_world);
}

// =============================================================================
// [11/17] 경험치구: 서버가 정한 위치(바닥) 위에서 위아래로 둥둥 + 천천히 회전
//   - 위치는 움직이지 않으므로(정적 드롭) 화면 효과만 클라가 계산한다. 판정에는 영향 없음
// =============================================================================
void ClientApp::DrawXpOrbs() const
{
	constexpr float BASE_HEIGHT = 0.8f;      // 바닥에서 띄우는 높이
	constexpr float BOB_HEIGHT  = 0.3f;      // 위아래 폭 (+-)
	constexpr float BOB_PERIOD  = 1.6f;      // 한 번 오르내리는 시간(초)
	constexpr float SPIN_SPEED  = 90.0f;     // 초당 회전(도)
	constexpr float TWO_PI = 6.2831853f;

	const std::uint64_t nowMs = GetTickCount64();
	for (const auto& entry : m_world.GetXpOrbs()) {
		const XpOrb& orb = entry.second;
		const float t = (float)(nowMs - orb.spawnMs) / 1000.0f;
		const float phase = (float)(entry.first % 8) * (TWO_PI / 8.0f);   // 구슬마다 박자를 조금씩 다르게
		const float bob = BOB_HEIGHT * std::sin(TWO_PI * t / BOB_PERIOD + phase);

		// 경험치가 많은 구슬일수록 조금 크고 진한 색 (1 ~ 4)
		const float scale = 5.0f + 1.0f * (float)(orb.xp > 4 ? 4 : orb.xp);
		const glm::vec3 color = (orb.xp >= 3) ? glm::vec3(0.2f, 1.0f, 0.6f) : glm::vec3(0.4f, 0.95f, 1.0f);

		m_rangedBulletRenderer.DrawMesh(glm::vec3(orb.pos[0], orb.pos[1] + BASE_HEIGHT + bob, orb.pos[2]),
			color, scale, t * SPIN_SPEED, "main");
	}
}

// [11/17] 프레임 박자 정하기: 수직 동기화(wglSwapIntervalEXT(1))가 되면 모니터 주사율에 맞춰 그리고,
//   안 되면 ScheduleNextFrame 의 60fps 타이머로 맞춘다
//   (지형이 느릴 때(46ms) 켰다가 더 나빠져 껐었으나, 지형 메시 합치기 뒤에는 그리기가 7ms 안쪽이라 다시 켬)
void ClientApp::SetupFramePacing()
{
	typedef BOOL(WINAPI* SwapIntervalFn)(int);
	SwapIntervalFn swapInterval = reinterpret_cast<SwapIntervalFn>(wglGetProcAddress("wglSwapIntervalEXT"));
	m_vsync = (swapInterval != nullptr) && swapInterval(1);
	net::Log("ClientApp", "화면 프레임: %s", m_vsync ? "수직 동기화 (모니터 주사율)" : "60fps 타이머");
}

// [11/17] 구간별 그리기 시간: 5초 동안 구간마다 최대값을 모아 한 줄로 출력
void ClientApp::NoteDrawSection(int index, double ms)
{
	if (index < 0 || index >= DRAW_SECTION_COUNT)
		return;
	if (ms > m_drawSectionMax[index])
		m_drawSectionMax[index] = ms;
	if (index != DRAW_SECTION_COUNT - 1)
		return;

	const double now = NetNowMs();
	if (m_drawSectionLogMs == 0.0)
		m_drawSectionLogMs = now;
	if (now - m_drawSectionLogMs < 5000.0)
		return;

	const double* m = m_drawSectionMax;
	net::Log("ClientApp", "[그리기] 최대 ms - 지형 %.1f / 탱크 %.1f / 몬스터 %.1f / 탄·구슬 %.1f / 포탄·파티클 %.1f / 보스·스테이지 %.1f / 하늘 %.1f / UI %.1f | 개수: 몬스터 %zu, 원거리 탄 %zu, 구슬 %zu, 포탄 %zu, 파티클 %zu",
		m[0], m[1], m[2], m[3], m[4], m[5], m[6], m[7],
		m_world.GetMonsters().size(), m_world.GetRangedBullets().size(), m_world.GetXpOrbs().size(),
		m_effects.GetShellCount(), m_effects.GetParticleCount());
	for (int i = 0; i < DRAW_SECTION_COUNT; ++i) m_drawSectionMax[i] = 0.0;
	m_drawSectionLogMs = now;
}

// ==================== 
// [11/18] UI가 특정 시간 이후 사라지도록...
// ====================
void ClientApp::LvlUpUIUpdate(std::uint32_t currTime)
{
	if (currTime >= m_uTimestamp && m_uVisualType >= selanim_select1)
	{
		m_uTimestamp = 0;
		if (m_uStashed == true)
		{
			m_uStashed = false;
			m_uvisualLvl = m_uNextvisualLvl;
			m_uSelList[0] = m_uNextSelList[0];
			m_uSelList[1] = m_uNextSelList[1];
			m_uSelList[2] = m_uNextSelList[2];
			m_uVisualType = selanim_idle;
			m_uInput = true;
		}
		else
		{
			m_uActive = false;
			m_uVisualType = selanim_null;
			m_uInput = false;
		}
	}
}

void ClientApp::LvlUpUI_Init()
{
	m_uActive = false;
	m_uInput = false;
	m_uvisualLvl = 1;
	// [기존 코드 보존]
	// m_uSelList[0] = 0;
	// m_uSelList[1] = 0;
	// m_uSelList[2] = 0;
	m_uSelList[0] = UpgradeType::upgr_Null;
	m_uSelList[1] = UpgradeType::upgr_Null;
	m_uSelList[2] = UpgradeType::upgr_Null;
	m_uVisualType = 0;
	m_uTimestamp = 0;
	m_uStashed = false;
	// [기존 코드 보존]
	// m_uNextSelList[0] = 0;
	m_uNextSelList[0] = UpgradeType::upgr_Null;
	m_uNextSelList[1] = UpgradeType::upgr_Null;
	m_uNextSelList[2] = UpgradeType::upgr_Null;
	m_uNextvisualLvl = 1;
};