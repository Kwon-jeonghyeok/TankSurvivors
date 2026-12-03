#include <algorithm>
#include <cmath>

#include "Game/GameTypes.h"
#include "MovementSystem.h"
#include "Tank.h"
#include "Game/Terrain.h"
#include "Cage.h"

namespace
{
    // 일반 이동과 대시에서 같은 탱크 충돌 크기를 사용한다.
    constexpr float TANK_WIDTH = Tank::COLLISION_WIDTH;
    constexpr float TANK_DEPTH = Tank::COLLISION_DEPTH;
}

void MovementSystem::Update(std::vector<Tank>& tanks, const Terrain& terrain,
    const CageState* cage, float deltaSeconds)
{
    if (deltaSeconds <= 0.0f)
        return;

    for (Tank& tank : tanks)
    {
        if (!tank.IsAlive())
        {
            if (tank.IsDashing())
                EndDash(tank);
        }
        else
        {
            MoveTank(tank, terrain, cage, deltaSeconds);
            UpdateDash(tank, deltaSeconds);
        }
        // 이 틱의 이동을 제한한 뒤 시간을 줄여 짧은 빙결도 무시되지 않게 한다.
        tank.SetFreezeDuration(tank.GetFreezeDuration() - deltaSeconds);
    }
}

void MovementSystem::UpdateDash(Tank& tank, float deltaSeconds)
{
    TankDashState& dash = tank.GetDashState();

    if (dash.active || dash.charges == tank.GetMaxDashCharges()) // Dash 풀차징
    {
        return;
    }
    
    dash.cooldownRemainingSeconds -= deltaSeconds;

    // 쿨 돌면 -> 충전 + 쿨 타임 재설정
    if (dash.cooldownRemainingSeconds <= 0.0f)
    {
        ++dash.charges;
        dash.cooldownRemainingSeconds = DASH_COOLDOWN_SECONDS[tank.GetDashLevel()];
    }
}

bool MovementSystem::TryStartDash(Tank& tank)
{
    TankDashState& dash = tank.GetDashState();
    if (!tank.IsAlive() || tank.IsFrozen() || tank.GetDashLevel() == 0 || dash.charges <= 0 ||
        dash.active /*|| dash.cooldownRemainingSeconds > 0.0f*/)
    {
        return false;
    }

    // 초기 방향 규칙은 탱크 전방이다. 대시 도중 방향은 바꾸지 않는다.
    constexpr float DEG_TO_RAD = 3.14159265f / 180.0f;
    const float yawRadians = tank.GetState().yaw * DEG_TO_RAD;
    dash.directionXZ = { std::sin(yawRadians), std::cos(yawRadians) };
    dash.distanceRemaining = DASH_DISTANCE;
    dash.active = true;
    --dash.charges;
    tank.SetForwardSpeed(0.0f);
    return true;
}

bool MovementSystem::TryStartJump(Tank& tank)
{
    if (!tank.IsGrounded() || tank.IsDashing() || tank.IsFrozen())
        return false;

    constexpr float JUMP_SPEED = 20.0f;
    tank.SetVerticalSpeed(JUMP_SPEED);
    tank.SetGrounded(false);
    return true;
}

void MovementSystem::MoveDash(Tank& tank, const Terrain& terrain, const CageState* cage, float deltaSeconds)
{
    constexpr float COLLISION_SAMPLE_STEP = Terrain::BLOCK_SIZE * 0.25f;

    TankDashState& dash = tank.GetDashState();
    auto& pos = tank.GetState().pos;
    const auto start = pos;
    const float step = std::min(DASH_SPEED * deltaSeconds, dash.distanceRemaining);
    const int sampleCount = std::max(
        1, static_cast<int>(std::ceil(step / COLLISION_SAMPLE_STEP)));
    float traveled = 0.0f;
    bool blocked = false;

    for (int i = 1; i <= sampleCount; ++i)
    {
        const float distance = step * (static_cast<float>(i) / sampleCount);
        const float nextX = start[0] + dash.directionXZ[0] * distance;
        const float nextZ = start[2] + dash.directionXZ[1] * distance;
        if (IsBlockedByCage(tank, cage, nextX, nextZ) ||
            terrain.CheckCollision(nextX, nextZ, start[1], TANK_WIDTH, TANK_DEPTH))
        {
            blocked = true;
            break;
        }

        pos[0] = nextX;
        pos[2] = nextZ;
        traveled = distance;
    }

    dash.distanceRemaining = std::max(0.0f, dash.distanceRemaining - traveled);
    if (blocked || dash.distanceRemaining <= 0.0f)
        EndDash(tank);
}

void MovementSystem::EndDash(Tank& tank)
{
    TankDashState& dash = tank.GetDashState();
    dash.active = false;
    dash.distanceRemaining = 0.0f;
    dash.cooldownRemainingSeconds = DASH_COOLDOWN_SECONDS[tank.GetDashLevel()];
}

void MovementSystem::MoveTank(Tank& tank, const Terrain& terrain, const CageState* cage, float deltaSeconds)
{
    constexpr float CLIENT_REFERENCE_HZ = 60.0f;
    constexpr float ACCELERATION = 1.0f * CLIENT_REFERENCE_HZ;
    constexpr float DECELERATION = 1.0f * CLIENT_REFERENCE_HZ;
    constexpr float GRAVITY = -1.0f * CLIENT_REFERENCE_HZ;

    constexpr float TURN_RADIUS = 0.15f;
    constexpr float DEG_TO_RAD = 3.14159265f / 180.0f;
    constexpr float HALF_MAP_WIDTH = Terrain::MAP_SIZE * Terrain::BLOCK_SIZE * 0.5f;

    PlayerState& state = tank.GetState();
    const std::uint8_t input = tank.GetInputBits();

    const bool frozen = tank.IsFrozen();
    if (frozen)
    {
        tank.SetForwardSpeed(0.0f);
        if (tank.IsDashing())
            EndDash(tank);
    }
    const bool wasDashing = tank.IsDashing();
    if (wasDashing)
        MoveDash(tank, terrain, cage, deltaSeconds);
    else if (!frozen)
    {
        // 1. W/S 입력으로 목표 속도를 정하고 가속·감속한다.
        const bool forward = (input & INPUT_FORWARD) != 0;
        const bool backward = (input & INPUT_BACKWARD) != 0;
        const int moveDirection = static_cast<int>(forward) - static_cast<int>(backward);
        const float targetSpeed = moveDirection * tank.GetMaxMoveSpeed() * tank.StarSpeedBoost();   //[11/21] 무적돌진 아이템 적용시 최대 이동속도 배수.

        const float rate = (moveDirection == 0) ? DECELERATION * tank.StarSpeedBoost() : ACCELERATION * tank.StarSpeedBoost();
        const float maxSpeedChange = rate * deltaSeconds * tank.StarSpeedBoost();
        float speed = tank.GetForwardSpeed();
        speed += std::clamp(targetSpeed - speed, -maxSpeedChange, maxSpeedChange);
        tank.SetForwardSpeed(speed);

        // 2. 틱 시작 시점의 방향으로 이동 후보를 계산한다. yaw 0도는 +Z다.
        const float yawRadians = state.yaw * DEG_TO_RAD;
        const float distance = speed * deltaSeconds;
        const float nextX = state.pos[0] + std::sin(yawRadians) * distance;
        const float nextZ = state.pos[2] + std::cos(yawRadians) * distance;

        // 3. X와 Z를 각각 검사해 한쪽이 막혀도 다른 쪽으로 이동할 수 있게 한다.
        if (nextX >= -HALF_MAP_WIDTH && nextX < HALF_MAP_WIDTH &&
            !IsBlockedByCage(tank, cage, nextX, state.pos[2]) &&
            !terrain.CheckCollision(nextX, state.pos[2], state.pos[1],
                TANK_WIDTH, TANK_DEPTH))
        {
            state.pos[0] = nextX;
        }

        if (nextZ >= -HALF_MAP_WIDTH && nextZ < HALF_MAP_WIDTH &&
            !IsBlockedByCage(tank, cage, state.pos[0], nextZ) &&
            !terrain.CheckCollision(state.pos[0], nextZ, state.pos[1],
                TANK_WIDTH, TANK_DEPTH))
        {
            state.pos[2] = nextZ;
        }

        // 4. 기존 클라이언트처럼 A는 양의 회전, D는 음의 회전을 적용한다.
        const bool left = (input & INPUT_LEFT) != 0;
        const bool right = (input & INPUT_RIGHT) != 0;
        const int turnDirection = static_cast<int>(left) - static_cast<int>(right);

        state.yaw += turnDirection * (speed / TURN_RADIUS) * deltaSeconds * tank.StarTurnBoost();          //속도 통제를 위한 무적돌진 회전 배수.
        state.yaw = std::fmod(state.yaw, 360.0f);
        if (state.yaw < 0.0f)
            state.yaw += 360.0f;
    }

    // Start a jump on the press, once per held key.
    const bool jumpDown = (input & INPUT_JUMP) != 0;
    const bool jumpPressed = jumpDown && !tank.WasJumpDown();
    tank.SetJumpDown(jumpDown);
    if (jumpPressed && !wasDashing && !frozen)
        TryStartJump(tank);

    // 빙결 중에는 공중에서도 위치를 고정한다. 해제 후 기존 수직 속도로 운동을 재개한다.
    if (frozen)
        return;

    // 5. 이동 후 지형 높이를 기준으로 중력과 착지를 처리한다.
    float verticalSpeed = tank.GetVerticalSpeed() + GRAVITY * deltaSeconds;
    const float nextY = state.pos[1] + verticalSpeed * deltaSeconds;
    const float groundY = terrain.GetHeight(state.pos[0], state.pos[2]);
    const bool landed = nextY <= groundY;

    state.pos[1] = landed ? groundY : nextY;
    tank.SetVerticalSpeed(landed ? 0.0f : verticalSpeed);
    tank.SetGrounded(landed);
}

bool MovementSystem::IsBlockedByCage(const Tank& tank, const CageState* cage, float x, float z) const
{
    if (cage == nullptr || cage->cageId == 0 || cage->remainingSeconds <= 0.0f ||
        cage->targetPlayerId != tank.GetPlayerId())
    {
        return false;
    }

    const float halfWidth = cage->size[0] * 0.5f;
    const float halfDepth = cage->size[2] * 0.5f;
    const float tankHalfWidth = TANK_WIDTH * 0.5f;
    const float tankHalfDepth = TANK_DEPTH * 0.5f;
    return x - tankHalfWidth < cage->center[0] - halfWidth ||
        x + tankHalfWidth > cage->center[0] + halfWidth ||
        z - tankHalfDepth < cage->center[2] - halfDepth ||
        z + tankHalfDepth > cage->center[2] + halfDepth;
}
