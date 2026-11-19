#include "ShieldRenderer.h"
#include "Game/CollisionTypes.h" // (테스트 후 삭제 예정)

#include <cstdio>
#include <cstdlib>
#include <limits>
#include <memory>

#include <gl/glm/gtc/matrix_transform.hpp>
#include <gl/glm/gtc/type_ptr.hpp>

#include "CameraMain.h"
#include "MyExtern.h"
#include "MyStruct.h"
#include "MyUtils.h"

bool ShieldRenderer::Init(const char* modelPath)
{
    if (m_indexCount != 0)
        return true;
    if (modelPath == nullptr || modelPath[0] == '\0')
        return false;

    // OBJ 로더는 파일을 열지 못하면 프로그램을 종료한다.
    std::FILE* file = nullptr;
    if (fopen_s(&file, modelPath, "r") != 0)
        return false;
    std::fclose(file);

    Model model{};
    read_obj_file(modelPath, &model);

    std::unique_ptr<Vertex, decltype(&std::free)> vertices(model.vertices, &std::free);
    std::unique_ptr<Vertex, decltype(&std::free)> normals(model.normals, &std::free);
    std::unique_ptr<Face, decltype(&std::free)> faces(model.faces, &std::free);

    constexpr auto MAX_FACE_COUNT =
        static_cast<std::size_t>((std::numeric_limits<GLsizei>::max)()) / 3;
    if (!vertices || !normals || !faces || model.vertex_count == 0 ||
        model.normal_count == 0 || model.face_count == 0 || model.face_count > MAX_FACE_COUNT)
    {
        return false;
    }

    for (std::size_t i = 0; i < model.face_count; ++i)
    {
        const Face& face = model.faces[i];
        if (face.v1 >= model.vertex_count || face.v2 >= model.vertex_count ||
            face.v3 >= model.vertex_count || face.vn1 >= model.normal_count ||
            face.vn2 >= model.normal_count || face.vn3 >= model.normal_count)
        {
            return false;
        }
    }

    InitBuffers(m_vao, m_positionVbo, m_normalVbo, m_ebo,
        vertices.get(), normals.get(), faces.get(),
        model.vertex_count, model.face_count, model.normal_count);
    if (m_vao == 0 || m_positionVbo == 0 || m_normalVbo == 0 || m_ebo == 0)
    {
        Release();
        return false;
    }

    // (테스트 후 삭제 예정) 단위 박스의 꼭짓점과 12개 모서리를 한 번만 준비한다.
    constexpr float collisionVertices[8][3] = {
        { -1.0f, -1.0f, -1.0f }, { 1.0f, -1.0f, -1.0f },
        { -1.0f,  1.0f, -1.0f }, { 1.0f,  1.0f, -1.0f },
        { -1.0f, -1.0f,  1.0f }, { 1.0f, -1.0f,  1.0f },
        { -1.0f,  1.0f,  1.0f }, { 1.0f,  1.0f,  1.0f }
    };
    constexpr GLuint indices[24] = {
        0, 1, 1, 3, 3, 2, 2, 0,
        4, 5, 5, 7, 7, 6, 6, 4,
        0, 4, 1, 5, 2, 6, 3, 7
    };
    glGenVertexArrays(1, &m_collisionVao);
    glGenBuffers(1, &m_collisionVbo);
    glGenBuffers(1, &m_collisionEbo);
    if (m_collisionVao == 0 || m_collisionVbo == 0 || m_collisionEbo == 0)
    {
        Release();
        return false;
    }

    glBindVertexArray(m_collisionVao);
    glBindBuffer(GL_ARRAY_BUFFER, m_collisionVbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(collisionVertices), collisionVertices, GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(collisionVertices[0]), nullptr);
    glEnableVertexAttribArray(0);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, m_collisionEbo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(indices), indices, GL_STATIC_DRAW);
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);

    m_indexCount = static_cast<GLsizei>(model.face_count * 3);
    return true;
}

void ShieldRenderer::Draw(const glm::vec3& pos, float yawDeg, const std::string& camera) const
{
    if (m_indexCount == 0)
        return;

    constexpr float SHIELD_SCALE = 3.3f;
    const glm::vec3 color{ 1.0f, 0.75f, 0.2f };
    const glm::mat4 model = glm::translate(glm::mat4(1.0f), pos) *
        glm::rotate(glm::mat4(1.0f), glm::radians(yawDeg), glm::vec3(0.0f, 1.0f, 0.0f)) *
        glm::scale(glm::mat4(1.0f), glm::vec3(SHIELD_SCALE));

    glm::vec3 cameraPos{ 0.0f };
    if (camera == "main" && myMainCamera)
        cameraPos = myMainCamera->GetEye();

    glUseProgram(shaderProgramID);
    glBindVertexArray(m_vao);

    glUniformMatrix4fv(glGetUniformLocation(shaderProgramID, "model"),
        1, GL_FALSE, glm::value_ptr(model));
    glUniformMatrix4fv(glGetUniformLocation(shaderProgramID, "view"),
        1, GL_FALSE, glm::value_ptr(gViewMat));
    glUniformMatrix4fv(glGetUniformLocation(shaderProgramID, "projection"),
        1, GL_FALSE, glm::value_ptr(gProjMat));
    glUniform3fv(glGetUniformLocation(shaderProgramID, "viewPos"), 1, glm::value_ptr(cameraPos));
    glUniform3fv(glGetUniformLocation(shaderProgramID, "lightPos"), 1, glm::value_ptr(lightPos));
    glUniform3fv(glGetUniformLocation(shaderProgramID, "lightColor"), 1, glm::value_ptr(lightColor));
    glUniform3fv(glGetUniformLocation(shaderProgramID, "objectColor"), 1, glm::value_ptr(color));
    glUniform1f(glGetUniformLocation(shaderProgramID, "alpha"), 1.0f);

    glDrawElements(GL_TRIANGLES, m_indexCount, GL_UNSIGNED_INT, nullptr);
    glBindVertexArray(0);
}

// (테스트 후 삭제 예정) 모델의 위치나 회전을 다시 적용하지 않고 수신한 OBB를 표시한다.
void ShieldRenderer::DrawCollisionBox(const OrientedBox& box, const std::string& camera) const
{
    if (m_collisionVao == 0)
        return;

    glm::mat4 model(1.0f);
    for (int i = 0; i < 3; ++i)
    {
        const auto& axis = box.axes[i];
        model[i] = glm::vec4(
            axis[0] * box.halfExtents[i],
            axis[1] * box.halfExtents[i],
            axis[2] * box.halfExtents[i], 0.0f);
    }
    model[3] = glm::vec4(box.center[0], box.center[1], box.center[2], 1.0f);

    glm::vec3 cameraPos(0.0f);
    if (camera == "main" && myMainCamera)
        cameraPos = myMainCamera->GetEye();

    const glm::vec3 color{ 0.0f, 1.0f, 0.0f };
    glUseProgram(shaderProgramID);
    glBindVertexArray(m_collisionVao);
    glVertexAttrib3f(1, 0.0f, 1.0f, 0.0f);
    glUniformMatrix4fv(glGetUniformLocation(shaderProgramID, "model"),
        1, GL_FALSE, glm::value_ptr(model));
    glUniformMatrix4fv(glGetUniformLocation(shaderProgramID, "view"),
        1, GL_FALSE, glm::value_ptr(gViewMat));
    glUniformMatrix4fv(glGetUniformLocation(shaderProgramID, "projection"),
        1, GL_FALSE, glm::value_ptr(gProjMat));
    glUniform3fv(glGetUniformLocation(shaderProgramID, "viewPos"), 1, glm::value_ptr(cameraPos));
    glUniform3fv(glGetUniformLocation(shaderProgramID, "lightPos"), 1, glm::value_ptr(lightPos));
    glUniform3fv(glGetUniformLocation(shaderProgramID, "lightColor"), 1, glm::value_ptr(lightColor));
    glUniform3fv(glGetUniformLocation(shaderProgramID, "objectColor"), 1, glm::value_ptr(color));
    glUniform1f(glGetUniformLocation(shaderProgramID, "alpha"), 1.0f);

    // 모델 내부와 뒷면의 모서리도 확인할 수 있도록 깊이 검사를 잠시 끈다.
    const GLboolean depthTestEnabled = glIsEnabled(GL_DEPTH_TEST);
    glDisable(GL_DEPTH_TEST);
    glDrawElements(GL_LINES, 24, GL_UNSIGNED_INT, nullptr);
    if (depthTestEnabled)
        glEnable(GL_DEPTH_TEST);
    glBindVertexArray(0);
}

void ShieldRenderer::Release()
{
    if (m_vao != 0)
        glDeleteVertexArrays(1, &m_vao);

    if (m_positionVbo != 0 || m_normalVbo != 0 || m_ebo != 0)
    {
        const GLuint buffers[] = { m_positionVbo, m_normalVbo, m_ebo };
        glDeleteBuffers(3, buffers);
    }

    // (테스트 후 삭제 예정) 충돌박스 표시용 GPU 자원을 해제한다.
    if (m_collisionVao != 0)
        glDeleteVertexArrays(1, &m_collisionVao);
    if (m_collisionVbo != 0 || m_collisionEbo != 0)
    {
        const GLuint buffers[] = { m_collisionVbo, m_collisionEbo };
        glDeleteBuffers(2, buffers);
    }
    m_collisionVao = 0;
    m_collisionVbo = 0;
    m_collisionEbo = 0;

    m_vao = 0;
    m_positionVbo = 0;
    m_normalVbo = 0;
    m_ebo = 0;
    m_indexCount = 0;
}
