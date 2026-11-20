#pragma once
#include "ClientNet.h"          // winsock2.h 가 windows.h·GL 헤더보다 먼저 오도록 맨 위에
#include "ClientWorld.h"
#include "InputController.h"
#include "EffectSystem.h"       // [11/20] CombatEffects → EffectSystem
#include "RangedBulletRenderer.h"
#include "ShieldRenderer.h"
#include "Game/GameTypes.h"
#include <vector>
#include <string>
#include <unordered_map>

// =============================================================================
// ClientApp - 클라 프로그램 전체 흐름 (계획서: ClientApp)
//   - 창·GL 초기화(Init), 메인 루프(Run), GLUT 콜백, 씬별 그리기·입력·갱신을 맡는다.
//   - ClientWorld(서버가 알려 준 상태), InputController(키 → INPUT 비트), ClientNet(통신)을 소유한다.
//   - GLUT 콜백은 C 함수만 받으므로 static 함수(On*)가 s_instance 로 멤버 함수를 부른다.
//   - 게임 전역(myTank 등)은 아직 MyExtern 에 그대로 두고 여기서 사용만 한다.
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
	int  Run();                         // 통신 시작 → glutMainLoop → 통신 종료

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
	void Display();
	void Keyboard(unsigned char key);
	void KeyboardUp(unsigned char key);
	void SpecialKey(int key);
	void SpecialKeyUp(int key);
	void Mouse(int button, int state);
	void PassiveMotion(int x, int y);
	void Timer();

	void StartPlay();

	void SetMouseLocked(bool locked);           // 마우스 고정 켜기/끄기 (커서 표시·중앙 고정)

	// ---- 씬별 처리 ----
	void DrawTitle();
	void DrawLobby();                           // [11/15]
	void DrawFailure();
	void DrawClear();
	void DrawPlay();
	bool HandleTestKeys(unsigned char key);     // [임시] t: HELLO, r: READY, p: ClientWorld 출력
	void KeyTitle(unsigned char key);
	void KeyLobby(unsigned char key);           // [11/15] R·Enter: 준비 전환
	void KeyResult(unsigned char key);          // 실패·클리어 화면 공통
	void KeyPlayDown(unsigned char key);
	void KeyPlayUp(unsigned char key);
	void UpdatePlay();                          // 로컬 게임 1프레임 갱신 (기존 Timer 본문)

	void CreateRemoteTanks();                   // 이번 판의 다른 플레이어마다 Tank 생성 (StartPlay 에서)
	void DestroyRemoteTanks();
	void UpdateRemoteTanks();                   // 보간 위치 → 다른 플레이어 탱크
	void DrawRemoteTanks();

	// [11/18] UI 업데이트
	void LvlUpUIUpdate(std::uint32_t currTime);
	void LvlUpUI_Init();

	// [11/15] 전투 표시
	Tank* FindTankByPlayer(int playerId);       // 내 탱크(myTank) 또는 다른 플레이어 탱크
	void  UpdateTurretAims();                   // 각 탱크 포탑이 가장 가까운 서버 몬스터를 보게
	void  ProcessCombatEvents();                // [11/20] ClientWorld 에 쌓인 사건 → 연출은 EffectSystem, 증강은 UI
	void  HandleUpgradeEvent(const CombatEvent& e);   // [11/20] 증강 선택지·적용 사건 → 선택 UI (ProcessCombatEffects 에서 분리)

	static ClientApp* s_instance;

	ClientWorld     m_world;                    // 서버가 알려 준 이번 판 상태 (메인 스레드 전용)
	InputController m_input;
	ClientNet       m_net;
	const char*     m_serverIp = "127.0.0.1";
	int             m_serverPort = 9000;

	// [11/15] 입장 화면 입력
	std::string     m_nickname = "Player";      // 타이틀에서 입력 (영문·숫자·_-, 최대 15자). 실행 인자 2번째로도 지정 가능
	std::string     m_statusText;               // 화면 아래 안내 (연결 실패 등)

	SceneState m_currentScene = SceneState::Title;
	bool m_mouseLocked = true;                  // true: 커서 숨김 + 화면 중앙 고정 (카메라 회전)
	bool m_dashKeyDown = false; // 누른 채로 유지해도 대시 요청은 한 번만 보낸다.
	// 다른 플레이어의 화면 탱크 (내 탱크는 기존 전역 myTank)
	struct RemoteTank
	{
		int   playerId = 0;
		Tank* tank = nullptr;                   // ClientApp 소유 (DestroyRemoteTanks 에서 delete)
	};
	std::vector<RemoteTank> m_remoteTanks;

	EffectSystem m_effects;                     // [11/15] 포탄·파티클·반동 연출 ([11/20] CombatEffects → EffectSystem)
	RangedBulletRenderer m_rangedBulletRenderer;
	ShieldRenderer m_shieldRenderer;

	// [11/17] 경험치구 그리기 (위아래로 둥둥 + 천천히 회전). 모델은 원거리 탄과 같은 bullet.obj
	void  DrawXpOrbs() const;

	// [11/17] 프레임 예약 (고정 60fps, 처리 시간을 빼고 기다림)
	void   ScheduleNextFrame();
	void   SetupFramePacing();
	double m_nextFrameMs = 0.0;             // 다음 프레임 예정 시각 (NetNowMs, 수직 동기화가 안 될 때)
	bool   m_vsync = false;                 // 수직 동기화로 프레임을 맞추는 중
	double m_lastScheduleMs = 0.0;
	int    m_shortFrames = 0;               // 3ms 보다 짧은 프레임 (수직 동기화가 실제로 걸리는지 판단)

	// [11/17] 구간별 그리기 시간 측정 (지형·탱크·몬스터·탄·구슬·포탄·파티클·보스·스테이지·하늘·UI)
	static constexpr int DRAW_SECTION_COUNT = 8;
	double m_drawSectionMax[DRAW_SECTION_COUNT] = {};
	double m_drawSectionLogMs = 0.0;
	void   NoteDrawSection(int index, double ms);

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
