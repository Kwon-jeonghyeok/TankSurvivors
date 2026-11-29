#pragma once
#include <string>
#include <vector>
#include <gl/glew.h>
#include <gl/glm/glm.hpp>

// =============================================================================
// UiKit - 2D UI 그리기 도구 (11/27 권정혁)
//   - 좌표: 설계 화면 1920 x 1080, 왼쪽 위 (0,0), 아래로 갈수록 y 증가.
//     창 크기가 달라도 UiBegin 이 비율을 맞추므로 시안(PNG)에서 잰 위치를 그대로 쓴다.
//   - 한글: Windows GDI(맑은 고딕)로 문자열을 그림 → 텍스처로 캐시 (GLUT 비트맵 글꼴은 영문만 됨)
//   - 버튼: 그릴 때 영역을 등록해 두고, 클릭 때 UiHitTest 로 어느 버튼인지 찾는다 (창 크기가 바뀌어도 맞음)
// =============================================================================

constexpr float UI_W = 1920.0f;
constexpr float UI_H = 1080.0f;

enum class UiAlign { Left, Center, Right };
enum class UiFont  { Regular, Bold, Symbol };

struct UiRect
{
	float x = 0, y = 0, w = 0, h = 0;
	bool Contains(float px, float py) const { return px >= x && px <= x + w && py >= y && py <= y + h; }
};

// ---- 프레임 ----
void UiBegin(int scrW, int scrH);      // 셰이더 끄기, 깊이 검사 끄기, 설계 좌표계로 전환
void UiEnd();                          // 행렬·상태 복구

// ---- 마우스 (설계 좌표) ----
void UiSetMouse(int winX, int winY, int scrW, int scrH);   // 창 좌표 → 설계 좌표로 저장
glm::vec2 UiMouse();
void UiClearHits();                    // 화면마다 그리기 전에 호출
void UiAddHit(int id, const UiRect& r);
int  UiHitTest(int winX, int winY, int scrW, int scrH);    // 없으면 0
bool UiIsHover(const UiRect& r);

// ---- 도형 ----
void UiImage(GLuint tex, const UiRect& r, float alpha = 1.0f);   // BMP(아래→위 저장) 그대로
void UiFill(const UiRect& r, const glm::vec4& c);
void UiFillV(const UiRect& r, const glm::vec4& top, const glm::vec4& bottom);
void UiPoly(const std::vector<glm::vec2>& pts, const glm::vec4& c);                      // 볼록 다각형
void UiPolyV(const std::vector<glm::vec2>& pts, float yTop, float yBottom,
	const glm::vec4& top, const glm::vec4& bottom);                                       // 세로 그라데이션
void UiLine(const std::vector<glm::vec2>& pts, const glm::vec4& c, float width, bool closed);
void UiCircle(float cx, float cy, float r, const glm::vec4& c, int seg = 32);
void UiRing(float cx, float cy, float r, const glm::vec4& c, float width, float fromDeg = 0, float toDeg = 360, int seg = 40);

// 시안의 모서리 잘린 패널·버튼 모양 (왼쪽 위·오른쪽 아래를 cut 만큼 자름)
std::vector<glm::vec2> UiChamfer(const UiRect& r, float cut);
// 양 끝이 뾰족한 버튼 모양 (시안의 주황 버튼)
std::vector<glm::vec2> UiHexButton(const UiRect& r, float tip);

// ---- 글자 ----
void  UiText(float x, float yCenter, const std::wstring& text, float size, const glm::vec4& color,
	UiAlign align = UiAlign::Left, UiFont font = UiFont::Bold, bool shadow = true);
float UiTextWidth(const std::wstring& text, float size, UiFont font = UiFont::Bold);
std::wstring UiWiden(const std::string& s);       // UTF-8(영문 닉네임 등) → 화면 글자
void  UiRelease();                                // 글자 텍스처·글꼴 해제 (창 닫을 때)
