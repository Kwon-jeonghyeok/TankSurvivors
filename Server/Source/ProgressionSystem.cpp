#include "ProgressionSystem.h"
#include "Tank.h"
#include "Game/Progression.h"   // GAME_MAX_LEVEL, LevelForXp
#include "Codec/Protocol.h"     // EntityType
#include "Net/NetError.h"       // net::Log

bool ProgressionSystem::CanReceiveXp(const Tank& tank)
{
    return tank.IsAlive() && tank.GetLevel() < GAME_MAX_LEVEL;
}

void ProgressionSystem::GrantXp(Tank& tank, int xp, std::uint32_t serverTick,
    std::vector<CombatEvent>& events)
{
    if (xp <= 0)
        return;

    PlayerState& state = tank.GetState();
    const int oldLevel = state.level;

    state.xp += xp;
    state.level = LevelForXp(state.xp);

    // 사건: 누적 경험치와 레벨 (변화량이 아니라 "지금 값" → 사건이 중복·순서가 바뀌어도 마지막 값이 맞다)
    CombatEvent e;
    e.kind = CombatEventKind::PlayerXp;
    e.targetType = static_cast<std::uint8_t>(EntityType::Player);
    e.serverTick = serverTick;
    e.sourceId = static_cast<std::uint32_t>(state.level);
    e.targetId = static_cast<std::uint32_t>(state.playerId);
    e.value = static_cast<float>(state.xp);
    e.pos[0] = state.pos[0]; e.pos[1] = state.pos[1]; e.pos[2] = state.pos[2];
    events.push_back(e);

    if (state.level != oldLevel)
    {
        // [11/18 신승민] 레벨업 처리(증강 후보 큐 등)는 여기서 시작하면 된다. 여러 단계가 한 번에 오를 수 있음
        net::Log("Progression", "레벨업: playerId=%d Lv%d -> Lv%d (xp=%d)",
            state.playerId, oldLevel, state.level, state.xp);
    }
}
