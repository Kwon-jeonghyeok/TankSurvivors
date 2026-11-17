#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include "Game/GameTypes.h"     // CombatEvent
#include "XpDrop.h"

class Tank;
class ProgressionSystem;

// =============================================================================
// PickupSystem - 경험치구 생성·획득 판정 (계획서 6장 PickupSystem::Resolve, 11/17 권정혁)
//
//   [획득 규칙] (계획서 3장)
//   - 탱크 중심에서 PICKUP_RADIUS 안에 들어온 구슬을 줍는다
//   - 사망한 플레이어, 최대 레벨 플레이어는 후보에서 빠진다 → 구슬은 다른 사람을 위해 남는다
//   - 한 틱에 같은 구슬을 여러 명이 노리면: 가까운 사람 1명, 거리가 같으면 playerId 가 작은 사람
//     → 판정이 서버 한 곳에서 끝나므로 두 명이 같은 구슬을 동시에 얻는 일이 없다
//   - 확정되면 그 사람만 경험치를 받고(ProgressionSystem), DropPickup 사건으로 전 클라에서 구슬 삭제
// =============================================================================
class PickupSystem
{
public:
    static constexpr float PICKUP_RADIUS = 2.5f;

    // 구슬 1개 생성 → DropSpawn 사건 (sourceId = 처치된 몬스터 ID, 시험용이면 0)
    void SpawnDrop(const std::array<float, 3>& pos, int xp, std::uint32_t sourceMonsterId,
        std::uint32_t serverTick, std::vector<CombatEvent>& events);

    // 한 틱의 획득 판정 (이동이 끝난 뒤의 탱크 위치 기준)
    void Resolve(std::vector<Tank>& tanks, ProgressionSystem& progression,
        std::uint32_t serverTick, std::vector<CombatEvent>& events);

    void Reset();   // 새 판: 구슬·ID·통계 초기화

    const std::vector<XpDrop>& GetDrops() const { return m_drops; }
    int GetSpawnedXp() const { return m_spawnedXp; }   // 이번 판에 생성된 경험치 총량 (밸런스 확인용)
    int GetPickedXp() const { return m_pickedXp; }     // 이번 판에 획득된 경험치 총량

private:
    std::vector<XpDrop> m_drops;
    std::uint32_t       m_nextDropId = 1;
    int                 m_spawnedXp = 0;
    int                 m_pickedXp = 0;
};
