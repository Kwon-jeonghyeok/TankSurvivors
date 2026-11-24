#pragma once

#include <array>
#include <vector>

class Tank;
class Terrain;
struct CageState;

class MovementSystem
{
public:
    // 테스트하면서 조정할 초기 수치. 거리/속도로 대시 시간이 정해진다.
    static constexpr float DASH_SPEED = 60.0f;
    static constexpr float DASH_DISTANCE = 18.0f;
    // 대시 입력 테스트를 위해 모든 단계의 쿨타임을 0초로 둔다. (테스트 후 삭제 예정)
    static constexpr std::array<float, 3> DASH_COOLDOWN_SECONDS{ 6.0f, 4.0f, 2.0f };

    // 생존, 증강 단계, 충전, 진행 여부와 쿨타임을 확인해 대시를 시작한다.
    bool TryStartDash(Tank& tank);
    // 모든 탱크의 입력을 반영하여 이동 상태를 갱신한다.
    void Update(std::vector<Tank>& tanks, const Terrain& terrain,
        const CageState* cage, float deltaSeconds);
    void UpdateDash(Tank& tank, float deltaSeconds);
    bool TryStartJump(Tank& tank);

private:
    // 대시 경로를 나눠 지형과 경계를 검사하며, 이동을 마치거나 막히면 종료한다.
    void MoveDash(Tank& tank, const Terrain& terrain, const CageState* cage, float deltaSeconds);
    // 사용 종료 상태와 단계별 쿨타임을 기록한다.
    void EndDash(Tank& tank);

    // 탱크 한 대의 이동·회전과 지형 판정을 처리한다.
    void MoveTank(Tank& tank, const Terrain& terrain, const CageState* cage, float deltaSeconds);

    // 감금 대상의 몸통이 XZ 경계를 넘는 후보 위치인지 검사한다. 점프 높이와 관계없이 적용한다.
    bool IsBlockedByCage(const Tank& tank, const CageState* cage, float x, float z) const;
};