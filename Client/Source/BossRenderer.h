#pragma once

#include <string>
#include <vector>
#include <gl/glew.h>
#include <gl/glm/glm.hpp>
#include "MyStruct.h"   // [11/24] MaterialRange

// boss.obj를 한 번 로드하고 전달받은 표시 상태로만 그린다.
class CameraMain;

class BossRenderer
{
public:
    BossRenderer() = default;
    BossRenderer(const BossRenderer&) = delete;
    BossRenderer& operator=(const BossRenderer&) = delete;

    bool Init(const char* modelPath);
    void Draw(const glm::vec3& pos, float yawDeg, float size,
        GLuint shaderProgramID, const CameraMain& camera,
        const glm::vec3& lightPos, const glm::vec3& lightColor) const;
    // GL 컨텍스트가 살아 있을 때 SceneRenderer가 호출한다.
    void Release();

private:
    GLuint m_vao = 0;
    GLuint m_positionVbo = 0;
    GLuint m_normalVbo = 0;
    GLuint m_ebo = 0;
    GLsizei m_indexCount = 0;
    std::vector<MaterialRange> m_materials;   // [11/24] boss.materials.json 부품별 색. 비어 있으면 기존 자홍색 한 색
};
