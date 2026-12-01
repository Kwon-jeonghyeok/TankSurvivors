#pragma once

#include <string>
#include <gl/glew.h>
#include <gl/glm/glm.hpp>

// 모델을 한 번 로드하고 서버가 정한 중심·전체 크기로 고정된 감금 영역을 그린다.
class CameraMain;

class CageRenderer
{
public:
    CageRenderer() = default;
    CageRenderer(const CageRenderer&) = delete;
    CageRenderer& operator=(const CageRenderer&) = delete;

    bool Init(const char* modelPath);
    void Draw(const glm::vec3& center, const glm::vec3& size,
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
    glm::vec3 m_modelCenter{ 0.0f };
    glm::vec3 m_modelSize{ 1.0f };
};
