// UserInterface.cpp
#include "UserInterface.h"
#include <cstdio>
#include "Game/RulesConfig.h"   // [11/20] 단계별 공격력·이동 속도 (스탯 패널)

void RenderText(float x, float y, std::string text, void* font, glm::vec3 color) {
    glColor3f(color.r, color.g, color.b);
    glRasterPos2f(x, y); // 텍스트 시작 위치
    for (char c : text) {
        glutBitmapCharacter(font, c);
    }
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
