#include "ProgressionSystem.h"
#include "Tank.h"
#include "Game/Progression.h"   // GAME_MAX_LEVEL, LevelForXp
#include "Codec/Protocol.h"     // EntityType
#include "Net/NetError.h"       // net::Log
#include "Game/GameTypes.h"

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
        // [11/18 신승민] 레벨업 처리(증강 후보 큐 등) 분리. 플레이어의 선택을 확인하기 전에 증강을 생성해 송신할 경우 최대 단계를 고려할 수 없음.
        net::Log("Progression", "레벨업: playerId=%d Lv%d -> Lv%d (xp=%d)",
            state.playerId, oldLevel, state.level, state.xp);
        SetUpgradeSelection(tank, serverTick, events);
    }
}

bool ProgressionSystem::RandUpgrade(Tank& tank, std::uint32_t serverTick, std::vector<CombatEvent>& events)
{
    PlayerState& state = tank.GetState();
    static std::mt19937 rng{ std::random_device{}() };
    std::uniform_int_distribution<int> pickRule(1, 3);
    GrantUpgrade(tank, state.lastUpgradeLevel, pickRule(rng), serverTick,events);
    return 1;
};

bool ProgressionSystem::SetUpgradeSelection(Tank& tank, std::uint32_t serverTick, std::vector<CombatEvent>& events)
{
    PlayerState& state = tank.GetState();
    if (state.lastUpgradeLevel < state.level && state.lastUpgradeLevel < 10 && state.WaitSelection == false)
    {
        state.lastUpgradeLevel++;
        static std::mt19937 rng{ std::random_device{}() };
        std::vector<UpgradeType> uTmpList
        {
            UpgradeType::upgr_Multishot,
            UpgradeType::upgr_Shield,
            UpgradeType::upgr_Dash,
            UpgradeType::upgr_Attack,
            UpgradeType::upgr_Health,
            UpgradeType::upgr_Speed
        };

        //후보 중 레벨이 최대인 것은 제거
        for (UpgradeType& type : uTmpList)
        {
            int maxLevel = 4;

            switch (type)
            {
            case UpgradeType::upgr_Multishot:
            case UpgradeType::upgr_Shield:
                maxLevel = 3;
                break;

            case UpgradeType::upgr_Dash:
                maxLevel = 2;
                break;

            default:
                break;
            }

            const int index = static_cast<int>(type) - 1;
            if (state.upgrades[index] >= maxLevel)
                type = UpgradeType::upgr_Null;
        }

        uTmpList.erase(
            std::remove_if(uTmpList.begin(), uTmpList.end(),
                [](UpgradeType type)
                {
                    return type == UpgradeType::upgr_Null;
                }),
            uTmpList.end());

        //for (int i = 0; i < 2; i++)
        //{
        //    if (state.upgrades[uTmpList[i]] >= 3) uTmpList[i] = 0;
        //}
        //if (state.upgrades[uTmpList[2]] >= 2) uTmpList[2] = 0;
        //for (int i = 3; i < 6; i++)
        //{
        //    if (state.upgrades[uTmpList[i]] >= 4) uTmpList[i] = 0;
        //}
        //uTmpList.erase(                                                         //에러 생기나 확인
        //    std::remove_if(uTmpList.begin(), uTmpList.end(), [](int n) {
        //        return n == 0;
        //        }),
        //    uTmpList.end()
        //);
        
        //섞기
        int r = 0;
        for (int i = 0; i < 3; i++)
        {
            std::uniform_int_distribution<int> pickRule(0, uTmpList.size() - 1);
            r = pickRule(rng);
            std::swap(uTmpList[i], uTmpList[r]);
        }
        const std::uint32_t mergednum =
            static_cast<std::uint32_t>(state.lastUpgradeLevel) * 512 +
            static_cast<std::uint32_t>(uTmpList[0]) * 64 +
            static_cast<std::uint32_t>(uTmpList[1]) * 8 +
            static_cast<std::uint32_t>(uTmpList[2]);
        state.UList[0] = uTmpList[0];
        state.UList[1] = uTmpList[1];
        state.UList[2] = uTmpList[2];

        CombatEvent e;
        e.kind = CombatEventKind::PlayerSelection;
        e.targetType = static_cast<std::uint8_t>(EntityType::Player);
        e.serverTick = serverTick;
        e.sourceId = static_cast<std::uint32_t>(state.playerId);
        e.targetId = static_cast<std::uint32_t>(state.playerId);
        e.value = static_cast<float>(mergednum);
        e.pos[0] = state.pos[0]; e.pos[1] = state.pos[1]; e.pos[2] = state.pos[2];
        events.push_back(e);

        net::Log(
            "Progression",
            "증강 선택지 발급: playerId=%d, level=%d, choices=[%d,%d,%d]",
            state.playerId,
            state.lastUpgradeLevel,
            static_cast<int>(state.UList[0]),
            static_cast<int>(state.UList[1]),
            static_cast<int>(state.UList[2]));

        state.WaitSelection = true;
        state.SelectionTime = serverTick;
        return 1;
    }
    return 0;
}

bool ProgressionSystem::GrantUpgrade(Tank& tank, int ulevel, int num, std::uint32_t serverTick, std::vector<CombatEvent>& events) //num은 1/2/3.
{
    PlayerState& state = tank.GetState();
    if (num<=0||num>3||ulevel<=1||ulevel>10)  //이전 레벨에서 ulevel로 넘어오는 업그레이드에서, num번째 항목을 택함. 입력이 범위를 벗어날 경우 실패.
    {
        return false;
    }
    if (!state.WaitSelection || ulevel != state.lastUpgradeLevel)
    {
        return false;
    }
    //int mergednum = (num*8 +state.UList[(num-1)%3]);

    //int n = state.UList[(num - 1) % 3];
    //if (n <= 0 or n > 6) return false;
    const UpgradeType type = state.UList[num - 1];

    //if (n == 2 && lvl >= 2) return false;
    //if (n <= 3 && lvl >= 3) return false;
    //else if (lvl >= 4) return false;

    int maxLevel = 4;

    switch (type)
    {
    case UpgradeType::upgr_Multishot:
    case UpgradeType::upgr_Shield:
        maxLevel = 3;
        break;

    case UpgradeType::upgr_Dash:
        maxLevel = 2;
        break;

    default:
        break;
    }
    //int lvl = state.upgrades[n - 1];
    const int index = static_cast<int>(type) - 1;
    const int lvl = state.upgrades[index];

    if (lvl >= maxLevel)
        return false;

    //state.upgrades[state.UList[(num - 1) % 3] - 1]++;

    // 선택한 증강 단계를 실제 능력에 반영한다.
    const int newLevel = ++state.upgrades[index];
    switch (type)
    {
    case UpgradeType::upgr_Multishot:
        tank.SetMultishotLevel(newLevel);
        break;

    case UpgradeType::upgr_Shield:
        tank.SetShieldLevel(newLevel);
        break;

    case UpgradeType::upgr_Dash:
        tank.SetDashLevel(newLevel);
        break;

    case UpgradeType::upgr_Attack:
        tank.SetAttackLevel(newLevel);
        break;

    case UpgradeType::upgr_Speed:
        tank.SetSpeedLevel(newLevel);
        break;

    case UpgradeType::upgr_Health:
        tank.SetHealthLevel(newLevel);
        break;

    default:
        break;
    }

    net::Log(
        "Progression",
        "증강 적용: playerId=%d, ulevel=%d, type=%d, 현재 (%d,%d,%d,%d,%d,%d)",
        state.playerId, ulevel, static_cast<int>(type),
        state.upgrades[0],
        state.upgrades[1],
        state.upgrades[2],
        state.upgrades[3],
        state.upgrades[4],
        state.upgrades[5]);

    state.WaitSelection = false;

    const int mergednum = num * 8 + static_cast<int>(type);

    CombatEvent e;
    e.kind = CombatEventKind::PlayerUpgrade;
    e.targetType = static_cast<std::uint8_t>(EntityType::Player);
    e.serverTick = serverTick;
    e.sourceId = static_cast<std::uint32_t>(state.playerId);
    e.targetId = static_cast<std::uint32_t>(state.playerId);
    e.value = static_cast<float>(mergednum);
    e.pos[0] = state.pos[0]; e.pos[1] = state.pos[1]; e.pos[2] = state.pos[2];
    events.push_back(e);

    return true;
}

void ProgressionSystem::Update(std::vector<Tank>& tanks, float deltaSeconds, std::uint32_t serverTick,
    std::vector<CombatEvent>& events)
{
    if (deltaSeconds <= 0.0f)
        return;

    for (Tank& tank : tanks)
        if (tank.IfWaitingSelection() && tank.GetSelectionTimestamp() + GAME_TICK_HZ* SERVER_UPGRADECHOICE_WAIT_SECOND < serverTick)
            if (RandUpgrade(tank, serverTick,events))
            {
                if (tank.IfUpgradeLeft()) SetUpgradeSelection(tank, serverTick, events);
            }
            
}