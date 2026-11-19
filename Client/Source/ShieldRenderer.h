#pragma once

#include <string>
#include <gl/glew.h>
#include <gl/glm/glm.hpp>

class ShieldRenderer
{
public:
    ShieldRenderer() = default;
    ShieldRenderer(const ShieldRenderer&) = delete;
    ShieldRenderer& operator=(const ShieldRenderer&) = delete;

    bool Init(const char* modelPath);
    void Draw(const glm::vec3& pos, float yawDeg, const std::string& camera) const;
    void Release();

private:
    GLuint m_vao = 0;
    GLuint m_positionVbo = 0;
    GLuint m_normalVbo = 0;
    GLuint m_ebo = 0;
    GLsizei m_indexCount = 0;
};
