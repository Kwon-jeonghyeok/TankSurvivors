#pragma once

#include <cstdint>
#include <string>
#include <gl/glew.h>
#include <gl/glm/glm.hpp>

struct Model; // MyStruct.h에 정의된 타입

class Monster
{
public:
    // 전달받은 model의 소유권을 가져간다.
    Monster(Model* model, std::uint32_t id, std::uint8_t type,
        const glm::vec3& spawnPos, float spawnYawDeg);
    ~Monster();

    Monster(const Monster&) = delete;
    Monster& operator=(const Monster&) = delete;

    std::uint32_t GetId() const { return m_id; }
    std::uint8_t GetType() const { return m_type; }

    void ApplyPose(const glm::vec3& pos, float yawDeg, std::uint64_t recvMs);
    void Interpolate(std::uint64_t nowMs);
    void Draw(std::string camera);

private:
    struct Pose
    {
        glm::vec3 pos{ 0.0f };
        float yawDeg = 0.0f;
        std::uint64_t recvMs = 0;
    };

    std::uint32_t m_id;
    std::uint8_t m_type;

    Pose m_prev;
    Pose m_latest;
    glm::vec3 m_renderPos{ 0.0f };
    float m_renderYawDeg = 0.0f;

    Model* m_model = nullptr;

    GLuint m_vao = 0;
    GLuint m_positionVbo = 0;
    GLuint m_normalVbo = 0;
    GLuint m_ebo = 0;
    GLsizei m_indexCount = 0;

    GLint uModelLoc = -1;
    GLint uViewLoc = -1;
    GLint uProjLoc = -1;
    GLint uLightPosLoc = -1;
    GLint uLightColorLoc = -1;
    GLint uViewPosLoc = -1;
    GLint uObjColorLoc = -1;
    GLint uAlphaLoc = -1;

    glm::vec3 uColor{ 1.0f, 1.0f, 0.0f };
    float uAlpha = 1.0f;
};