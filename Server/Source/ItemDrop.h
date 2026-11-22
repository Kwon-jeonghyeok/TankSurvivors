#pragma once

#include <array>
#include <cstdint>
#include "Game/GameTypes.h"

// =============================================================================
// ItemDrop - 아이템 1개. 현재로썬 경험치구와 유사한 방식으로 처리한다.
//   - 몬스터가 처치되면 낮은 확률로 그 자리에 생긴다. 
//   - 생성 사건 : ItemSpawn
//   - 누가 주우면 ItemSystem 이 목록에서 지우고 ItemPickup 사건으로 전 클라에 알린다.
//   - type에 따라 획득 시 이벤트가 달라진다.
// =============================================================================
struct ItemDrop
{
    std::uint32_t itemid = 0;
    std::uint32_t createdtick = 0;
    std::array<float, 3> pos{};
    ItemType type;
};
