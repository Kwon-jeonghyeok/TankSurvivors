#pragma once

#include <vector>
#include <gl/glew.h>
#include <gl/glm/glm.hpp>

class Terrain;

// 지형의 병합 메시·텍스처·셰이더를 소유한다. SceneRenderer가 관리한다.
class TerrainRenderer
{
public:
    TerrainRenderer() = default;
    TerrainRenderer(const TerrainRenderer&) = delete;
    TerrainRenderer& operator=(const TerrainRenderer&) = delete;

    bool Init();
    // 새 판의 높이맵을 읽어 이전 GPU 메시를 교체한다.
    void Rebuild(const Terrain& terrain);
    void Draw(const glm::mat4& view, const glm::mat4& projection,
        const glm::vec3& lightPos, const glm::vec3& lightColor,
        const glm::vec3& cameraPos) const;
    // GL 컨텍스트가 살아 있을 때 호출한다.
    void Release();

private:
    struct RenderChunk
    {
        float x = 0.0f;
        float z = 0.0f;
        float w = 0.0f;
        float d = 0.0f;
        int height = 0;
    };

    void BuildRenderList(const Terrain& terrain);
    void BuildTerrainMesh();
    void ReleaseMesh();

    std::vector<RenderChunk> m_renderList;
    GLuint m_vao = 0;
    GLuint m_vbo = 0;
    GLsizei m_vertexCount = 0;
    GLuint m_shader = 0;
    GLuint m_texture = 0;
};
