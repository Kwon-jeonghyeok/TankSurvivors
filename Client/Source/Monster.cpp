#include <algorithm>
#include <cmath>
#include <gl/glm/gtc/matrix_transform.hpp>
#include <gl/glm/gtc/type_ptr.hpp>

#include "CameraMain.h"
#include "Monster.h"
#include "MyStruct.h"
#include "MyUtils.h"
#include "MyExtern.h"

Monster::Monster(Model* model, const MonsterPose& pose, std::uint64_t recvMs)
    : m_type(pose.type),
      m_lastServerTick(pose.serverTick),
      m_dashPhase(pose.dashPhase),
      m_prev{glm::vec3{pose.pos[0], pose.pos[1], pose.pos[2]}, pose.yaw, recvMs},
      m_latest(m_prev),
      m_renderPos(m_latest.pos),
      m_renderYawDeg(m_latest.yawDeg),
      m_model(model)
{
    SetColor();

    if (!m_model || !m_model->normals || m_model->normal_count == 0) {
        std::cerr << "ERROR: Monster model normals are not loaded!\n";
        return;
    }

    InitBuffers(
        m_vao, m_positionVbo, m_normalVbo, m_ebo,
        m_model->vertices, m_model->normals, m_model->faces,
        m_model->vertex_count, m_model->face_count, m_model->normal_count
    );

    m_indexCount = static_cast<GLsizei>(m_model->face_count * 3);

    uLightPosLoc = glGetUniformLocation(shaderProgramID, "lightPos");
    uLightColorLoc = glGetUniformLocation(shaderProgramID, "lightColor");
    uModelLoc = glGetUniformLocation(shaderProgramID, "model");
    uViewLoc = glGetUniformLocation(shaderProgramID, "view");
    uProjLoc = glGetUniformLocation(shaderProgramID, "projection");
    uViewPosLoc = glGetUniformLocation(shaderProgramID, "viewPos");
    uObjColorLoc = glGetUniformLocation(shaderProgramID, "objectColor");
    uAlphaLoc = glGetUniformLocation(shaderProgramID, "alpha");
}

Monster::~Monster()
{
    glDeleteVertexArrays(1, &m_vao);
    glDeleteBuffers(1, &m_positionVbo);
    glDeleteBuffers(1, &m_normalVbo);
    glDeleteBuffers(1, &m_ebo);

    if (m_model != nullptr) {
        if (m_model->vertices) free(m_model->vertices);
        if (m_model->normals)  free(m_model->normals);
        if (m_model->faces)    free(m_model->faces);
        delete m_model;
    }
}

void Monster::SetColor()
{
    switch (static_cast<MonsterType>(m_type))
    {
    case MonsterType::Ranged:
        uColor = { 0.2f, 0.7f, 1.0f };
        break;
    case MonsterType::HeavyMelee:
        uColor = { 0.7f, 0.3f, 1.0f };
        break;
    case MonsterType::Dash:
        if (m_dashPhase == DashPhase::Windup || m_dashPhase == DashPhase::Dashing)
            uColor = { 1.0f, 0.55f, 0.1f };
        else
            uColor = { 0.8f, 0.8f, 0.8f };
        break;
    case MonsterType::Melee:
    default:
        uColor = { 1.0f, 1.0f, 0.0f };
        break;
    }
}

void Monster::Draw(std::string camera) const
{
    if (m_indexCount == 0)
        return;

    const glm::mat4 modelMat =
        glm::translate(glm::mat4{ 1.0f }, m_renderPos) *
        glm::rotate(glm::mat4{ 1.0f }, glm::radians(m_renderYawDeg),
            glm::vec3{ 0.0f, 1.0f, 0.0f });

    glUseProgram(shaderProgramID);
    glBindVertexArray(m_vao);

    glUniform3fv(uLightPosLoc, 1, glm::value_ptr(lightPos));
    glUniform3fv(uLightColorLoc, 1, glm::value_ptr(lightColor));

    glUniformMatrix4fv(uModelLoc, 1, GL_FALSE, glm::value_ptr(modelMat));
    glUniformMatrix4fv(uViewLoc, 1, GL_FALSE, glm::value_ptr(gViewMat));
    glUniformMatrix4fv(uProjLoc, 1, GL_FALSE, glm::value_ptr(gProjMat));

    glm::vec3 cameraPos{ 0.0f };
    if (camera == "main" && myMainCamera)
        cameraPos = myMainCamera->GetEye();

    glUniform3fv(uViewPosLoc, 1, glm::value_ptr(cameraPos));
    // [11/15] 맞은 직후 잠깐 빨간색
    const glm::vec3 hitColor{ 1.0f, 0.15f, 0.15f };
    const bool dashWarning = m_dashPhase == DashPhase::Windup || m_dashPhase == DashPhase::Dashing;
    const bool flashing = !dashWarning && m_flashUntilMs != 0 && m_nowMs < m_flashUntilMs;
    glUniform3fv(uObjColorLoc, 1, glm::value_ptr(flashing ? hitColor : uColor));
    glUniform1f(uAlphaLoc, uAlpha);

    glDrawElements(GL_TRIANGLES, m_indexCount, GL_UNSIGNED_INT, nullptr);
    glBindVertexArray(0);
}

bool Monster::ApplyPose(const MonsterPose& pose, std::uint64_t recvMs)
{
    if (pose.serverTick <= m_lastServerTick)
        return false;

    m_lastServerTick = pose.serverTick;
    if (m_type != pose.type || m_dashPhase != pose.dashPhase)
    {
        m_type = pose.type;
        m_dashPhase = pose.dashPhase;
        SetColor();
    }
    m_prev = m_latest;
    m_latest = {glm::vec3{pose.pos[0], pose.pos[1], pose.pos[2]}, pose.yaw, recvMs};

    return true;
}

void Monster::Interpolate(std::uint64_t nowMs)
{
    m_nowMs = nowMs;
    float t = 1.0f;

    if (m_latest.recvMs > m_prev.recvMs && nowMs >= m_latest.recvMs)
    {
        const float elapsed = static_cast<float>(nowMs - m_latest.recvMs);
        const float interval = static_cast<float>(
            m_latest.recvMs - m_prev.recvMs);

        t = std::clamp(elapsed / interval, 0.0f, 1.0f);
    }

    m_renderPos = m_prev.pos + (m_latest.pos - m_prev.pos) * t;

    // 359도에서 1도로 갈 때 짧은 방향으로 회전한다.
    const float yawDelta =
        std::remainder(m_latest.yawDeg - m_prev.yawDeg, 360.0f);
    m_renderYawDeg = m_prev.yawDeg + yawDelta * t;
}