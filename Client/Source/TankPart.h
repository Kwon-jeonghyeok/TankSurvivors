#pragma once

#include <gl/glew.h>
#include <gl/freeglut.h>
#include <gl/glm/glm.hpp>
#include <string>
#include <vector>
#include "MyStruct.h"   // [11/24] MaterialRange

struct Model;

class CameraMain;

class TankPart
{
public:
	TankPart(Model* model, std::string name, GLuint shaderProgram);
    ~TankPart();
    void SetColor();
    void SetFrozenColor();
    void SetStaredColor(float slider);
    void SetWreckColor();               // [11/24] 사망: 그을린 잔해색 (전체 한 색)
    void SetModelMat(glm::mat4 m);
    void DrawPart(const CameraMain& camera,
        const glm::vec3& lightPos, const glm::vec3& lightColor);
    void SetChild(TankPart* child);
    void ResetModelMat();

private:
    Model* model;
    GLuint VAO;
    GLuint VBO_pos, VBO_nol, EBO;
    GLuint m_shaderProgram = 0; // 공유 핸들이며 SceneRenderer가 해제한다.
    GLuint vCount, fCount;
    GLuint uModelLoc, uViewLoc, uProjLoc;
    GLuint uLightPosLoc, uLightColorLoc, uObjColorLoc, uViewPosLoc, uAlphaLoc;
    glm::vec3 uColor;
    float uAlpha;
    glm::mat4 modelMat;
    TankPart* pChild;
    std::string name;

    // [11/24] 모델 재질색 (tank_<name>.materials.json). 비어 있으면 기존 부품 단색(uColor)
    std::vector<MaterialRange> m_materials;
    bool m_tintOverride = false;        // 얼음·별 효과 중: 재질색 대신 uColor 한 색으로 (SetColor 가 다시 끔)
};

