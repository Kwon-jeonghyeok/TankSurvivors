#include <gl/glm/gtc/matrix_transform.hpp>
#include <gl/glm/gtc/type_ptr.hpp>

#include "CameraMain.h"
#include "Monster.h"
#include "MyStruct.h"
#include "MyUtils.h"
#include "MyExtern.h"

Monster::Monster(Model* model, std::uint32_t id, std::uint8_t type,
    const glm::vec3& spawnPos, float spawnYawDeg)
    : m_id(id),
    m_type(type),
    m_prev{ spawnPos, spawnYawDeg, 0 },
    m_latest{ spawnPos, spawnYawDeg, 0 },
    m_renderPos(spawnPos),
    m_renderYawDeg(spawnYawDeg),
    m_model(model)
{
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

void Monster::Draw(std::string camera)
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
    glUniform3fv(uObjColorLoc, 1, glm::value_ptr(uColor));
    glUniform1f(uAlphaLoc, uAlpha);

    glDrawElements(GL_TRIANGLES, m_indexCount, GL_UNSIGNED_INT, nullptr);
    glBindVertexArray(0);
}

void Monster::ApplyPose(const glm::vec3& pos, float yawDeg,
    std::uint64_t recvMs)
{
    m_prev = m_latest;
    m_latest = { pos, yawDeg, recvMs };
    m_renderPos = pos;
    m_renderYawDeg = yawDeg;
}