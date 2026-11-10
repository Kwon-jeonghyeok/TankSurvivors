#include "NetControl.h"
#include "ByteStream.h"

int EncodeWelcome(int playerId, uint64_t token, char* out)
{
	ByteWriter w(out, WELCOME_LEN);
	w.WriteU32((uint32_t)playerId);
	w.WriteU64(token);
	return w.Ok() ? w.Size() : -1;
}

bool DecodeWelcome(const char* in, int len, int& playerId, uint64_t& token)
{
	if (len != WELCOME_LEN) return false;
	ByteReader r(in, len);
	uint32_t id = 0;
	uint64_t tk = 0;
	if (!r.ReadU32(id) || !r.ReadU64(tk)) return false;
	playerId = (int)id;
	token = tk;
	return true;
}

int EncodeUdpBind(int playerId, char* out)
{
	ByteWriter w(out, UDPBIND_LEN);
	w.WriteU32((uint32_t)playerId);
	return w.Ok() ? w.Size() : -1;
}

bool DecodeUdpBind(const char* in, int len, int& playerId)
{
	if (len != UDPBIND_LEN) return false;
	ByteReader r(in, len);
	uint32_t id = 0;
	if (!r.ReadU32(id)) return false;
	playerId = (int)id;
	return true;
}

int EncodeInput(uint8_t keyBits, char* out)
{
	ByteWriter w(out, INPUT_LEN);
	w.WriteU8(keyBits);
	return w.Ok() ? w.Size() : -1;
}

bool DecodeInput(const char* in, int len, uint8_t& keyBits)
{
	if (len != INPUT_LEN) return false;
	ByteReader r(in, len);
	uint8_t bits = 0;
	if (!r.ReadU8(bits)) return false;
	if ((bits & ~INPUT_VALID_MASK) != 0) return false;   // 쓰지 않는 상위 비트가 켜져 있으면 잘못된 패킷
	keyBits = bits;
	return true;
}

int EncodePose(const PoseSnapshot& snap, char* out, int outCap)
{
	if (snap.count < 0 || snap.count > POSE_MAX_PLAYERS) return -1;

	ByteWriter w(out, outCap);
	w.WriteU32(snap.serverTick);
	w.WriteU8((uint8_t)snap.count);
	for (int i = 0; i < snap.count; i++)
	{
		const PlayerPose& p = snap.players[i];
		w.WriteU32((uint32_t)p.playerId);
		w.WriteF32(p.pos[0]);
		w.WriteF32(p.pos[1]);
		w.WriteF32(p.pos[2]);
		w.WriteF32(p.yaw);
		w.WriteU32(p.lastInputSeq);
	}
	return w.Ok() ? w.Size() : -1;
}

bool DecodePose(const char* in, int len, PoseSnapshot& out)
{
	ByteReader r(in, len);
	PoseSnapshot snap;
	uint8_t n = 0;
	if (!r.ReadU32(snap.serverTick) || !r.ReadU8(n)) return false;
	if (n > POSE_MAX_PLAYERS || len != POSE_HEADER_LEN + POSE_ENTRY_LEN * n)
		return false;                           // 적힌 인원 수와 실제 길이가 다르면 버림

	for (int i = 0; i < n; i++)
	{
		PlayerPose& p = snap.players[i];
		uint32_t id = 0;
		r.ReadU32(id);
		r.ReadF32(p.pos[0]);
		r.ReadF32(p.pos[1]);
		r.ReadF32(p.pos[2]);
		r.ReadF32(p.yaw);
		r.ReadU32(p.lastInputSeq);
		p.playerId = (int)id;
	}
	if (!r.Ok()) return false;

	snap.count = n;
	out = snap;
	return true;
}
