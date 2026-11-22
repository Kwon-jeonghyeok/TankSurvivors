#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include "Game/GameTypes.h"     // CombatEvent, ItemType
#include "ItemDrop.h"
#include "Net/NetError.h"       // net::Log

class Tank;
class ProgressionSystem;

// =============================================================================
// [11/21] 신승민: ItemSystem.h
// 몇몇 차이점을 제외하면 전반적으로 PickUpSystem과 동일하다.
//
// - 아이템은 레벨 관계없이 생존했다면 획득 가능.
// - 아이템 획득 시 해당 아이템의 type에 따라 다른 명령어를 호출.
// =============================================================================
class ItemSystem
{
public:
    static constexpr float ITEM_RADIUS = 2.5f;                  //구슬보다 더 넓게
    static constexpr float OBTAIN_DELAY = 0.5;                         //생성 이후 0.5초 동안 획득 불가

    void Update(std::vector<Tank>& tanks, float deltaSeconds, std::uint32_t serverTick, std::vector<CombatEvent>& events);

    bool HeartChanceSpawn(std::uint32_t sourceMonsterId, const std::array<float, 3>& pos, float chance, std::uint32_t serverTick, std::vector<CombatEvent>& events);
    bool RandItemChanceSpawn(std::uint32_t sourceMonsterId, const std::array<float, 3>& pos, float chance, std::uint32_t serverTick, std::vector<CombatEvent>& events);

    // 생성: ItemSpawn 사건 (sourceId = 처치된 몬스터 ID)
    void SpawnItem(const std::array<float, 3>& pos, ItemType type, std::uint32_t sourceMonsterId,
        std::uint32_t serverTick, std::vector<CombatEvent>& events);

    // 한 틱의 획득 판정 (이동이 끝난 뒤의 탱크 위치 기준)
    void Resolve(std::vector<Tank>& tanks, ProgressionSystem& progression,
        std::uint32_t serverTick, std::vector<CombatEvent>& events);

    void Reset();   // 아이템·ID 초기화

    void Item_Revive(std::vector<Tank>& tanks, int healerId, std::uint32_t serverTick, std::vector<CombatEvent>& events);
    void GrantHeal(Tank& tank, int healerId, float heal, std::uint32_t serverTick, std::vector<CombatEvent>& events);
    void GrantBuff(Tank& tank, int bufferId, std::uint32_t serverTick, std::vector<CombatEvent>& events);

    const std::vector<ItemDrop>& GetItems() const { return m_items; }

private:
    std::vector<ItemDrop> m_items;
    std::uint32_t       m_nextItemId = 1;
};
