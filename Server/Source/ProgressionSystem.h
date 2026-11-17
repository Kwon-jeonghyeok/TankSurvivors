#pragma once

#include <cstdint>
#include <vector>

#include "Game/GameTypes.h"     // CombatEvent

class Tank;

// =============================================================================
// ProgressionSystem - 경험치 지급·레벨 판정 (계획서 6장 ProgressionSystem::GrantXp, 11/17 권정혁)
//   - 레벨 경계값은 Shared/Game/Progression.h 표를 쓴다 (클라 경험치 바와 같은 표)
//   - 지급할 때마다 PlayerXp 사건(누적 경험치·레벨)을 남긴다 → 전 클라가 해당 플레이어 값을 갱신
//   - 레벨이 오르면 지금은 로그만 남긴다. 레벨업 효과·증강 후보는 11/18 (신승민) 이 여기에 붙인다
// =============================================================================
class ProgressionSystem
{
public:
    // 경험치를 받을 수 있는지: 살아 있고 최대 레벨이 아니어야 한다 (계획서 규칙)
    static bool CanReceiveXp(const Tank& tank);

    // tank 에 xp 만큼 지급하고 레벨을 다시 계산한다. PlayerXp 사건을 events 에 추가
    void GrantXp(Tank& tank, int xp, std::uint32_t serverTick, std::vector<CombatEvent>& events);
};
