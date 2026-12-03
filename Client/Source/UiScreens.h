#pragma once
#include <cstdint>
#include <string>
#include "UiKit.h"
#include "Game/GameTypes.h"     // GAME_MAX_PLAYERS (로비 칸 수)
#include "Codec/EventCodec.h"   // [12/03] LobbyStatus (로비 칸 상태)

// =============================================================================
// UiScreens - 시안(Docs: TankSurvivors_UI_Concept) 화면 그리기 (11/27 권정혁)
//   - 배경 BMP 위에 버튼·한글·통계·게이지를 런타임 값으로 그린다
//   - 화면 흐름(어느 화면으로 갈지)은 ClientApp 이 정하고, 여기는 그리기와 버튼 영역 등록만 한다
//   - 한글 문자열은 이 파일(UTF-8)에만 둔다 (ClientApp.cpp 는 cp949)
// =============================================================================

// 버튼 ID (UiHitTest 결과)
enum UiButtonId : int
{
	UI_BTN_NONE = 0,
	UI_BTN_RESULT_RETURN,       // 결과 화면: 로비로 / 메인으로
	UI_BTN_MAIN_START,          // 메인: 게임 시작 → 작전 준비 (닉네임·서버)
	UI_BTN_MAIN_SETTINGS,       // 메인: 설정 → 조작 안내
	UI_BTN_MAIN_QUIT,           // 메인: 종료
	UI_BTN_JOIN_LOBBY,          // 작전 준비: 로비 참가
	UI_BTN_PLAY_SOLO,           // 작전 준비: 혼자 플레이
	UI_BTN_BACK,                // 작전 준비·조작 안내: 뒤로
	UI_BTN_LOBBY_READY,         // 로비: 준비 / 준비 취소 (R·Enter 와 같은 동작)
	UI_BTN_MENU_RESUME,         // [11/30] 전투 ESC 메뉴: 게임 재개
	UI_BTN_MENU_LOBBY,          // [11/30] 전투 ESC 메뉴: 로비로 복귀
	UI_BTN_MENU_QUIT,           // [11/30] 전투 ESC 메뉴: 게임 종료
	UI_BTN_LOBBY_REJOIN,        // [11/30] 로비: 진행 중인 판에 재접속
	UI_INPUT_SERVER_IP,         // 작전 준비: 서버 IPv4 입력칸
	UI_INPUT_NICKNAME,          // 작전 준비: 닉네임 입력칸
};

// 화면 아래 안내 (접속 오류 등). 문구는 UiScreens.cpp 에
enum class UiNotice
{
	None,
	NotConnected,       // 서버에 연결 안 됨 (로비 참가를 눌렀을 때)
	NeedNickname,       // 닉네임이 비어 있음
	Disconnected,       // 로비에서 연결이 끊김 (인원 초과·버전 불일치·서버 종료)
	UdpNotReady,        // 로비: UDP 연결 전이라 준비할 수 없음
	SoloStarting,       // [11/30] 혼자 플레이: 서버 접속·UDP 연결 후 1인 판 요청 중
	LeftRound,          // [11/30] 전투 중 로비로 복귀함 (탱크는 판이 끝날 때까지 남음)
	DuplicateName,      // 연결은 유지하고 닉네임을 바꿔 다시 HELLO 요청
	VersionMismatch,    // HELLO 거절: 프로토콜 버전 불일치
	LobbyFull,          // HELLO 거절: 참가 인원 초과
	InvalidName,        // HELLO 거절: 사용할 수 없는 이름
	InvalidSession,     // HELLO 거절: 잘못된 세션 상태
	ServerError,        // HELLO 거절: 서버 내부 오류
	TimedOut,           // [11/30] 서버 응답 없음 (PING 시간 초과) → 다시 실행해 같은 닉네임으로 재접속
	InvalidServerIp,    // 서버 IPv4 주소 형식 오류
};

// ---- 결과 화면 (클리어·실패 공통) ----
struct UiResultView
{
	bool          clear = false;      // true: 작전 성공, false: 작전 실패
	bool          hasTime = false;    // 정확한 값이 없으면 그 줄을 그리지 않는다
	float         seconds = 0.0f;     // 판 시작 ~ 결과 확정 (멀티: 서버 팀 시간)
	bool          hasKills = false;
	std::uint32_t kills = 0;          // 내가 처치한 몬스터 수 (서버 PlayerResult)
	bool          hasLevel = false;
	int           level = 1;          // 내 도달 레벨
	bool          toLobby = false;    // true: 로비로, false: 메인으로 (실제 복귀 목적지)
};
void UiDrawResult(GLuint background, const UiResultView& v, int scrW, int scrH);

// ---- 전투 HUD (04_combat_hud.png) : 3D 전투 화면 위에 그린다 ----
struct UiHudView
{
	float time = 0.0f;            // 판 경과 시간 (왼쪽 위 타이머)
	float hp = 0.0f;              // 내 HP / 최대 HP (최대가 0 이어도 그린다)
	float maxHp = 0.0f;
	bool  hasXp = false;          // 서버 판에서만 (혼자 하기는 경험치 없음)
	int   level = 1;
	int   xp = 0;                 // 누적 경험치 → 현재 레벨 구간으로 바꿔 표시
	bool  hasDash = false;        // 서버 판에서만
	int   dashCharges = 0;
	int   dashMaxCharges = 0;     // 0: 대시 증강 전
	bool  hasBoss = false;        // 보스가 살아 있는 동안만 상단 보스 바
	float bossHp = 0.0f;
	float bossMaxHp = 0.0f;
};
void UiDrawHud(const UiHudView& v, int scrW, int scrH);

// ---- 메인 (01_main.png) ----
enum class UiTitlePage { Menu, Start, Controls };
enum class UiTitleInput { ServerIp, Nickname };
struct UiTitleView
{
	UiTitlePage page = UiTitlePage::Menu;
	std::string nickname;
	std::string serverIp;
	UiTitleInput activeInput = UiTitleInput::ServerIp;
	bool        selectAll = false;
	bool        busy = false;         // 접속 확인 중에는 입력 변경을 막는다.
	bool        caret = false;        // 깜빡이는 입력 커서
	std::string server;               // "127.0.0.1:9000"
	bool        connected = false;
	UiNotice    notice = UiNotice::None;
};
void UiDrawTitle(GLuint background, const UiTitleView& v, int scrW, int scrH);

// ---- 로비 (02_lobby.png) : 격납고 3칸 ----
struct UiLobbySlot
{
	bool        used = false;         // false: 참가 대기 (빈 칸)
	int         playerId = 0;
	std::string nickname;
	std::uint8_t status = 0;          // [12/03] LobbyStatus: 대기 중·준비 완료·게임 중
	bool        me = false;           // 내 칸 ('나' 표시. 서버에 호스트 정보가 없음)
};
struct UiLobbyView
{
	UiLobbySlot slots[GAME_MAX_PLAYERS];
	int         count = 0;            // 참가 인원
	bool        welcomed = false;     // WELCOME 받음 (내 playerId 확정)
	bool        udpBound = false;     // UDP 연결 완료 (준비 가능)
	bool        myReady = false;
	std::string server;
	UiNotice    notice = UiNotice::None;
	bool        rejoin = false;       // [11/30] 진행 중인 판에 재접속 가능 → 큰 버튼이 '재접속'
};
void UiDrawLobby(GLuint background, const UiLobbyView& v, int scrW, int scrH);

// ---- 전투 ESC 메뉴 (11/30) : 전투 화면 위에 겹쳐 그린다. 메뉴를 열어도 서버 판은 계속 진행 ----
void UiDrawPauseMenu(int scrW, int scrH);

// ---- [11/30] 통신 상태 표시 (오른쪽 위): PING 왕복 시간 + 손실·느린 수신자 시험 중이면 빨간 글씨 ----
void UiDrawNetBadge(const std::wstring& text, bool warn, int scrW, int scrH);
