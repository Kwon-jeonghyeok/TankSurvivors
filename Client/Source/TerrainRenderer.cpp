#include "TerrainRenderer.h"
#include "Game/Terrain.h"
#include "MyUtils.h"

#include <iostream>
#include <gl/glm/gtc/type_ptr.hpp>

namespace
{
constexpr float CUBE_VERTICES[] =
{
		// Pos                 // Normal           // TexCoords
		-0.5f, -0.5f, -0.5f,  0.0f,  0.0f, -1.0f,  0.0f, 0.0f, 0.5f, -0.5f, -0.5f,  0.0f,  0.0f, -1.0f,  1.0f, 0.0f, 0.5f,  0.5f, -0.5f,  0.0f,  0.0f, -1.0f,  1.0f, 1.0f,
		0.5f,  0.5f, -0.5f,  0.0f,  0.0f, -1.0f,  1.0f, 1.0f, -0.5f,  0.5f, -0.5f,  0.0f,  0.0f, -1.0f,  0.0f, 1.0f, -0.5f, -0.5f, -0.5f,  0.0f,  0.0f, -1.0f,  0.0f, 0.0f,
		-0.5f, -0.5f,  0.5f,  0.0f,  0.0f, 1.0f,   0.0f, 0.0f, 0.5f, -0.5f,  0.5f,  0.0f,  0.0f, 1.0f,   1.0f, 0.0f, 0.5f,  0.5f,  0.5f,  0.0f,  0.0f, 1.0f,   1.0f, 1.0f,
		0.5f,  0.5f,  0.5f,  0.0f,  0.0f, 1.0f,   1.0f, 1.0f, -0.5f,  0.5f,  0.5f,  0.0f,  0.0f, 1.0f,   0.0f, 1.0f, -0.5f, -0.5f,  0.5f,  0.0f,  0.0f, 1.0f,   0.0f, 0.0f,
		-0.5f,  0.5f,  0.5f, -1.0f,  0.0f,  0.0f,  1.0f, 0.0f, -0.5f,  0.5f, -0.5f, -1.0f,  0.0f,  0.0f,  1.0f, 1.0f, -0.5f, -0.5f, -0.5f, -1.0f,  0.0f,  0.0f,  0.0f, 1.0f,
		-0.5f, -0.5f, -0.5f, -1.0f,  0.0f,  0.0f,  0.0f, 1.0f, -0.5f, -0.5f,  0.5f, -1.0f,  0.0f,  0.0f,  0.0f, 0.0f, -0.5f,  0.5f,  0.5f, -1.0f,  0.0f,  0.0f,  1.0f, 0.0f,
		 0.5f,  0.5f,  0.5f,  1.0f,  0.0f,  0.0f,  1.0f, 0.0f, 0.5f,  0.5f, -0.5f,  1.0f,  0.0f,  0.0f,  1.0f, 1.0f, 0.5f, -0.5f, -0.5f,  1.0f,  0.0f,  0.0f,  0.0f, 1.0f,
		 0.5f, -0.5f, -0.5f,  1.0f,  0.0f,  0.0f,  0.0f, 1.0f, 0.5f, -0.5f,  0.5f,  1.0f,  0.0f,  0.0f,  0.0f, 0.0f, 0.5f,  0.5f,  0.5f,  1.0f,  0.0f,  0.0f,  1.0f, 0.0f,
		-0.5f, -0.5f, -0.5f,  0.0f, -1.0f,  0.0f,  0.0f, 1.0f, 0.5f, -0.5f, -0.5f,  0.0f, -1.0f,  0.0f,  1.0f, 1.0f, 0.5f, -0.5f,  0.5f,  0.0f, -1.0f,  0.0f,  1.0f, 0.0f,
		 0.5f, -0.5f,  0.5f,  0.0f, -1.0f,  0.0f,  1.0f, 0.0f, -0.5f, -0.5f,  0.5f,  0.0f, -1.0f,  0.0f,  0.0f, 0.0f, -0.5f, -0.5f, -0.5f,  0.0f, -1.0f,  0.0f,  0.0f, 1.0f,
		-0.5f,  0.5f, -0.5f,  0.0f,  1.0f,  0.0f,  0.0f, 1.0f, 0.5f,  0.5f, -0.5f,  0.0f,  1.0f,  0.0f,  1.0f, 1.0f, 0.5f,  0.5f,  0.5f,  0.0f,  1.0f,  0.0f,  1.0f, 0.0f,
		 0.5f,  0.5f,  0.5f,  0.0f,  1.0f,  0.0f,  1.0f, 0.0f, -0.5f,  0.5f,  0.5f,  0.0f,  1.0f,  0.0f,  0.0f, 0.0f, -0.5f,  0.5f, -0.5f,  0.0f,  1.0f,  0.0f,  0.0f, 1.0f
	};
}

bool TerrainRenderer::Init()
{
    Release();
    m_shader = CreateShaderProgram("light_tex_vs.glsl", "light_tex_fs.glsl");
    m_texture = LoadBitmapTexture("grass.bmp");
    return m_shader != 0 && m_texture != 0;
}

void TerrainRenderer::Rebuild(const Terrain& terrain)
{
    ReleaseMesh();
    if (!terrain.HasGenerated())
        return;

    BuildRenderList(terrain);
    BuildTerrainMesh();
}

void TerrainRenderer::BuildRenderList(const Terrain& terrain)
{
    // 바닥은 큰 판 하나로, 언덕은 행별로 같은 높이를 합쳐 그린다.
    RenderChunk base{};
    base.w = static_cast<float>(Terrain::MAP_SIZE);
    base.d = static_cast<float>(Terrain::MAP_SIZE);
    m_renderList.push_back(base);

    for (int z = 0; z < Terrain::MAP_SIZE; ++z)
    {
        int startX = 0;
        while (startX < Terrain::MAP_SIZE)
        {
            const int height = terrain.GetCellHeight(startX, z);
            if (height <= 0)
            {
                ++startX;
                continue;
            }

            int endX = startX + 1;
            while (endX < Terrain::MAP_SIZE && terrain.GetCellHeight(endX, z) == height)
                ++endX;

            const float width = static_cast<float>(endX - startX);
            RenderChunk chunk{};
            chunk.x = (-Terrain::MAP_SIZE / 2.0f + startX + width / 2.0f) * Terrain::BLOCK_SIZE;
            chunk.z = (-Terrain::MAP_SIZE / 2.0f + z + 0.5f) * Terrain::BLOCK_SIZE;
            chunk.w = width;
            chunk.d = 1.0f;
            chunk.height = height;
            m_renderList.push_back(chunk);
            startX = endX;
        }
    }

    std::cout << "Map optimized! Render chunks: " << m_renderList.size() << std::endl;
}

void TerrainRenderer::BuildTerrainMesh()
{
    constexpr int FLOATS = 8; // 위치 3 + 노말 3 + UV 2
    constexpr int CUBE_VERTS = 36;
    std::vector<float> data;
    data.reserve(m_renderList.size() * 30 * FLOATS);

    for (const RenderChunk& chunk : m_renderList)
    {
        const float h = static_cast<float>(chunk.height);
        const float totalH = h + 1.0f;
        const float centerY = h / 2.0f - 0.5f;
        const float sx = chunk.w * Terrain::BLOCK_SIZE;
        const float sz = chunk.d * Terrain::BLOCK_SIZE;
        const float uvx = chunk.w * 0.5f;
        const float uvy = chunk.d * 0.5f;

        for (int v = 0; v < CUBE_VERTS; ++v)
        {
            const float* c = &CUBE_VERTICES[v * FLOATS];
            if (c[4] < -0.5f)
                continue; // 땅 아래의 면은 생성하지 않는다.

            data.push_back(chunk.x + c[0] * sx);
            data.push_back(centerY + c[1] * totalH);
            data.push_back(chunk.z + c[2] * sz);
            data.push_back(c[3]);
            data.push_back(c[4]);
            data.push_back(c[5]);
            data.push_back(c[6] * uvx);
            data.push_back(c[7] * uvy);
        }
    }

    glGenVertexArrays(1, &m_vao);
    glGenBuffers(1, &m_vbo);
    glBindVertexArray(m_vao);
    glBindBuffer(GL_ARRAY_BUFFER, m_vbo);
    glBufferData(GL_ARRAY_BUFFER, data.size() * sizeof(float), data.data(), GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, FLOATS * sizeof(float), nullptr);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, FLOATS * sizeof(float),
        reinterpret_cast<const void*>(3 * sizeof(float)));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, FLOATS * sizeof(float),
        reinterpret_cast<const void*>(6 * sizeof(float)));
    glEnableVertexAttribArray(2);
    glBindVertexArray(0);

    m_vertexCount = static_cast<GLsizei>(data.size() / FLOATS);
    std::cout << "Terrain mesh: " << m_vertexCount << " vertices (1 draw call)" << std::endl;
}

void TerrainRenderer::Draw(const glm::mat4& view, const glm::mat4& projection,
    const glm::vec3& lightPos, const glm::vec3& lightColor, const glm::vec3& cameraPos) const
{
    if (m_vao == 0 || m_vertexCount == 0 || m_shader == 0 || m_texture == 0)
        return;

    glUseProgram(m_shader);
    glUniformMatrix4fv(glGetUniformLocation(m_shader, "view"), 1, GL_FALSE, glm::value_ptr(view));
    glUniformMatrix4fv(glGetUniformLocation(m_shader, "projection"), 1, GL_FALSE, glm::value_ptr(projection));
    glUniform3fv(glGetUniformLocation(m_shader, "lightPos"), 1, glm::value_ptr(lightPos));
    glUniform3fv(glGetUniformLocation(m_shader, "viewPos"), 1, glm::value_ptr(cameraPos));
    glUniform3fv(glGetUniformLocation(m_shader, "lightColor"), 1, glm::value_ptr(lightColor));
    const glm::mat4 identity(1.0f);
    glUniformMatrix4fv(glGetUniformLocation(m_shader, "model"), 1, GL_FALSE, glm::value_ptr(identity));
    glUniform2f(glGetUniformLocation(m_shader, "uvScale"), 1.0f, 1.0f);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, m_texture);
    glBindVertexArray(m_vao);
    glDrawArrays(GL_TRIANGLES, 0, m_vertexCount);
}

void TerrainRenderer::ReleaseMesh()
{
    if (m_vbo != 0)
        glDeleteBuffers(1, &m_vbo);
    if (m_vao != 0)
        glDeleteVertexArrays(1, &m_vao);
    m_vbo = 0;
    m_vao = 0;
    m_vertexCount = 0;
    m_renderList.clear();
}

void TerrainRenderer::Release()
{
    ReleaseMesh();
    if (m_texture != 0)
        glDeleteTextures(1, &m_texture);
    if (m_shader != 0)
        glDeleteProgram(m_shader);
    m_texture = 0;
    m_shader = 0;
}
