#pragma once

#include <string>
#include <gl/glew.h>
#include <gl/glm/glm.hpp>

struct OrientedBox; // (테스트 후 삭제 예정)

class ShieldRenderer
{
public:
    ShieldRenderer() = default;
    ShieldRenderer(const ShieldRenderer&) = delete;
    ShieldRenderer& operator=(const ShieldRenderer&) = delete;

    bool Init(const char* modelPath);
    void Draw(const glm::vec3& pos, float yawDeg, const std::string& camera) const;
    // (테스트 후 삭제 예정) 서버가 보낸 충돌박스를 선으로 표시한다.
    void DrawCollisionBox(const OrientedBox& box, const std::string& camera) const;
    void Release();

private:
    GLuint m_vao = 0;
    GLuint m_positionVbo = 0;
    GLuint m_normalVbo = 0;
    GLuint m_ebo = 0;
    GLsizei m_indexCount = 0;
    GLuint m_collisionVao = 0; // (테스트 후 삭제 예정)
    GLuint m_collisionVbo = 0; // (테스트 후 삭제 예정)
    GLuint m_collisionEbo = 0; // (테스트 후 삭제 예정)
};
