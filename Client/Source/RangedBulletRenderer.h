#pragma once

#include <string>
#include <vector>
#include <gl/glew.h>
#include <gl/glm/glm.hpp>
#include "MyStruct.h"   // [11/24] MaterialRange

class CameraMain;

class RangedBulletRenderer
{
public:
    RangedBulletRenderer() = default;
    RangedBulletRenderer(const RangedBulletRenderer&) = delete;
    RangedBulletRenderer& operator=(const RangedBulletRenderer&) = delete;

    bool Init(const char* modelPath);
    void Draw(const glm::vec3& pos, GLuint shaderProgramID, const CameraMain& camera,
        const glm::vec3& lightPos, const glm::vec3& lightColor) const;
    // [11/17] 같은 모델을 색·크기·Y축 회전(도)을 바꿔 그린다 (경험치구도 이 모델을 같이 씀)
    void DrawMesh(const glm::vec3& pos, const glm::vec3& color, float scale, float yawDeg,
        GLuint shaderProgramID, const CameraMain& camera,
        const glm::vec3& lightPos, const glm::vec3& lightColor) const;
    // [11/24] 모델 재질색으로 그린다 (재질 파일이 없으면 fallbackColor 한 색)
    void DrawWithMaterials(const glm::vec3& pos, const glm::vec3& fallbackColor, float scale, float yawDeg,
        GLuint shaderProgramID, const CameraMain& camera,
        const glm::vec3& lightPos, const glm::vec3& lightColor) const;
    void Release();

private:
    GLuint m_vao = 0;
    GLuint m_positionVbo = 0;
    GLuint m_normalVbo = 0;
    GLuint m_ebo = 0;
    GLsizei m_indexCount = 0;
    std::vector<MaterialRange> m_materials;   // [11/24] 모델이름.materials.json

    void DrawImpl(const glm::vec3& pos, const glm::vec3& color, float scale, float yawDeg,
        GLuint shaderProgramID, const CameraMain& camera,
        const glm::vec3& lightPos, const glm::vec3& lightColor, bool useMaterials) const;
};