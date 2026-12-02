#pragma once
#include "ClientNet.h"          // winsock2.h 가 windows.h·GL 헤더보다 먼저 오도록 맨 위에
#include "ClientWorld.h"
#include "CameraMain.h"
#include "InputController.h"
#include "EffectSystem.h"       // [11/20] CombatEffects → EffectSystem
#include "SceneRenderer.h"      // [11/20] 3D 월드 그리기
#include "UiScreens.h"          // [11/27] 시안 화면 (결과·메인·로비·HUD)
#include "Game/GameTypes.h"
#include <vector>
#include <string>
#include <memory>
#include <unordered_map>

// =============================================================================
// ClientApp - 클라 프로그램 전체 흐름 (계획서: ClientApp)
//   - 창·GL 초기화(Init), 메인 루프(Run), GLUT 콜백, 씬별 그리기·입력·갱신을 맡는다.
//   - ClientWorld(서버가 알려 준 상태), InputController(키 → INPUT 비트), ClientNet(통신)을 소유한다.
//   - GLUT 콜백은 C 함수만 받으므로 static 함수(On*)가 s_instance 로 멤버 함수를 부른다.
//   - 카메라를 직접 소유하고, 화면용 탱크는 SceneRenderer에서 조회한다.
// =============================================================================

class Tank;                     // 화면 탱크 (Tank.h 는 GL 헤더를 끌고 오므로 .cpp 에서만 include)

enum class SceneState
{
	Title,
	Lobby,          // [11/15] 로비: 참가자·준비 상태 표시, 전원 준비 시 서버가 게임 시작
	Play,
	Failure,
	Clear
};

class ClientApp
{
public:
	ClientApp();
	~ClientApp();
	ClientApp(const ClientApp&) = delete;
	ClientApp& operator=(const ClientApp&) = delete;

	bool Init(int argc, char** argv);   // 창·GLEW·셰이더·게임 초기화, 콜백 등록
	int  Run();                         // glutMainLoop 실행 후 남은 통신 종료

private:
	// ---- GLUT 콜백 진입점 (static → 인스턴스로 전달) ----
	static void OnDisplay();
	static void OnReshape(int w, int h);
	static void OnKeyboard(unsigned char key, int x, int y);
	static void OnKeyboardUp(unsigned char key, int x, int y);
	static void OnSpecialKey(int key, int x, int y);
	static void OnSpecialKeyUp(int key, int x, int y);
	static void OnMouse(int button, int state, int x, int y);
	static void OnPassiveMotion(int x, int y);
	static void OnTimer(int value);
	static void OnClose();

	// ---- 콜백 본문 ----
	void DrawScene();                           // [11/20] 계획서 이름 (기존 Display): 화면 상태별로 그릴 것을 고른다
	void Keyboard(unsigned char key);
	void KeyboardUp(unsigned char key);
	void SpecialKey(int key);
	void SpecialKeyUp(int key);
	void Mouse(int button, int state, int x, int y);   // [11/27] 버튼 클릭 위치
	void PassiveMotion(int x, int y);
	void Timer();

    // 어플리케이션이 공유 UI 자원의 수명을 관리한다.
    void InitGameResources();
    void ReleaseGameResources();

	// 새 접속마다 통신 객체와 채널을 생성한다. 반환값은 스레드 시작 요청의 성공 여부다.
	bool ConnectToServer(const std::string& serverIp, int port);
	// 스레드 종료 확인 후 통신 객체와 판 상태를 정리하고 타이틀로 돌아간다.
	void ReturnToTitle();
	void ProcessTitleConsoleInput(); // 타이틀에서 서버 IP 콘솔 입력 (테스트 후 삭제 예정)

	void StartPlay();
	void EndPlay(msgEnum_GameState result); // 서버 결과를 받아 화면·입력·커서를 정리한다.

	void SetMouseLocked(bool locked);           // 마우스 고정 켜기/끄기 (커서 표시·중앙 고정)

	// ---- 씬별 처리 ----
	void DrawTitle();
	void DrawLobby();                           // [11/15]
	void DrawFailure();
	void DrawClear();
	void DrawPlay();
	bool HandleTestKeys(unsigned char key);     // [임시] t: HELLO, r: READY, p: ClientWorld 출력
	void KeyTitle(unsigned char key);           // [11/27] 닉네임 입력만 (메뉴는 클릭)
	void ClickTitle(int buttonId);              // [11/27] 메인 화면 버튼
	void JoinLobby();                           // [11/27] 로비 참가 (기존 Enter 동작)
	void StartSolo();                           // [11/30] 혼자 플레이: 서버에 접속해 1인 판 요청 (클라 단독 게임은 삭제)
	void SetMenuOpen(bool open);                // [11/30] 전투 ESC 메뉴 열기/닫기 (열면 입력을 비우고 커서 표시)
	void ClickMenu(int buttonId);               // [11/30] ESC 메뉴 버튼
	void LeaveToLobby();                        // [11/30] ESC 메뉴 '로비로 복귀' (탱크는 판이 끝날 때까지 남음)
	void DrawNetBadge();                        // [11/30] 오른쪽 위 PING·시험 상태
	void KeyLobby(unsigned char key);           // [11/15] R·Enter: 준비 전환
	void ToggleReady();                         // [11/27] 준비 전환 (R·Enter·큰 버튼 공통)
	void KeyResult(unsigned char key);          // 실패·클리어 화면 공통
	void ReturnFromResult();                    // [11/27] 결과 화면 복귀 (버튼·Space 같은 동작): 로비 또는 메인
	void KeyPlayDown(unsigned char key);
	void KeyPlayUp(unsigned char key);
	void UpdatePlay();                          // 로컬 게임 1프레임 갱신 (기존 Timer 본문)

	// [11/18] UI 업데이트
	void LvlUpUIUpdate(std::uint32_t currTime);
	void LvlUpUI_Init();

	// [11/15] 전투 표시
	Tank* GetLocalTank() const; // 소유하지 않는 조회용 포인터
	Tank* FindTankByPlayer(int playerId);
	void  ProcessCombatEvents();                // [11/20] ClientWorld 에 쌓인 사건 → 연출은 EffectSystem, 증강은 UI
	void  HandleUpgradeEvent(const CombatEvent& e);   // [11/20] 증강 선택지·적용 사건 → 선택 UI (ProcessCombatEffects 에서 분리)

	static ClientApp* s_instance;

	ClientWorld     m_world;                    // 서버가 알려 준 이번 판 상태 (메인 스레드 전용)
	InputController m_input;
	std::unique_ptr<ClientNet> m_net;          // 접속할 때 생성하고 서버를 떠날 때 해제
	std::string     m_serverIp = "127.0.0.1";
	int             m_serverPort = 9000;
	std::string     m_consoleIpInput;          // 콘솔 입력 중인 주소 (테스트 후 삭제 예정)
	bool            m_consoleIpPrompted = false; // 입력 안내 출력 여부 (테스트 후 삭제 예정)

	// [11/15] 입장 화면 입력
	std::string     m_nickname = "Player";      // 타이틀에서 입력 (영문·숫자·_-, 최대 15자). 실행 인자 2번째로도 지정 가능
	UiTitlePage     m_titlePage = UiTitlePage::Menu;   // [11/27] 메인: 메뉴 / 작전 준비 / 조작 안내
	UiNotice        m_notice = UiNotice::None;         // [11/27] 메인·로비 화면 안내 (한글 문구는 UiScreens)
	bool            m_lobbyPending = false;            // 접속·HELLO·UDP 확인 후 로비 진입 대기
	bool            m_soloPending = false;             // [11/30] 혼자 플레이 요청 대기 (WELCOME·UDP 연결이 끝나면 READY_SOLO 송신)
	bool            m_menuOpen = false;                // [11/30] 전투 중 ESC 메뉴가 열려 있음 (서버 판은 계속 진행)

	// UI 텍스처는 앱 초기화 시 로드하고 GL 컨텍스트가 살아 있을 때 해제한다.
	GLuint m_failTexture = 0;
	GLuint m_titleTexture = 0;
	GLuint m_clearTexture = 0;
	GLuint m_lobbyTexture = 0;
	GLuint m_upgradeIconTexture = 0;

	int m_windowWidth = 1920;
	int m_windowHeight = 1080;

	SceneState m_currentScene = SceneState::Title;
	bool m_mouseLocked = true;                  // true: 커서 숨김 + 화면 중앙 고정 (카메라 회전)
	bool m_dashKeyDown = false; // 누른 채로 유지해도 대시 요청은 한 번만 보낸다.
	float m_gameStartTime = 0.0f; // 경과 시간 계산 기준. 재접속 시 서버 시간에 맞춰 보정한다.
	float m_deltaTime = 0.0f;      // 이전 프레임부터 경과한 시간(초)
	float m_lastFrameTime = 0.0f;  // 이전 프레임의 시각(초)
	float m_inGameTime = 0.0f;                  // [11/20] 판 시작 뒤 지난 시간(초). UpdatePlay 가 계산, 그리기(하늘·UI)가 사용
	UiResultView m_record;                      // [11/27] 결과가 확정될 때 한 번 저장하는 전투 기록 (다음 판 시작에 초기화)

	EffectSystem m_effects;                     // [11/15] 포탄·파티클·반동 연출 ([11/20] CombatEffects → EffectSystem)
	CameraMain m_camera{ glm::vec3(0.0f) }; // 프로그램 실행 동안 유지
	SceneRenderer m_scene;                      // [11/20] 3D 월드 그리기 + 다른 플레이어 탱크 (원거리 탄·방패·경험치구 모델, 구간별 그리기 시간)

	// [11/17] 프레임 예약 (고정 60fps, 처리 시간을 빼고 기다림)
	void   ScheduleNextFrame();
	void   SetupFramePacing();
	double m_nextFrameMs = 0.0;             // 다음 프레임 예정 시각 (NetNowMs, 수직 동기화가 안 될 때)
	bool   m_vsync = false;                 // 수직 동기화로 프레임을 맞추는 중
	double m_lastScheduleMs = 0.0;
	int    m_shortFrames = 0;               // 3ms 보다 짧은 프레임 (수직 동기화가 실제로 걸리는지 판단)

	// [11/18] 증강 선택지
	bool m_uActive=false;			//증강 선택지 시각적 활성화 여부.
	bool m_uInput = false;	//증강 선택지를 선택 가능한 상태인지. ([11/20] 초기값 없이 읽히던 문제 수정)
	int m_uvisualLvl;		//증강 선택지에 나타나는 레벨.
	UpgradeType m_uSelList[3]{};		//시각적인 증강 선택지.
	int m_uVisualType;		//증강 선택지 시각적 state.
	std::uint32_t m_uTimestamp;			//업그레이드 표시 소멸 시점.

	//선택한 증강이 잠시 화면에 남았다가 사라지는 동안 받는 증강 선택지.
	bool m_uStashed;			//다음 나올 게 남았는지에 대한 여부.
	UpgradeType m_uNextSelList[3]{};		//다음 나올 시각적인 증강 선택지.
	int m_uNextvisualLvl;		//다음 증강 선택지에 나타나는 레벨.
};
