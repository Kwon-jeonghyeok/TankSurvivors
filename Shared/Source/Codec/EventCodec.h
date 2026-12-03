#pragma once
#include <cstdint>
#include <vector>
#include "Game/GameTypes.h"

// =============================================================================
// EventCodec - msg_CombatEvent (TCP 서버→클라) 본문 인코딩·디코딩 (11/15 권정혁)
//
//   본문: [u8 count] + count × [u8 kind][u8 targetType][u32 serverTick][u32 sourceId]
//                              [u32 targetId][u32 projectileId][f32 value][f32 x][f32 y][f32 z]
//   - 기본 사건은 34바이트. BossSpawn은 [f32 size][f32 hp][f32 maxHp]를 덧붙여 46바이트.
//   - CageSpawn은 [u32 targetPlayerId][f32 sizeX/sizeY/sizeZ]를 덧붙여 50바이트.
//   - BossHp는 [f32 maxHp]를 덧붙여 38바이트. 현재 HP는 value에 담는다.
//   - [11/27] PlayerResult는 [u32 kills][u32 xp][u32 orbs][u8 level][u8 deaths][u8 items][f32 damageTaken]를
//     덧붙여 53바이트. 판 진행 시간(초)은 value에 담는다.
//   - 프레임당 최대 14개이며, 실제 본문도 508바이트 이하로 나눠야 한다.
//   - 보내는 쪽은 사건 수와 직렬화 크기를 함께 확인해 순서대로 묶는다.
//   - 정수·실수는 ByteWriter/ByteReader 로 네트워크 바이트 순서 변환
// =============================================================================

constexpr int COMBAT_EVENT_SIZE = 34;
constexpr int BOSS_SPAWN_EXTRA_SIZE = 12;
constexpr int CAGE_SPAWN_EXTRA_SIZE = 16;
constexpr int BOSS_HP_EXTRA_SIZE = 4;
constexpr int PLAYER_RESULT_EXTRA_SIZE = 19;   // [11/27]
constexpr int COMBAT_EVENTS_PER_FRAME = 14;

constexpr int GetCombatEventEncodedSize(CombatEventKind kind)
{
    if (kind == CombatEventKind::BossSpawn)
        return COMBAT_EVENT_SIZE + BOSS_SPAWN_EXTRA_SIZE;
    if (kind == CombatEventKind::CageSpawn)
        return COMBAT_EVENT_SIZE + CAGE_SPAWN_EXTRA_SIZE;
    if (kind == CombatEventKind::BossHp)
        return COMBAT_EVENT_SIZE + BOSS_HP_EXTRA_SIZE;
    if (kind == CombatEventKind::PlayerResult)
        return COMBAT_EVENT_SIZE + PLAYER_RESULT_EXTRA_SIZE;
    return COMBAT_EVENT_SIZE;
}

// events[0..count) 를 out 에 쓴다. 성공하면 쓴 바이트 수, 실패(count 범위·버퍼 부족)하면 -1
int  EncodeCombatEvents(const CombatEvent* events, int count, char* out, int outCap);

// 본문 전체를 읽어 out 에 덧붙인다. 길이·종류가 맞지 않으면 false (이때 out 은 바뀌지 않음)
bool DecodeCombatEvents(const char* in, int len, std::vector<CombatEvent>& out);

// =============================================================================
// msg_LobbyState (TCP 서버→클라, 11/15) - 로비 참가자 목록
//   본문: [u8 count] + count × [u32 playerId][u8 ready][char nickname[16]]  (1명 21바이트, 최대 3명)
//   서버가 입장(WELCOME)·준비 변경·퇴장 때마다 전원에게 다시 보낸다 (목록 전체를 보내므로 순서 걱정 없음)
// =============================================================================
constexpr int LOBBY_ENTRY_SIZE = 21;
constexpr int LOBBY_NAME_LEN = 16;          // 끝의 '\0' 포함 (MsgEnterLobby::nickname 과 같음)

// [12/03] 로비 칸의 상태 (예전 ready 1바이트 자리를 그대로 씀)
enum LobbyStatus : std::uint8_t
{
	LOBBY_WAITING = 0,      // 대기 중: 로비에서 준비 전 (로비로 복귀한 판 참가자 포함)
	LOBBY_READY   = 1,      // 준비 완료
	LOBBY_INGAME  = 2,      // 게임 중: 판에 들어가 있음 (재접속을 마친 사람 포함)
	LOBBY_STATUS_LAST = LOBBY_INGAME
};

struct LobbyPlayerInfo
{
	std::uint32_t playerId = 0;
	std::uint8_t  status = LOBBY_WAITING;  // LobbyStatus
	char          nickname[LOBBY_NAME_LEN]{};
};

int  EncodeLobbyState(const std::vector<LobbyPlayerInfo>& players, char* out, int outCap);   // 실패 -1
bool DecodeLobbyState(const char* in, int len, std::vector<LobbyPlayerInfo>& out);          // 실패 시 out 그대로
