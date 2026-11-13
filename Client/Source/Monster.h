#pragma once

#include <cstdint>
#include <string>
#include <gl/glew.h>
#include <gl/glm/glm.hpp>

struct Model; // MyStruct.h에 정의된 타입

struct MonsterPose;

class Monster
{
public:
    // 전달받은 model의 소유권을 가져간다.
    Monster(Model* model, const MonsterPose& pose, std::uint64_t recvMs);
    ~Monster();

    Monster(const Monster&) = delete;
    Monster& operator=(const Monster&) = delete;

    std::uint8_t GetType() const { return m_type; }
    std::uint32_t GetLastServerTick() const { return m_lastServerTick; }
    const glm::vec3& GetLatestPosition() const { return m_latest.pos; }
    float GetLatestYaw() const { return m_latest.yawDeg; }

    bool ApplyPose(const MonsterPose& pose, std::uint64_t recvMs);
    void Interpolate(std::uint64_t nowMs);
    void Draw(std::string camera) const;

private:
    struct Pose
    {
        glm::vec3 pos{ 0.0f };
        float yawDeg = 0.0f;
        std::uint64_t recvMs = 0;
    };

    std::uint8_t m_type;
    std::uint32_t m_lastServerTick;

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