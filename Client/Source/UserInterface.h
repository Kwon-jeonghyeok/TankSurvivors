#pragma once
#include <gl/glew.h>
#include <gl/freeglut.h>
#include <gl/glm/glm.hpp>
#include <string>
#include <vector>
#include "Game/GameTypes.h"

// 2D 그리기 모드로 전환/복구하는 헬퍼 함수
void Begin2D();
void End2D();

// 텍스트 그리기
void RenderText(float x, float y, std::string text, void* font = GLUT_BITMAP_HELVETICA_18, glm::vec3 color = glm::vec3(1, 1, 1));

// 사각형 그리기 (HP바 등)
void DrawRect(float x, float y, float w, float h, glm::vec3 color);

// 전체 UI 그리기 함수
void DrawTitleScreen(GLuint texID, int scrWidth, int scrHeight);
void DrawFailScreen(GLuint texID, int scrWidth, int scrHeight);
void DrawClearScreen(GLuint texID, int scrWidth, int scrHeight);
void DrawInGameUI(float time, float currentHp, float maxHp, float boss_currentHp, float boss_maxHp, int scrWidth, int scrHeight);
// [11/17] 내 경험치 바 (HP 바 바로 아래) + 레벨 글자 (HP 바 오른쪽). xp 는 누적 경험치
void DrawXpBar(int level, int xp, int scrWidth, int scrHeight);
// [11/20] 대시 충전 칸 (HP 글자 위). maxCharges 가 0 이면(대시 증강 전) 그리지 않음
void DrawDashCharges(int charges, int maxCharges, int scrWidth, int scrHeight);
// [11/20] 증강 단계·능력치 패널 (오른쪽 아래)
//   levels 순서: 멀티샷, 회전방패, 대시, 공격력, 체력, 이동속도 (클라 Tank::upgrades 와 같음). maxHp 는 서버 값
void DrawStatPanel(const int levels[6], float maxHp, int scrWidth, int scrHeight);

//[11/18] 선택지 출력 UI 추가.
enum SelectionVisualState : int	//변할 경우 ClientApp::LvlUpUIUpdate()의 조건문 등에 문제가 생길 수 있음.
{
	selanim_null,
	selanim_idle,
	selanim_select1,
	selanim_select2,
	selanim_select3
};
void DrawSelection(GLuint texID, const UpgradeType selection[3],int level, SelectionVisualState animstate, int scrWidth, int scrHeight);

// [11/15] 로비·입장 화면용 글자 패널 (어두운 사각형 + 여러 줄). GLUT 비트맵 글꼴이라 영문·숫자만 표시됨
struct UiLine
{
	std::string text;
	glm::vec3   color = glm::vec3(1, 1, 1);
};
void DrawTextPanel(float x, float yTop, float w, const std::vector<UiLine>& lines, int scrWidth, int scrHeight);