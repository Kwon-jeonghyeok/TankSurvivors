#pragma once
#include <gl/glew.h>
#include <gl/freeglut.h>
#include <gl/glm/glm.hpp>
#include <string>
#include <vector>
#include "Game/GameTypes.h"

// 텍스트 그리기
void RenderText(float x, float y, std::string text, void* font = GLUT_BITMAP_HELVETICA_18, glm::vec3 color = glm::vec3(1, 1, 1));

// 사각형 그리기 (HP바 등)
void DrawRect(float x, float y, float w, float h, glm::vec3 color);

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
