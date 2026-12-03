#include "Net/NetCommon.h"      // winsock 계열을 먼저 (ByteStream 이 htonl 사용)
#include "Codec/EventCodec.h"
#include "Codec/Protocol.h"
#include "Net/ByteStream.h"

#include <cmath>
#include <cstring>

namespace
{
    bool IsValidBossSpawn(const CombatEvent& e)
    {
        const BossSpawnData& data = e.bossSpawn;
        return e.targetType == static_cast<std::uint8_t>(EntityType::Boss) &&
            e.targetId != 0 && std::isfinite(data.size) && data.size > 0.0f &&
            std::isfinite(data.hp) && data.hp >= 0.0f &&
            std::isfinite(data.maxHp) && data.maxHp > 0.0f && data.hp <= data.maxHp &&
            std::isfinite(e.pos[0]) && std::isfinite(e.pos[1]) && std::isfinite(e.pos[2]);
    }

	bool IsValidCageSpawn(const CombatEvent& e)
	{
		if (e.targetType != static_cast<std::uint8_t>(EntityType::Cage) ||
			e.targetId == 0 || e.sourceId == 0 || e.cageSpawn.targetPlayerId == 0 ||
			!std::isfinite(e.value) || e.value <= 0.0f)
		{
			return false;
		}
		for (int i = 0; i < 3; ++i)
		{
			if (!std::isfinite(e.pos[i]) || !std::isfinite(e.cageSpawn.size[i]) ||
				e.cageSpawn.size[i] <= 0.0f)
			{
				return false;
			}
		}
		return true;
	}

    bool IsValidBossHp(const CombatEvent& e)
    {
        return e.targetType == static_cast<std::uint8_t>(EntityType::Boss) &&
            e.targetId != 0 && std::isfinite(e.value) && e.value >= 0.0f &&
            std::isfinite(e.bossHp.maxHp) && e.bossHp.maxHp > 0.0f &&
            e.value <= e.bossHp.maxHp;
    }

    // [11/27] 결과 통계: 플레이어 대상, 시간·피해는 0 이상 유한값, 레벨 1 이상
    bool IsValidPlayerResult(const CombatEvent& e)
    {
        const PlayerResultData& r = e.playerResult;
        return e.targetType == static_cast<std::uint8_t>(EntityType::Player) &&
            e.targetId != 0 && std::isfinite(e.value) && e.value >= 0.0f &&
            std::isfinite(r.damageTaken) && r.damageTaken >= 0.0f && r.level >= 1;
    }
}

int EncodeCombatEvents(const CombatEvent* events, int count, char* out, int outCap)
{
	if (count < 0 || count > COMBAT_EVENTS_PER_FRAME || out == nullptr ||
		(count > 0 && events == nullptr))
		return -1;

	ByteWriter w(out, outCap);
	w.WriteU8(static_cast<std::uint8_t>(count));
	for (int i = 0; i < count; i++)
	{
		const CombatEvent& e = events[i];
		if ((e.kind == CombatEventKind::BossSpawn && !IsValidBossSpawn(e)) ||
			(e.kind == CombatEventKind::CageSpawn && !IsValidCageSpawn(e)) ||
			(e.kind == CombatEventKind::BossHp && !IsValidBossHp(e)) ||
			(e.kind == CombatEventKind::PlayerResult && !IsValidPlayerResult(e)))   // [11/27]
			return -1;
		w.WriteU8(static_cast<std::uint8_t>(e.kind));
		w.WriteU8(e.targetType);
		w.WriteU32(e.serverTick);
		w.WriteU32(e.sourceId);
		w.WriteU32(e.targetId);
		w.WriteU32(e.projectileId);
		w.WriteF32(e.value);
		w.WriteF32(e.pos[0]);
		w.WriteF32(e.pos[1]);
		w.WriteF32(e.pos[2]);
		if (e.kind == CombatEventKind::BossSpawn)
		{
			w.WriteF32(e.bossSpawn.size);
			w.WriteF32(e.bossSpawn.hp);
			w.WriteF32(e.bossSpawn.maxHp);
		}
		else if (e.kind == CombatEventKind::CageSpawn)
		{
			w.WriteU32(e.cageSpawn.targetPlayerId);
			for (float size : e.cageSpawn.size)
				w.WriteF32(size);
		}
		else if (e.kind == CombatEventKind::BossHp)
		{
			w.WriteF32(e.bossHp.maxHp);
		}
		else if (e.kind == CombatEventKind::PlayerResult)   // [11/27]
		{
			w.WriteU32(e.playerResult.kills);
			w.WriteU32(e.playerResult.xp);
			w.WriteU32(e.playerResult.orbs);
			w.WriteU8(e.playerResult.level);
			w.WriteU8(e.playerResult.deaths);
			w.WriteU8(e.playerResult.items);
			w.WriteF32(e.playerResult.damageTaken);
		}
	}
	return w.Ok() ? w.Size() : -1;
}

bool DecodeCombatEvents(const char* in, int len, std::vector<CombatEvent>& out)
{
	if (in == nullptr || len < 1)
		return false;

	ByteReader r(in, len);
	std::uint8_t count = 0;
	if (!r.ReadU8(count) || count > COMBAT_EVENTS_PER_FRAME)
		return false;
	if (len < 1 + count * COMBAT_EVENT_SIZE)       // 기본 필드와 종류별 추가 필드를 각각 검사한다.
		return false;

	std::vector<CombatEvent> decoded;
	decoded.reserve(count);
	for (int i = 0; i < count; i++)
	{
		CombatEvent e;
		std::uint8_t kind = 0;
		r.ReadU8(kind);
		r.ReadU8(e.targetType);
		r.ReadU32(e.serverTick);
		r.ReadU32(e.sourceId);
		r.ReadU32(e.targetId);
		r.ReadU32(e.projectileId);
		r.ReadF32(e.value);
		r.ReadF32(e.pos[0]);
		r.ReadF32(e.pos[1]);
		r.ReadF32(e.pos[2]);

		if (kind == 0 || kind > static_cast<std::uint8_t>(COMBAT_EVENT_KIND_LAST))   // [11/20] 마지막 종류 상수로
			return false;                           // 모르는 종류
		e.kind = static_cast<CombatEventKind>(kind);
		if (e.kind == CombatEventKind::BossSpawn)
		{
			r.ReadF32(e.bossSpawn.size);
			r.ReadF32(e.bossSpawn.hp);
			r.ReadF32(e.bossSpawn.maxHp);
			if (!r.Ok() || !IsValidBossSpawn(e))
				return false;
		}
		else if (e.kind == CombatEventKind::CageSpawn)
		{
			r.ReadU32(e.cageSpawn.targetPlayerId);
			for (float& size : e.cageSpawn.size)
				r.ReadF32(size);
			if (!r.Ok() || !IsValidCageSpawn(e))
				return false;
		}
		else if (e.kind == CombatEventKind::BossHp)
		{
			r.ReadF32(e.bossHp.maxHp);
			if (!r.Ok() || !IsValidBossHp(e))
				return false;
		}
		else if (e.kind == CombatEventKind::PlayerResult)   // [11/27]
		{
			r.ReadU32(e.playerResult.kills);
			r.ReadU32(e.playerResult.xp);
			r.ReadU32(e.playerResult.orbs);
			r.ReadU8(e.playerResult.level);
			r.ReadU8(e.playerResult.deaths);
			r.ReadU8(e.playerResult.items);
			r.ReadF32(e.playerResult.damageTaken);
			if (!r.Ok() || !IsValidPlayerResult(e))
				return false;
		}
		decoded.push_back(e);
	}
	if (!r.Ok() || r.Remaining() != 0)
		return false;

	out.insert(out.end(), decoded.begin(), decoded.end());
	return true;
}

int EncodeLobbyState(const std::vector<LobbyPlayerInfo>& players, char* out, int outCap)
{
	if (players.size() > static_cast<std::size_t>(GAME_MAX_PLAYERS))
		return -1;

	ByteWriter w(out, outCap);
	w.WriteU8(static_cast<std::uint8_t>(players.size()));
	for (const LobbyPlayerInfo& p : players)
	{
		char name[LOBBY_NAME_LEN] = {};
		std::memcpy(name, p.nickname, LOBBY_NAME_LEN - 1);     // 마지막 칸은 항상 '\0'
		w.WriteU32(p.playerId);
		w.WriteU8(p.status);                                // [12/03] 대기 중·준비 완료·게임 중
		w.WriteBytes(name, LOBBY_NAME_LEN);
	}
	return w.Ok() ? w.Size() : -1;
}

bool DecodeLobbyState(const char* in, int len, std::vector<LobbyPlayerInfo>& out)
{
	ByteReader r(in, len);
	std::uint8_t count = 0;
	if (!r.ReadU8(count) || count > GAME_MAX_PLAYERS || len != 1 + count * LOBBY_ENTRY_SIZE)
		return false;

	std::vector<LobbyPlayerInfo> decoded(count);
	for (LobbyPlayerInfo& p : decoded)
	{
		std::uint8_t status = 0;
		r.ReadU32(p.playerId);
		r.ReadU8(status);
		r.ReadBytes(p.nickname, LOBBY_NAME_LEN);
		if (status > LOBBY_STATUS_LAST)                    // [12/03] 모르는 상태값은 형식 오류
			return false;
		p.status = status;
		p.nickname[LOBBY_NAME_LEN - 1] = '\0';
	}
	if (!r.Ok())
		return false;

	out = decoded;
	return true;
}
