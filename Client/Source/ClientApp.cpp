#include "ClientApp.h"          // winsock 계열을 먼저 (ClientNet.h → NetInterface.h)
#include "Net/NetClock.h"       // [11/17] NetNowMs (프레임 예약)
#include "Net/NetError.h"       // net::Log
#include <iostream>
#include <vector>
#include <string>
#include <cstdlib>
#include <cstring>
#include <cctype>
#include <ctime>
#include <algorithm>
#include <cmath>                // [11/17] std::sin (경험치구 둥둥)
#include <gl/glew.h>
#include <gl/freeglut.h>
#include <gl/freeglut_ext.h>
#include <gl/glm/glm.hpp>
#include <gl/glm/ext.hpp>
#include <gl/glm/gtc/matrix_transform.hpp>
#include "MyStruct.h"
#include "MyUtils.h"
#include "Tank.h"
#include "CameraMain.h"
#include "UserInterface.h"
#include "Codec/Protocol.h"

ClientApp* ClientApp::s_instance = nullptr;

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
	srand(static_cast<unsigned int>(time(NULL))); // 시드 초기화
	//--- 윈도우 생성하기
	glutInit(&argc, argv);
	// q 키(glutLeaveMainLoop)나 창 닫기 때 exit() 하지 말고 glutMainLoop 에서 돌아오게 함
	glutSetOption(GLUT_ACTION_ON_WINDOW_CLOSE, GLUT_ACTION_GLUTMAINLOOP_RETURNS);
	glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGBA | GLUT_DEPTH);
	glutInitWindowPosition(0, 0);
	glutInitWindowSize(m_windowWidth, m_windowHeight);
	glutCreateWindow("Example1");
	//--- GLEW 초기화하기
	glewExperimental = GL_TRUE;
	glewInit();
	SetupFramePacing();                     // [11/17] 수직 동기화가 되면 모니터 박자로, 안 되면 60fps 타이머로
	if (!m_scene.InitShader())
		return false;

	glEnable(GL_DEPTH_TEST);
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

	InitGameResources();
	m_camera.SetPerspective(m_windowWidth, m_windowHeight);
	m_effects.Init();   // [11/15] 전투 연출 모델 (GL 컨텍스트 생성 뒤)
	m_scene.Init();     // 지형·하늘·월드 모델의 GPU 자원 초기화

	// [11/30] 몬스터·보스·포탄은 모두 서버 판에서만 생긴다 (혼자 플레이도 서버 1인 판)

	SetMouseLocked(false);              // [11/27] 메인·로비는 클릭으로 조작하므로 커서를 보인다 (게임 시작 때 고정)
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

	//[11=18] ui 관련 초기화... ([11/20] return 뒤에 있어 실행되지 않던 것을 앞으로)
	LvlUpUI_Init();
	return true;
}

void ClientApp::InitGameResources()
{
    m_titleTexture = LoadBitmapTexture("start_image.bmp");
    m_failTexture = LoadBitmapTexture("death_image.bmp");
    m_clearTexture = LoadBitmapTexture("clear_image.bmp");
    m_lobbyTexture = LoadBitmapTexture("lobby_image.bmp");
    m_upgradeIconTexture = LoadBitmapTexture("upgrade_icons.bmp");
}

void ClientApp::ReleaseGameResources()
{
    const GLuint textures[] = { m_titleTexture, m_failTexture, m_clearTexture, m_lobbyTexture, m_upgradeIconTexture };
    glDeleteTextures(static_cast<GLsizei>(sizeof(textures) / sizeof(textures[0])), textures);
    m_titleTexture = m_failTexture = m_clearTexture = m_lobbyTexture = m_upgradeIconTexture = 0;
}

int ClientApp::Run()
{
    glutMainLoop();

    if (m_net)
    {
        m_net->Stop();
        m_net.reset();
    }

    return 0;
}

bool ClientApp::ConnectToServer(const std::string& serverIp, int port)
{
    IN_ADDR address{};
    if (inet_pton(AF_INET, serverIp.c_str(), &address) != 1)
    {
        m_notice = UiNotice::InvalidServerIp;
        m_titleInput = UiTitleInput::ServerIp;
        m_titleSelectAll = true;
        return false;
    }

    if (m_net)
    {
        if (m_net->IsConnected() || m_net->IsConnecting())
            return false;

        m_net->Stop();
        m_net.reset();
    }

    m_net = std::make_unique<ClientNet>();
    m_net->BindWorld(&m_world);

    m_net->SetBaselineAppliedHandler([this]
    {
        m_scene.RebuildTerrain(m_world.GetTerrain());
    });
    m_net->SetGameStartHandler([this]
    {
        StartPlay();
    });
    m_net->SetGameEndHandler([this](msgEnum_GameState result)
    {
        EndPlay(result);
    });

    if (!m_net->Start(serverIp.c_str(), port))
    {
        m_net->Stop();
        m_net.reset();
        m_notice = UiNotice::NotConnected;
        return false;
    }

    return true;
}

void ClientApp::ReturnToTitle()
{
    // 이후에는 이전 연결의 사건을 처리하지 않고, 새 접속 요청만 받는다.
    m_currentScene = SceneState::Title;
    m_lobbyPending = false;
    m_soloPending = false;

    if (m_net)
    {
        m_net->Stop();
        m_net.reset();
    }

    m_effects.Clear();
    m_scene.ClearTanks();
    m_world.Clear();
    m_input.Clear();
    m_menuOpen = false;
    m_dashKeyDown = false;
    m_record = UiResultView{};
    m_gameStartTime = 0.0f;
    m_deltaTime = 0.0f;
    m_lastFrameTime = 0.0f;
    m_inGameTime = 0.0f;
    LvlUpUI_Init();

    m_titleInput = UiTitleInput::ServerIp;
    m_titleSelectAll = true;
    m_titlePage = UiTitlePage::Menu;
    m_notice = UiNotice::None;
    SetMouseLocked(false);
}


// =============================================================================
// GLUT 콜백 진입점
// =============================================================================
void ClientApp::OnDisplay()
{
	if (!s_instance) return;
	const double t0 = NetNowMs();
	s_instance->DrawScene();                // 그리기 + glutSwapBuffers
	s_instance->m_world.NoteFrameCost(0.0, NetNowMs() - t0);   // [11/17] 측정
}
void ClientApp::OnReshape(int w, int h)
{
	if (w <= 0 || h <= 0) return;           // 최소화
	if (s_instance)
	{
		s_instance->m_windowWidth = w;
		s_instance->m_windowHeight = h;
		s_instance->m_camera.SetPerspective(w, h);
	}
	glViewport(0, 0, w, h);                 // [11/27] 창 크기를 바꾸면 그리기 영역도 맞춘다 (없으면 화면 일부만 그려짐)
}
void ClientApp::OnKeyboard(unsigned char key, int, int)       { if (s_instance) s_instance->Keyboard(key); }
void ClientApp::OnKeyboardUp(unsigned char key, int, int)     { if (s_instance) s_instance->KeyboardUp(key); }
void ClientApp::OnSpecialKey(int key, int, int)               { if (s_instance) s_instance->SpecialKey(key); }
void ClientApp::OnSpecialKeyUp(int key, int, int)             { if (s_instance) s_instance->SpecialKeyUp(key); }
void ClientApp::OnMouse(int button, int state, int x, int y)  { if (s_instance) s_instance->Mouse(button, state, x, y); }
void ClientApp::OnPassiveMotion(int x, int y)                 { if (s_instance) s_instance->PassiveMotion(x, y); }
void ClientApp::OnTimer(int)
{
	if (!s_instance) return;
	const double t0 = NetNowMs();
	s_instance->Timer();                    // 네트워크 처리 + 게임 갱신
	s_instance->m_world.NoteFrameCost(NetNowMs() - t0, 0.0);   // [11/17] 측정
}

// [11/30] 창을 닫을 때 (X 버튼, 메뉴의 게임 종료, glutLeaveMainLoop 모두 여기로 온다)
//   GL 컨텍스트가 살아 있는 마지막 순간이라 GPU 자원은 모두 여기서 지운다. 두 번 불려도 안전 (지운 뒤 0/nullptr)
//   통신 스레드 정리(m_net->Stop)는 glutMainLoop 가 돌아온 뒤 Run() 에서 (LEAVE 송신 → FIN → 스레드 종료 대기)
void ClientApp::OnClose()
{
	if (!s_instance)
		return;
	s_instance->m_world.Clear();            // 몬스터·보스 등 화면 객체 먼저 (공유 메시를 가리키므로)
	s_instance->m_effects.Release();        // [11/30] 포탄·파편 메시
	s_instance->m_scene.Release();          // 지형·하늘·원격 탱크·렌더러 자원 해제
	ReleaseMonsterMeshes();                 // [11/30] 몬스터 종류별 공유 메시
	s_instance->ReleaseGameResources();
	UiRelease();                            // [11/27] 글자 텍스처·글꼴
}

// 사용자 등록 콜백
void ClientApp::StartPlay()
{
	if (m_currentScene != SceneState::Title && m_currentScene != SceneState::Lobby)
		return;

	m_scene.CreateTanks(m_world);
	if (const Tank* localTank = GetLocalTank())
		m_camera.UpdateVectors(localTank->GetCenter());
	m_effects.Clear();                      // 진행 중인 연출 + 레벨업 기록 ([11/20] m_shownLevel 은 EffectSystem 으로)
	m_lobbyPending = false;
	m_soloPending = false;                  // [11/30]
	m_notice = UiNotice::None;
	m_menuOpen = false;

	m_record = UiResultView{};              // [11/27] 이전 판 전투 기록 지우기
	m_gameStartTime = static_cast<float>(glutGet(GLUT_ELAPSED_TIME)) / 1000.0f;
	m_lastFrameTime = m_gameStartTime;
	m_deltaTime = 0.0f;
	m_inGameTime = 0.0f;

	m_currentScene = SceneState::Play;
	SetMouseLocked(true);                   // 게임 시작은 항상 고정 상태로

	LvlUpUI_Init();	//[11/18] UI 초기화
}

// =============================================================================
// 그리기
// =============================================================================
// [11/20] 계획서의 DrawScene (기존 Display): 화면 상태별로 그릴 것을 고르기만 한다
void ClientApp::DrawScene()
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

	// [11/27] 시안 메인 화면: 메뉴(게임 시작·설정·종료) → 작전 준비(닉네임·서버 상태·로비 참가·혼자 플레이) / 조작 안내
	UiTitleView view;
	view.page = m_titlePage;
	view.nickname = m_nickname;
	view.serverIp = m_serverIp;
	view.activeInput = m_titleInput;
	view.selectAll = m_titleSelectAll;
	view.busy = m_lobbyPending || m_soloPending;
	view.caret = (glutGet(GLUT_ELAPSED_TIME) / 500) % 2 == 0;
	view.server = m_serverIp + ":" + std::to_string(m_serverPort);
	view.connected = m_net && m_net->IsConnected();
	view.notice = m_notice;
	UiDrawTitle(m_titleTexture, view, m_windowWidth, m_windowHeight);

	glutSwapBuffers();
}

// [11/15] 로비 화면: 참가자 목록·준비 상태 (msg_LobbyState), 내 연결 단계
void ClientApp::DrawLobby()
{
	if (!m_net || !m_net->IsConnected()) {  // 단절된 로비는 통신 객체도 정리한다.
		ReturnToTitle();
		m_titlePage = UiTitlePage::Start;   // [11/27] 작전 준비 화면에서 오류 안내
		m_notice = UiNotice::Disconnected;
		return;
	}

	glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
	glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

	// [11/27] 시안 로비: 격납고 3칸에 서버 참가 목록 (msg_LobbyState), 인원수, 준비 버튼
	UiLobbyView view;
	const auto& lobby = m_world.GetLobby();
	for (int slot = 0; slot < GAME_MAX_PLAYERS && slot < static_cast<int>(lobby.size()); slot++) {
		const LobbyPlayerInfo& p = lobby[slot];
		UiLobbySlot& s = view.slots[slot];
		s.used = true;
		s.playerId = static_cast<int>(p.playerId);
		s.nickname = p.nickname;
		s.status = p.status;
		s.me = m_net->HasWelcome() && static_cast<int>(p.playerId) == m_net->GetPlayerId();
		if (s.me) view.myReady = (p.status == LOBBY_READY);
	}
	view.count = (std::min)(static_cast<int>(lobby.size()), GAME_MAX_PLAYERS);
	view.welcomed = m_net->HasWelcome();
	view.udpBound = m_net->IsUdpBound();
	view.server = m_serverIp + ":" + std::to_string(m_serverPort);
	view.notice = m_notice;
	view.rejoin = m_net->CanRejoin();        // [11/30] 큰 버튼이 '재접속'
	UiDrawLobby(m_lobbyTexture, view, m_windowWidth, m_windowHeight);
	DrawNetBadge();                         // [11/30]

	glutSwapBuffers();
}

// [11/27] 결과 화면: 시안 배경 + 전투 기록 패널 + 복귀 버튼 (기록은 EndPlay 에서 한 번 저장한 값이라 기다려도 바뀌지 않음)
void ClientApp::DrawFailure()
{
	glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
	glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
	UiDrawResult(m_failTexture, m_record, m_windowWidth, m_windowHeight);
	glutSwapBuffers();
}

void ClientApp::DrawClear()
{
	glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
	glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
	UiDrawResult(m_clearTexture, m_record, m_windowWidth, m_windowHeight);
	glutSwapBuffers();
}

void ClientApp::DrawPlay()
{
	Tank* localTank = GetLocalTank();
	// [11/20] 그리기만 한다. 시간 계산·보스 집결 시작·실패 판정은 UpdatePlay 로 옮김
	const float inGameTime = m_inGameTime;

	m_scene.Draw(inGameTime, m_world, m_effects, m_camera, m_windowWidth, m_windowHeight);   // 3D 월드 (조명·하늘색 계산 ~ 스카이박스)
	const double uiStartMs = NetNowMs();     // UI 구간 시간 측정 시작 (구간별 그리기 시간의 마지막 구간)

	// [11/15] 판 진행 중이면 HP 표시는 서버 값(ClientWorld) 기준
	// [11/30] 혼자 플레이도 서버 판이라 HP 는 항상 서버 값
	const bool netRound = m_world.HasRound();
	const WorldPlayer* me = netRound ? m_world.FindLocalPlayer() : nullptr;
	const float myHp = me ? me->hp : 0.0f;
	const float myMaxHp = me ? me->maxHp : 0.0f;   // [11/20] 서버가 알려 준 최대 HP (체력 강화 반영)

	// 3. 인게임 UI 그리기 ([11/27] 시안 HUD: HP·경험치·대시·보스 HP·타이머, 화면 가운데는 비움)
	if (localTank) {
		UiHudView hud;
		hud.time = inGameTime;
		hud.hp = myHp;
		hud.maxHp = myMaxHp;
		if (me) {                             // 경험치·대시는 서버 값
			hud.hasXp = true;
			hud.level = me->level;
			hud.xp = me->xp;
			hud.hasDash = true;
			hud.dashCharges = me->dashCharges;
			hud.dashMaxCharges = me->dashMaxCharges;
		}
		if (const Boss* boss = m_world.GetBoss()) {   // 살아 있는 동안만 상단 보스 바
			hud.hasBoss = boss->GetHp() > 0.0f;
			hud.bossHp = boss->GetHp();
			hud.bossMaxHp = boss->GetMaxHp();
		}
		UiDrawHud(hud, m_windowWidth, m_windowHeight);
	}
	if (netRound && localTank && me) {
		DrawStatPanel(localTank->GetUpgradeLevels(), myMaxHp, m_windowWidth, m_windowHeight);     // [11/20] 증강 단계·능력치 ([11/27] 대시 패널 위로)
	}
	if (m_uActive)
	{
		DrawSelection(m_upgradeIconTexture, m_uSelList, m_uvisualLvl, (SelectionVisualState)m_uVisualType, m_windowWidth, m_windowHeight);
	}
	DrawNetBadge();                          // [11/30] PING·시험 상태
	if (m_menuOpen)                          // [11/30] ESC 메뉴 (맨 위)
		UiDrawPauseMenu(m_windowWidth, m_windowHeight);
	m_scene.NoteUiTime(NetNowMs() - uiStartMs, m_world, m_effects);   // UI (글자·바)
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

void ClientApp::SpecialKey(int key)
{
	// 통신 객체가 있을 때만 손실·느린 수신자 시험 키를 처리한다.
	if (key == GLUT_KEY_F7 || key == GLUT_KEY_F8)
	{
		if (m_net)
		{
			if (key == GLUT_KEY_F7)
				m_net->CycleTestLoss();
			else
				m_net->ToggleTestPauseRecv();
		}
		glutPostRedisplay();
		return;
	}

	if (key == GLUT_KEY_SHIFT_L && !m_dashKeyDown)
	{
		m_dashKeyDown = true;
		if (m_net && m_currentScene == SceneState::Play && m_world.HasRound() && !m_menuOpen)
			m_net->RequestDash();
	}
	glutPostRedisplay();
}

void ClientApp::SpecialKeyUp(int key)
{
	if (key == GLUT_KEY_SHIFT_L)
		m_dashKeyDown = false;
	glutPostRedisplay();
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

// [11/27] 메인 화면: 메뉴 이동·로비 참가·혼자 플레이·종료는 모두 클릭 (ClickTitle).
//   키보드는 작전 준비 화면의 서버 IP·닉네임 입력에 사용한다.
void ClientApp::KeyTitle(unsigned char key)
{
    if (m_titlePage != UiTitlePage::Start || m_lobbyPending || m_soloPending)
        return;

    if (key == '\t')
    {
        m_titleInput = m_titleInput == UiTitleInput::ServerIp ?
            UiTitleInput::Nickname : UiTitleInput::ServerIp;
        m_titleSelectAll = true;
        return;
    }
    if (key == 1) // Ctrl+A: 현재 입력칸 전체 선택
    {
        m_titleSelectAll = true;
        return;
    }

    const bool editingIp = m_titleInput == UiTitleInput::ServerIp;
    const bool erase = key == 8 || key == 127;
    const bool digit = key >= '0' && key <= '9';
    const bool allowed = editingIp ? (digit || key == '.') :
        (digit || (key >= 'a' && key <= 'z') || (key >= 'A' && key <= 'Z') ||
            key == '_' || key == '-');
    if (!erase && !allowed)
        return;

    // 연결이 남아 있는 타이틀에서 주소를 바꾸면 이전 서버 연결부터 정리한다.
    if (editingIp && m_net)
    {
        const bool selectAll = m_titleSelectAll;
        ReturnToTitle();
        m_titlePage = UiTitlePage::Start;
        m_titleSelectAll = selectAll;
    }

    std::string& input = editingIp ? m_serverIp : m_nickname;
    if (m_titleSelectAll)
        input.clear();

    if (erase)
    {
        if (!input.empty())
            input.pop_back();
    }
    else if (input.size() < 15)
    {
        input.push_back(static_cast<char>(key));
    }
    m_titleSelectAll = false;

    if (m_notice == UiNotice::InvalidServerIp || m_notice == UiNotice::NotConnected ||
        (!editingIp && (m_notice == UiNotice::NeedNickname ||
            m_notice == UiNotice::DuplicateName || m_notice == UiNotice::InvalidName)))
    {
        m_notice = UiNotice::None;
    }
}

void ClientApp::ClickTitle(int buttonId)
{
	switch (buttonId) {
	case UI_BTN_MAIN_START:
		m_titlePage = UiTitlePage::Start;
		m_titleInput = UiTitleInput::ServerIp;
		m_titleSelectAll = true;
		m_notice = UiNotice::None;
		break;
	case UI_INPUT_SERVER_IP:
	case UI_INPUT_NICKNAME:
		if (!m_lobbyPending && !m_soloPending)
		{
			m_titleInput = buttonId == UI_INPUT_SERVER_IP ?
				UiTitleInput::ServerIp : UiTitleInput::Nickname;
			// [12/03] 클릭은 입력칸만 옮기고 커서를 끝에 둔다 (예전: 전체 선택이라 한 글자 고치려다 전부 지워짐)
			//   전체 선택은 Ctrl+A, Tab 이동·오류 안내 때만
			m_titleSelectAll = false;
		}
		break;
	case UI_BTN_MAIN_SETTINGS: m_titlePage = UiTitlePage::Controls; break;
	case UI_BTN_MAIN_QUIT:     glutLeaveMainLoop(); break;
	case UI_BTN_BACK:
		if (m_lobbyPending || m_soloPending)
			ReturnToTitle();
		else
		{
			m_titlePage = UiTitlePage::Menu;
			m_notice = UiNotice::None;
		}
		break;
	case UI_BTN_JOIN_LOBBY:    JoinLobby(); break;
	case UI_BTN_PLAY_SOLO:     StartSolo(); break;   // [11/30] 서버 1인 판
	default: break;
	}
}

// 로비 참가 (기존 Enter): 연결·닉네임 확인 → HELLO → 로비 화면
void ClientApp::JoinLobby()
{
    if (m_lobbyPending || m_soloPending)
        return;

    if (m_nickname.empty())
    {
        m_notice = UiNotice::NeedNickname;
        m_titleInput = UiTitleInput::Nickname;
        m_titleSelectAll = true;
        return;
    }

    if (!m_net || (!m_net->IsConnected() && !m_net->IsConnecting()))
    {
        if (!ConnectToServer(m_serverIp, m_serverPort))
            return;
    }

    m_lobbyPending = true;
    m_notice = UiNotice::None;
}

// [11/30] 혼자 플레이: 서버 접속·닉네임 확인 → HELLO → (WELCOME·UDP 연결 뒤) READY_SOLO → 서버가 1인 판을 연다
//   게임 시작 통지(state_gamestart)를 받으면 StartPlay 로 전환. 기다리는 동안은 작전 준비 화면에 안내
void ClientApp::StartSolo()
{
    if (m_lobbyPending || m_soloPending)
        return;

    if (m_nickname.empty())
    {
        m_notice = UiNotice::NeedNickname;
        m_titleInput = UiTitleInput::Nickname;
        m_titleSelectAll = true;
        return;
    }

    if (!m_net || (!m_net->IsConnected() && !m_net->IsConnecting()))
    {
        if (!ConnectToServer(m_serverIp, m_serverPort))
            return;
    }

    m_soloPending = true;
    m_notice = UiNotice::SoloStarting;
}

// [11/15] 로비: R·Enter 로 준비 전환 (서버가 전원 준비를 확인하면 자동으로 게임 시작)
void ClientApp::KeyLobby(unsigned char key)
{
	if (key == 27) {
		ReturnToTitle();
		return;
	}
	if (key == 'r' || key == 'R' || key == '\r' || key == '\n')
		ToggleReady();
}

// [11/27] 준비 전환: R·Enter 와 로비의 큰 버튼이 같은 함수를 부른다 (전원 준비면 서버가 출격시킴)
void ClientApp::ToggleReady()
{
	if (!m_net || !m_net->HasWelcome())
		return;
	// [11/30] 진행 중인 판에 재접속할 수 있으면 같은 버튼·키가 '재접속'
	if (m_net->CanRejoin()) {
		if (!m_net->IsUdpBound()) {
			m_notice = UiNotice::UdpNotReady;
			return;
		}
		m_net->SendRejoin();
		m_notice = UiNotice::None;
		return;
	}
	bool myReady = false;
	for (const LobbyPlayerInfo& p : m_world.GetLobby())
		if (static_cast<int>(p.playerId) == m_net->GetPlayerId())
			myReady = (p.status == LOBBY_READY);
	if (!myReady && !m_net->IsUdpBound()) {
		m_notice = UiNotice::UdpNotReady;
		return;
	}
	m_net->SendReady(!myReady);
	m_notice = UiNotice::None;
}

// 실패·클리어 화면: Space = 복귀 버튼과 같은 동작, Q = 종료
void ClientApp::KeyResult(unsigned char key)
{
	if (key == ' ') {
		ReturnFromResult();
	}
	if (key == 'q' || key == 'Q') {
		glutLeaveMainLoop();
	}
}

// [11/27] 결과 화면 복귀: 서버 판이고 연결이 살아 있으면 로비(서버가 이미 로비로 돌려놓음), 아니면 메인
void ClientApp::ReturnFromResult()
{
    if (m_record.toLobby && m_net && m_net->IsConnected())
    {
        m_currentScene = SceneState::Lobby;
        m_titlePage = UiTitlePage::Menu;
        m_notice = UiNotice::None;
        return;
    }

    ReturnToTitle();
}

void ClientApp::KeyPlayDown(unsigned char key)
{
	Tank* localTank = GetLocalTank();
	// [11/30] ESC: 메뉴 열기/닫기. 메뉴가 열려 있으면 다른 키는 무시 (이동·증강 선택 안 함)
	if (key == 27) {
		SetMenuOpen(!m_menuOpen);
		return;
	}
	if (m_menuOpen)
		return;

	// Shift를 누른 상태의 WASD도 동일한 이동 입력으로 처리한다.
	key = static_cast<unsigned char>(std::tolower(key));
	m_input.OnKeyDown(key);                 // 서버로 보낼 INPUT 비트

	switch (key) {                          // [11/30] 이동·점프는 INPUT 비트로만 (탱크 위치는 서버가 정함)
	case '1':
		if (m_net && localTank && m_uInput)
		{
			m_uInput = false;
			m_net->SendUpgradeSelect(m_world.GetLocalPlayerId(), m_uvisualLvl, 1, m_uSelList[0]);
		}
		break;
	case '2':
		if (m_net && localTank && m_uInput) {
			m_uInput = false;
			m_net->SendUpgradeSelect(m_world.GetLocalPlayerId(), m_uvisualLvl, 2, m_uSelList[1]);
		}
		break;
	case '3':
		if (m_net && localTank && m_uInput) {
			m_uInput = false;
			m_net->SendUpgradeSelect(m_world.GetLocalPlayerId(), m_uvisualLvl, 3, m_uSelList[2]);
		}
		break;
	// [11/30] q 바로 종료 삭제 → ESC 메뉴의 '게임 종료'
	}
	glutPostRedisplay();
}

void ClientApp::KeyPlayUp(unsigned char key)
{
	key = static_cast<unsigned char>(std::tolower(key));
	m_input.OnKeyUp(key);                   // 점프 키를 뗀 상태도 보내야 함
	glutPostRedisplay();
}

void ClientApp::Mouse(int button, int state, int x, int y)
{
	Tank* localTank = GetLocalTank();
	// [11/27] 메인 화면: 메뉴·작전 준비·조작 안내 버튼
	if (m_currentScene == SceneState::Title) {
		if (button == GLUT_LEFT_BUTTON && state == GLUT_DOWN)
			ClickTitle(UiHitTest(x, y, m_windowWidth, m_windowHeight));
		glutPostRedisplay();
		return;
	}
	// [11/27] 로비: 큰 준비 버튼 (R·Enter 와 같은 동작)
	if (m_currentScene == SceneState::Lobby) {
		if (button == GLUT_LEFT_BUTTON && state == GLUT_DOWN) {
			const int hit = UiHitTest(x, y, m_windowWidth, m_windowHeight);
			if (hit == UI_BTN_LOBBY_READY || hit == UI_BTN_LOBBY_REJOIN)   // [11/30] 재접속도 같은 함수
				ToggleReady();
		}
		glutPostRedisplay();
		return;
	}
	// [11/30] 전투 ESC 메뉴: 메뉴가 열려 있으면 클릭은 메뉴 버튼만 (발사하지 않음)
	if (m_currentScene == SceneState::Play && m_menuOpen) {
		if (button == GLUT_LEFT_BUTTON && state == GLUT_DOWN)
			ClickMenu(UiHitTest(x, y, m_windowWidth, m_windowHeight));
		glutPostRedisplay();
		return;
	}
	// [11/27] 결과 화면: 복귀 버튼 클릭 (버튼 영역은 그릴 때 등록, 창 크기가 바뀌어도 맞음)
	if (m_currentScene == SceneState::Failure || m_currentScene == SceneState::Clear) {
		if (button == GLUT_LEFT_BUTTON && state == GLUT_DOWN &&
			UiHitTest(x, y, m_windowWidth, m_windowHeight) == UI_BTN_RESULT_RETURN)
			ReturnFromResult();
		glutPostRedisplay();
		return;
	}
	if (button == GLUT_LEFT_BUTTON && state == GLUT_DOWN) {
		// Alt + 왼쪽 클릭: 마우스 고정 켜기/끄기 (클라 여러 개를 띄워 창을 오갈 때)
		if (glutGetModifiers() & GLUT_ACTIVE_ALT) {
			SetMouseLocked(!m_mouseLocked);
		}
		else if (m_net && m_mouseLocked && localTank && m_world.HasRound()) {   // 고정이 풀린 상태의 클릭은 창 선택용이라 공격하지 않음
			m_net->RequestFire();            // [11/15] 서버에 발사 요청 (판정·포탄은 서버)
		}
	}
	glutPostRedisplay();
}

void ClientApp::SetMouseLocked(bool locked)
{
	m_mouseLocked = locked;
	if (locked) {
		glutSetCursor(GLUT_CURSOR_NONE);
		glutWarpPointer(m_windowWidth / 2, m_windowHeight / 2);   // 가운데에서 다시 시작 (카메라가 튀지 않게)
	}
	else {
		glutSetCursor(GLUT_CURSOR_INHERIT);
	}
	std::cout << "[ClientApp] 마우스 고정 " << (locked ? "켜짐" : "꺼짐") << " (Alt+클릭으로 전환)" << std::endl;
}

void ClientApp::PassiveMotion(int x, int y)
{
	if (!m_mouseLocked) {                   // 고정이 풀려 있으면 카메라 회전·중앙 이동을 하지 않음
		UiSetMouse(x, y, m_windowWidth, m_windowHeight);   // [11/27] 버튼 강조 표시용
		return;
	}
	// 화면 중앙 좌표 계산
	int centerX = m_windowWidth / 2;
	int centerY = m_windowHeight / 2;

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

	m_camera.Rotate(xoffset, yoffset);

	// 4. [핵심] 마우스를 다시 화면 중앙으로 강제 이동
	glutWarpPointer(centerX, centerY);
}

// =============================================================================
// 타이머 (약 60fps)
// =============================================================================
void ClientApp::Timer()
{
    // Process()의 콜백이 끝난 뒤에만 통신 객체를 해제한다.
    if (m_net)
        m_net->Process(m_input.BuildInput());

    MsgErrorCode helloError = MsgErrorCode::None;
    if (m_net && m_net->TakeHelloError(helloError))
    {
        m_lobbyPending = false;
        m_soloPending = false;
        m_currentScene = SceneState::Title;
        m_titlePage = UiTitlePage::Start;
        switch (helloError)
        {
        case MsgErrorCode::DuplicateName:
            m_notice = UiNotice::DuplicateName;
            m_titleInput = UiTitleInput::Nickname;
            m_titleSelectAll = true;
            break;
        case MsgErrorCode::VersionMismatch:
            m_notice = UiNotice::VersionMismatch;
            break;
        case MsgErrorCode::LobbyFull:
            m_notice = UiNotice::LobbyFull;
            break;
        case MsgErrorCode::InvalidName:
            m_notice = UiNotice::InvalidName;
            break;
        case MsgErrorCode::InvalidSession:
            m_notice = UiNotice::InvalidSession;
            break;
        case MsgErrorCode::InternalError:
        default:
            m_notice = UiNotice::ServerError;
            break;
        }

        // 중복 이름은 같은 연결에서 HELLO를 다시 보낼 수 있다.
        if (helloError != MsgErrorCode::DuplicateName)
        {
            const UiNotice notice = m_notice;
            ReturnToTitle();
            m_titlePage = UiTitlePage::Start;
            m_notice = notice;
        }
    }

    if (m_net && m_net->HasUdpBindFailed())
    {
        ReturnToTitle();
        m_titlePage = UiTitlePage::Start;
        m_notice = UiNotice::UdpNotReady;
    }

    if (m_net && !m_net->IsConnected() && !m_net->IsConnecting())
    {
        const bool timedOut = m_net->LostByTimeout();
        const bool pending = m_lobbyPending || m_soloPending;
        const bool inRoundOrLobby =
            m_currentScene == SceneState::Play || m_currentScene == SceneState::Lobby;
        const UiNotice notice = m_notice;

        // 결과 화면에서는 기록을 유지하되, 끊긴 로비로 돌아가지 않게 한다.
        if (m_currentScene == SceneState::Failure || m_currentScene == SceneState::Clear)
        {
            m_net->Stop();
            m_net.reset();
            m_record.toLobby = false;
        }
        else
        {
            ReturnToTitle();
            if (helloError != MsgErrorCode::None)
            {
                m_titlePage = UiTitlePage::Start;
                m_notice = notice;
            }
            else if (pending || inRoundOrLobby)
            {
                m_titlePage = UiTitlePage::Start;
                m_notice = timedOut ? UiNotice::TimedOut :
                    (inRoundOrLobby ? UiNotice::Disconnected : UiNotice::NotConnected);
            }
        }
    }

    // 접속 요청 한 번으로 TCP 연결 → HELLO → UDP 확인을 순서대로 진행한다.
    if (m_net && (m_lobbyPending || m_soloPending) && m_net->IsConnected())
    {
        if (!m_net->HasWelcome())
            m_net->SendHello(m_nickname.c_str());

        if (m_net->HasWelcome() && m_net->IsUdpBound())
        {
            if (m_lobbyPending)
            {
                m_lobbyPending = false;
                m_currentScene = SceneState::Lobby;
                m_notice = UiNotice::None;
            }
            else if (m_net->SendSoloStart())
            {
                m_soloPending = false;
            }
        }
    }

    if (m_currentScene != SceneState::Play)
    {
        glutPostRedisplay();
        ScheduleNextFrame();
        return;
    }

    UpdatePlay();
    glutPostRedisplay();
    ScheduleNextFrame();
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
	// [11/20] 시간 계산·보스 집결 시작은 DrawPlay(그리기) 에서 옮겨 옴 (내용 그대로)
	const float currentTime = (float)glutGet(GLUT_ELAPSED_TIME) / 1000.0f;
	m_inGameTime = currentTime - m_gameStartTime;
	m_deltaTime = currentTime - m_lastFrameTime;
	m_lastFrameTime = currentTime;

	// [11/24] 사망·부활·빙결 표시: 서버가 알려 준 상태를 화면 탱크에 (죽으면 잔해색, 얼면 얼음색, 아니면 원래 색)
	for (const WorldPlayer& p : m_world.GetPlayers())
	{
		if (Tank* t = FindTankByPlayer(p.playerId)) {
			t->SetNetDead(!p.alive);
			t->SetNetFrozen(p.alive && m_world.IsPlayerFrozen(static_cast<std::uint32_t>(p.playerId)));
		}
	}

	for (auto& it : m_world.GetStarbuff())
	{
		Tank* t = FindTankByPlayer(it.first);
		if (t == nullptr)
			continue;
		if (t->ifStarActive() != it.second)
		{
			net::Log("[ClientApp]", "Line 665:Test Succeeded!,%d",it.second);
			t->StarEffect(it.second);
		}
	}

	m_world.Interpolate();                   // 서버 위치 → 이번 프레임에 그릴 위치 ([11/17] 서버 틱 기준)
	m_scene.UpdateTurretAims(m_world);
	m_scene.UpdateTanks(m_world);
	ProcessCombatEvents();
	if (const Tank* localTank = GetLocalTank())
		m_camera.UpdateVectors(localTank->GetCenter());

	//[11/18] 선택지 UI 업데이트. 최적화 필요.
	if (GetLocalTank() && m_uActive && m_uVisualType >= selanim_select1)
	{
		LvlUpUIUpdate(GetTickCount64());
	}
}

void ClientApp::EndPlay(msgEnum_GameState result)
{
	if (m_currentScene != SceneState::Play ||
		(result != state_gameover && result != state_gameclear))
	{
		return;
	}

	// [11/27] 전투 기록: 결과가 확정되는 지금 한 번만 저장한다 (결과 화면에서 기다려도 값이 바뀌지 않게)
	m_record = UiResultView{};
	m_record.clear = (result == state_gameclear);
	const bool netRound = m_world.HasRound();
	m_record.toLobby = netRound && m_net && m_net->IsConnected();
	m_record.hasTime = true;
	m_record.seconds = m_inGameTime;        // 통계가 안 왔을 때: 내 화면 기준 시간
	if (netRound) {
		if (const PlayerResultData* r = m_world.FindResult(m_world.GetLocalPlayerId())) {
			m_record.seconds = m_world.GetResultSeconds();   // 서버 팀 시간 (판 시작 ~ 결과 확정)
			m_record.hasKills = true;
			m_record.kills = r->kills;
			m_record.hasLevel = true;
			m_record.level = r->level;
		}
		else if (const WorldPlayer* me = m_world.FindLocalPlayer()) {
			m_record.hasLevel = true;           // 통계가 안 왔으면 처치 수는 출처가 없어 생략
			m_record.level = me->level;
		}
	}

	m_currentScene = result == state_gameover ? SceneState::Failure : SceneState::Clear;
	m_menuOpen = false;                     // [11/30]
	m_input.Clear();
	m_dashKeyDown = false;
	m_uActive = false;
	m_uInput = false;
	m_effects.Clear();
	// 커서 표시와 중앙 고정 해제를 함께 적용한다.
	SetMouseLocked(false);
}

// =============================================================================
// [11/30] 전투 ESC 메뉴: 게임 재개 / 로비로 복귀 / 게임 종료
//   메뉴를 열어도 서버 판은 멈추지 않는다 (입력만 비워서 내 탱크가 제자리에 선다)
// =============================================================================
void ClientApp::SetMenuOpen(bool open)
{
	m_menuOpen = open;
	m_input.Clear();                        // 누르고 있던 이동 키를 놓은 것으로
	m_dashKeyDown = false;
	SetMouseLocked(!open);                  // 열면 커서 표시, 닫으면 다시 카메라 고정
}

void ClientApp::ClickMenu(int buttonId)
{
	switch (buttonId) {
	case UI_BTN_MENU_RESUME: SetMenuOpen(false); break;
	case UI_BTN_MENU_LOBBY:  LeaveToLobby(); break;
	case UI_BTN_MENU_QUIT:   glutLeaveMainLoop(); break;   // 연결이 끊긴 것과 같다 (서버가 처리)
	default: break;
	}
}

// [11/30] 오른쪽 위: PING 왕복 시간, 시험 중이면 손실률·버린 개수·TCP 받기 멈춤 (화면 녹화로 시험 기록을 남기기 쉽게)
void ClientApp::DrawNetBadge()
{
	if (!m_net || !m_net->IsConnected())
		return;
	std::string text;
	const double rtt = m_net->GetRttMs();
	text = (rtt >= 0.0) ? "PING " + std::to_string(static_cast<int>(rtt + 0.5)) + "ms" : "PING -";
	const bool testing = m_net->GetTestLoss() > 0 || m_net->IsTestPauseRecv();
	if (m_net->GetTestLoss() > 0)
		text += "  |  TEST UDP LOSS " + std::to_string(m_net->GetTestLoss()) + "% (dropped " + std::to_string(m_net->GetTestDropped()) + ")";
	if (m_net->IsTestPauseRecv())
		text += "  |  TEST TCP RECV PAUSED";
	UiDrawNetBadge(UiWiden(text), testing, m_windowWidth, m_windowHeight);
}

// '로비로 복귀': 서버에 알리고 로비 화면으로. 탱크는 판이 끝날 때까지 그 자리에 남는다
void ClientApp::LeaveToLobby()
{
	if (!m_net || !m_net->IsConnected())
	{
		ReturnToTitle();
		return;
	}

	m_net->LeaveRound();
	m_menuOpen = false;
	m_input.Clear();
	m_dashKeyDown = false;
	m_uActive = false;
	m_uInput = false;
	m_effects.Clear();
	m_currentScene = SceneState::Lobby;
	m_notice = UiNotice::LeftRound;
	SetMouseLocked(false);
}

// =============================================================================
// [11/15] 전투 표시: 사건 연출 ([11/20] 다른 플레이어 탱크·포탑 조준은 SceneRenderer 로)
// =============================================================================
Tank* ClientApp::GetLocalTank() const
{
    return m_scene.FindTank(m_world.GetLocalPlayerId());
}

Tank* ClientApp::FindTankByPlayer(int playerId)
{
	return m_scene.FindTank(playerId);
}

void ClientApp::ProcessCombatEvents()
{
	Tank* localTank = GetLocalTank();
	std::vector<CombatEvent> events;
	m_world.TakeCombatEvents(events);

	// [11/20] 연출(포탄·파티클·반동·레벨업)은 EffectSystem 이 한 번에 처리
	m_effects.ApplyEvents(events, m_world.GetLocalPlayerId(),
		[this](int playerId) { return FindTankByPlayer(playerId); });

	// 증강 선택지·적용은 UI 상태라 ClientApp 이 처리
	for (const CombatEvent& e : events) {
		if (e.kind == CombatEventKind::PlayerSelection || e.kind == CombatEventKind::PlayerUpgrade)
			HandleUpgradeEvent(e);
		// [11/30] 재접속 따라잡기: 판 진행 시간에 타이머를 맞추고, 내 증강 단계를 서버 값으로
		else if (e.kind == CombatEventKind::RoundClock) {
			const float now = static_cast<float>(glutGet(GLUT_ELAPSED_TIME)) / 1000.0f;
			m_gameStartTime = now - e.value;
			m_inGameTime = e.value;
		}
		else if (e.kind == CombatEventKind::PlayerUpgradeLevels &&
			static_cast<int>(e.targetId) == m_world.GetLocalPlayerId() && localTank) {
			const std::uint32_t packed = static_cast<std::uint32_t>(e.value);
			int levels[6];
			for (int k = 0; k < 6; ++k)
				levels[k] = static_cast<int>((packed >> (3 * k)) & 7u);
			localTank->SetUpgradeLevels(levels);
		}
	}

	m_effects.Update(m_deltaTime, m_world);
}

// [11/20] ProcessCombatEffects 의 증강 부분을 그대로 옮김 (내용 변경 없음)
void ClientApp::HandleUpgradeEvent(const CombatEvent& e)
{
	Tank* localTank = GetLocalTank();
	switch (e.kind) {
	//  ---- [11/18] 증강 ----
	case CombatEventKind::PlayerSelection:{
		//증강 선택지 디코딩...
		const int playerId = static_cast<int>(e.targetId);
		const std::uint32_t mergedData = static_cast<int>(e.value);
		if (localTank && playerId == m_world.GetLocalPlayerId())
		{
			if (m_uActive == false)
			{
				m_uActive = true;
				m_uvisualLvl = static_cast<int>(mergedData / 512);
				m_uSelList[0] = static_cast<UpgradeType>((mergedData / 64) % 8);
				m_uSelList[1] = static_cast<UpgradeType>((mergedData / 8) % 8);
				m_uSelList[2] = static_cast<UpgradeType>(mergedData % 8);
				std::cout << "[ClientApp] 업그레이드 목록 수신 성공 : level " << m_uvisualLvl << ", " << "(" << static_cast<int>(m_uSelList[0]) << "," << static_cast<int>(m_uSelList[1]) << "," << static_cast<int>(m_uSelList[2]) << ")\n";
				m_uVisualType = selanim_idle;
				m_uInput = true;
			}
			else
			{
				m_uNextvisualLvl = static_cast<int>(mergedData / 512);
				m_uNextSelList[0] = static_cast<UpgradeType>((mergedData / 64) % 8);
				m_uNextSelList[1] = static_cast<UpgradeType>((mergedData / 8) % 8);
				m_uNextSelList[2] = static_cast<UpgradeType>(mergedData % 8);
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
		const UpgradeType type = static_cast<UpgradeType>(mergedData % 8);
		if (type <= UpgradeType::upgr_Null || type > UpgradeType::upgr_Speed)
			break;
		if (localTank && playerId == m_world.GetLocalPlayerId())
		{
			//m_uvisualLvl= (mergedData / 64) % 8;
			m_uActive = true;
			m_uVisualType = selanim_select1+(num-1)%3;
			std::cout << "[ClientApp] 업그레이드 적용 수신 성공 : level " << m_uvisualLvl << ", " << "num:" << num << ",type:" << static_cast<int>(type) << "\n";
			localTank->ApplyUpgrade(type);
			m_uInput = false;					//입력 불가 상태
			m_uTimestamp = GetTickCount64() + 1500;	//1.5s
		}
		break;
	}
	default:
		break;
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
	m_uSelList[0] = UpgradeType::upgr_Null;
	m_uSelList[1] = UpgradeType::upgr_Null;
	m_uSelList[2] = UpgradeType::upgr_Null;
	m_uVisualType = 0;
	m_uTimestamp = 0;
	m_uStashed = false;
	m_uNextSelList[0] = UpgradeType::upgr_Null;
	m_uNextSelList[1] = UpgradeType::upgr_Null;
	m_uNextSelList[2] = UpgradeType::upgr_Null;
	m_uNextvisualLvl = 1;
};