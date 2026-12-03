#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

#include "CombatSystem.h"
#include "Codec/Protocol.h"     // EntityType
#include "Monster.h"
#include "Boss.h"
#include "BossSystem.h"
#include "Tank.h"
#include "Game/Terrain.h"

constexpr float ITEM_STAR_RAM_DAMAGE = 30.0f;

namespace
{
    std::uint8_t ToByte(EntityType type) { return static_cast<std::uint8_t>(type); }

    CombatEvent MakeEvent(CombatEventKind kind, EntityType targetType, std::uint32_t tick,
        std::uint32_t sourceId, std::uint32_t targetId, const std::array<float, 3>& pos)
    {
        CombatEvent e;
        e.kind = kind;
        e.targetType = ToByte(targetType);
        e.serverTick = tick;
        e.sourceId = sourceId;
        e.targetId = targetId;
        e.pos[0] = pos[0];
        e.pos[1] = pos[1];
        e.pos[2] = pos[2];
        return e;
    }

    void ApplyTankDamage(Tank& tank, float damage, std::uint32_t sourceId,
        std::uint32_t serverTick, std::vector<CombatEvent>& events,
        std::uint32_t projectileId = 0)
    {
        if (tank.GetStarDuration() > 0) return;     //무적돌진 동안 피해를 입지 않는다.
        tank.SetHp(tank.GetHp() - damage);

        const auto playerId = static_cast<std::uint32_t>(tank.GetPlayerId());
        const auto& pos = tank.GetState().pos;
        CombatEvent hit = MakeEvent(CombatEventKind::PlayerHit, EntityType::Player,
            serverTick, sourceId, playerId, pos);
        hit.projectileId = projectileId;
        hit.value = tank.GetHp();
        events.push_back(hit);

        if (!tank.IsAlive())
        {
            events.push_back(MakeEvent(CombatEventKind::PlayerDead, EntityType::Player,
                serverTick, sourceId, playerId, pos));
        }
    }

    // 선분과 OBB의 충돌 여부를 검사한다.
    // 충돌 시 outHitT는 최초 충돌 지점의 비율이다. 시작점은 0, 끝점은 1.
    bool IntersectSegmentOBB(const std::array<float, 3>& start, const std::array<float, 3>& end,
        const OrientedBox& box,  float& outHitT)
    {
        float enterT = 0.0f;
        float exitT = 1.0f;

        for (int axisIndex = 0; axisIndex < 3; ++axisIndex)
        {
            const auto& axis = box.axes[axisIndex];

            float localStart = 0.0f;
            float localDirection = 0.0f;

            // 박스 중심과 축을 기준으로 선분을 로컬 좌표로 변환한다.
            for (int component = 0; component < 3; ++component)
            {
                localStart += (start[component] - box.center[component]) * axis[component];
                localDirection += (end[component] - start[component]) * axis[component];
            }

            const float halfExtent = box.halfExtents[axisIndex];

            // 이 축으로 이동하지 않는 선분은 처음부터 해당 축 범위 안에 있어야 한다.
            if (localDirection == 0.0f)
            {
                if (localStart < -halfExtent || localStart > halfExtent)
                    return false;

                continue;
            }

            float nearT = (-halfExtent - localStart) / localDirection;
            float farT = (halfExtent - localStart) / localDirection;

            if (nearT > farT)
                std::swap(nearT, farT);

            // 세 축에서 박스 내부에 머무는 공통 구간을 구한다.
            enterT = std::max(enterT, nearT);
            exitT = std::min(exitT, farT);

            if (enterT > exitT)
                return false;
        }

        outHitT = enterT;
        return true;
    }

    // 선분과 구의 최초 교차 지점을 구해 방패 충돌과 같은 비율로 비교한다.
    bool IntersectSegmentSphere(const std::array<float, 3>& start,
        const std::array<float, 3>& end, const std::array<float, 3>& center,
        float radius, float& outHitT)
    {
        float lengthSquared = 0.0f;
        float projection = 0.0f;
        float distanceSquared = 0.0f;
        for (int i = 0; i < 3; ++i)
        {
            const float direction = end[i] - start[i];
            const float offset = start[i] - center[i];
            lengthSquared += direction * direction;
            projection += offset * direction;
            distanceSquared += offset * offset;
        }

        const float outside = distanceSquared - radius * radius;
        if (outside <= 0.0f)
        {
            outHitT = 0.0f;
            return true;
        }
        if (lengthSquared == 0.0f || projection >= 0.0f)
            return false;

        const float discriminant = projection * projection - lengthSquared * outside;
        if (discriminant < 0.0f)
            return false;

        const float hitT = (-projection - std::sqrt(discriminant)) / lengthSquared;
        if (hitT < 0.0f || hitT > 1.0f)
            return false;

        outHitT = hitT;
        return true;
    }

    // 구와 OBB의 겹침 여부를 검사한다.
    bool IntersectSphereOBB(const std::array<float, 3>& center,
        float radius, const OrientedBox& box)
    {
        if (radius < 0.0f)
            return false;

        float distanceSquared = 0.0f;

        for (int axisIndex = 0; axisIndex < 3; ++axisIndex)
        {
            const auto& axis = box.axes[axisIndex];
            float localCenter = 0.0f;

            // 구의 중심을 박스 로컬 좌표로 변환한다.
            for (int component = 0; component < 3; ++component)
            {
                localCenter += (center[component] - box.center[component]) * axis[component];
            }

            const float halfExtent = box.halfExtents[axisIndex];

            // 이 축에서 박스 내부의 가장 가까운 좌표를 구한다.
            const float closest = std::clamp(
                localCenter, -halfExtent, halfExtent);

            const float separation = localCenter - closest;
            distanceSquared += separation * separation;
        }

        return distanceSquared <= radius * radius;
    }
}

bool CombatSystem::SelectTarget(
    const Tank& shooter,
    const std::unordered_map<std::uint32_t, Monster>& monsters,
    const Boss* boss,
    CombatTarget& outTarget) const
{
    const auto& pos = shooter.GetState().pos;
    float bestSquared = FIRE_RANGE * FIRE_RANGE;
    CombatTarget bestTarget{};
    bool found = false;

    for (const auto& [id, monster] : monsters)
    {
        if (!monster.IsAlive())
            continue;

        const auto& targetPos = monster.GetState().pos;
        const float dx = targetPos[0] - pos[0];
        const float dy = targetPos[1] - pos[1];
        const float dz = targetPos[2] - pos[2];
        const float squared = dx * dx + dy * dy + dz * dz;
        if (squared <= bestSquared)
        {
            bestSquared = squared;
            bestTarget = { EntityType::Monster, id };
            found = true;
        }
    }

    if (boss != nullptr && boss->IsAlive() && boss->GetBossId() != 0)
    {
        const auto& targetPos = boss->GetState().pos;
        const float dx = targetPos[0] - pos[0];
        const float dy = targetPos[1] - pos[1];
        const float dz = targetPos[2] - pos[2];
        const float squared = dx * dx + dy * dy + dz * dz;
        if (squared <= bestSquared)
        {
            bestTarget = { EntityType::Boss, boss->GetBossId() };
            found = true;
        }
    }

    if (found)
        outTarget = bestTarget;
    return found;
}

bool CombatSystem::TryGetTargetPosition(const CombatTarget& target,
    const std::unordered_map<std::uint32_t, Monster>& monsters,
    const Boss* boss, std::array<float, 3>& outPosition) const
{
    if (target.id == 0)
        return false;

    switch (target.type)
    {
    case EntityType::Monster:
    {
        const auto it = monsters.find(target.id);
        if (it == monsters.end() || !it->second.IsAlive())
            return false;

        outPosition = it->second.GetState().pos;
        outPosition[1] += MONSTER_CENTER_HEIGHT;
        return true;
    }
    case EntityType::Boss:
        if (boss == nullptr || boss->GetBossId() != target.id || !boss->IsAlive())
            return false;

        outPosition = boss->GetState().pos;
        outPosition[1] += boss->GetSize() * 0.5f;
        return true;
    default:
        return false;
    }
}

bool CombatSystem::TryFire(Tank& shooter,
    const std::unordered_map<std::uint32_t, Monster>& monsters, const Boss* boss,
    std::uint32_t serverTick, std::vector<CombatEvent>& events)
{
    if (!shooter.IsAlive() || shooter.IsFrozen() || shooter.GetFireCooldown() > 0.0f)
        return false;

    CombatTarget target{};
    if (!SelectTarget(shooter, monsters, boss, target))
        return false;

    SpawnPlayerProjectile(shooter, target, serverTick, events);
    const int remainingShots = shooter.GetMultishotLevel();
    if (remainingShots > 0)
    {
        m_pendingBursts.push_back({
            shooter.GetPlayerId(), target, serverTick, remainingShots
        });
    }

    shooter.SetFireCooldown(FIRE_INTERVAL_SECONDS);
    return true;
}

void CombatSystem::SpawnPlayerProjectile(const Tank& shooter, const CombatTarget& target,
    std::uint32_t serverTick, std::vector<CombatEvent>& events)
{
    Projectile shot{};
    shot.projectileId = m_nextProjectileId++;
    shot.ownerPlayerId = shooter.GetPlayerId();
    shot.target = target;
    shot.pos = shooter.GetState().pos;
    shot.pos[1] += MUZZLE_HEIGHT;
    shot.speed = PROJECTILE_SPEED;
    shot.damage = shooter.GetAttackDamage();
    shot.lifeSeconds = PROJECTILE_LIFE;
    m_projectiles.push_back(shot);

    CombatEvent e = MakeEvent(CombatEventKind::Fire, shot.target.type, serverTick,
        static_cast<std::uint32_t>(shot.ownerPlayerId), shot.target.id, shot.pos);
    e.projectileId = shot.projectileId;
    e.value = shot.speed;
    events.push_back(e);
}

void CombatSystem::UpdatePendingBursts(const std::vector<Tank>& tanks,
    const std::unordered_map<std::uint32_t, Monster>& monsters, const Boss* boss,
    std::uint32_t serverTick, std::vector<CombatEvent>& events)
{
    constexpr std::uint32_t BURST_SHOT_INTERVAL_TICKS = 2;

    for (auto it = m_pendingBursts.begin(); it != m_pendingBursts.end();)
    {
        std::array<float, 3> targetPos{};
        const bool targetExists = TryGetTargetPosition(it->target, monsters, boss, targetPos);
        const auto shooter = std::find_if(tanks.begin(), tanks.end(), [&](const Tank& tank)
        {
            return tank.GetPlayerId() == it->playerId;
        });

        if (!targetExists || shooter == tanks.end() || !shooter->IsAlive() || shooter->IsFrozen())
        {
            it = m_pendingBursts.erase(it);
            continue;
        }

        if (serverTick - it->lastFireTick < BURST_SHOT_INTERVAL_TICKS)
        {
            ++it;
            continue;
        }

        SpawnPlayerProjectile(*shooter, it->target, serverTick, events);
        --it->remainingShots;
        if (it->remainingShots == 0)
        {
            it = m_pendingBursts.erase(it);
        }
        else
        {
            it->lastFireTick = serverTick;
            ++it;
        }
    }
}

void CombatSystem::Update(std::vector<Tank>& tanks,
    std::unordered_map<std::uint32_t, Monster>& monsters,
    Boss* boss,
    const Terrain& terrain,
    float deltaSeconds, std::uint32_t serverTick,
    std::vector<CombatEvent>& events)
{
    if (deltaSeconds <= 0.0f)
        return;

    for (Tank& tank : tanks)
    {
        if (tank.GetFireCooldown() > 0.0f)
            tank.SetFireCooldown(tank.GetFireCooldown() - deltaSeconds*tank.StarReloadBoost());
        if (tank.GetStarDuration() > 0.0f)                                  //11/20
        {
            StarRamming(monsters,tank,serverTick,events);
        }
    }

    ResolveHits(monsters, boss, deltaSeconds, serverTick, events);
    UpdateShieldPoses(tanks, serverTick);
    UpdateRangedBullets(tanks, terrain, deltaSeconds, serverTick, events);
    ResolveDashHits(tanks, monsters, terrain, serverTick, events);
    UpdateMonsterAttacks(tanks, monsters, deltaSeconds, serverTick, events);
    UpdateBossAttack(boss, tanks, serverTick, events);
    UpdatePendingBursts(tanks, monsters, boss, serverTick, events);

    // 이번 틱의 공격으로 소유자가 죽은 방패는 접촉 피해와 송신 대상에서 제거한다.
    m_shields.erase(std::remove_if(m_shields.begin(), m_shields.end(),
        [&](const ShieldState& shield)
        {
            const auto owner = std::find_if(tanks.begin(), tanks.end(), [&](const Tank& tank)
            {
                return static_cast<std::uint32_t>(tank.GetPlayerId()) == shield.pose.ownerPlayerId;
            });
            return owner == tanks.end() || !owner->IsAlive();
        }), m_shields.end());
    ResolveShieldHits(monsters, boss, serverTick, events);
}

void CombatSystem::UpdateShieldPoses(const std::vector<Tank>& tanks, std::uint32_t serverTick)
{
    constexpr float TWO_PI = 6.28318530718f;
    constexpr float RAD_TO_DEG = 360.0f / TWO_PI;
    constexpr std::uint32_t SHIELD_REVOLUTION_TICKS = 2 * GAME_TICK_HZ;
    constexpr float SHIELD_ORBIT_RADIUS = 3.9f;
    constexpr float SHIELD_CENTER_HEIGHT = 0.65f;

    // shield.obj의 로컬 경계와 클라이언트 표시 배율을 기준으로 박스 크기를 정한다.
    constexpr float SHIELD_MODEL_SCALE = 3.3f;
    constexpr float SHIELD_COLLISION_SCALE = 1.2f; // 충돌 범위의 폭과 높이를 모델 경계보다 20% 크게 잡는다.
    constexpr float SHIELD_HALF_WIDTH = 0.3f * SHIELD_MODEL_SCALE * SHIELD_COLLISION_SCALE;
    constexpr float SHIELD_HALF_HEIGHT = 0.155f * SHIELD_MODEL_SCALE * SHIELD_COLLISION_SCALE;
    constexpr float SHIELD_HALF_DEPTH = 0.375f;
    constexpr float SHIELD_BOX_OFFSET_Z = -0.0125f * SHIELD_MODEL_SCALE;

    // 서버 틱으로 기준 각도를 정해 방패 수가 달라져도 회전 속도를 유지한다.
    const float baseAngle = TWO_PI *
        static_cast<float>(serverTick % SHIELD_REVOLUTION_TICKS) / SHIELD_REVOLUTION_TICKS;

    m_shields.clear();

    for (const Tank& tank : tanks)
    {
        const int level = tank.GetShieldLevel();
        if (!tank.IsAlive() || level == 0)
            continue;

        const int shieldCount = level + 1;
        const float angleStep = TWO_PI / shieldCount;
        const auto& tankPos = tank.GetState().pos;

        // 원 한 바퀴를 방패 수로 나눠 탱크 주위에 등간격으로 배치한다.
        for (int i = 0; i < shieldCount && m_shields.size() < GAME_MAX_SHIELDS; ++i)
        {
            const float angle = baseAngle + angleStep * i;
            const float outwardX = std::cos(angle);
            const float outwardZ = std::sin(angle);

            // 방패의 앞면이 탱크 중심에서 바깥쪽을 향하도록 회전한다.
            float yaw = std::atan2(outwardX, outwardZ) * RAD_TO_DEG;
            if (yaw < 0.0f)
                yaw += 360.0f;

            ShieldState& state = m_shields.emplace_back();
            ShieldPose& shield = state.pose;
            shield.ownerPlayerId = static_cast<std::uint32_t>(tank.GetPlayerId());
            shield.shieldIndex = static_cast<std::uint8_t>(i);
            shield.pos[0] = tankPos[0] + SHIELD_ORBIT_RADIUS * outwardX;
            shield.pos[1] = tankPos[1] + SHIELD_CENTER_HEIGHT;
            shield.pos[2] = tankPos[2] + SHIELD_ORBIT_RADIUS * outwardZ;
            shield.yaw = yaw;

            // +Y축 회전이 적용된 로컬 축과 모델 중심의 오프셋을 반영한다.
            OrientedBox& box = state.collisionBox;
            box.axes[0] = { outwardZ, 0.0f, -outwardX };
            box.axes[1] = { 0.0f, 1.0f, 0.0f };
            box.axes[2] = { outwardX, 0.0f, outwardZ };
            box.center = {
                shield.pos[0] + box.axes[2][0] * SHIELD_BOX_OFFSET_Z,
                shield.pos[1],
                shield.pos[2] + box.axes[2][2] * SHIELD_BOX_OFFSET_Z
            };
            box.halfExtents = { SHIELD_HALF_WIDTH, SHIELD_HALF_HEIGHT, SHIELD_HALF_DEPTH };
        }
    }
}

void CombatSystem::ResolveShieldHits(
    std::unordered_map<std::uint32_t, Monster>& monsters, Boss* boss,
    std::uint32_t serverTick, std::vector<CombatEvent>& events)
{
    // 간격이 지난 기록은 지워 사라진 몬스터의 타격 기록이 계속 쌓이지 않게 한다.
    for (auto it = m_shieldLastHitTicks.begin(); it != m_shieldLastHitTicks.end();)
    {
        if (serverTick - it->second >= SHIELD_HIT_INTERVAL_TICKS)
            it = m_shieldLastHitTicks.erase(it);
        else
            ++it;
    }

    for (const ShieldState& shield : m_shields)
    {
        for (auto& entry : monsters)
        {
            Monster& monster = entry.second;
            if (!monster.IsAlive())
                continue;

            MonsterState& state = monster.GetState();
            const ShieldHitKey hitKey{
                shield.pose.ownerPlayerId, EntityType::Monster, state.monsterId
            };
            if (m_shieldLastHitTicks.find(hitKey) != m_shieldLastHitTicks.end())
                continue;

            // 기존 몸통 중심 높이와 충돌 폭/깊이를 이용해 몬스터를 구로 근사한다.
            const MonsterConfig& config = monster.GetConfig();
            std::array<float, 3> center = state.pos;
            center[1] += MONSTER_CENTER_HEIGHT;
            const float radius = std::max(config.collisionWidth, config.collisionDepth) * 0.5f;
            if (!IntersectSphereOBB(center, radius, shield.collisionBox))
                continue;

            const bool killed = ApplyDamage(monster, SHIELD_DAMAGE);
            m_shieldLastHitTicks.insert_or_assign(hitKey, serverTick);

            CombatEvent hit = MakeEvent(
                CombatEventKind::MonsterHit, EntityType::Monster, serverTick,
                shield.pose.ownerPlayerId, state.monsterId, center);
            hit.value = state.hp;
            events.push_back(hit);

            if (killed)
            {
                events.push_back(MakeEvent(
                    CombatEventKind::MonsterKill, EntityType::Monster, serverTick,
                    shield.pose.ownerPlayerId, state.monsterId, state.pos));
            }
        }

        if (boss == nullptr || !boss->IsAlive())
            continue;

        const ShieldHitKey hitKey{
            shield.pose.ownerPlayerId, EntityType::Boss, boss->GetBossId()
        };
        if (m_shieldLastHitTicks.find(hitKey) != m_shieldLastHitTicks.end())
            continue;

        std::array<float, 3> center = boss->GetState().pos;
        center[1] += boss->GetSize() * 0.5f;
        const float radius = (std::max)(boss->GetCollisionWidth(), boss->GetCollisionDepth()) * 0.5f;
        if (!IntersectSphereOBB(center, radius, shield.collisionBox))
            continue;

        ApplyDamage(*boss, SHIELD_DAMAGE);
        m_shieldLastHitTicks.insert_or_assign(hitKey, serverTick);
        // 변경된 보스 HP는 틱 끝에 ServerWorld가 알린다.
    }
}

void CombatSystem::ResolveHits(std::unordered_map<std::uint32_t, Monster>& monsters,
    Boss* boss, float deltaSeconds,
    std::uint32_t serverTick, std::vector<CombatEvent>& events)
{
    for (auto it = m_projectiles.begin(); it != m_projectiles.end();)
    {
        Projectile& shot = *it;
        shot.lifeSeconds -= deltaSeconds;
        std::array<float, 3> targetPos{};
        const bool targetExists = TryGetTargetPosition(shot.target, monsters, boss, targetPos);

        if (!targetExists || shot.lifeSeconds <= 0.0f)
        {
            CombatEvent e = MakeEvent(CombatEventKind::Despawn, EntityType::Projectile, serverTick,
                static_cast<std::uint32_t>(shot.ownerPlayerId), shot.projectileId, shot.pos);
            e.projectileId = shot.projectileId;
            events.push_back(e);
            it = m_projectiles.erase(it);
            continue;
        }

        const float dx = targetPos[0] - shot.pos[0];
        const float dy = targetPos[1] - shot.pos[1];
        const float dz = targetPos[2] - shot.pos[2];
        const float dist = std::sqrt(dx * dx + dy * dy + dz * dz);
        const float step = shot.speed * deltaSeconds;
        float hitRadius = HIT_RADIUS;
        if (shot.target.type == EntityType::Boss)
            hitRadius = (std::max)(HIT_RADIUS,
                (std::max)(boss->GetCollisionWidth(), boss->GetCollisionDepth()) * 0.5f);

        if (dist <= hitRadius + step)
        {
            if (shot.target.type == EntityType::Monster)
            {
                shot.pos = targetPos;
                Monster& monster = monsters.find(shot.target.id)->second;
                const bool killed = ApplyDamage(monster, shot.damage);

                CombatEvent hit = MakeEvent(CombatEventKind::MonsterHit, shot.target.type, serverTick,
                    static_cast<std::uint32_t>(shot.ownerPlayerId), shot.target.id, shot.pos);
                hit.projectileId = shot.projectileId;
                hit.value = monster.GetState().hp;
                events.push_back(hit);

                if (killed)
                {
                    events.push_back(MakeEvent(CombatEventKind::MonsterKill, shot.target.type, serverTick,
                        static_cast<std::uint32_t>(shot.ownerPlayerId), shot.target.id, monster.GetState().pos));
                }
            }
            else if (shot.target.type == EntityType::Boss)
            {
                // 크기가 커져도 중심으로 순간이동하지 않고 몸통 경계에서 멈춘다.
                if (dist > 0.0f)
                {
                    const float impactStep = (std::min)(step, (std::max)(0.0f, dist - hitRadius));
                    shot.pos[0] += dx / dist * impactStep;
                    shot.pos[1] += dy / dist * impactStep;
                    shot.pos[2] += dz / dist * impactStep;
                }
                ApplyDamage(*boss, shot.damage);

                // 보스 HP는 틱 끝에 알리고, 명중한 포탄은 기존 사건으로 정리한다.
                CombatEvent e = MakeEvent(CombatEventKind::Despawn, EntityType::Projectile, serverTick,
                    static_cast<std::uint32_t>(shot.ownerPlayerId), shot.projectileId, shot.pos);
                e.projectileId = shot.projectileId;
                events.push_back(e);
            }
            it = m_projectiles.erase(it);
            continue;
        }

        shot.pos[0] += dx / dist * step;
        shot.pos[1] += dy / dist * step;
        shot.pos[2] += dz / dist * step;
        ++it;
    }
}

bool CombatSystem::ApplyDamage(Monster& monster, float damage)
{
    MonsterState& state = monster.GetState();
    if (!monster.IsAlive())
        return false;

    state.hp = std::max(0.0f, state.hp - damage);
    if (state.hp <= 0.0f)
    {
        state.behavior = MonsterBehavior::Dead;   // ServerWorld 가 틱 끝에 목록에서 지운다
        return true;
    }
    return false;
}

bool CombatSystem::ApplyDamage(Boss& boss, float damage)
{
    if (!boss.IsAlive())
        return false;

    boss.SetHp(boss.GetHp() - damage);
    return !boss.IsAlive();
}

bool CombatSystem::UpdateHomingDirection(RangedBullet& bullet, const std::vector<Tank>& tanks)
{
    const auto target = std::find_if(tanks.begin(), tanks.end(), [&](const Tank& tank)
    {
        return tank.GetPlayerId() == bullet.targetPlayerId && tank.IsAlive();
    });
    if (target == tanks.end())
        return false;

    const auto& pos = target->GetState().pos;
    constexpr float TANK_CENTER_HEIGHT = 1.0f;
    const float dx = pos[0] - bullet.pos[0];
    const float dy = pos[1] + TANK_CENTER_HEIGHT - bullet.pos[1];
    const float dz = pos[2] - bullet.pos[2];
    const float distanceSquared = dx * dx + dy * dy + dz * dz;
    if (distanceSquared <= 0.000001f)
        return true; // 이미 중심에 있으면 뒤의 공통 충돌 검사에 맡긴다.

    const auto& velocity = bullet.velocity;
    const float speed = std::sqrt(velocity[0] * velocity[0] +
        velocity[1] * velocity[1] + velocity[2] * velocity[2]);
    if (!std::isfinite(speed) || speed <= 0.0f)
        return false;

    const float scale = speed / std::sqrt(distanceSquared);
    bullet.velocity = { dx * scale, dy * scale, dz * scale };
    return true;
}

void CombatSystem::UpdateRangedBullets(std::vector<Tank>& tanks,
    const Terrain& terrain,
    float deltaSeconds, std::uint32_t serverTick,
    std::vector<CombatEvent>& events)
{
    constexpr float TANK_CENTER_HEIGHT = 1.0f;
    constexpr float TANK_HIT_RADIUS = 1.0f;
    constexpr float COLLISION_SAMPLE_STEP = Terrain::BLOCK_SIZE * 0.25f;
    constexpr float HALF_MAP_WIDTH =
        Terrain::MAP_SIZE * Terrain::BLOCK_SIZE * 0.5f;

    for (auto it = m_rangedBullets.begin(); it != m_rangedBullets.end();)
    {
        RangedBullet& bullet = *it;
        if (bullet.type == EnemyBulletType::Ice && !UpdateHomingDirection(bullet, tanks))
        {
            CombatEvent despawn = MakeEvent(CombatEventKind::Despawn, EntityType::Projectile,
                serverTick, bullet.ownerId, bullet.projectileId, bullet.pos);
            despawn.projectileId = bullet.projectileId;
            events.push_back(despawn);
            it = m_rangedBullets.erase(it);
            continue;
        }
        const auto startPos = bullet.pos;
        const auto& velocity = bullet.velocity;

        // 발사 위치 기준으로 최대 사거리까지만 이동한다.
        const float dx = startPos[0] - bullet.spawnPos[0];
        const float dy = startPos[1] - bullet.spawnPos[1];
        const float dz = startPos[2] - bullet.spawnPos[2];
        const float traveled = std::sqrt(dx * dx + dy * dy + dz * dz);
        const float remaining = std::max(0.0f, bullet.maxTravelDistance - traveled);

        const float speed = std::sqrt(
            velocity[0] * velocity[0] +
            velocity[1] * velocity[1] +
            velocity[2] * velocity[2]);
        const float step = std::min(speed * deltaSeconds, remaining);
        const float moveSeconds = speed > 0.0f ? step / speed : 0.0f;
        const bool expired = step >= remaining || speed <= 0.0f;

        const std::array<float, 3> endPos = {
            startPos[0] + velocity[0] * moveSeconds,
            startPos[1] + velocity[1] * moveSeconds,
            startPos[2] + velocity[2] * moveSeconds
        };

        // 탱크와 방패를 같은 이동 선분으로 검사해 가장 먼저 닿는 대상을 고른다.
        float nearestHitT = std::numeric_limits<float>::infinity();
        Tank* hitTank = nullptr;
        const ShieldState* hitShield = nullptr;
        for (Tank& tank : tanks)
        {
            if (!tank.IsAlive())
                continue;

            std::array<float, 3> center = tank.GetState().pos;
            center[1] += TANK_CENTER_HEIGHT;
            float hitT = 0.0f;
            if (IntersectSegmentSphere(startPos, endPos, center, TANK_HIT_RADIUS, hitT) &&
                hitT < nearestHitT)
            {
                nearestHitT = hitT;
                hitTank = &tank;
            }
        }

        for (const ShieldState& shield : m_shields)
        {
            // 앞서 처리한 탄에 소유자가 죽었다면 그 방패로 다음 탄을 막지 않는다.
            const auto owner = std::find_if(tanks.begin(), tanks.end(), [&](const Tank& tank)
            {
                return static_cast<std::uint32_t>(tank.GetPlayerId()) == shield.pose.ownerPlayerId;
            });
            if (owner == tanks.end() || !owner->IsAlive())
                continue;

            float hitT = 0.0f;
            if (IntersectSegmentOBB(startPos, endPos, shield.collisionBox, hitT) &&
                hitT <= nearestHitT)
            {
                nearestHitT = hitT;
                hitShield = &shield;
                hitTank = nullptr;
            }
        }

        // 최초 충돌 지점까지 지형을 검사해 벽 뒤의 방패나 탱크가 먼저 처리되지 않게 한다.
        const float travelT = std::min(1.0f, nearestHitT);
        const int samples = std::max(
            1, static_cast<int>(std::ceil(step * travelT / COLLISION_SAMPLE_STEP)));
        bool hitTerrain = false;
        for (int i = 0; i <= samples; ++i)
        {
            const float t = moveSeconds * travelT * static_cast<float>(i) / samples;
            bullet.pos = {
                startPos[0] + velocity[0] * t,
                startPos[1] + velocity[1] * t,
                startPos[2] + velocity[2] * t
            };

            const auto& pos = bullet.pos;
            const bool outsideMap =
                pos[0] < -HALF_MAP_WIDTH || pos[0] >= HALF_MAP_WIDTH ||
                pos[2] < -HALF_MAP_WIDTH || pos[2] >= HALF_MAP_WIDTH;
            if (outsideMap || pos[1] <= terrain.GetHeight(pos[0], pos[2]))
            {
                hitTerrain = true;
                hitTank = nullptr;
                hitShield = nullptr;
                break;
            }
        }

        // 실제로 탱크에 명중한 경우에만 피해·빙결을 적용한다. 대시·별 무적은 둘 다 막는다.
        if (hitTank != nullptr && !hitTank->IsDashing() && hitTank->GetStarDuration() <= 0.0f)
        {
            if (bullet.damage > 0.0f)
            {
                ApplyTankDamage(*hitTank, bullet.damage, bullet.ownerId,
                    serverTick, events, bullet.projectileId);
            }
            if (hitTank->IsAlive() && bullet.type == EnemyBulletType::Ice)
            {
                // 다시 맞아도 기존 빙결 시간을 줄이지 않는다.
                hitTank->SetFreezeDuration((std::max)(
                    hitTank->GetFreezeDuration(), bullet.freezeDurationSeconds));

                // [11/24] 빙결 표시: 클라가 탱크를 얼음색으로 그리고 서리 연출을 하도록 알린다 (값 = 남은 빙결 시간)
                CombatEvent freeze = MakeEvent(CombatEventKind::PlayerFreeze, EntityType::Player,
                    serverTick, bullet.ownerId, static_cast<std::uint32_t>(hitTank->GetPlayerId()),
                    hitTank->GetState().pos);
                freeze.value = hitTank->GetFreezeDuration();
                events.push_back(freeze);
            }
        }

        // 방패에 차단된 탄은 피해 적용 없이 기존 소멸 이벤트로 제거한다.
        if (hitTerrain || hitShield || hitTank || expired)
        {
            CombatEvent despawn = MakeEvent(
                CombatEventKind::Despawn, EntityType::Projectile, serverTick,
                bullet.ownerId, bullet.projectileId, bullet.pos);
            despawn.projectileId = bullet.projectileId;
            events.push_back(despawn);

            it = m_rangedBullets.erase(it);
        }
        else
        {
            ++it;
        }
    }
}

void CombatSystem::ResolveDashHits(std::vector<Tank>& tanks,
    std::unordered_map<std::uint32_t, Monster>& monsters, const Terrain& terrain,
    std::uint32_t serverTick, std::vector<CombatEvent>& events)
{
    constexpr float DASH_HIT_RADIUS = 1.25f;
    constexpr float TANK_CENTER_HEIGHT = 1.0f;
    constexpr float MAX_CENTER_HEIGHT_DIFFERENCE = 1.0f;
    constexpr float COLLISION_SAMPLE_STEP = Terrain::BLOCK_SIZE * 0.25f;

    for (auto& entry : monsters)
    {
        Monster& monster = entry.second;
        MonsterState& state = monster.GetState();
        MonsterDashState& dash = state.dash;
        if (!monster.IsAlive() || !dash.movedThisTick)
            continue;

        dash.movedThisTick = false;
        const auto& start = dash.moveStartPos;
        const float dx = state.pos[0] - start[0];
        const float dz = state.pos[2] - start[2];
        const float distance = std::sqrt(dx * dx + dz * dz);
        const int sampleCount = std::max(
            1, static_cast<int>(std::ceil(distance / COLLISION_SAMPLE_STEP)));
        const float monsterCenterY = start[1] + MONSTER_CENTER_HEIGHT;

        for (int i = 0; i <= sampleCount; ++i)
        {
            const float t = static_cast<float>(i) / sampleCount;
            const float x = start[0] + dx * t;
            const float z = start[2] + dz * t;

            const auto hitTank = std::find_if(tanks.begin(), tanks.end(), [&](const Tank& tank)
            {
                if (!tank.IsAlive())
                    return false;

                const auto& pos = tank.GetState().pos;
                const float offsetX = x - pos[0];
                const float offsetZ = z - pos[2];
                const float offsetY = monsterCenterY - (pos[1] + TANK_CENTER_HEIGHT);
                return offsetX * offsetX + offsetZ * offsetZ <= DASH_HIT_RADIUS * DASH_HIT_RADIUS &&
                    std::abs(offsetY) <= MAX_CENTER_HEIGHT_DIFFERENCE;
            });

            if (hitTank == tanks.end())
                continue;

            state.pos[0] = x;
            state.pos[2] = z;
            const float groundY = terrain.GetHeight(x, z);
            const bool landed = state.pos[1] <= groundY;
            if (landed)
            {
                state.pos[1] = groundY;
                monster.SetVerticalSpeed(0.0f);
            }
            monster.SetGrounded(landed);
            monster.BeginDashRecovery();
            if (hitTank->GetStarDuration()<=0) ApplyTankDamage(*hitTank, monster.GetConfig().attackDamage,
                state.monsterId, serverTick, events);
            break;
        }
    }
}

void CombatSystem::UpdateMonsterAttacks(std::vector<Tank>& tanks,
    std::unordered_map<std::uint32_t, Monster>& monsters,
    float deltaSeconds, std::uint32_t serverTick,
    std::vector<CombatEvent>& events)
{
    for (auto& [id, monster] : monsters)
    {
        if (monster.GetAttackCooldown() > 0.0f)
            monster.SetAttackCooldown(monster.GetAttackCooldown() - deltaSeconds);

        MonsterState& state = monster.GetState();
        if (!monster.IsAlive() || state.behavior != MonsterBehavior::Attack ||
            monster.GetAttackCooldown() > 0.0f)
            continue;

        auto target = std::find_if(tanks.begin(), tanks.end(),
            [&](const Tank& t) { return t.GetPlayerId() == state.targetPlayerId; });
        if (target == tanks.end() || !target->IsAlive())
            continue;

        // 근접 공격 1회
        //target->SetHp(target->GetHp() - monster.GetConfig().attackDamage);
        //monster.SetAttackCooldown(monster.GetConfig().attackCooldownSeconds);

        // Monster type 에 따른 공격
        switch (state.type)
        {
        case MonsterType::Melee:
        case MonsterType::HeavyMelee:
        {

            if (target->GetStarDuration() <= 0) ApplyTankDamage(*target, monster.GetConfig().attackDamage,
                state.monsterId, serverTick, events);
            monster.SetAttackCooldown(monster.GetConfig().attackCooldownSeconds);
            break;
        }

        case MonsterType::Ranged:
        {
            if (TryFireRangedBullet(monster, *target, serverTick, events))
                monster.SetAttackCooldown(monster.GetConfig().attackCooldownSeconds);

            break;
        }

        case MonsterType::Dash:
            break;
        }
    }
}

void CombatSystem::UpdateBossAttack(Boss* boss, std::vector<Tank>& tanks,
    std::uint32_t serverTick, std::vector<CombatEvent>& events)
{
    if (boss == nullptr || !boss->IsAlive() || boss->GetAttackCooldown() > 0.0f)
        return;

    const BossState& state = boss->GetState();
    if (state.behavior != BossBehavior::Attack || state.attack.phase != BossAttackPhase::None)
        return;

    const BossConfig& config = boss->GetConfig();
    if (config.attackDamage <= 0.0f)
        return;

    const auto target = std::find_if(tanks.begin(), tanks.end(), [&](const Tank& tank)
    {
        return tank.GetPlayerId() == state.targetPlayerId;
    });
    if (target == tanks.end() || !target->IsAlive())
        return;

    const auto& targetPos = target->GetState().pos;
    const float dx = targetPos[0] - state.pos[0];
    const float dz = targetPos[2] - state.pos[2];
    const float range = boss->GetContactAttackRange();
    if (dx * dx + dz * dz > range * range)
        return;

    // 수평 거리가 가까워도 높이가 분리된 탱크에게는 닿지 않는다.
    constexpr float TANK_HEIGHT = 2.0f;
    const float bossTop = state.pos[1] + boss->GetSize();
    if (targetPos[1] > bossTop || targetPos[1] + TANK_HEIGHT < state.pos[1])
        return;

    // 무적으로 피해를 막아도 접촉 공격 1회의 간격은 소모한다.
    boss->SetAttackCooldown(config.attackCooldownSeconds);
    if (target->IsDashing() || target->GetStarDuration() > 0.0f)
        return;

    ApplyTankDamage(*target, config.attackDamage, boss->GetBossId(), serverTick, events);
}

bool CombatSystem::TryCreateBossIceProjectile(const BossAttackRequest& request, const BossConfig& config,
    std::uint32_t serverTick, std::vector<CombatEvent>& events)
{
    const BossAttackConfig& pattern = config.attacks[static_cast<std::size_t>(BossAttackType::Freeze)];
    if (request.type != BossAttackType::Freeze || request.bossId == 0 || request.targetPlayerId <= 0 ||
        !std::isfinite(config.freezeProjectileSpeed) || config.freezeProjectileSpeed <= 0.0f ||
        !std::isfinite(config.freezeDurationSeconds) || config.freezeDurationSeconds <= 0.0f ||
        !std::isfinite(pattern.range) || pattern.range <= 0.0f ||
        !std::isfinite(pattern.damage) || pattern.damage < 0.0f)
    {
        return false;
    }
    for (int i = 0; i < 3; ++i)
    {
        if (!std::isfinite(request.origin[i]) || !std::isfinite(request.targetPos[i]))
            return false;
    }

    RangedBullet bullet{};
    bullet.projectileId = m_nextProjectileId++;
    bullet.ownerId = request.bossId;
    bullet.ownerType = EntityType::Boss;
    bullet.targetPlayerId = request.targetPlayerId;
    bullet.type = EnemyBulletType::Ice;
    bullet.spawnPos = request.origin;
    bullet.pos = request.origin;
    bullet.damage = pattern.damage;
    bullet.freezeDurationSeconds = config.freezeDurationSeconds;
    bullet.maxTravelDistance = pattern.range;

    constexpr float TANK_CENTER_HEIGHT = 1.0f;
    const float dx = request.targetPos[0] - bullet.pos[0];
    const float dy = request.targetPos[1] + TANK_CENTER_HEIGHT - bullet.pos[1];
    const float dz = request.targetPos[2] - bullet.pos[2];
    const float distanceSquared = dx * dx + dy * dy + dz * dz;
    if (distanceSquared > 0.000001f)
    {
        const float scale = config.freezeProjectileSpeed / std::sqrt(distanceSquared);
        bullet.velocity = { dx * scale, dy * scale, dz * scale };
    }
    else
        bullet.velocity = { 0.0f, 0.0f, config.freezeProjectileSpeed };

    // 다음 이동 틱부터는 저장한 대상 ID의 현재 위치로 유도한다.
    m_rangedBullets.push_back(bullet);
    CombatEvent fire = MakeEvent(CombatEventKind::EnemyFire, EntityType::Projectile,
        serverTick, bullet.ownerId, bullet.projectileId, bullet.spawnPos);
    fire.projectileId = bullet.projectileId;
    fire.value = 1.0f;                  // [11/24] 얼음탄 표시 (일반 탄은 0)
    events.push_back(fire);
    return true;
}

bool CombatSystem::TryCreateBossCage(const BossAttackRequest& request, const BossConfig& config,
    std::uint32_t serverTick, std::vector<CombatEvent>& events)
{
    if (m_cage.cageId != 0 || m_nextCageId == 0 ||
        request.type != BossAttackType::SummonCage || request.bossId == 0 ||
        request.targetPlayerId <= 0 || !std::isfinite(config.cageDurationSeconds) ||
        config.cageDurationSeconds <= 0.0f)
    {
        return false;
    }
    for (int i = 0; i < 3; ++i)
    {
        if (!std::isfinite(request.targetPos[i]) ||
            !std::isfinite(config.cageSize[i]) || config.cageSize[i] <= 0.0f)
        {
            return false;
        }
    }

    // 탱크 몸통이 들어갈 수 없는 영역은 만들지 않는다.
    if (config.cageSize[0] < Tank::COLLISION_WIDTH || config.cageSize[2] < Tank::COLLISION_DEPTH)
        return false;

    CageState cage{};
    cage.ownerBossId = request.bossId;
    cage.targetPlayerId = request.targetPlayerId;
    cage.center = request.targetPos;
    cage.size = config.cageSize;
    // center는 박스 중심이므로 바닥이 지면에 놓이도록 높이의 절반을 더한다.
    cage.center[1] += cage.size[1] * 0.5f;
    if (!std::isfinite(cage.center[1]))
        return false;

    cage.remainingSeconds = config.cageDurationSeconds;
    cage.cageId = m_nextCageId++;
    m_cage = cage;

    CombatEvent spawn = MakeEvent(CombatEventKind::CageSpawn, EntityType::Cage,
        serverTick, cage.ownerBossId, cage.cageId, cage.center);
    spawn.value = cage.remainingSeconds;
    spawn.cageSpawn.targetPlayerId = static_cast<std::uint32_t>(cage.targetPlayerId);
    for (int i = 0; i < 3; ++i)
        spawn.cageSpawn.size[i] = cage.size[i];
    events.push_back(spawn);
    return true;
}

void CombatSystem::UpdateCage(float deltaSeconds, std::uint32_t serverTick,
    std::vector<CombatEvent>& events)
{
    if (m_cage.cageId == 0 || !std::isfinite(deltaSeconds) || deltaSeconds <= 0.0f)
        return;

    m_cage.remainingSeconds = (std::max)(0.0f, m_cage.remainingSeconds - deltaSeconds);
    if (m_cage.remainingSeconds <= 0.0f)
    {
        events.push_back(MakeEvent(CombatEventKind::Despawn, EntityType::Cage,
            serverTick, m_cage.ownerBossId, m_cage.cageId, m_cage.center));
        m_cage = {};
    }
}

bool CombatSystem::TryFireRangedBullet(Monster& monster, const Tank& target,
    std::uint32_t serverTick, std::vector<CombatEvent>& events)
{
    constexpr float BULLET_SPEED = 25.0f;         // 초당 이동 거리
    constexpr float MAX_TRAVEL_DISTANCE = 40.0f;  // 발사 위치 기준 최대 거리
    constexpr float TANK_AIM_HEIGHT = 1.0f;       // 탱크 바닥에서 조준점까지의 높이

    const MonsterState& state = monster.GetState();

    RangedBullet bullet{};
    bullet.spawnPos = state.pos;
    bullet.spawnPos[1] += MONSTER_CENTER_HEIGHT;
    bullet.pos = bullet.spawnPos;

    // 발사하는 순간의 탱크 위치로 방향을 정한다.
    const auto& targetPos = target.GetState().pos;
    const float dx = targetPos[0] - bullet.spawnPos[0];
    const float dy = targetPos[1] + TANK_AIM_HEIGHT - bullet.spawnPos[1];
    const float dz = targetPos[2] - bullet.spawnPos[2];

    const float distanceSquared = dx * dx + dy * dy + dz * dz;
    if (distanceSquared <= 0.000001f)
        return false;

    // 방향을 정규화하고 탄속을 곱한다.
    const float scale = BULLET_SPEED / std::sqrt(distanceSquared);
    bullet.velocity = { dx * scale, dy * scale, dz * scale };

    bullet.projectileId = m_nextProjectileId++;
    bullet.ownerId = state.monsterId;
    bullet.ownerType = EntityType::Monster;
    bullet.type = EnemyBulletType::Normal;
    bullet.freezeDurationSeconds = 0.0f;
    bullet.damage = monster.GetConfig().attackDamage;
    bullet.maxTravelDistance = MAX_TRAVEL_DISTANCE;

    m_rangedBullets.push_back(bullet);

    CombatEvent fire = MakeEvent(CombatEventKind::EnemyFire, EntityType::Projectile, serverTick,
        bullet.ownerId, bullet.projectileId, bullet.spawnPos);
    fire.projectileId = bullet.projectileId;
    events.push_back(fire);
    return true;
}

void CombatSystem::Reset()
{
    m_cage = {};
    m_nextCageId = 1;
    m_shields.clear();
    m_shieldLastHitTicks.clear();
    m_pendingBursts.clear();
    m_projectiles.clear();
    m_rangedBullets.clear();
    m_nextProjectileId = 1;
}

void CombatSystem::StarRamming(std::unordered_map<std::uint32_t, Monster>& monsters, const Tank& rammer,
    std::uint32_t serverTick, std::vector<CombatEvent>& events)
{
    constexpr float ITEM_STAR_DAMAGE_RADIUS_SQUARED = 2.0f;
    const auto& rammerPos = rammer.GetState().pos;
    for (auto& [id, monster] : monsters)
    {
        MonsterState& mstate = monster.GetState();
        if (!monster.IsAlive())
            continue;
        float squareDist = pow(rammerPos[0] - mstate.pos[0], 2) + pow(rammerPos[1] - mstate.pos[1], 2) + pow(rammerPos[2] - mstate.pos[2], 2);
        if (squareDist <= ITEM_STAR_DAMAGE_RADIUS_SQUARED)
        {
            bool killed = ApplyDamage(monster, ITEM_STAR_RAM_DAMAGE);
            CombatEvent hit = MakeEvent(CombatEventKind::MonsterHit, EntityType::Monster, serverTick,
                rammer.GetPlayerId(), id, rammerPos);
            hit.value = monster.GetState().hp;
            events.push_back(hit);

            if (killed)
            {
                events.push_back(MakeEvent(CombatEventKind::MonsterKill, EntityType::Monster, serverTick,
                    static_cast<std::uint32_t>(rammer.GetPlayerId()), id, monster.GetState().pos));
            }
        }
    }
}