#pragma once
#include "Game/GameTypes.h"     // MonsterType

// =============================================================================
// Progression.h — 경험치·레벨 규칙 표 (11/17 권정혁)
//   - 서버: 경험치구 생성량(XpForMonster)·레벨 판정(LevelForXp)
//   - 클라: 경험치 바 (현재 레벨 구간의 진행률)
//   - 레벨업 효과·증강 선택은 11/18 신승민 일정. 이 표는 "몇 경험치에 몇 레벨" 만 정한다
//
// [밸런스 기준] 보스 전(300초) 몬스터 전부를 처치·획득했을 때 총 경험치 ≈ 660~720
//   (1초 1마리 스폰, 해금 0·15·30·45초, 종류 균등 선택. 실제 지형으로 20판 모의 → 평균 691, 최소 666)
//   - 3명이 똑같이 나누면      : 각 220 → 전원 8레벨            (3 × 220 = 660)
//   - 한 명이 몰아서 먹으면    : 328 + 166 + 166 = 660 → 10 / 7 / 7
//     → 위 두 식이 같은 총량이 되도록 7→8, 8→9, 9→10 구간을 모두 54 로 맞췄다
//   - 7레벨(166)까지는 총량의 약 75%. 보스 직전 남은 몬스터·못 주운 구슬이 있어도 전원 7레벨 가능
//   - 스폰 간격·해금 시간·몬스터 종류가 바뀌면 이 표를 다시 맞춘다 (서버 콘솔 p 로 총량 확인)
// =============================================================================

constexpr int GAME_MAX_LEVEL = 10;

// GAME_LEVEL_XP_TOTAL[L] = 레벨 L 이 되는 데 필요한 "누적" 경험치 (인덱스 0 은 쓰지 않음)
//   구간 필요량: 1→2 4, 2→3 8, 3→4 11, 4→5 14, 5→6 17, 6→7 20, 7→8 22, 8→9 24, 9→10 26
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
	99,    // 8  ← 3명이 똑같이 나눴을 때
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