#include "PickupSystem.h"
#include "ProgressionSystem.h"
#include "Tank.h"
#include "Codec/Protocol.h"     // EntityType

namespace
{
    CombatEvent MakeDropEvent(CombatEventKind kind, std::uint32_t serverTick,
        std::uint32_t sourceId, const XpDrop& drop)
    {
        CombatEvent e;
        e.kind = kind;
        e.targetType = static_cast<std::uint8_t>(EntityType::Drop);
        e.serverTick = serverTick;
        e.sourceId = sourceId;
        e.targetId = drop.dropId;
        e.value = static_cast<float>(drop.xp);
        e.pos[0] = drop.pos[0]; e.pos[1] = drop.pos[1]; e.pos[2] = drop.pos[2];
        return e;
    }
}

void PickupSystem::SpawnDrop(const std::array<float, 3>& pos, int xp, std::uint32_t sourceMonsterId,
    std::uint32_t serverTick, std::vector<CombatEvent>& events)
{
    if (xp <= 0)
        return;

    XpDrop drop;
    drop.dropId = m_nextDropId++;
    drop.pos = pos;
    drop.xp = xp;
    m_drops.push_back(drop);
    m_spawnedXp += xp;

    events.push_back(MakeDropEvent(CombatEventKind::DropSpawn, serverTick, sourceMonsterId, drop));
}

void PickupSystem::Resolve(std::vector<Tank>& tanks, ProgressionSystem& progression,
    std::uint32_t serverTick, std::vector<CombatEvent>& events)
{
    constexpr float RADIUS_SQ = PICKUP_RADIUS * PICKUP_RADIUS;

    for (auto it = m_drops.begin(); it != m_drops.end();)
    {
        const XpDrop& drop = *it;

        // 1. 후보 중 1명 확정: 가까운 순, 같으면 playerId 작은 순
        Tank* winner = nullptr;
        float winnerSq = 0.0f;
        for (Tank& tank : tanks)
        {
            if (!ProgressionSystem::CanReceiveXp(tank))
                continue;                   // 사망·최대 레벨은 후보 아님 (구슬은 남는다)

            const auto& p = tank.GetState().pos;
            const float dx = p[0] - drop.pos[0];
            const float dy = p[1] - drop.pos[1];
            const float dz = p[2] - drop.pos[2];
            const float distSq = dx * dx + dy * dy + dz * dz;
            if (distSq > RADIUS_SQ)
                continue;

            const bool closer = (winner == nullptr) || (distSq < winnerSq) ||
                (distSq == winnerSq && tank.GetPlayerId() < winner->GetPlayerId());
            if (closer)
            {
                winner = &tank;
                winnerSq = distSq;
            }
        }

        if (winner == nullptr)
        {
            ++it;                           // 아무도 못 주움 → 남겨 둔다
            continue;
        }

        // 2. 획득 사건 → 전 클라에서 구슬 삭제 (먼저 보내야 클라가 구슬 위치에서 효과를 낼 수 있다)
        events.push_back(MakeDropEvent(CombatEventKind::DropPickup, serverTick,
            static_cast<std::uint32_t>(winner->GetPlayerId()), drop));

        // 3. 그 사람만 경험치 (PlayerXp 사건). 이걸로 최대 레벨이 되면 다음 구슬부터는 후보에서 빠진다
        progression.GrantXp(*winner, drop.xp, serverTick, events);
        m_pickedXp += drop.xp;

        it = m_drops.erase(it);
    }
}

void PickupSystem::Reset()
{
    m_drops.clear();
    m_nextDropId = 1;
    m_spawnedXp = 0;
    m_pickedXp = 0;
}
