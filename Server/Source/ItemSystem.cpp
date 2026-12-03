#include "ItemSystem.h"
#include "ProgressionSystem.h"
#include "Tank.h"
#include "Codec/Protocol.h"     // EntityType

static constexpr float ITEM_HEAL_PERCENTAGE = 0.2f;         //치유 아이템은 획득 시 체력을 최대의 20%만큼 회복시킨다.
static constexpr float ITEM_REVIVE_HP_PERCENTAGE = 0.3f;    //부활 아이템은 죽은 플레이어를 30%의 체력으로 부활시킨다.
static constexpr float ITEM_LESSHEAL_PERCENTAGE = 0.15f;    //죽은 플레이어가 없을 경우, 부활 아이템은 모두를 최대 체력의 15%만큼 회복시킨다.
static constexpr float ITEM_STAR_DURATION = 5.0f;           //무적돌진 아이템은 5초 동안 지속된다.

namespace
{
    CombatEvent MakeItemEvent(CombatEventKind kind, std::uint32_t serverTick,
        std::uint32_t sourceId, const ItemDrop& item)
    {
        CombatEvent e;
        e.kind = kind;
        e.targetType = static_cast<std::uint8_t>(EntityType::Item);
        e.serverTick = serverTick;
        e.sourceId = sourceId;
        e.targetId = item.itemid;
        e.value = static_cast<float>(item.type);
        e.pos[0] = item.pos[0]; e.pos[1] = item.pos[1]; e.pos[2] = item.pos[2];
        return e;
    }
}

void ItemSystem::Update(std::vector<Tank>& tanks, float deltaSeconds, std::uint32_t serverTick, std::vector<CombatEvent>& events)
{
    if (deltaSeconds <= 0.0f)
        return;

    for (Tank& tank : tanks)
    {
        if (tank.GetFireCooldown() > 0.0f)
            tank.SetFireCooldown(tank.GetFireCooldown() - deltaSeconds * tank.StarReloadBoost());
        if (tank.GetStarDuration() > 0.0f)
        {
            tank.SetStarDuration(tank.GetStarDuration() - deltaSeconds);
            if (tank.GetStarDuration() <= 0.0f)
            {
                CombatEvent e;
                e.kind = CombatEventKind::PlayerBuff;
                e.value = 0.0f;
                e.targetType = static_cast<std::uint8_t>(EntityType::Player);
                e.targetId = static_cast<std::uint32_t>(tank.GetState().playerId);
                e.sourceId = static_cast<std::uint32_t>(tank.GetState().playerId);
                e.serverTick = serverTick;
                e.pos[0] = tank.GetState().pos[0]; e.pos[1] = tank.GetState().pos[1]; e.pos[2] = tank.GetState().pos[2];
                events.push_back(e);
            }
        }
    }
}

void ItemSystem::SpawnItem(const std::array<float, 3>& pos, ItemType type, std::uint32_t sourceMonsterId,
    std::uint32_t serverTick, std::vector<CombatEvent>& events)
{
    if (type<=ItemType::Item_null || type>=ItemType::item_invalid)
        return;

    ItemDrop item;
    item.itemid = m_nextItemId++;
    item.pos = pos;
    item.type = type;
    item.createdtick = serverTick;
    m_items.push_back(item);

    events.push_back(MakeItemEvent(CombatEventKind::ItemSpawn, serverTick, sourceMonsterId, item));
}

void ItemSystem::Resolve(std::vector<Tank>& tanks, ProgressionSystem& progression,
    std::uint32_t serverTick, std::vector<CombatEvent>& events)
{
    constexpr float ITEMRADIUS_SQ = ITEM_RADIUS * ITEM_RADIUS;

    for (auto it = m_items.begin(); it != m_items.end();)
    {
        const ItemDrop& drop = *it;
        
        // 1. 후보 중 1명 확정: 가까운 순, 같으면 playerId 작은 순
        Tank* winner = nullptr;
        float winnerSq = 0.0f;
        for (Tank& tank : tanks)
        {
            if (!tank.IsAlive())
                continue;                   //획득에는 생존여부만 따진다.

            const auto& p = tank.GetState().pos;
            const float dx = p[0] - drop.pos[0];
            const float dy = p[1] - drop.pos[1];
            const float dz = p[2] - drop.pos[2];
            const float distSq = dx * dx + dy * dy + dz * dz;
            if (distSq <= ITEMRADIUS_SQ && serverTick - drop.createdtick >= GAME_TICK_HZ * OBTAIN_DELAY)
            {
                const bool closer = (winner == nullptr) || (distSq < winnerSq) ||
                    (distSq == winnerSq && tank.GetPlayerId() < winner->GetPlayerId());
                if (closer)
                {
                    winner = &tank;
                    winnerSq = distSq;
                }
            }
        }

        if (winner == nullptr)
        {
            ++it;                           // 아무도 못 주움 → 남겨 둔다
            continue;
        }
        net::Log("ItemSystem", "아이템 획득 시도,%d",it->type);
        // 2. 전 클라에서 아이템 삭제
        events.push_back(MakeItemEvent(CombatEventKind::ItemPickup, serverTick,
            static_cast<std::uint32_t>(winner->GetPlayerId()), *it));

        // 3. item.type에 따라 다른 함수 호출
        switch (it->type)
        {
        case ItemType::item_heal: GrantHeal(*winner, winner->GetPlayerId(), (winner->GetMaxHp()) * ITEM_HEAL_PERCENTAGE, serverTick, events); break;
        case ItemType::item_revive: Item_Revive(tanks, winner->GetPlayerId(), serverTick, events); break;
        case ItemType::item_star: GrantBuff(*winner, winner->GetPlayerId(), serverTick, events); break;
        default:break;
        }

        it = m_items.erase(it);
    }
}

void ItemSystem::Reset()
{
    m_items.clear();
    m_nextItemId = 1;
}

bool ItemSystem::HeartChanceSpawn(std::uint32_t sourceMonsterId, const std::array<float, 3>& pos, float chance, std::uint32_t serverTick, std::vector<CombatEvent>& events)
{
    static std::mt19937 rng{ std::random_device{}() };
    std::uniform_int_distribution<int> chanceRule(0, 10000);
    if (chanceRule(rng) >= chance * 10000) return false;
    SpawnItem(pos, ItemType::item_heal, sourceMonsterId, serverTick, events);
    return true;
}

bool ItemSystem::RandItemChanceSpawn(std::uint32_t sourceMonsterId, const std::array<float, 3>& pos, float chance, std::uint32_t serverTick, std::vector<CombatEvent>& events)
{
    static std::mt19937 rng{ std::random_device{}() };
    std::uniform_int_distribution<int> chanceRule(0, 10000);
    std::uniform_int_distribution<int> typeRule(2, 3);
    if (chanceRule(rng) >= chance * 10000) return false;
    SpawnItem(pos, (ItemType)typeRule(rng), sourceMonsterId, serverTick, events);
    return true;
}

void ItemSystem::Item_Revive(std::vector<Tank>& tanks, int sourceId, std::uint32_t serverTick, std::vector<CombatEvent>& events)
{
    // [12/03] 계획서: "사망한 접속 아군 중 무작위 1명 부활, 없으면 전체 회복"
    //   예전: 첫 사망자를 넣고 바로 break 해서 항상 첫 번째 사망자만 살렸고, 자리를 비운(끊긴) 탱크도 대상이었다
    //         INT_MIN~INT_MAX 난수 % 개수 는 음수가 나올 수 있어 개수가 2 이상이면 범위 밖 접근 위험도 있었다
    std::vector<Tank*> deadTanks;
    for (Tank& tank : tanks)
    {
        if (!tank.IsAlive() && tank.IsConnected())
            deadTanks.push_back(&tank);
    }

    if (deadTanks.empty())
    {
        for (Tank& tank : tanks)
        {
            if (tank.IsAlive()) GrantHeal(tank, sourceId, tank.GetMaxHp() * ITEM_LESSHEAL_PERCENTAGE, serverTick, events);
        }
        return;
    }

    static std::mt19937 rng{ std::random_device{}() };
    std::uniform_int_distribution<std::size_t> pickRule(0, deadTanks.size() - 1);
    Tank* target = deadTanks[pickRule(rng)];
    target->SetHp(target->GetMaxHp() * ITEM_REVIVE_HP_PERCENTAGE);
    CombatEvent e;
    e.kind = CombatEventKind::PlayerRevive;
    e.value = target->GetHp();
    e.targetType = static_cast<std::uint8_t>(EntityType::Player);
    e.targetId = static_cast<std::uint32_t>(target->GetState().playerId);
    e.sourceId = static_cast<std::uint32_t>(sourceId);
    e.serverTick = serverTick;
    events.push_back(e);
}

void ItemSystem::GrantHeal(Tank& tank, int healerId, float heal, std::uint32_t serverTick, std::vector<CombatEvent>& events)
{
    net::Log("[ItemSystem]", "치유 시도");
    if (tank.GetHp() <= 0) return;
    tank.SetHp(tank.GetHp() + heal);
    const auto playerId = static_cast<std::uint32_t>(tank.GetPlayerId());
    const auto& pos = tank.GetState().pos;
    CombatEvent e;
    e.kind = CombatEventKind::PlayerHeal;
    e.value = tank.GetHp();
    e.targetType = static_cast<std::uint8_t>(EntityType::Player);
    e.targetId = static_cast<std::uint32_t>(tank.GetState().playerId);
    e.sourceId = static_cast<std::uint32_t>(healerId);
    e.serverTick = serverTick;
    events.push_back(e);
}

void ItemSystem::GrantBuff(Tank& tank, int bufferId, std::uint32_t serverTick, std::vector<CombatEvent>& events)
{
    tank.SetStarDuration(ITEM_STAR_DURATION);
    const auto playerId = static_cast<std::uint32_t>(tank.GetPlayerId());
    CombatEvent e;
    e.kind = CombatEventKind::PlayerBuff;
    e.value = 1.0f;
    e.targetType = static_cast<std::uint8_t>(EntityType::Player);
    e.targetId = static_cast<std::uint32_t>(tank.GetState().playerId);
    e.sourceId = static_cast<std::uint32_t>(bufferId);
    e.serverTick = serverTick;
    events.push_back(e);
}