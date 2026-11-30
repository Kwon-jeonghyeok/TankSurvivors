#pragma once

#include <array>

namespace RulesConfig
{
    // 라운드 시작 후 보스 집결을 시작할 시간(초). 클라이언트의 노을 전환 기준으로도 사용한다.
    inline constexpr float BOSS_GATHER_START_SECONDS = 60.0f;

    // 공격력·이동 속도·체력 증강의 최대 단계.
    inline constexpr int MAX_STAT_LEVEL = 4;

    // 인덱스는 증강 단계다. 0은 기본값, 1~4는 강화 단계이며 각 값은 해당 단계의 최종 능력치다.

    // 플레이어 포탄 1발의 피해량.
    inline constexpr std::array<float, MAX_STAT_LEVEL + 1> ATTACK_BY_LEVEL
    {
        10.0f, 15.0f, 20.0f, 25.0f, 30.0f
    };

    // 일반 이동의 최대 속도 (월드 좌표 단위/초). 대시 속도는 별도로 정한다.
    inline constexpr std::array<float, MAX_STAT_LEVEL + 1> SPEED_BY_LEVEL
    {
        20.0f, 24.0f, 26.0f, 28.0f, 30.0f
    };

    // 최대 체력. 강화 시 현재 체력의 회복 여부는 Setter에서 처리한다.
    inline constexpr std::array<float, MAX_STAT_LEVEL + 1> HEALTH_BY_LEVEL
    {
        100.0f, 125.0f, 150.0f, 175.0f, 200.0f
    };
}
