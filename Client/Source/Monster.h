#pragma once

#include <cstdint>
#include <string>
#include <vector>
#include <gl/glew.h>
#include <gl/glm/glm.hpp>

#include "Game/GameTypes.h"
#include "SnapshotBuffer.h"     // [11/17] 서버 틱 기준 보간

struct Model; // MyStruct.h에 정의된 타입
struct MaterialRange;   // [11/24] MyStruct.h

void ReleaseMonsterMeshes();   // [11/30] 몬스터 공유 메시 해제 (창 닫을 때)

class Monster
{
public:
    // [11/17] 모델·GPU 버퍼는 모든 몬스터가 같이 쓴다 (처음 만들 때 한 번만 읽음)
    // [11/24] 종류별 4개: monster_melee / monster_ranged / monster_heavy / monster_dash.obj
    explicit Monster(const MonsterPose& pose);
    ~Monster();

    Monster(const Monster&) = delete;
    Monster& operator=(const Monster&) = delete;

    std::uint8_t GetType() const { return m_type; }
    std::uint32_t GetLastServerTick() const { return m_lastServerTick; }
    glm::vec3 GetLatestPosition() const { const auto& p = m_poses.Newest().pos; return glm::vec3(p[0], p[1], p[2]); }
    const glm::vec3& GetRenderPosition() const { return m_renderPos; }   // [11/15] 보간된 화면 위치 (포탄 연출·포탑 조준용)
    float GetLatestYaw() const { return m_poses.Newest().yawDeg; }

    bool ApplyPose(const MonsterPose& pose);

    // [11/15] 전투 표시: 서버가 알려 준 남은 HP, 맞으면 잠깐 빨갛게
    void  SetHp(float hp) { m_hp = hp; }
    float GetHp() const { return m_hp; }
    void  Flash(std::uint64_t untilMs) { m_flashUntilMs = untilMs; }
    // [11/17] renderTick = 화면에 그릴 서버 시점 (ClientWorld 의 ServerClock), nowMs = 깜빡임 판단용 (GetTickCount64)
    void Interpolate(double renderTick, std::uint64_t nowMs);
    void Draw(std::string camera) const;

private:
    void SetColor();
    void UseMeshForType();                // [11/24] m_type 에 맞는 공유 메시의 VAO·indexCount·uniform 위치

    std::uint8_t m_type;
    std::uint32_t m_lastServerTick;
    DashPhase m_dashPhase;

    interp::SnapshotBuffer m_poses;       // [11/17] 최근 상태 8개 (예전 prev·latest 2개 대신)
    glm::vec3 m_renderPos{ 0.0f };
    float m_renderYawDeg = 0.0f;

    GLuint m_vao = 0;                     // [11/17] 공유 메시의 VAO (이 몬스터가 지우지 않음)
    GLsizei m_indexCount = 0;
    const std::vector<MaterialRange>* m_materials = nullptr;   // [11/24] 공유 메시의 재질색 (이 몬스터가 지우지 않음)

    GLint uModelLoc = -1;
    GLint uViewLoc = -1;
    GLint uProjLoc = -1;
    GLint uLightPosLoc = -1;
    GLint uLightColorLoc = -1;
    GLint uViewPosLoc = -1;
    GLint uObjColorLoc = -1;
    GLint uAlphaLoc = -1;

    glm::vec3 uColor{ 1.0f, 1.0f, 0.0f };
    float uAlpha = 1.0f;

    float m_hp = 0.0f;                    // 0 = 아직 맞은 적 없음 (서버 최대 HP 를 모름)
    std::uint64_t m_flashUntilMs = 0;     // 이 시각까지 피격 색으로 그림
    std::uint64_t m_nowMs = 0;            // 마지막 Interpolate 시각 (Draw 에서 깜빡임 판단용)
};