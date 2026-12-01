// UserInterface.cpp
#include "UserInterface.h"
#include <cstdio>
#include "Game/Progression.h"   // [11/17] GAME_MAX_LEVEL, GAME_LEVEL_XP_TOTAL
#include "Game/RulesConfig.h"   // [11/20] 단계별 공격력·이동 속도 (스탯 패널)

void Begin2D() {
    glDisable(GL_DEPTH_TEST); // UI는 깊이 검사 끄기 (항상 위에 그림)
    glDisable(GL_LIGHTING);   // 조명 끄기 (원래 색 그대로)

    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    // 좌표계: 왼쪽 아래(0,0) ~ 오른쪽 위(1, 1) 로 설정 (비율 계산 쉽게)
    // 혹은 픽셀 단위로 하려면 gluOrtho2D(0, width, 0, height)를 사용
    // 여기서는 편의상 GLUT 좌표계와 맞추거나 정규화 좌표를 쓸 수 있는데,
    // 직관적인 픽셀 매칭을 위해 외부에서 width/height를 받아오는 방식으로 처리
}

void End2D() {
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);

    glEnable(GL_LIGHTING);
    glEnable(GL_DEPTH_TEST);
}

void RenderText(float x, float y, std::string text, void* font, glm::vec3 color) {
    glColor3f(color.r, color.g, color.b);
    glRasterPos2f(x, y); // 텍스트 시작 위치
    for (char c : text) {
        glutBitmapCharacter(font, c);
    }
}

void RenderLargeText(float x, float y, std::string text, float scale, glm::vec3 color) {
    // 1. 색상 및 두께 설정
    glColor3f(color.r, color.g, color.b);
    glLineWidth(2.0f); // 글씨 두께 (2.0f 정도로 하면 적당히 굵어짐)

    // 2. 위치 및 크기 변환을 위한 행렬 저장
    glPushMatrix();

    // 3. 위치 이동 (Stroke 폰트는 glRasterPos가 아니라 translate로 이동함)
    glTranslatef(x, y, 0.0f);

    // 4. 크기 조절 (scale 값으로 폰트 크기 조정)
    // 기본 Stroke 폰트가 매우 크기 때문에 보통 0.2 ~ 0.5 정도로 줄여서 사용함
    glScalef(scale, scale, scale);

    // 5. 글자 그리기 (GLUT_STROKE_ROMAN 사용)
    for (char c : text) {
        glutStrokeCharacter(GLUT_STROKE_ROMAN, c);
    }

    // 6. 행렬 복구
    glPopMatrix();
    glLineWidth(1.0f); // 두께 원상복구
}

void DrawRect(float x, float y, float w, float h, glm::vec3 color) {
    glColor3f(color.r, color.g, color.b);
    glBegin(GL_QUADS);
    glVertex2f(x, y);
    glVertex2f(x + w, y);
    glVertex2f(x + w, y + h);
    glVertex2f(x, y + h);
    glEnd();
}

void DrawTitleScreen(GLuint texID, int scrWidth, int scrHeight) {
    glUseProgram(0);

    glDisable(GL_DEPTH_TEST);
    glDisable(GL_LIGHTING);

    // 전체 화면 텍스처 그리기
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glOrtho(0, scrWidth, 0, scrHeight, -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();

    // 텍스처가 로드되지 않았을 경우를 대비해 흰색 바탕 확인
    if (texID == 0) {
        // 이미지가 없으면 빨간색으로라도 칠해서 화면이 나오는지 테스트
        glColor3f(1.0f, 0.0f, 0.0f);
    }
    else {
        glColor3f(1, 1, 1);
        glEnable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, texID);
    }

    glBegin(GL_QUADS);
    glTexCoord2f(0, 0); glVertex2f(0, 0);
    glTexCoord2f(1, 0); glVertex2f((float)scrWidth, 0);
    glTexCoord2f(1, 1); glVertex2f((float)scrWidth, (float)scrHeight);
    glTexCoord2f(0, 1); glVertex2f(0, (float)scrHeight);
    glEnd();

    if (texID != 0) glDisable(GL_TEXTURE_2D);

 
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glEnable(GL_DEPTH_TEST);
}
void DrawFailScreen(GLuint texID, int scrWidth, int scrHeight) {
    glUseProgram(0);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_LIGHTING);

    // 배경 그리기 (DrawTitleScreen과 동일)
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glOrtho(0, scrWidth, 0, scrHeight, -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();

    if (texID == 0) {
        glColor3f(0.5f, 0.0f, 0.0f); // 이미지가 없으면 어두운 빨강 배경
    }
    else {
        glColor3f(1, 1, 1);
        glEnable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, texID);
    }

    glBegin(GL_QUADS);
    glTexCoord2f(0, 0); glVertex2f(0, 0);
    glTexCoord2f(1, 0); glVertex2f((float)scrWidth, 0);
    glTexCoord2f(1, 1); glVertex2f((float)scrWidth, (float)scrHeight);
    glTexCoord2f(0, 1); glVertex2f(0, (float)scrHeight);
    glEnd();

    if (texID != 0) glDisable(GL_TEXTURE_2D);
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glEnable(GL_DEPTH_TEST);
}
void DrawClearScreen(GLuint texID, int scrWidth, int scrHeight) {
    glUseProgram(0);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_LIGHTING);

    // 배경 그리기 (다른 화면들과 동일)
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glOrtho(0, scrWidth, 0, scrHeight, -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();

    if (texID == 0) {
        glColor3f(0.0f, 0.0f, 0.5f); // 이미지가 없으면 파란색 배경
    }
    else {
        glColor3f(1, 1, 1);
        glEnable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, texID);
    }

    glBegin(GL_QUADS);
    glTexCoord2f(0, 0); glVertex2f(0, 0);
    glTexCoord2f(1, 0); glVertex2f((float)scrWidth, 0);
    glTexCoord2f(1, 1); glVertex2f((float)scrWidth, (float)scrHeight);
    glTexCoord2f(0, 1); glVertex2f(0, (float)scrHeight);
    glEnd();

    if (texID != 0) glDisable(GL_TEXTURE_2D);


    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glEnable(GL_DEPTH_TEST);
}

void DrawInGameUI(float time, float currentHp, float maxHp,float boss_currentHp, float boss_maxHp, int scrWidth, int scrHeight) {
    glUseProgram(0);
    // 2D 모드 진입 (좌표계: 0~Width, 0~Height)
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glOrtho(0, scrWidth, 0, scrHeight, -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_LIGHTING);

    // 1. 서버에서 받은 보스 체력이 없거나 보스가 사망했으면 타이머를 표시한다.
    const bool hasBoss = boss_currentHp > 0.0f && boss_maxHp > 0.0f;
    if (!hasBoss)
    {
        int min = (int)time / 60;
        int sec = (int)time % 60;
        char buf[100];
        sprintf_s(buf, "Time: %02d:%02d", min, sec);
        RenderText(20, scrHeight - 40, buf, GLUT_BITMAP_TIMES_ROMAN_24, glm::vec3(1, 1, 1));
    }
    // 2. 살아 있는 보스의 HP바를 표시한다.
    else
    {
        float barW = 600.0f;
        float barH = 30.0f;
        float barX = (scrWidth - barW) / 2.0f;
        float barY = scrHeight - 60.0f;

        // 배경 (회색)
        DrawRect(barX, barY, barW, barH, glm::vec3(0.3f, 0.3f, 0.3f));

        // 보스 체력 비율 계산
        float bossRatio = boss_currentHp / boss_maxHp;
        if (bossRatio < 0) bossRatio = 0;

        // 서버에서 받은 현재 체력 비율 (빨강)
        DrawRect(barX, barY, barW * bossRatio, barH, glm::vec3(0.8f, 0.0f, 0.0f));


        // 텍스트
        RenderText(barX + barW / 2.0f - 40, barY + 5, "BOSS", GLUT_BITMAP_HELVETICA_18, glm::vec3(1, 1, 1));
    }

    // 3. 하단: 플레이어 탱크 HP
    {
        float barW = 400.0f;
        float barH = 20.0f;
        float barX = 20.0f; // 왼쪽 하단
        float barY = 20.0f;

        // 배경
        DrawRect(barX, barY, barW, barH, glm::vec3(0.2f, 0.2f, 0.2f));

        // 현재 체력 비율
        float ratio = currentHp / maxHp;
        if (ratio < 0) ratio = 0;

        // 체력 (초록 -> 노랑 -> 빨강 논리도 가능하지만 일단 초록)
        DrawRect(barX, barY, barW * ratio, barH, glm::vec3(0.0f, 0.8f, 0.0f));

        char buf[50];
        sprintf_s(buf, "HP: %.0f / %.0f", currentHp, maxHp);
        RenderText(barX + 10, barY + 25, buf, GLUT_BITMAP_HELVETICA_18, glm::vec3(1, 1, 1));
    }

    // 복구
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_LIGHTING); // 조명 다시 켜주기
}

// [11/15] 로비·입장 화면 패널: (x, yTop) 왼쪽 위 기준, 줄 간격 30px
void DrawTextPanel(float x, float yTop, float w, const std::vector<UiLine>& lines, int scrWidth, int scrHeight) {
    glUseProgram(0);
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glOrtho(0, scrWidth, 0, scrHeight, -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_LIGHTING);

    const float lineH = 30.0f;
    const float pad = 16.0f;
    const float h = lineH * lines.size() + pad * 2.0f;
    const float yBottom = scrHeight - yTop - h;      // 화면 위쪽 기준 → OpenGL 아래쪽 기준
    DrawRect(x, yBottom, w, h, glm::vec3(0.08f, 0.08f, 0.12f));

    float y = scrHeight - yTop - pad - 20.0f;
    for (const UiLine& line : lines) {
        RenderText(x + pad, y, line.text, GLUT_BITMAP_HELVETICA_18, line.color);
        y -= lineH;
    }

    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glEnable(GL_DEPTH_TEST);
}

// [11/17] 경험치 바: 현재 레벨 구간에서 얼마나 찼는지 (표는 Shared/Game/Progression.h, 서버와 같음)
void DrawXpBar(int level, int xp, int scrWidth, int scrHeight) {
    if (level < 1) level = 1;
    if (level > GAME_MAX_LEVEL) level = GAME_MAX_LEVEL;

    float ratio = 1.0f;                       // 최대 레벨이면 가득
    char  buf[64];
    if (level < GAME_MAX_LEVEL) {
        const int from = GAME_LEVEL_XP_TOTAL[level];
        const int to = GAME_LEVEL_XP_TOTAL[level + 1];
        ratio = (float)(xp - from) / (float)(to - from);
        if (ratio < 0.0f) ratio = 0.0f;
        if (ratio > 1.0f) ratio = 1.0f;
        sprintf_s(buf, "Lv %d   XP %d / %d", level, xp, to);
    }
    else {
        sprintf_s(buf, "Lv %d   MAX", level);
    }

    glUseProgram(0);
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glOrtho(0, scrWidth, 0, scrHeight, -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_LIGHTING);

    // HP 바(x=20, y=20, 400x20) 바로 아래
    const float barW = 400.0f, barH = 8.0f, barX = 20.0f, barY = 8.0f;
    DrawRect(barX, barY, barW, barH, glm::vec3(0.15f, 0.15f, 0.2f));                 // 배경
    DrawRect(barX, barY, barW * ratio, barH, glm::vec3(0.3f, 0.85f, 1.0f));          // 경험치 (하늘색)
    RenderText(barX + barW + 15.0f, 22.0f, buf, GLUT_BITMAP_HELVETICA_18, glm::vec3(0.6f, 0.95f, 1.0f));

    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_LIGHTING);
}


void DrawSelection(GLuint texID, const UpgradeType selection[3], int level, SelectionVisualState animstate, int scrWidth, int scrHeight)
{
    //화면 오른쪽 중앙
    const float SelW = 256, SelH = 36;  //높이는 32 + 사이 간격 4칸
    const float SelX = scrWidth - (SelW + 4), SelY = (scrHeight) * 0.5;
    glUseProgram(0);
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glOrtho(0, scrWidth, 0, scrHeight, -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_LIGHTING);

    if (texID == 0) {
        glColor3f(1.0f, 1.0f, 1.0f); // 이미지가 없으면 보라색
    }
    else {
        glColor3f(1.0f, 1.0f, 1.0f);
        glEnable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, texID);
    }

    float iconX = SelX +32, iconW = 64, iconH = 64;     //iconX, iconY는 아이콘의 정중앙의 좌표
    for (int i = 0; i < 3; i++) if (animstate == selanim_idle || animstate == selanim_select1 + i)
    {
        float iconY = SelY + 68 - (i * 68);
        // 기존 아이콘 이미지의 배치를 유지하고 증강 종류를 아이콘 번호에 연결한다.
        int iconIndex = 0;

        switch (selection[i])
        {
        case UpgradeType::upgr_Multishot:
            iconIndex = 1;
            break;
        case UpgradeType::upgr_Shield:
            iconIndex = 3;
            break;
        case UpgradeType::upgr_Dash:
            iconIndex = 2;
            break;
        case UpgradeType::upgr_Attack:
            iconIndex = 4;
            break;
        case UpgradeType::upgr_Health:
            iconIndex = 6;
            break;
        case UpgradeType::upgr_Speed:
            iconIndex = 5;
            break;
        default:
            break;
        }

        const int texnum = iconIndex * 2;
        float texU = (float)(texnum % 4)*0.25,texV=(float)(3 - (texnum / 4)) * 0.25;
        if (animstate == selanim_select1 + i) texU += 0.25;
        glBegin(GL_QUADS);
        glTexCoord2f(texU, texV); glVertex2f(iconX-(iconW/2), iconY - (iconH/2));
        glTexCoord2f(texU + 0.25, texV); glVertex2f(iconX + (iconW / 2), iconY - (iconH / 2));
        glTexCoord2f(texU+0.25, texV+0.25); glVertex2f(iconX + (iconW / 2), iconY + (iconH / 2));
        glTexCoord2f(texU, texV+0.25); glVertex2f(iconX - (iconW / 2), iconY + (iconH / 2));
        glEnd();
    }
    if (texID != 0) glDisable(GL_TEXTURE_2D);
    glColor3f(1, 1, 1);
    
    std::string lvlmsg = "UPGRADE : LEVEL ";
    lvlmsg += std::to_string(level);
    if (animstate == selanim_idle) RenderText(SelX+7, SelY+116, lvlmsg, GLUT_BITMAP_HELVETICA_18, glm::vec3(1, 1, 0.8));

    float barX = SelX + 152, barW = 160, barH = 64;     //barX, barY는 bar의 정중앙의 좌표
    glm::vec3 color_barRim = glm::vec3(0.25, 0.25, 0.25);
    glm::vec3 color_barFill = glm::vec3(0.5, 0.5, 0.5);
    glm::vec3 color_text = glm::vec3(0, 0, 0);
    std::string upgrText="Error";
    for (int i = 0; i < 3; i++) if (animstate==selanim_idle || animstate == selanim_select1 + i)
    {
        switch (selection[i])
        {
        case UpgradeType::upgr_Multishot:
            upgrText = "Multishot";
            break;
        case UpgradeType::upgr_Shield:
            upgrText = "Orbital Shield";
            break;
        case UpgradeType::upgr_Dash:
            upgrText = "Dash";
            break;
        case UpgradeType::upgr_Attack:
            upgrText = "Bullet Damage";
            break;
        case UpgradeType::upgr_Health:
            upgrText = "Max Health";
            break;
        case UpgradeType::upgr_Speed:
            upgrText = "Movement Speed";
            break;
        default:
            upgrText = "Error";
            break;
        }
        float barY = SelY + 36 - (i * 68);
        if (animstate==selanim_select1+i)
        {
            color_barRim = glm::vec3(1, 0.7, 0.25);
            color_barFill = glm::vec3(1, 1, 1);
            color_text = glm::vec3(1, 0.67, 0);
        }

        DrawRect(barX-(barW/2), barY, barW, barH, color_barRim);                 // 테두리
        DrawRect(barX - (barW / 2) + 2, barY + 2, barW - 4, barH - 4, color_barFill);          // 내부
        if (animstate==selanim_idle||animstate==selanim_select1+i) RenderText(barX - 73.0f, barY + 39.0f, upgrText, GLUT_BITMAP_HELVETICA_18, color_text);
    }

    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_LIGHTING);
}

// =============================================================================
// [11/20] 대시 충전 칸: HP 바 글자 위에 "DASH" + 충전 수만큼 칸 (남은 것은 하늘색, 쓴 것은 어둡게)
//   값은 서버가 PlayerDash 사건으로 알려 준 것. 쿨타임 진행 표시는 서버 쿨타임 구현(J02) 뒤에 추가
// =============================================================================
void DrawDashCharges(int charges, int maxCharges, int scrWidth, int scrHeight) {
    if (maxCharges <= 0)
        return;                                   // 대시 증강 전

    glUseProgram(0);
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glOrtho(0, scrWidth, 0, scrHeight, -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_LIGHTING);

    const float x = 20.0f, y = 72.0f;             // HP 글자(y=45) 위
    const float boxW = 30.0f, boxH = 14.0f, gap = 6.0f;
    RenderText(x, y + 1.0f, "DASH [Shift]", GLUT_BITMAP_HELVETICA_12, glm::vec3(0.75f, 0.9f, 1.0f));
    const float boxX = x + 85.0f;
    for (int i = 0; i < maxCharges; ++i) {
        const bool ready = (i < charges);
        DrawRect(boxX + i * (boxW + gap), y, boxW, boxH,
            ready ? glm::vec3(0.3f, 0.85f, 1.0f) : glm::vec3(0.22f, 0.24f, 0.3f));
    }

    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_LIGHTING);
}

// =============================================================================
// [11/20] 증강 단계·능력치 패널 (오른쪽 아래)
//   한 줄 = 이름 / 단계(Lv 현재/최대) / 지금 효과. 0단계는 회색, 최대 단계는 금색
//   공격력·이동 속도는 RulesConfig 의 단계별 값(서버와 같은 표), 최대 HP 는 서버가 보낸 값
// =============================================================================
void DrawStatPanel(const int levels[6], float maxHp, int scrWidth, int scrHeight) {
    if (levels == nullptr)
        return;

    // 클라 Tank::ApplyUpgrade 의 최대 단계와 같게 (멀티샷 3, 방패 3, 대시 2, 스탯 4)
    static const int  MAX_LEVEL[6] = { 3, 3, 2, RulesConfig::MAX_STAT_LEVEL, RulesConfig::MAX_STAT_LEVEL, RulesConfig::MAX_STAT_LEVEL };
    static const char* NAME[6] = { "MULTI-SHOT", "SHIELD", "DASH", "ATTACK", "HEALTH", "SPEED" };

    auto clampLevel = [](int lv, int maxLv) { return lv < 0 ? 0 : (lv > maxLv ? maxLv : lv); };

    char effect[6][32];
    {
        const int ms = clampLevel(levels[0], MAX_LEVEL[0]);
        const int sh = clampLevel(levels[1], MAX_LEVEL[1]);
        const int da = clampLevel(levels[2], MAX_LEVEL[2]);
        const int at = clampLevel(levels[3], MAX_LEVEL[3]);
        const int sp = clampLevel(levels[5], MAX_LEVEL[5]);
        sprintf_s(effect[0], "%d shot%s", ms + 1, ms > 0 ? "s" : "");                // 1·2·3단계 = 2·3·4발
        if (sh > 0) sprintf_s(effect[1], "%d orbit", sh + 1); else sprintf_s(effect[1], "-");   // 1·2·3단계 = 2·3·4개
        if (da > 0) sprintf_s(effect[2], "%d charges", da + 1); else sprintf_s(effect[2], "-"); // 1·2단계 = 최대 2·3회
        sprintf_s(effect[3], "%.0f dmg", RulesConfig::ATTACK_BY_LEVEL[at]);
        sprintf_s(effect[4], "%.0f max", maxHp);
        sprintf_s(effect[5], "%.0f", RulesConfig::SPEED_BY_LEVEL[sp]);
    }

    glUseProgram(0);
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glOrtho(0, scrWidth, 0, scrHeight, -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_LIGHTING);

    const float lineH = 20.0f, pad = 10.0f, w = 270.0f;
    const float h = lineH * 6 + pad * 2.0f;
    const float x = scrWidth - w - 20.0f;
    const float yBottom = 150.0f * scrHeight / 1080.0f;     // [11/27] 오른쪽 아래 대시 패널(HUD) 위에
    DrawRect(x, yBottom, w, h, glm::vec3(0.08f, 0.08f, 0.12f));

    float y = yBottom + h - pad - 14.0f;
    for (int i = 0; i < 6; ++i) {
        const int lv = clampLevel(levels[i], MAX_LEVEL[i]);
        const glm::vec3 color = (lv == 0) ? glm::vec3(0.55f, 0.55f, 0.6f)
            : (lv >= MAX_LEVEL[i]) ? glm::vec3(1.0f, 0.85f, 0.3f) : glm::vec3(1.0f, 1.0f, 1.0f);
        char lvBuf[16];
        sprintf_s(lvBuf, "Lv %d/%d", lv, MAX_LEVEL[i]);
        RenderText(x + pad, y, NAME[i], GLUT_BITMAP_HELVETICA_12, color);
        RenderText(x + pad + 95.0f, y, lvBuf, GLUT_BITMAP_HELVETICA_12, color);
        RenderText(x + pad + 160.0f, y, effect[i], GLUT_BITMAP_HELVETICA_12, color);
        y -= lineH;
    }

    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_LIGHTING);
}
