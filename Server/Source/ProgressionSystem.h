#pragma once

#include <cstdint>
#include <vector>
#include <random>               //무작위 증강 선택
#include <utility>

#include "Game/GameTypes.h"     // CombatEvent

constexpr int SERVER_UPGRADECHOICE_WAIT_SECOND = 10;        //선택지를 보낸 후 이 시간 동안 선택하지 않으면 무작위로 선택된다. 2개 이상의 업그레이드의 경우 공유되며, 선택마다 초기화된다.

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
    // 가능할 경우 증강 선택지를 생성한다.
    bool SetUpgradeSelection(Tank& tank, std::uint32_t serverTick, std::vector<CombatEvent>& events);
    // 무작위 증강을 부여한다.
    bool RandUpgrade(Tank& tank, std::uint32_t serverTick, std::vector<CombatEvent>& events);
    // tank에게 ulevel 레벨 증강 선택지 중 num번째 증강을 선택해 부여한다. 
    bool GrantUpgrade(Tank& tank, int ulevel, int num, std::uint32_t serverTick, std::vector<CombatEvent>& events);
    // 아직까지는 RandUpgrade만 적용된다. 호출이나 확인하는 것에 비해 일하는 게 적기에 최적화 필요. 
    void Update(std::vector<Tank>& tanks, float deltaSeconds, std::uint32_t serverTick, std::vector<CombatEvent>& events);
};
