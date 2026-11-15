#include "Net/NetCommon.h"      // winsock 계열을 먼저 (ByteStream 이 htonl 사용)
#include "Codec/EventCodec.h"
#include "Net/ByteStream.h"

int EncodeCombatEvents(const CombatEvent* events, int count, char* out, int outCap)
{
	if (count < 0 || count > COMBAT_EVENTS_PER_FRAME)
		return -1;

	ByteWriter w(out, outCap);
	w.WriteU8(static_cast<std::uint8_t>(count));
	for (int i = 0; i < count; i++)
	{
		const CombatEvent& e = events[i];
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
	}
	return w.Ok() ? w.Size() : -1;
}

bool DecodeCombatEvents(const char* in, int len, std::vector<CombatEvent>& out)
{
	ByteReader r(in, len);
	std::uint8_t count = 0;
	if (!r.ReadU8(count) || count > COMBAT_EVENTS_PER_FRAME)
		return false;
	if (len != 1 + count * COMBAT_EVENT_SIZE)       // 길이가 정확히 맞아야 받는다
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

		if (kind == 0 || kind > static_cast<std::uint8_t>(CombatEventKind::Despawn))
			return false;                           // 모르는 종류
		e.kind = static_cast<CombatEventKind>(kind);
		decoded.push_back(e);
	}
	if (!r.Ok())
		return false;

	out.insert(out.end(), decoded.begin(), decoded.end());
	return true;
}
