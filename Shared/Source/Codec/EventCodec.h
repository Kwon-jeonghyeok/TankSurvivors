#pragma once
#include <cstdint>
#include <vector>
#include "Game/GameTypes.h"

// =============================================================================
// EventCodec - msg_CombatEvent (TCP 서버→클라) 본문 인코딩·디코딩 (11/15 권정혁)
//
//   본문: [u8 count] + count × [u8 kind][u8 targetType][u32 serverTick][u32 sourceId]
//                              [u32 targetId][u32 projectileId][f32 value][f32 x][f32 y][f32 z]
//   - 사건 1개 = 34바이트, 한 프레임에 최대 14개 (1 + 14×34 = 477 ≤ TCP 본문 최대 508 = 512 - 헤더 4)
//   - 사건이 더 많으면 보내는 쪽이 14개씩 나눠 여러 프레임으로 보낸다
//   - 정수·실수는 ByteWriter/ByteReader 로 네트워크 바이트 순서 변환
// =============================================================================

constexpr int COMBAT_EVENT_SIZE = 34;
constexpr int COMBAT_EVENTS_PER_FRAME = 14;

// events[0..count) 를 out 에 쓴다. 성공하면 쓴 바이트 수, 실패(count 범위·버퍼 부족)하면 -1
int  EncodeCombatEvents(const CombatEvent* events, int count, char* out, int outCap);

// 본문 전체를 읽어 out 에 덧붙인다. 길이·종류가 맞지 않으면 false (이때 out 은 바뀌지 않음)
bool DecodeCombatEvents(const char* in, int len, std::vector<CombatEvent>& out);
