#include "RangedBulletRenderer.h"

#include <cstdio>
#include <cstdlib>
#include <limits>
#include <memory>

#include <gl/glm/gtc/matrix_transform.hpp>
#include <gl/glm/gtc/type_ptr.hpp>

#include "CameraMain.h"
#include "MyStruct.h"
#include "MyUtils.h"

bool RangedBulletRenderer::Init(const char* modelPath)
{
    if (m_indexCount != 0)
        return true;
    if (modelPath == nullptr || modelPath[0] == '\0')
        return false;

    // The OBJ loader exits if the file cannot be opened.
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

    m_indexCount = static_cast<GLsizei>(model.face_count * 3);
    LoadMaterialRanges(modelPath, m_indexCount, m_materials);   // [11/24] 모델 재질색 (없으면 단색)
    return true;
}

void RangedBulletRenderer::Draw(const glm::vec3& pos, GLuint shaderProgramID, const CameraMain& camera,
        const glm::vec3& lightPos, const glm::vec3& lightColor) const
{
    constexpr float BULLET_SCALE = 5.0f;
    // [11/24] 적 탄: 모델 재질색 (enemy_bullet.materials.json). 없으면 기존 하늘색
    DrawImpl(pos, glm::vec3(0.2f, 0.7f, 1.0f), BULLET_SCALE, 0.0f, shaderProgramID, camera, lightPos, lightColor, true);
}

void RangedBulletRenderer::DrawMesh(const glm::vec3& pos, const glm::vec3& color, float scale,
    float yawDeg, GLuint shaderProgramID, const CameraMain& camera,
        const glm::vec3& lightPos, const glm::vec3& lightColor) const
{
    DrawImpl(pos, color, scale, yawDeg, shaderProgramID, camera, lightPos, lightColor, false);
}

void RangedBulletRenderer::DrawWithMaterials(const glm::vec3& pos, const glm::vec3& fallbackColor, float scale,
    float yawDeg, GLuint shaderProgramID, const CameraMain& camera,
        const glm::vec3& lightPos, const glm::vec3& lightColor) const
{
    DrawImpl(pos, fallbackColor, scale, yawDeg, shaderProgramID, camera, lightPos, lightColor, true);
}

void RangedBulletRenderer::DrawImpl(const glm::vec3& pos, const glm::vec3& color, float scale,
    float yawDeg, GLuint shaderProgramID, const CameraMain& camera,
        const glm::vec3& lightPos, const glm::vec3& lightColor, bool useMaterials) const
{
    if (m_indexCount == 0)
        return;

    const glm::mat4 model = glm::translate(glm::mat4(1.0f), pos) *
        glm::rotate(glm::mat4(1.0f), glm::radians(yawDeg), glm::vec3(0.0f, 1.0f, 0.0f)) *
        glm::scale(glm::mat4(1.0f), glm::vec3(scale));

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
    glUniform1f(glGetUniformLocation(shaderProgramID, "alpha"), 1.0f);

    const GLint colorLoc = glGetUniformLocation(shaderProgramID, "objectColor");
    if (useMaterials && !m_materials.empty())
    {
        DrawMaterialRanges(m_materials, colorLoc);   // [11/24] 모델 재질색
    }
    else
    {
        glUniform3fv(colorLoc, 1, glm::value_ptr(color));
        glDrawElements(GL_TRIANGLES, m_indexCount, GL_UNSIGNED_INT, nullptr);
    }
    glBindVertexArray(0);
}

void RangedBulletRenderer::Release()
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
    m_materials.clear();
}
