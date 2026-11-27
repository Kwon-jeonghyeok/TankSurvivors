#pragma once
#include <cstdint>
#include <string>
#include "UiKit.h"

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
};

// 화면 아래 안내 (접속 오류 등). 문구는 UiScreens.cpp 에
enum class UiNotice
{
	None,
	NotConnected,       // 서버에 연결 안 됨 (로비 참가를 눌렀을 때)
	NeedNickname,       // 닉네임이 비어 있음
	Disconnected,       // 로비에서 연결이 끊김 (인원 초과·버전 불일치·서버 종료)
	UdpNotReady,        // 로비: UDP 연결 전이라 준비할 수 없음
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
struct UiTitleView
{
	UiTitlePage page = UiTitlePage::Menu;
	std::string nickname;
	bool        caret = false;        // 깜빡이는 입력 커서
	std::string server;               // "127.0.0.1:9000"
	bool        connected = false;
	UiNotice    notice = UiNotice::None;
};
void UiDrawTitle(GLuint background, const UiTitleView& v, int scrW, int scrH);
