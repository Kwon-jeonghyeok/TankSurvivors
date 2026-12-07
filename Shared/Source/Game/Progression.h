#pragma once
#include "Game/GameTypes.h"     // MonsterType

// =============================================================================
// Progression.h — 경험치·레벨 규칙 표 (11/17 권정혁)
//   - 서버: 경험치구 생성량(XpForMonster)·레벨 판정(LevelForXp)
//   - 클라: 경험치 바 (현재 레벨 구간의 진행률)
//   - 레벨업 효과·증강 선택은 11/18 신승민 일정. 이 표는 "몇 경험치에 몇 레벨" 만 정한다
//
// =============================================================================

constexpr int GAME_MAX_LEVEL = 10;

// GAME_LEVEL_XP_TOTAL[L] = 레벨 L 이 되는 데 필요한 "누적" 경험치 (인덱스 0 은 쓰지 않음)
constexpr int GAME_LEVEL_XP_TOTAL[GAME_MAX_LEVEL + 1] =
{
	0,      // (사용 안 함)
	0,      // 1레벨 (시작)
	4,     // 2
	12,     // 3		15s
	23,     // 4
	37,     // 5
	57,    // 6		30s
	77,    // 7  ← 보스 전 전원 최소 목표
	99,    // 8
	123,    // 9
	149     // 10 ← 최대 레벨
};

// 몬스터 종류별 경험치구 1개의 경험치량 (강할수록 많이)
inline int XpForMonster(MonsterType type)
{
	switch (type)
	{
	case MonsterType::Melee:      return 2;
	case MonsterType::Ranged:     return 3;
	case MonsterType::Dash:       return 4;
	case MonsterType::HeavyMelee: return 5;
	}
	return 1;
}

// 누적 경험치 → 레벨 (1 ~ GAME_MAX_LEVEL)
inline int LevelForXp(int totalXp)
{
	int level = 1;
	while (level < GAME_MAX_LEVEL && totalXp >= GAME_LEVEL_XP_TOTAL[level + 1])
		++level;
	return level;
}

//11/25