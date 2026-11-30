#pragma once

#include <gl/glm/glm.hpp>

class CameraMain
{
public:
    explicit CameraMain(const glm::vec3& center);
    ~CameraMain() = default;

    void UpdateVectors(const glm::vec3& target);
    // 입력 측에서 감도를 적용한 마우스 이동량을 받는다.
    void Rotate(float xOffset, float yOffset);
    void SetAngles(float yawDeg, float pitchDeg);
    void SetPerspective(int width, int height);

    float GetYaw() const { return m_yaw; }
    float GetPitch() const { return m_pitch; }
    const glm::vec3& GetEye() const { return m_eye; }
    const glm::mat4& GetViewMatrix() const { return m_viewMatrix; }
    const glm::mat4& GetProjectionMatrix() const { return m_projectionMatrix; }

private:
    void UpdateEyeAndView();

    glm::vec3 m_eye{};
    glm::vec3 m_at{};
    glm::vec3 m_up{ 0.0f, 1.0f, 0.0f };
    float m_distance = 20.0f;
    float m_height = 17.5f;
    float m_yaw = 45.0f;
    float m_pitch = 35.0f;
    glm::mat4 m_viewMatrix{ 1.0f };
    glm::mat4 m_projectionMatrix{ 1.0f };
};
