#include "CameraMain.h"

#include <algorithm>
#include <cmath>
#include <gl/glm/gtc/matrix_transform.hpp>

CameraMain::CameraMain(const glm::vec3& center)
    : m_at(center)
{
    UpdateEyeAndView();
}

void CameraMain::UpdateVectors(const glm::vec3& target)
{
    m_at = target;
    UpdateEyeAndView();
}

void CameraMain::Rotate(float xOffset, float yOffset)
{
    // 기존 회전 방향과 pitch 범위를 유지한다. 위치는 다음 갱신에서 계산한다.
    m_yaw -= xOffset;
    m_pitch = std::clamp(m_pitch - yOffset, 5.0f, 89.0f);
}

void CameraMain::SetAngles(float yawDeg, float pitchDeg)
{
    m_yaw = yawDeg;
    m_pitch = std::clamp(pitchDeg, 5.0f, 89.0f);
    UpdateEyeAndView();
}

void CameraMain::SetPerspective(int width, int height)
{
    if (width <= 0 || height <= 0)
        return;

    m_projectionMatrix = glm::perspective(glm::radians(60.0f),
        static_cast<float>(width) / static_cast<float>(height), 0.1f, 1000.0f);
}

void CameraMain::UpdateEyeAndView()
{
    const float yawRad = glm::radians(m_yaw);
    const float pitchRad = glm::radians(m_pitch);
    m_eye.x = m_at.x + m_distance * std::cos(pitchRad) * std::sin(yawRad);
    m_eye.y = m_at.y + m_height * std::sin(pitchRad);
    m_eye.z = m_at.z + m_distance * std::cos(pitchRad) * std::cos(yawRad);
    m_viewMatrix = glm::lookAt(m_eye, m_at, m_up);
}
