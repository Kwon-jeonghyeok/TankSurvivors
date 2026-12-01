#include "CageRenderer.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <memory>

#include <gl/glm/gtc/matrix_transform.hpp>
#include <gl/glm/gtc/type_ptr.hpp>

#include "CameraMain.h"
#include "MyStruct.h"
#include "MyUtils.h"

bool CageRenderer::Init(const char* modelPath)
{
    if (m_indexCount != 0)
        return true;
    if (modelPath == nullptr || modelPath[0] == '\0')
        return false;

    // OBJ 로더의 강제 종료를 피하기 위해 파일 존재를 먼저 확인한다.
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

    // stage.obj의 중심과 원본 크기를 계산해 서버 박스와 정확히 맞춘다.
    glm::vec3 minCorner{ vertices.get()[0].x, vertices.get()[0].y, vertices.get()[0].z };
    glm::vec3 maxCorner = minCorner;
    for (std::size_t i = 0; i < model.vertex_count; ++i)
    {
        const Vertex& vertex = vertices.get()[i];
        const glm::vec3 pos{ vertex.x, vertex.y, vertex.z };
        for (int axis = 0; axis < 3; ++axis)
        {
            if (!std::isfinite(pos[axis]))
                return false;
            minCorner[axis] = (std::min)(minCorner[axis], pos[axis]);
            maxCorner[axis] = (std::max)(maxCorner[axis], pos[axis]);
        }
    }
    const glm::vec3 modelSize = maxCorner - minCorner;
    for (int axis = 0; axis < 3; ++axis)
    {
        if (!std::isfinite(modelSize[axis]) || modelSize[axis] <= 0.0f)
            return false;
    }

    InitBuffers(m_vao, m_positionVbo, m_normalVbo, m_ebo,
        vertices.get(), normals.get(), faces.get(),
        model.vertex_count, model.face_count, model.normal_count);
    if (m_vao == 0 || m_positionVbo == 0 || m_normalVbo == 0 || m_ebo == 0)
    {
        Release();
        return false;
    }

    m_indexCount = static_cast<GLsizei>(model.face_count * 3);
    m_modelCenter = minCorner + modelSize * 0.5f;
    m_modelSize = modelSize;
    return true;
}

void CageRenderer::Draw(const glm::vec3& center, const glm::vec3& size,
    GLuint shaderProgramID, const CameraMain& camera,
        const glm::vec3& lightPos, const glm::vec3& lightColor) const
{
    if (m_indexCount == 0)
        return;
    for (int axis = 0; axis < 3; ++axis)
    {
        if (!std::isfinite(center[axis]) || !std::isfinite(size[axis]) || size[axis] <= 0.0f)
            return;
    }

    const glm::vec3 color{ 1.0f, 0.1f, 0.1f };
    const glm::mat4 model = glm::translate(glm::mat4(1.0f), center) *
        glm::scale(glm::mat4(1.0f), size / m_modelSize) *
        glm::translate(glm::mat4(1.0f), -m_modelCenter);

    const glm::vec3& cameraPos = camera.GetEye();

    glUseProgram(shaderProgramID);
    glBindVertexArray(m_vao);

    glUniformMatrix4fv(glGetUniformLocation(shaderProgramID, "model"),
        1, GL_FALSE, glm::value_ptr(model));
    glUniformMatrix4fv(glGetUniformLocation(shaderProgramID, "view"),
        1, GL_FALSE, glm::value_ptr(camera.GetViewMatrix()));
    glUniformMatrix4fv(glGetUniformLocation(shaderProgramID, "projection"),
        1, GL_FALSE, glm::value_ptr(camera.GetProjectionMatrix()));
    glUniform3fv(glGetUniformLocation(shaderProgramID, "viewPos"), 1, glm::value_ptr(cameraPos));
    glUniform3fv(glGetUniformLocation(shaderProgramID, "lightPos"), 1, glm::value_ptr(lightPos));
    glUniform3fv(glGetUniformLocation(shaderProgramID, "lightColor"), 1, glm::value_ptr(lightColor));
    glUniform3fv(glGetUniformLocation(shaderProgramID, "objectColor"), 1, glm::value_ptr(color));
    glUniform1f(glGetUniformLocation(shaderProgramID, "alpha"), 0.35f);

    // 안쪽에서도 벽이 보이도록 양면을 그리고, 깊이 기록은 막아 투명한 벽 뒤의 객체를 가리지 않는다.
    const GLboolean blendEnabled = glIsEnabled(GL_BLEND);
    const GLboolean cullEnabled = glIsEnabled(GL_CULL_FACE);
    GLboolean depthWrite = GL_TRUE;
    GLint srcRgb = 0, dstRgb = 0, srcAlpha = 0, dstAlpha = 0;
    glGetBooleanv(GL_DEPTH_WRITEMASK, &depthWrite);
    glGetIntegerv(GL_BLEND_SRC_RGB, &srcRgb);
    glGetIntegerv(GL_BLEND_DST_RGB, &dstRgb);
    glGetIntegerv(GL_BLEND_SRC_ALPHA, &srcAlpha);
    glGetIntegerv(GL_BLEND_DST_ALPHA, &dstAlpha);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDisable(GL_CULL_FACE);
    glDepthMask(GL_FALSE);

    glDrawElements(GL_TRIANGLES, m_indexCount, GL_UNSIGNED_INT, nullptr);

    glDepthMask(depthWrite);
    glBlendFuncSeparate(srcRgb, dstRgb, srcAlpha, dstAlpha);
    if (!blendEnabled)
        glDisable(GL_BLEND);
    if (cullEnabled)
        glEnable(GL_CULL_FACE);
    glUniform1f(glGetUniformLocation(shaderProgramID, "alpha"), 1.0f);
    glBindVertexArray(0);
}

void CageRenderer::Release()
{
    if (m_vao != 0)
        glDeleteVertexArrays(1, &m_vao);

    if (m_positionVbo != 0 || m_normalVbo != 0 || m_ebo != 0)
    {
        const GLuint buffers[] = { m_positionVbo, m_normalVbo, m_ebo };
        glDeleteBuffers(3, buffers);
    }

    m_vao = 0;
    m_positionVbo = 0;
    m_normalVbo = 0;
    m_ebo = 0;
    m_indexCount = 0;
    m_modelCenter = glm::vec3(0.0f);
    m_modelSize = glm::vec3(1.0f);
}
