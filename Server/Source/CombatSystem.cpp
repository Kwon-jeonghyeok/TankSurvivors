#include <algorithm>
#include <cmath>

#include "CombatSystem.h"
#include "Codec/Protocol.h"     // EntityType
#include "Monster.h"
#include "Tank.h"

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
}

const Monster* CombatSystem::SelectTarget(const Tank& shooter,
    const std::unordered_map<std::uint32_t, Monster>& monsters) const
{
    const auto& p = shooter.GetState().pos;
    const Monster* best = nullptr;
    float bestSq = FIRE_RANGE * FIRE_RANGE;

    for (const auto& [id, monster] : monsters)
    {
        if (!monster.IsAlive())
            continue;
        const auto& m = monster.GetState().pos;
        const float dx = m[0] - p[0], dy = m[1] - p[1], dz = m[2] - p[2];
        const float sq = dx * dx + dy * dy + dz * dz;
        if (sq <= bestSq)
        {
            best = &monster;
            bestSq = sq;
        }
    }
    return best;
}

bool CombatSystem::TryFire(Tank& shooter, const std::unordered_map<std::uint32_t, Monster>& monsters,
    std::uint32_t serverTick, std::vector<CombatEvent>& events)
{
    // 1. 발사 조건: 살아 있고 발사 간격이 지났을 것
    if (!shooter.IsAlive() || shooter.GetFireCooldown() > 0.0f)
        return false;

    // 2. 자동 조준: 사거리 안 가장 가까운 몬스터 (없으면 거절 - 기존 게임도 표적이 없으면 쏘지 않음)
    const Monster* target = SelectTarget(shooter, monsters);
    if (target == nullptr)
        return false;

    // 3. 포탄 생성
    Projectile shot;
    shot.projectileId = m_nextProjectileId++;
    shot.ownerPlayerId = shooter.GetPlayerId();
    shot.targetMonsterId = target->GetState().monsterId;
    shot.pos = shooter.GetState().pos;
    shot.pos[1] += MUZZLE_HEIGHT;
    shot.speed = PROJECTILE_SPEED;
    shot.damage = PROJECTILE_DAMAGE;
    shot.lifeSeconds = PROJECTILE_LIFE;
    m_projectiles.push_back(shot);

    shooter.SetFireCooldown(FIRE_INTERVAL_SECONDS);

    // 4. 사건: 발사 (클라는 쏜 탱크의 포신 반동 + 포탄 연출)
    CombatEvent e = MakeEvent(CombatEventKind::Fire, EntityType::Monster, serverTick,
        static_cast<std::uint32_t>(shot.ownerPlayerId), shot.targetMonsterId, shot.pos);
    e.projectileId = shot.projectileId;
    e.value = shot.speed;
    events.push_back(e);
    return true;
}

void CombatSystem::Update(std::vector<Tank>& tanks,
    std::unordered_map<std::uint32_t, Monster>& monsters,
    std::vector<RangedBullet>& rangedBullets,
    float deltaSeconds, std::uint32_t serverTick,
    std::vector<CombatEvent>& events)
{
    if (deltaSeconds <= 0.0f)
        return;

    for (Tank& tank : tanks)
        if (tank.GetFireCooldown() > 0.0f)
            tank.SetFireCooldown(tank.GetFireCooldown() - deltaSeconds);

    ResolveHits(monsters, deltaSeconds, serverTick, events);
    UpdateMonsterAttacks(tanks, monsters, rangedBullets, deltaSeconds, serverTick, events);
}

void CombatSystem::ResolveHits(std::unordered_map<std::uint32_t, Monster>& monsters, float deltaSeconds,
    std::uint32_t serverTick, std::vector<CombatEvent>& events)
{
    for (auto it = m_projectiles.begin(); it != m_projectiles.end();)
    {
        Projectile& shot = *it;
        shot.lifeSeconds -= deltaSeconds;

        auto target = monsters.find(shot.targetMonsterId);
        const bool targetGone = (target == monsters.end() || !target->second.IsAlive());

        // 표적이 사라졌거나 수명이 끝나면 소멸 (클라는 포탄 연출만 지움)
        if (targetGone || shot.lifeSeconds <= 0.0f)
        {
            CombatEvent e = MakeEvent(CombatEventKind::Despawn, EntityType::Projectile, serverTick,
                static_cast<std::uint32_t>(shot.ownerPlayerId), shot.projectileId, shot.pos);
            e.projectileId = shot.projectileId;
            events.push_back(e);
            it = m_projectiles.erase(it);
            continue;
        }

        // 유도: 이번 틱 이동 거리만큼 표적 중심 쪽으로
        Monster& monster = target->second;
        const auto& m = monster.GetState().pos;
        const float tx = m[0], ty = m[1] + MONSTER_CENTER_HEIGHT, tz = m[2];
        const float dx = tx - shot.pos[0], dy = ty - shot.pos[1], dz = tz - shot.pos[2];
        const float dist = std::sqrt(dx * dx + dy * dy + dz * dz);
        const float step = shot.speed * deltaSeconds;

        if (dist <= HIT_RADIUS + step)
        {
            // 명중
            shot.pos = { tx, ty, tz };
            const bool killed = ApplyDamage(monster, shot.damage);

            CombatEvent hit = MakeEvent(CombatEventKind::MonsterHit, EntityType::Monster, serverTick,
                static_cast<std::uint32_t>(shot.ownerPlayerId), shot.targetMonsterId, shot.pos);
            hit.projectileId = shot.projectileId;
            hit.value = monster.GetState().hp;
            events.push_back(hit);

            if (killed)
            {
                events.push_back(MakeEvent(CombatEventKind::MonsterKill, EntityType::Monster, serverTick,
                    static_cast<std::uint32_t>(shot.ownerPlayerId), shot.targetMonsterId, monster.GetState().pos));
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

void CombatSystem::UpdateMonsterAttacks(std::vector<Tank>& tanks,
    std::unordered_map<std::uint32_t, Monster>& monsters,
    std::vector<RangedBullet>& rangedBullets,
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
            target->SetHp(target->GetHp() - monster.GetConfig().attackDamage);
            monster.SetAttackCooldown(monster.GetConfig().attackCooldownSeconds);

            const auto playerId = static_cast<std::uint32_t>(target->GetPlayerId());
            const auto& targetPos = target->GetState().pos;

            CombatEvent hit = MakeEvent(
                CombatEventKind::PlayerHit, EntityType::Player, serverTick,
                state.monsterId, playerId, targetPos);
            hit.value = target->GetHp();
            events.push_back(hit);

            if (!target->IsAlive())
            {
                events.push_back(MakeEvent(
                    CombatEventKind::PlayerDead, EntityType::Player, serverTick,
                    state.monsterId, playerId, targetPos));
            }

            break;
        }

        case MonsterType::Ranged:
        {
            if (TryFireAttack(monster, *target, rangedBullets))
                monster.SetAttackCooldown(monster.GetConfig().attackCooldownSeconds);

            break;
        }

        case MonsterType::Dash:
            break;
        }

        CombatEvent hit = MakeEvent(CombatEventKind::PlayerHit, EntityType::Player, serverTick,
            state.monsterId, static_cast<std::uint32_t>(target->GetPlayerId()), target->GetState().pos);
        hit.value = target->GetHp();
        events.push_back(hit);

        if (!target->IsAlive())
        {
            events.push_back(MakeEvent(CombatEventKind::PlayerDead, EntityType::Player, serverTick,
                state.monsterId, static_cast<std::uint32_t>(target->GetPlayerId()), target->GetState().pos));
        }
    }
}

bool CombatSystem::TryFireAttack(
    Monster&, const Tank&, std::vector<RangedBullet>&)
{
    return false;
}

void CombatSystem::Reset()
{
    m_projectiles.clear();
    m_nextProjectileId = 1;
}
