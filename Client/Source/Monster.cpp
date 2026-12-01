#include <algorithm>
#include <cmath>
#include <gl/glm/gtc/matrix_transform.hpp>
#include <gl/glm/gtc/type_ptr.hpp>

#include "CameraMain.h"
#include "Monster.h"
#include "MyStruct.h"
#include "MyUtils.h"

// =============================================================================
// [11/17] 몬스터 메시 공유
//   예전: 몬스터가 생길 때마다 monster.obj 를 파일에서 다시 읽고 VAO·VBO 를 새로 만들고, 사라질 때 지웠다
//         → 1초마다 스폰·처치가 일어나는 동안 메인 스레드에서 파일 읽기 + GPU 버퍼 생성·삭제가 반복
//   지금: 처음 한 번만 읽어 GPU 에 올리고 모든 몬스터가 같은 VAO 를 쓴다 (프로그램 끝까지 유지)
// [11/24] 몬스터 종류별 모델 4개 (선정팩 2단계). 종류마다 칸이 하나씩, 그 종류가 처음 나올 때 한 번만 읽는다
//   Melee → monster_melee.obj (근접 집게), Ranged → monster_ranged.obj (호버 포탑),
//   HeavyMelee → monster_heavy.obj (중장갑 방패), Dash → monster_dash.obj (돌진 쐐기)
//   색: 평소에는 모델 재질색(monster_*.materials.json), 피격·돌진 경고 때만 전체 단색 (SetColor 는 재질 파일이 없을 때 쓰임)
// =============================================================================
namespace
{
    struct SharedMonsterMesh
    {
        bool    tried = false;
        GLuint  shaderProgram = 0; // 조회 위치 캐시용. 프로그램은 SceneRenderer가 소유한다.
        GLuint  vao = 0, positionVbo = 0, normalVbo = 0, ebo = 0;
        GLsizei indexCount = 0;
        std::vector<MaterialRange> materials;      // [11/24] monster_*.materials.json 부품별 색
        GLint   modelLoc = -1, viewLoc = -1, projLoc = -1, lightPosLoc = -1,
                lightColorLoc = -1, viewPosLoc = -1, objColorLoc = -1, alphaLoc = -1;
    };

    constexpr int MONSTER_MESH_COUNT = 4;          // MonsterType 개수 (Melee, Ranged, HeavyMelee, Dash 순서)
    const char* const MONSTER_MESH_FILES[MONSTER_MESH_COUNT] =
    {
        "monster_melee.obj",     // MonsterType::Melee
        "monster_ranged.obj",    // MonsterType::Ranged
        "monster_heavy.obj",     // MonsterType::HeavyMelee
        "monster_dash.obj",      // MonsterType::Dash
    };

    SharedMonsterMesh g_monsterMeshes[MONSTER_MESH_COUNT];   // [11/30] 함수 밖으로: 종료 때 ReleaseMonsterMeshes 가 지운다

    const SharedMonsterMesh& GetSharedMonsterMesh(std::uint8_t type, GLuint shaderProgramID = 0)
    {
        SharedMonsterMesh* meshes = g_monsterMeshes;
        const int slot = (type < MONSTER_MESH_COUNT) ? type : 0;   // 모르는 종류는 근접 모델로
        SharedMonsterMesh& mesh = meshes[slot];
        if (!mesh.tried)
        {
            mesh.tried = true;

            Model model{};
            read_obj_file(MONSTER_MESH_FILES[slot], &model);
            if (!model.normals || model.normal_count == 0) {
                std::cerr << "ERROR: Monster model normals are not loaded!\n";
            }
            else {
                InitBuffers(mesh.vao, mesh.positionVbo, mesh.normalVbo, mesh.ebo,
                    model.vertices, model.normals, model.faces,
                    model.vertex_count, model.face_count, model.normal_count);
                mesh.indexCount = static_cast<GLsizei>(model.face_count * 3);
                LoadMaterialRanges(MONSTER_MESH_FILES[slot], mesh.indexCount, mesh.materials);   // [11/24]
            }
            if (model.vertices) free(model.vertices);     // GPU 에 올렸으니 CPU 쪽 정점은 필요 없음
            if (model.normals)  free(model.normals);
            if (model.faces)    free(model.faces);

        }

        if (shaderProgramID != 0 && mesh.shaderProgram != shaderProgramID)
        {
            mesh.lightPosLoc = glGetUniformLocation(shaderProgramID, "lightPos");
            mesh.lightColorLoc = glGetUniformLocation(shaderProgramID, "lightColor");
            mesh.modelLoc = glGetUniformLocation(shaderProgramID, "model");
            mesh.viewLoc = glGetUniformLocation(shaderProgramID, "view");
            mesh.projLoc = glGetUniformLocation(shaderProgramID, "projection");
            mesh.viewPosLoc = glGetUniformLocation(shaderProgramID, "viewPos");
            mesh.objColorLoc = glGetUniformLocation(shaderProgramID, "objectColor");
            mesh.alphaLoc = glGetUniformLocation(shaderProgramID, "alpha");
            mesh.shaderProgram = shaderProgramID;
        }
        return mesh;
    }
}

// [11/30] 창을 닫을 때 (GL 컨텍스트가 살아 있을 때) 공유 메시의 GPU 버퍼를 지운다
void ReleaseMonsterMeshes()
{
    for (SharedMonsterMesh& mesh : g_monsterMeshes) {
        if (mesh.vao) glDeleteVertexArrays(1, &mesh.vao);
        const GLuint buffers[] = { mesh.positionVbo, mesh.normalVbo, mesh.ebo };
        glDeleteBuffers(3, buffers);       // 0 은 무시된다
        mesh = SharedMonsterMesh{};        // tried 도 false 로 (다시 쓰면 새로 읽음)
    }
}

Monster::Monster(const MonsterPose& pose)
    : m_type(pose.type),
      m_lastServerTick(pose.serverTick),
      m_dashPhase(pose.dashPhase),
      m_renderPos(pose.pos[0], pose.pos[1], pose.pos[2]),
      m_renderYawDeg(pose.yaw)
{
    interp::Snap s;                       // [11/17] 생성 시점 위치가 첫 값
    s.tick = pose.serverTick;
    s.pos = { pose.pos[0], pose.pos[1], pose.pos[2] };
    s.yawDeg = pose.yaw;
    m_poses.Push(s);

    SetColor();
    UseMeshForType();                     // [11/24] 종류에 맞는 공유 메시 (그 종류의 첫 몬스터 때만 실제로 읽음)
}

// [11/24] 지금 종류(m_type)의 공유 메시를 쓴다. 생성 때와, 서버가 알려 준 종류가 바뀌었을 때
void Monster::UseMeshForType()
{
    const SharedMonsterMesh& mesh = GetSharedMonsterMesh(m_type);
    m_vao = mesh.vao;
    m_indexCount = mesh.indexCount;
    m_materials = &mesh.materials;
}

Monster::~Monster()
{
    // [11/17] 공유 메시라 GPU 버퍼·모델을 지우지 않는다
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

void Monster::Draw(GLuint shaderProgramID, const CameraMain& camera,
        const glm::vec3& lightPos, const glm::vec3& lightColor) const
{
    if (m_indexCount == 0)
        return;

    const SharedMonsterMesh& mesh = GetSharedMonsterMesh(m_type, shaderProgramID);

    const glm::mat4 modelMat =
        glm::translate(glm::mat4{ 1.0f }, m_renderPos) *
        glm::rotate(glm::mat4{ 1.0f }, glm::radians(m_renderYawDeg),
            glm::vec3{ 0.0f, 1.0f, 0.0f })* glm::scale(glm::mat4{ 1.0f }, glm::vec3{ 1.5f });

    glUseProgram(shaderProgramID);
    glBindVertexArray(m_vao);

    glUniform3fv(mesh.lightPosLoc, 1, glm::value_ptr(lightPos));
    glUniform3fv(mesh.lightColorLoc, 1, glm::value_ptr(lightColor));

    glUniformMatrix4fv(mesh.modelLoc, 1, GL_FALSE, glm::value_ptr(modelMat));
    glUniformMatrix4fv(mesh.viewLoc, 1, GL_FALSE, glm::value_ptr(camera.GetViewMatrix()));
    glUniformMatrix4fv(mesh.projLoc, 1, GL_FALSE, glm::value_ptr(camera.GetProjectionMatrix()));

    const glm::vec3& cameraPos = camera.GetEye();

    glUniform3fv(mesh.viewPosLoc, 1, glm::value_ptr(cameraPos));
    // [11/15] 맞은 직후 잠깐 빨간색
    const glm::vec3 hitColor{ 1.0f, 0.15f, 0.15f };
    const bool dashWarning = m_dashPhase == DashPhase::Windup || m_dashPhase == DashPhase::Dashing;
    const bool flashing = !dashWarning && m_flashUntilMs != 0 && m_nowMs < m_flashUntilMs;
    glUniform1f(mesh.alphaLoc, uAlpha);

    // [11/24] 평소에는 모델 재질색. 피격(빨강)·돌진 경고(주황)는 알아보기 쉽게 몬스터 전체를 한 색으로
    if (!flashing && !dashWarning && m_materials && !m_materials->empty()) {
        DrawMaterialRanges(*m_materials, mesh.objColorLoc);
    }
    else {
        glUniform3fv(mesh.objColorLoc, 1, glm::value_ptr(flashing ? hitColor : uColor));
        glDrawElements(GL_TRIANGLES, m_indexCount, GL_UNSIGNED_INT, nullptr);
    }
    glBindVertexArray(0);
}

bool Monster::ApplyPose(const MonsterPose& pose)
{
    if (pose.serverTick <= m_lastServerTick)
        return false;

    m_lastServerTick = pose.serverTick;
    if (m_type != pose.type || m_dashPhase != pose.dashPhase)
    {
        const bool typeChanged = (m_type != pose.type);
        m_type = pose.type;
        m_dashPhase = pose.dashPhase;
        SetColor();
        if (typeChanged)
            UseMeshForType();             // [11/24] 종류가 바뀌면 모델(VAO·indexCount)도 같이
    }
    interp::Snap s;                       // [11/17]
    s.tick = pose.serverTick;
    s.pos = { pose.pos[0], pose.pos[1], pose.pos[2] };
    s.yawDeg = pose.yaw;
    m_poses.Push(s);

    return true;
}

void Monster::Interpolate(double renderTick, std::uint64_t nowMs)
{
    m_nowMs = nowMs;

    // [11/17] 서버 틱 기준: renderTick 을 감싸는 두 상태 사이를 보간 (예전: 받은 시각 기준 prev→latest)
    std::array<float, 3> pos{ m_renderPos.x, m_renderPos.y, m_renderPos.z };
    float yaw = m_renderYawDeg;
    m_poses.Sample(renderTick, pos, yaw);
    m_renderPos = glm::vec3(pos[0], pos[1], pos[2]);
    m_renderYawDeg = yaw;
}