#pragma once

#include <string>
#include <vector>
#include <gl/glew.h>
#include <gl/glm/glm.hpp>
#include "MyStruct.h"   // [11/24] MaterialRange

class CameraMain;

class ShieldRenderer
{
public:
    ShieldRenderer() = default;
    ShieldRenderer(const ShieldRenderer&) = delete;
    ShieldRenderer& operator=(const ShieldRenderer&) = delete;

    bool Init(const char* modelPath);
    void Draw(const glm::vec3& pos, float yawDeg, GLuint shaderProgramID, const CameraMain& camera,
        const glm::vec3& lightPos, const glm::vec3& lightColor) const;
    void Release();

private:
    GLuint m_vao = 0;
    GLuint m_positionVbo = 0;
    GLuint m_normalVbo = 0;
    GLuint m_ebo = 0;
    GLsizei m_indexCount = 0;
    std::vector<MaterialRange> m_materials;   // [11/24] shield.materials.json (테두리·세라믹 장갑·아연 면·청록 표시등). 비어 있으면 기존 금색 한 색
};
