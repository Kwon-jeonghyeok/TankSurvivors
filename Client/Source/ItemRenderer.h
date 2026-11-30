#pragma once

#include <string>
#include <gl/glew.h>
#include <gl/glm/glm.hpp>

class CameraMain;

class ItemRenderer
{
public:
    ItemRenderer() = default;
    ItemRenderer& operator=(const ItemRenderer&) = delete;
    ~ItemRenderer()
    {
        Release();
    }

    bool Init(const char* modelPath);
    bool DrawMesh(const glm::vec3& pos, const glm::vec3& color, float scale, float yawDeg,
        GLuint shaderProgramID, const CameraMain& camera,
        const glm::vec3& lightPos, const glm::vec3& lightColor) const;
    void Release();

private:
    bool init_success=false;
    GLuint m_vao = 0;
    GLuint m_positionVbo = 0;
    GLuint m_normalVbo = 0;
    GLuint m_ebo = 0;
    GLsizei m_indexCount = 0;
};