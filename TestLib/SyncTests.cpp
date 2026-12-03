#include "Net/NetCommon.h"          // winsock 계열을 먼저
#include "SyncTests.h"

#include <cstdio>
#include <cstring>
#include <limits>
#include <memory>
#include <vector>

#include "Net/NetInterface.h"       // NetQueue, LatestMailbox, UdpEvent
#include "Net/UdpPacket.h"
#include "Net/TcpFrame.h"
#include "Net/NetControl.h"
#include "Net/WinsockContext.h"
#include "Codec/EventCodec.h"
#include "Codec/UdpCodec.h"
#include "Codec/Protocol.h"

namespace
{
	int g_pass = 0;
	int g_fail = 0;

	void Check(bool ok, const char* what)
	{
		if (ok) { g_pass++; std::printf("  [통과] %s\n", what); }
		else    { g_fail++; std::printf("  [실패] %s\n", what); }
	}

	// ---- 1. 최신값 보관함 ---------------------------------------------------------
	void TestMailbox()
	{
		std::printf("\n[1] 최신값 보관함 (LatestMailbox)\n");
		LatestMailbox<std::uint64_t, int> box;

		box.Replace(1, 100, 10);
		box.Replace(1, 101, 11);                       // 같은 키 → 덮어씀
		box.Replace(2, 200, 5);                        // 다른 키 → 따로 보관
		const bool oldRejected = !box.Replace(1, 99, 9);   // 늦게 온(seq 작은) 값 → 무시

		std::vector<int> out;
		const std::size_t n = box.TakeAll(out);
		int v1 = 0, v2 = 0;
		for (int v : out) { if (v >= 100 && v < 200) v1 = v; else v2 = v; }

		Check(n == 2, "키 2개 → 칸 2개만 나옴 (값 4번 넣어도)");
		Check(v1 == 101, "같은 키는 마지막 값(101)으로 덮어씀");
		Check(oldRejected && v1 != 99, "seq 가 더 작은 늦은 값은 덮어쓰지 않음");
		Check(v2 == 200, "다른 키 값은 그대로");

		std::vector<int> again;
		Check(box.TakeAll(again) == 0, "꺼낸 뒤에는 비어 있음 (같은 값을 두 번 처리하지 않음)");

		// 메인이 멈춘 상황: 1000번 덮어써도 칸은 1개
		for (std::uint32_t s = 1; s <= 1000; s++) box.Replace(7, static_cast<int>(s), s);
		std::vector<int> burst;
		box.TakeAll(burst);
		Check(burst.size() == 1 && burst[0] == 1000, "1000번 받아도 최신 1개만 남음 (큐처럼 쌓이지 않음)");
	}

	// ---- 2. 큐 상한 -----------------------------------------------------------------
	void TestQueue()
	{
		std::printf("\n[2] 제어 큐 (NetQueue)\n");
		NetQueue<int> q(4);
		bool allPushed = q.Push(1) && q.Push(2) && q.Push(3) && q.Push(4);
		Check(allPushed, "용량(4)까지는 들어감");
		Check(!q.Push(5), "가득 차면 넣기 실패 (메모리 무한 증가 없음)");

		int a = 0, b = 0;
		q.TryPop(a); q.TryPop(b);
		Check(a == 1 && b == 2, "넣은 순서대로 나옴 (제어 패킷 순서 보장)");
		int x = 0; q.TryPop(x); q.TryPop(x);
		Check(!q.TryPop(x), "비면 기다리지 않고 false");
	}

	// ---- 3. UDP 헤더 (토큰·순번) ------------------------------------------------------
	void TestUdpHeader()
	{
		std::printf("\n[3] UDP 헤더 (type·seq·token)\n");
		char payload[4] = { 1, 2, 3, 4 };
		char pkt[UDP_MAX_PACKET];
		const std::uint64_t token = 0x1122334455667788ull;   // 상위 32비트도 있는 토큰
		const int n = BuildUdpPacket(msg_UserInput, 0xABCDEF01u, token, payload, 4, pkt, sizeof(pkt));

		UdpHeader h{};
		const bool ok = ParseUdpPacket(pkt, n, h);
		Check(n == UDP_HEADER + 4 && ok, "헤더 16바이트 + 본문 4바이트");
		Check(h.type == msg_UserInput && h.seq == 0xABCDEF01u, "type·seq 그대로");
		Check(h.token == token, "64비트 token 상·하위 모두 그대로 (htonl 2번)");
		Check(std::memcmp(pkt + UDP_HEADER, payload, 4) == 0, "본문 그대로");

		Check(!ParseUdpPacket(pkt, 10, h), "16바이트보다 짧은 패킷은 거절");
		Check(!ParseUdpPacket(pkt, n - 1, h), "헤더의 본문 길이와 받은 크기가 다르면 거절");
	}

	// ---- 4. 제어 메시지 ------------------------------------------------------------
	void TestControl()
	{
		std::printf("\n[4] 제어 메시지 (WELCOME·INPUT·POSE)\n");
		char buf[64];
		int pid = 0; std::uint64_t tok = 0;
		int n = EncodeWelcome(3, 0xCAFEBABE12345678ull, buf);
		Check(DecodeWelcome(buf, n, pid, tok) && pid == 3 && tok == 0xCAFEBABE12345678ull, "WELCOME playerId·token 왕복");
		Check(!DecodeWelcome(buf, n - 1, pid, tok), "WELCOME 길이 틀리면 거절");

		std::uint8_t bits = 0;
		n = EncodeInput(INPUT_FORWARD | INPUT_JUMP, buf);
		Check(DecodeInput(buf, n, bits) && bits == (INPUT_FORWARD | INPUT_JUMP), "INPUT 키 비트 왕복");
		buf[0] = static_cast<char>(0x80);
		Check(!DecodeInput(buf, 1, bits), "쓰지 않는 비트가 켜진 INPUT 은 거절");

		PoseSnapshot snap;
		snap.serverTick = 777; snap.count = 3;
		for (int i = 0; i < 3; i++) {
			snap.players[i].playerId = i + 1;
			snap.players[i].pos[0] = 1.5f * i; snap.players[i].pos[1] = -2.0f; snap.players[i].pos[2] = 3.25f;
			snap.players[i].yaw = 359.5f; snap.players[i].lastInputSeq = 1000u + i;
		}
		char pose[128];
		n = EncodePose(snap, pose, sizeof(pose));
		PoseSnapshot got;
		const bool ok = DecodePose(pose, n, got);
		Check(ok && got.count == 3 && got.serverTick == 777 && got.players[2].lastInputSeq == 1002u &&
			got.players[1].pos[0] == 1.5f && got.players[0].yaw == 359.5f, "POSE 3명 왕복 (float 비트 그대로)");
		Check(!DecodePose(pose, n - 1, got), "POSE 길이 틀리면 거절");
	}

	// ---- 5. 전투 사건 묶음 ----------------------------------------------------------
	void TestCombatEvents()
	{
		std::printf("\n[5] 전투 사건 묶음 (msg_CombatEvent)\n");
		CombatEvent e[COMBAT_EVENTS_PER_FRAME + 1];
		for (int i = 0; i <= COMBAT_EVENTS_PER_FRAME; i++)
		{
			e[i].kind = static_cast<CombatEventKind>(1 + i % 7);
			e[i].targetType = static_cast<std::uint8_t>(EntityType::Monster);
			e[i].serverTick = 500u + i; e[i].sourceId = 1; e[i].targetId = 9000u + i;
			e[i].projectileId = 42; e[i].value = 0.5f * i;
			e[i].pos[0] = -1.0f; e[i].pos[1] = 2.0f; e[i].pos[2] = 3.0f;
			if (e[i].kind == CombatEventKind::BossSpawn)
			{
				e[i].targetType = static_cast<std::uint8_t>(EntityType::Boss);
				e[i].bossSpawn = { 1.5f + static_cast<float>(i), 75.5f, 200.75f };
			}
		}
		char buf[TCP_MAX_PAYLOAD];
		const int n = EncodeCombatEvents(e, COMBAT_EVENTS_PER_FRAME, buf, sizeof(buf));
		std::vector<CombatEvent> out;
		const bool ok = DecodeCombatEvents(buf, n, out);
		bool same = ok && out.size() == static_cast<std::size_t>(COMBAT_EVENTS_PER_FRAME);
		for (int i = 0; same && i < COMBAT_EVENTS_PER_FRAME; i++)
		{
			same = out[i].kind == e[i].kind && out[i].targetId == e[i].targetId && out[i].value == e[i].value;
			if (same && e[i].kind == CombatEventKind::BossSpawn)
			{
				same = out[i].targetType == e[i].targetType &&
					out[i].bossSpawn.size == e[i].bossSpawn.size &&
					out[i].bossSpawn.hp == e[i].bossSpawn.hp &&
					out[i].bossSpawn.maxHp == e[i].bossSpawn.maxHp &&
					out[i].pos[0] == e[i].pos[0] && out[i].pos[1] == e[i].pos[1] &&
					out[i].pos[2] == e[i].pos[2];
			}
		}
		Check(n > 0 && n <= TCP_MAX_PAYLOAD, "14개 묶음이 TCP 본문 최대(508바이트) 안에 들어감");
		Check(same, "14개 왕복 (종류·대상·값)");
		Check(EncodeCombatEvents(e, COMBAT_EVENTS_PER_FRAME + 1, buf, sizeof(buf)) == -1, "15개는 인코딩 거절 (보내는 쪽이 나눠야 함)");

		std::vector<CombatEvent> bad;
		Check(!DecodeCombatEvents(buf, n - 1, bad) && bad.empty(), "길이가 1바이트라도 틀리면 거절하고 출력 안 건드림");
		if (n > 0 && n < static_cast<int>(sizeof(buf)))
			buf[n] = 0;
		Check(n > 0 && n < static_cast<int>(sizeof(buf)) &&
			!DecodeCombatEvents(buf, n + 1, bad) && bad.empty(), "추가 바이트가 남아도 거절");
		buf[1] = 99;   // 첫 사건 종류를 모르는 값으로
		Check(!DecodeCombatEvents(buf, n, bad), "모르는 사건 종류는 거절");

		CombatEvent boss = e[1];
		boss.bossSpawn.size = 0.0f;
		Check(EncodeCombatEvents(&boss, 1, buf, sizeof(buf)) == -1,
			"BossSpawn의 잘못된 크기는 거절");

		CombatEvent bosses[12];
		for (CombatEvent& entry : bosses)
			entry = e[1];
		const int bossBytes = EncodeCombatEvents(bosses, 11, buf, sizeof(buf));
		std::vector<CombatEvent> decodedBosses;
		Check(bossBytes == 507 && DecodeCombatEvents(buf, bossBytes, decodedBosses) &&
			decodedBosses.size() == 11, "BossSpawn 11개는 507바이트로 송수신");
		Check(!DecodeCombatEvents(buf, bossBytes - 1, bad) && bad.empty(),
			"BossSpawn 추가 필드가 잘리면 거절");
		Check(EncodeCombatEvents(bosses, 12, buf, sizeof(buf)) == -1,
			"BossSpawn 12개는 TCP 본문 초과로 거절");

	}

	// ---- 6. 로비 상태 ----------------------------------------------------------------
	void TestLobbyState()
	{
		std::printf("\n[6] 로비 상태 (msg_LobbyState)\n");
		std::vector<LobbyPlayerInfo> in(3);
		const char* names[3] = { "Aye", "ThisNameIsTooLongForLobby", "C" };
		const LobbyStatus statuses[3] = { LOBBY_READY, LOBBY_WAITING, LOBBY_INGAME };
		for (int i = 0; i < 3; i++) {
			in[i].playerId = 10u + i;
			in[i].status = statuses[i];
			std::strncpy(in[i].nickname, names[i], LOBBY_NAME_LEN);   // 16자 이상은 잘림
		}
		char buf[TCP_MAX_PAYLOAD];
		const int n = EncodeLobbyState(in, buf, sizeof(buf));
		std::vector<LobbyPlayerInfo> out;
		const bool ok = DecodeLobbyState(buf, n, out);
		Check(n == 1 + 3 * LOBBY_ENTRY_SIZE && ok && out.size() == 3, "3명 왕복 (1 + 3×21 바이트)");
		Check(ok && out.size() == 3 &&
			out[0].playerId == 10u &&
			out[0].status == LOBBY_READY &&
			out[1].status == LOBBY_WAITING &&
			out[2].status == LOBBY_INGAME &&
			std::strcmp(out[0].nickname, "Aye") == 0,
			"ID·로비 상태 3종·닉네임 왕복");
		Check(ok && std::strlen(out[1].nickname) == LOBBY_NAME_LEN - 1, "긴 닉네임은 15자로 잘리고 항상 '\\0' 로 끝남");

		std::vector<LobbyPlayerInfo> four(4);
		Check(EncodeLobbyState(four, buf, sizeof(buf)) == -1, "4명 이상은 인코딩 거절");
		Check(!DecodeLobbyState(buf, n - 1, out), "길이 틀리면 거절");
	}

	void TestBossState()
	{
		std::printf("\n[UDP] 보스 상태 (msg_BossState)\n");
		MsgBossDisp state{};
		state.m_Time = 0x01234567u;
		state.m_Id = 0xF1234567u;
		state.m_Type = EntityType::Boss;
		state.m_Pos[0] = -12.5f;
		state.m_Pos[1] = 3.25f;
		state.m_Pos[2] = 80.0f;
		state.m_Rot = 315.5f;
		state.m_Size = 12.5f;
		char* encoded = nullptr;
		const int length = UdpCodecEncode(&state, msg_BossState, encoded);
		const std::unique_ptr<char[]> payload(encoded);
		Check(length == BOSS_STATE_PAYLOAD_SIZE && payload != nullptr,
			"BOSS_STATE 본문은 29바이트");
		if (length != BOSS_STATE_PAYLOAD_SIZE || !payload)
			return;

		void* decoded = nullptr;
		const bool ok = UdpCodecTryDecode(msg_BossState, payload.get(), decoded);
		const std::unique_ptr<MsgBossDisp> result(static_cast<MsgBossDisp*>(decoded));
		Check(ok && result && result->m_Time == state.m_Time && result->m_Id == state.m_Id &&
			result->m_Type == state.m_Type && result->m_Rot == state.m_Rot &&
			result->m_Size == state.m_Size && result->m_Pos[0] == state.m_Pos[0] &&
			result->m_Pos[1] == state.m_Pos[1] && result->m_Pos[2] == state.m_Pos[2],
			"보스 ID·틱·위치·회전·크기 왕복");
		Check(static_cast<unsigned char>(payload[0]) == 0x01 &&
			static_cast<unsigned char>(payload[1]) == 0x23 &&
			static_cast<unsigned char>(payload[4]) == 0xF1 &&
			static_cast<unsigned char>(payload[25]) == 0x41 &&
			static_cast<unsigned char>(payload[26]) == 0x48,
			"정수와 실수는 네트워크 바이트 순서로 기록");

		payload[24] = static_cast<char>(EntityType::Monster);
		decoded = nullptr;
		const bool wrongType = UdpCodecTryDecode(msg_BossState, payload.get(), decoded);
		const std::unique_ptr<MsgBossDisp> wrongResult(static_cast<MsgBossDisp*>(decoded));
		Check(!wrongType && !wrongResult, "보스가 아닌 개체 종류는 거절");
		payload[24] = static_cast<char>(EntityType::Boss);
		for (int i = 25; i < 29; ++i)
			payload[i] = 0;
		decoded = nullptr;
		const bool zeroSize = UdpCodecTryDecode(msg_BossState, payload.get(), decoded);
		const std::unique_ptr<MsgBossDisp> zeroResult(static_cast<MsgBossDisp*>(decoded));
		Check(!zeroSize && !zeroResult, "크기가 0인 보스 상태는 거절");

		state.m_Size = std::numeric_limits<float>::quiet_NaN();
		encoded = nullptr;
		const int invalidLength = UdpCodecEncode(&state, msg_BossState, encoded);
		const std::unique_ptr<char[]> invalidPayload(encoded);
		Check(invalidLength == 0 && !invalidPayload, "NaN 크기는 인코딩하지 않음");
	}


	void TestCageEvents()
	{
		std::printf("\n[TCP] 케이지 생성·삭제\n");
		CombatEvent events[3]{};
		events[0].kind = CombatEventKind::BossSpawn;
		events[0].targetType = static_cast<std::uint8_t>(EntityType::Boss);
		events[0].targetId = 7;
		events[0].bossSpawn = { 2.0f, 100.0f, 200.0f };
		CombatEvent& cage = events[1];
		cage.kind = CombatEventKind::CageSpawn;
		cage.targetType = static_cast<std::uint8_t>(EntityType::Cage);
		cage.serverTick = 100;
		cage.sourceId = 7;
		cage.targetId = 9;
		cage.pos[0] = -25.5f;
		cage.pos[1] = 12.0f;
		cage.pos[2] = 31.25f;
		cage.value = 10.0f;
		cage.cageSpawn.targetPlayerId = 2;
		cage.cageSpawn.size[0] = 100.0f;
		cage.cageSpawn.size[1] = 20.0f;
		cage.cageSpawn.size[2] = 100.0f;
		events[2] = cage;
		events[2].kind = CombatEventKind::Despawn;

		char payload[TCP_MAX_PAYLOAD];
		const int bytes = EncodeCombatEvents(events, 3, payload, sizeof(payload));
		std::vector<CombatEvent> decoded;
		const bool ok = DecodeCombatEvents(payload, bytes, decoded);
		Check(bytes == 131 && ok && decoded.size() == 3,
			"BossSpawn·CageSpawn·Despawn 혼합 본문은 131바이트");
		Check(ok && decoded.size() == 3 && decoded[0].bossSpawn.hp == 100.0f &&
			decoded[1].targetId == 9 && decoded[1].sourceId == 7 &&
			decoded[1].cageSpawn.targetPlayerId == 2 && decoded[1].value == 10.0f &&
			decoded[1].pos[0] == -25.5f && decoded[1].pos[1] == 12.0f &&
			decoded[1].pos[2] == 31.25f && decoded[1].cageSpawn.size[0] == 100.0f &&
			decoded[1].cageSpawn.size[1] == 20.0f && decoded[1].cageSpawn.size[2] == 100.0f &&
			decoded[2].kind == CombatEventKind::Despawn && decoded[2].targetId == 9 &&
			decoded[2].targetType == static_cast<std::uint8_t>(EntityType::Cage),
			"케이지 ID·대상·중심·크기·지속 시간과 삭제 종류 유지");
		std::vector<CombatEvent> bad;
		Check(!DecodeCombatEvents(payload, bytes - 1, bad) && bad.empty(),
			"케이지 혼합 본문이 잘리면 출력을 변경하지 않음");

		CombatEvent batch[11];
		for (CombatEvent& entry : batch)
			entry = cage;
		const int batchBytes = EncodeCombatEvents(batch, 10, payload, sizeof(payload));
		std::vector<CombatEvent> cages;
		Check(batchBytes == 501 && DecodeCombatEvents(payload, batchBytes, cages) && cages.size() == 10,
			"CageSpawn 10개는 501바이트로 송수신");
		Check(EncodeCombatEvents(batch, 11, payload, sizeof(payload)) == -1,
			"CageSpawn 11개는 TCP 본문 제한으로 거절");
		CombatEvent invalid = cage;
		invalid.cageSpawn.size[0] = 0.0f;
		Check(EncodeCombatEvents(&invalid, 1, payload, sizeof(payload)) == -1,
			"잘못된 케이지 크기는 거절");
	}


	void TestBossHpEvents()
	{
		std::printf("\n[TCP] 보스 HP \n");
		CombatEvent events[4]{};
		CombatEvent& spawn = events[0];
		spawn.kind = CombatEventKind::BossSpawn;
		spawn.targetType = static_cast<std::uint8_t>(EntityType::Boss);
		spawn.targetId = 7;
		spawn.bossSpawn = { 2.0f, 100.0f, 100.0f };
		for (int i = 1; i < 4; ++i)
		{
			events[i].kind = CombatEventKind::BossHp;
			events[i].targetType = static_cast<std::uint8_t>(EntityType::Boss);
			events[i].targetId = 7;
			events[i].serverTick = 100 + i;
			events[i].bossHp.maxHp = 250.75f;
		}
		events[1].value = 250.75f;
		events[2].value = 127.5f;
		events[3].value = 0.0f;

		char payload[TCP_MAX_PAYLOAD];
		const int bytes = EncodeCombatEvents(events, 4, payload, sizeof(payload));
		std::vector<CombatEvent> decoded;
		const bool ok = DecodeCombatEvents(payload, bytes, decoded);
		Check(bytes == 161 && ok && decoded.size() == 4 &&
			decoded[0].bossSpawn.hp == 100.0f && decoded[1].value == 250.75f &&
			decoded[2].value == 127.5f && decoded[3].value == 0.0f &&
			decoded[3].targetId == 7 && decoded[3].serverTick == 103 &&
			decoded[3].bossHp.maxHp == 250.75f,
			"BossSpawn 뒤 성장·피해·HP 0을 순서대로 복원");
		Check(GetCombatEventEncodedSize(CombatEventKind::BossHp) == 38,
			"BossHp의 직렬화 크기는 38바이트");
		std::vector<CombatEvent> unchanged(1, spawn);
		Check(!DecodeCombatEvents(payload, bytes - 1, unchanged) &&
			unchanged.size() == 1 && unchanged[0].kind == CombatEventKind::BossSpawn,
			"최대 HP 필드가 잘리면 출력을 변경하지 않음");

		CombatEvent batch[14];
		for (CombatEvent& entry : batch)
			entry = events[2];
		Check(EncodeCombatEvents(batch, 13, payload, sizeof(payload)) == 495 &&
			EncodeCombatEvents(batch, 14, payload, sizeof(payload)) == -1,
			"BossHp 13개는 허용하고 14개는 TCP 본문 제한으로 거절");
		CombatEvent invalid = events[2];
		invalid.value = invalid.bossHp.maxHp + 1.0f;
		Check(EncodeCombatEvents(&invalid, 1, payload, sizeof(payload)) == -1,
			"최대 HP보다 큰 현재 HP는 거절");
		invalid = events[2];
		invalid.bossHp.maxHp = std::numeric_limits<float>::quiet_NaN();
		Check(EncodeCombatEvents(&invalid, 1, payload, sizeof(payload)) == -1,
			"NaN 최대 HP는 거절");
		const int hpBytes = EncodeCombatEvents(&events[2], 1, payload, sizeof(payload));
		if (hpBytes == 39)
			std::memset(payload + 1 + COMBAT_EVENT_SIZE, 0, BOSS_HP_EXTRA_SIZE);
		Check(hpBytes == 39 && !DecodeCombatEvents(payload, hpBytes, unchanged) && unchanged.size() == 1,
			"수신한 최대 HP가 0이면 거절");
	}

}

int RunSyncTests()
{
	std::printf("===== 동기화 검증 시험 (TestLib) =====\n");
	TestMailbox();
	TestQueue();
	TestUdpHeader();
	TestControl();
	TestCombatEvents();
	TestLobbyState();
	TestBossState();
	TestCageEvents();
	TestBossHpEvents();
	std::printf("\n===== 결과: 통과 %d / 실패 %d =====\n", g_pass, g_fail);
	return g_fail;
}

// =============================================================================
// 실행 중인 서버에 잘못된 UDP 를 보낸다. 서버 콘솔에 아래 로그가 나오면 통과
//   ① token 이 틀린 UDP_BIND     → "UDP_BIND 거절: 맞는 세션 없음"
//   ② BIND 안 된 송신자의 INPUT  → "UDP 버림: 등록되지 않은 송신자"
//   ③ 16바이트보다 짧은 패킷     → "잘못된 패킷 버림"
//   ④ 본문 길이가 안 맞는 패킷   → "잘못된 패킷 버림"
// =============================================================================
int RunSpoofTest(const char* serverIp, int port)
{
	net::WinsockContext winsock;
	if (!winsock.Ok()) return 1;

	SOCKET sock = socket(AF_INET, SOCK_DGRAM, 0);
	if (sock == INVALID_SOCKET) return 1;

	sockaddr_in to{};
	to.sin_family = AF_INET;
	to.sin_port = htons(static_cast<u_short>(port));
	inet_pton(AF_INET, serverIp, &to.sin_addr);

	auto sendRaw = [&](const char* data, int len, const char* what) {
		sendto(sock, data, len, 0, reinterpret_cast<sockaddr*>(&to), sizeof(to));
		std::printf("  보냄: %s (%d바이트)\n", what, len);
	};

	char body[8], pkt[UDP_MAX_PACKET];
	const std::uint64_t fakeToken = 0xDEADBEEFDEADBEEFull;

	int len = EncodeUdpBind(1, body);
	int n = BuildUdpPacket(msg_UdpBind, 1, fakeToken, body, len, pkt, sizeof(pkt));
	sendRaw(pkt, n, "① 가짜 token 의 UDP_BIND (playerId=1)");

	len = EncodeInput(INPUT_FORWARD, body);
	n = BuildUdpPacket(msg_UserInput, 2, fakeToken, body, len, pkt, sizeof(pkt));
	sendRaw(pkt, n, "② BIND 안 된 주소의 INPUT");
	Sleep(50);   // 보관함 경로라 같은 키 덮어쓰기 없이 따로 보이도록

	sendRaw(pkt, 10, "③ 헤더보다 짧은 패킷");
	sendRaw(pkt, n + 3, "④ 본문 길이가 안 맞는 패킷");

	closesocket(sock);
	std::printf("\n서버 콘솔에서 위 4개가 모두 버려졌는지 확인하세요. 접속 중인 클라는 영향이 없어야 합니다.\n");
	return 0;
}
