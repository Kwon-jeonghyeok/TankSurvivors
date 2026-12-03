#include <algorithm>
#include <cstdlib>
#include <map>
#include <memory>
#include <random>
#include <chrono>
#include <thread>

#include "GameServer.h"
#include "Codec/Protocol.h"
#include "Codec/TcpCodec.h"
#include "Codec/UdpCodec.h"
#include "Codec/EventCodec.h"
#include "Net/NetControl.h"
#include "Net/NetClock.h"      // [11/17] NetNowMs

namespace
{
	// [11/17] 실제 틱 간격·처리 시간 측정. 판 진행 중에만 5초마다 로그 (목표: 간격 평균 33.3ms, 최대 35ms 안팎)
	struct TickStats
	{
		double lastStart = 0.0;
		std::uint32_t lastTick = 0;
		double sumGap = 0.0, minGap = 1e9, maxGap = 0.0, maxWork = 0.0;
		int    count = 0;

		void OnTick(double start, double workMs, std::uint32_t serverTick)
		{
			const bool running = (serverTick != lastTick);   // 판 진행 중이면 UpdateGame 이 틱을 올린다
			lastTick = serverTick;
			if (!running) { lastStart = 0.0; count = 0; return; }
			if (lastStart > 0.0)
			{
				const double gap = start - lastStart;
				sumGap += gap;
				if (gap < minGap) minGap = gap;
				if (gap > maxGap) maxGap = gap;
				if (workMs > maxWork) maxWork = workMs;
				++count;
			}
			lastStart = start;

			if (count >= GAME_TICK_HZ * 5)      // 5초
			{
				net::Log("GameServer", "[틱] tick=%u 실제 간격 평균 %.1f / 최소 %.1f / 최대 %.1f ms, 처리 최대 %.1f ms",
					serverTick, sumGap / count, minGap, maxGap, maxWork);
				sumGap = 0.0; minGap = 1e9; maxGap = 0.0; maxWork = 0.0; count = 0;
			}
		}
	};
}

int GameServer::Run()
{

	if (!StartThreads())
		return 1;

	net::Log("GameServer", "서버 실행 중. [s] 세션 조회  [b] 전체 공지  [k] 마지막 접속자 강퇴  [m] 몬스터 목록  [x] 몬스터 전체 처치(시험) [o] 경합 구슬(시험)  [p] 경험치 현황 [l] UDP 손실 시험(0/10/30/50%%) [q] 종료");

	// [11/17] 고정 틱: "다음 틱 예정 시각"까지만 잔다
	//   예전: 처리 + Sleep(33) → 한 바퀴가 33ms 보다 길고, Sleep 정밀도(15.6ms) 때문에 31~47ms 로 흔들림
	//   지금: 예정 시각을 1틱(30Hz 면 33.3ms)씩 더해 가며 그때까지 잔다 → 처리 시간이 달라도 평균 정확히 GAME_TICK_HZ
	using Clock = std::chrono::steady_clock;
	const float TICK_SECONDS = 1.0f / GAME_TICK_HZ;     // GameTypes.h (계획서 30Hz)
	const Clock::duration TICK = std::chrono::duration_cast<Clock::duration>(
		std::chrono::duration<double>(1.0 / GAME_TICK_HZ));
	Clock::time_point nextTick = Clock::now() + TICK;
	TickStats tickStats;                    // [11/17] 실제 틱 간격 측정 (5초마다 로그)
	PreciseSleeper sleeper;                 // [11/17] 고정밀 대기 타이머 (없으면 sleep_until)
	net::Log("GameServer", "틱 %dHz, 대기 타이머: %s", GAME_TICK_HZ,
		sleeper.IsHighResolution() ? "고정밀(1ms 이내)" : "기본(sleep_until)");
	m_lastClientId = 0;

	while (!m_tcpChannel.stop.IsRequested() && !m_udpChannel.stop.IsRequested())
	{
		// ---- (1) 콘솔 입력 ----
		if (_kbhit())
		{
			int key = _getch();
			if (key == 'q' || key == 'Q') {
				BeginShutdown("q 입력");
				break;
			}
			else if (key == 's' || key == 'S')
			{
				m_sessionManager.LogSessions();
			}
			else if (key == 'b' || key == 'B')
			{
				SendText(m_tcpChannel, NET_ALL_CLIENTS, "[서버 공지] 전체 메시지 시험\r\n");
				net::Log("GameServer", "전체 공지 요청");
			}
			else if ((key == 'k' || key == 'K') && m_lastClientId > 0)
			{
				SendText(m_tcpChannel, m_lastClientId, "bye\r\n", true);
				net::Log("GameServer", "id %d 강퇴 요청", m_lastClientId);
			}
			else if (key == 'm' || key == 'M')
			{
				m_world.LogMonsters();
			}
			else if (key == 'x' || key == 'X')
			{
				m_world.DebugKillAllMonsters(m_serverTick);   // [테스트 11/15] 처치 사건 → 클라 삭제 확인용
			}
			else if (key == 'o' || key == 'O')
			{
				m_world.DebugSpawnContestDrop(m_serverTick);  // [테스트 11/17] 두 탱크 사이 구슬 → 동시 획득 경합
			}
			else if (key == 'p' || key == 'P')
			{
				m_world.LogProgress();                        // [11/17] 레벨·경험치·구슬 현황
			}
			else if (key == 'l' || key == 'L')
			{
				// [11/30] 손실 시험: 서버 → 클라 UDP(위치·몬스터·보스·탄·방패)를 일부러 버린다. TCP 사건은 그대로
				const int now = m_udpChannel.testLossPercent.load();
				const int next = (now == 0) ? 10 : (now == 10) ? 30 : (now == 30) ? 50 : 0;
				m_udpChannel.testLossPercent.store(next);
				net::Log("GameServer", "[시험] UDP 송신 손실 %d%% → %d%% (지금까지 버린 패킷 %u개)",
					now, next, m_udpChannel.testDropped.load());
			}
		}

		FlushPendingSends();                // [11/27] 지난 틱에 큐가 가득 차 못 넣은 송신부터 (순서 유지)
		CheckPingTimeouts();                // [11/30] 응답 없는 연결 정리 (→ NET_DISCONNECTED → 판 참가자면 탱크 유지·재접속 대기)

		// ---- (2-0) [11/30] 단절 통지 먼저 (별도 보관함, 유실 없음. 계획서: 일반 요청보다 먼저 처리) ----
		ProcessDisconnects();

		// ---- (2) TCP 스레드가 보낸 사건 처리 (한 틱에 최대 64개) ----
		NetEvent ev;
		int count = 0;
		while (count < 64 && m_tcpChannel.recvQueue.TryPop(ev))
		{
			count++;
			if (m_closedClientIds.count(ev.clientId))   // [11/30] 이미 단절을 처리한 연결의 남은 사건 (접속 통지 포함) → 버림
				continue;
			switch (ev.type)
			{
			case NET_CONNECTED:
				m_lastRecvMs[ev.clientId] = NetNowMs();   // [11/30] PING 시간 초과 기준
				m_sessionManager.AddSession(ev.clientId);
				net::Log("GameServer", "id %d 접속 (%s:%d)", ev.clientId, ev.addr, ev.port);
				m_lastClientId = ev.clientId;
				break;

			case NET_RECEIVED:
				m_lastRecvMs[ev.clientId] = NetNowMs();   // [11/30] 어떤 TCP 메시지든 살아 있다는 뜻
				HandleTcpPacket(ev);
				break;
			
			case NET_DISCONNECTED:              // [11/30] 이제 closeBox 로 오지만, 혹시 큐로 와도 같은 처리
				HandleDisconnect(ev);
				break;
			}
		}

		// ---- (2-2) UDP 스레드가 보낸 패킷 처리 (임시: 교재 에코 서버처럼 그대로 돌려보냄) ----
				// ---- (2-2) UDP 스레드가 보낸 패킷 처리 ----
		UdpEvent uev;
		int ucount = 0;
		while (ucount < 64 && m_udpChannel.recvQueue.TryPop(uev))   // 제어 패킷 (UDP_BIND)
		{
			ucount++;
			HandleUdpPacket(uev);
		}
		// [11/15] INPUT 은 최신값 보관함에서 송신자별 최신 1개씩
		std::vector<UdpEvent> latestInputs;
		m_udpChannel.stateBox.TakeAll(latestInputs);
		for (const UdpEvent& in : latestInputs)
			HandleUdpPacket(in);

		// ---- (3) 게임 갱신 ----
		const double workStart = NetNowMs();
		UpdateGame(TICK_SECONDS);
		tickStats.OnTick(workStart, NetNowMs() - workStart, m_serverTick);

		// ---- (4) 다음 틱 예정 시각까지 대기 ----
		sleeper.SleepUntil(nextTick);
		nextTick += TICK;
		if (Clock::now() - nextTick > TICK * 5)
			nextTick = Clock::now() + TICK;     // 디버거 정지 등으로 크게 밀렸으면 몰아서 따라잡지 않고 새로 시작
	}

	// 통신 스레드가 스스로 멈춰서 루프를 빠져나온 경우: 클라에게도 알린다
	if (!m_tcpChannel.stop.IsRequested() || !m_udpChannel.stop.IsRequested())
		BeginShutdown("통신 스레드 중단");

	StopThreads();
	net::Log("GameServer", "서버 종료");
	return 0;
}

void GameServer::UpdateGame(float dt)
{
	if (m_roundEnded)
		return;

	// 이번 판 참가자 (판이 시작 전이면 비어 있음 → 아무것도 하지 않음)
	const std::vector<RoundUdpTarget> targets = m_sessionManager.GetRoundUdpTargets();
	if (targets.empty())
		return;

	++m_serverTick;

	m_world.Tick(dt, m_serverTick);

	// 사건(TCP)을 먼저 요청하고 위치(UDP)를 보낸다
	BroadcastEvents(targets);

	// 마지막 HP·사망 사건 다음에 결과를 보낸다. 빈 참가자 목록은 전원 사망이 아니다.
	const auto& tanks = m_world.GetTanks();
	const bool allDead = !tanks.empty() && std::all_of(tanks.begin(), tanks.end(),
		[](const Tank& tank) { return !tank.IsAlive(); });
	if (allDead)
	{
		EndRound(state_gameover, targets);
		return;
	}
	const Boss* boss = m_world.GetBoss();
	if (boss && !boss->IsAlive())
	{
		EndRound(state_gameclear, targets);
		return;
	}

	BroadcastPose(targets);
	BroadcastShieldState(targets);
	BroadcastMonsters(targets);
	BroadcastBoss(targets);
	BroadcastRangedBullet(targets);
}

// ============================================================
//  [Broadcast 함수]
// ============================================================
void GameServer::BroadcastPose(const std::vector<RoundUdpTarget>& targets)
{
	// 월드의 플레이어 상태 → PoseSnapshot (본문은 모두에게 같으므로 한 번만 인코딩)
	const auto& tanks = m_world.GetTanks();
	PoseSnapshot snap;
	snap.serverTick = m_serverTick;
	int count = 0;
	for (const Tank& tank : tanks)
	{
		if (count >= POSE_MAX_PLAYERS)
			break;

		const PlayerState& state = tank.GetState();
		PlayerPose& e = snap.players[count++];
		e.playerId = state.playerId;
		e.pos[0] = state.pos[0];
		e.pos[1] = state.pos[1];
		e.pos[2] = state.pos[2];
		e.yaw = state.yaw;
		e.lastInputSeq = state.lastInputSeq;
	}

	char payload[UDP_MAX_PAYLOAD];
	snap.count = count;
	const int plen = EncodePose(snap, payload, sizeof(payload));
	if (plen < 0)
	{
		net::Log("GameServer", "POSE 인코딩 실패 (인원 %d)", count);
		return;
	}

	// 받는 사람마다 헤더(token)만 다르게 붙여 UDP 송신 요청
	++m_poseSeq;
	for (const RoundUdpTarget& t : targets)
	{
		UdpSendRequest req;
		memset(&req, 0, sizeof(req));
		req.to.sin_family = AF_INET;
		req.to.sin_addr.s_addr = t.ip;          // 네트워크 순서 그대로 저장해 둔 값
		req.to.sin_port = t.port;
		req.len = BuildUdpPacket(msg_PlayerPose, m_poseSeq, t.token,
			payload, plen, req.data, sizeof(req.data));
		// [11/20] 상태 패킷은 송신 보관함: 받는 사람·개체별 최신 1개만 (UDP 스레드가 늦어도 쌓이지 않음)
		if (req.len < 0 || !m_udpChannel.sendBox.Replace(
			UdpStateKey(msg_PlayerPose, UdpTargetDiscriminator(t.clientId, 0)), req, m_poseSeq))
			net::Log("GameServer", "POSE 송신 요청 실패: clientId=%d", t.clientId);
	}

	// 로그 폭주 방지: 1초에 한 번만
	if (m_serverTick % GAME_TICK_HZ == 0)
		net::Log("GameServer", "POSE tick=%u 인원=%d 대상=%zu명",
			m_serverTick, count, targets.size());
}

void GameServer::BroadcastMonsters(
	const std::vector<RoundUdpTarget>& targets)
{
	if (targets.empty())
		return;

	const auto& monsters = m_world.GetMonsters();

	for (const auto& entry : monsters)
	{
		const MonsterState& state = entry.second.GetState();

		MsgMonsterDisp message{};
		message.m_Time = m_serverTick;
		message.m_Id = state.monsterId;

		for (int i = 0; i < 3; ++i)
			message.m_Pos[i] = state.pos[i];

		message.m_Rot = state.yaw;
		message.m_Type = EntityType::Monster;
		message.m_MonsterType = state.type;
		message.m_DashPhase = state.dash.phase;

		// 몬스터 한 마리의 상태를 한 번 인코딩한다.
		char* encoded = nullptr;
		const std::uint16_t payloadLen =
			UdpCodecEncode(&message, msg_MonsterState, encoded);

		// 인코더가 할당한 배열을 반복 종료 시 자동으로 해제한다.
		std::unique_ptr<char[]> payload(encoded);

		if (payloadLen == 0 || !payload)
		{
			net::Log("GameServer",
				"몬스터 인코딩 실패: id=%u",
				static_cast<unsigned int>(state.monsterId));
			continue;
		}

		// 같은 몬스터 상태를 받는 참가자들은 같은 순번을 사용한다.
		const std::uint32_t seq = ++m_monsterSeq;

		for (const RoundUdpTarget& target : targets)
		{
			UdpSendRequest req{};
			req.to.sin_family = AF_INET;
			req.to.sin_addr.s_addr = target.ip;
			req.to.sin_port = target.port;

			req.len = BuildUdpPacket(
				msg_MonsterState,
				seq,
				target.token,
				payload.get(),
				payloadLen,
				req.data,
				sizeof(req.data));

			// [11/20] 상태 패킷은 송신 보관함: 받는 사람·개체별 최신 1개만 (UDP 스레드가 늦어도 쌓이지 않음)
			if (req.len < 0 || !m_udpChannel.sendBox.Replace(
				UdpStateKey(msg_MonsterState, UdpTargetDiscriminator(target.clientId, state.monsterId)), req, seq))
			{
				net::Log("GameServer",
					"몬스터 송신 요청 실패: id=%u, clientId=%d",
					static_cast<unsigned int>(state.monsterId),
					target.clientId);
			}
		}
	}
}

void GameServer::BroadcastBoss(const std::vector<RoundUdpTarget>& targets)
{
	const Boss* boss = m_world.GetBoss();
	if (targets.empty() || boss == nullptr || !boss->IsAlive())
		return;

	const BossState& state = boss->GetState();
	MsgBossDisp message{};
	message.m_Time = m_serverTick;
	message.m_Id = state.bossId;
	for (int i = 0; i < 3; ++i)
		message.m_Pos[i] = state.pos[i];
	message.m_Rot = state.yaw;
	message.m_Type = EntityType::Boss;
	message.m_Size = state.size;

	char* encoded = nullptr;
	const std::uint16_t payloadLen = UdpCodecEncode(&message, msg_BossState, encoded);
	const std::unique_ptr<char[]> payload(encoded);
	if (payloadLen != BOSS_STATE_PAYLOAD_SIZE || !payload)
	{
		net::Log("GameServer", "BOSS_STATE 인코딩 실패: bossId=%u", state.bossId);
		return;
	}

	const std::uint32_t seq = ++m_bossSeq;
	for (const RoundUdpTarget& target : targets)
	{
		UdpSendRequest req{};
		req.to.sin_family = AF_INET;
		req.to.sin_addr.s_addr = target.ip;
		req.to.sin_port = target.port;
		req.len = BuildUdpPacket(msg_BossState, seq, target.token,
			payload.get(), payloadLen, req.data, sizeof(req.data));

		// 받는 사람·보스 ID별로 가장 최신 상태 하나만 송신한다.
		if (req.len < 0 || !m_udpChannel.sendBox.Replace(
			UdpStateKey(msg_BossState, UdpTargetDiscriminator(target.clientId, state.bossId)), req, seq))
		{
			net::Log("GameServer", "BOSS_STATE 송신 요청 실패: bossId=%u clientId=%d",
				state.bossId, target.clientId);
		}
	}
}

void GameServer::BroadcastEvents(const std::vector<RoundUdpTarget>& targets)
{
	std::vector<CombatEvent> events;
	m_world.TakeEvents(events);
	if (events.empty())
		return;

	std::vector<int> clientIds;
	clientIds.reserve(targets.size());
	for (const RoundUdpTarget& target : targets)
		clientIds.push_back(target.clientId);
	SendEventFrames(events, clientIds);

	// 사건 종류별 개수 로그 (생성·발사가 잦으므로 처치·피격만 매번 출력)
	for (const CombatEvent& e : events)
	{
		if (e.kind == CombatEventKind::BossSpawn)
			net::Log("GameServer", "보스 생성: bossId=%u size=%.2f hp=%.0f/%.0f",
				e.targetId, e.bossSpawn.size, e.bossSpawn.hp, e.bossSpawn.maxHp);
		else if (e.kind == CombatEventKind::MonsterKill)
			net::Log("GameServer", "처치: monsterId=%u by playerId=%u", e.targetId, e.sourceId);
		else if (e.kind == CombatEventKind::PlayerHit)
			net::Log("GameServer", "피격: playerId=%u hp=%.0f (monsterId=%u)", e.targetId, e.value, e.sourceId);
		else if (e.kind == CombatEventKind::PlayerDead)
			net::Log("GameServer", "사망: playerId=%u", e.targetId);
		else if (e.kind == CombatEventKind::DropPickup)
			net::Log("GameServer", "획득: dropId=%u xp=%.0f by playerId=%u", e.targetId, e.value, e.sourceId);
		else if (e.kind == CombatEventKind::PlayerXp)
			net::Log("GameServer", "경험치: playerId=%u xp=%.0f Lv%u", e.targetId, e.value, e.sourceId);
		else if (e.kind == CombatEventKind::PlayerHp)       // [11/20]
			net::Log("GameServer", "HP: playerId=%u hp=%.0f / 최대 %u", e.targetId, e.value, e.sourceId);
		else if (e.kind == CombatEventKind::PlayerDash)     // [11/20]
			net::Log("GameServer", "대시 충전: playerId=%u %.0f / %u", e.targetId, e.value, e.sourceId);
	}
}

// [11/30] 사건 목록을 프레임 크기(사건 수·바이트)에 맞춰 묶어 보낸다 (BroadcastEvents·재접속 따라잡기 공통)
void GameServer::SendEventFrames(const std::vector<CombatEvent>& events, const std::vector<int>& clientIds)
{
	if (events.empty() || clientIds.empty())
		return;
	// 사건 수와 바이트 수를 함께 제한해 BossSpawn의 추가 본문도 프레임 안에 넣는다.
	for (std::size_t first = 0; first < events.size();)
	{
		int count = 0;
		int encodedSize = 1; // count 필드
		while (count < COMBAT_EVENTS_PER_FRAME && first + count < events.size())
		{
			const int eventSize = GetCombatEventEncodedSize(events[first + count].kind);
			if (encodedSize + eventSize > TCP_MAX_PAYLOAD)
				break;
			encodedSize += eventSize;
			++count;
		}

		// 앞으로 사건 형식이 늘어나도 같은 사건에서 반복하지 않는다.
		if (count == 0)
		{
			net::Log("GameServer", "전투 사건이 TCP 본문 제한을 초과함");
			++first;
			continue;
		}
		const std::size_t batchFirst = first;
		first += count;

		char payload[TCP_MAX_PAYLOAD];
		const int payloadLen = EncodeCombatEvents(&events[batchFirst], count, payload, sizeof(payload));
		if (payloadLen < 0)
		{
			net::Log("GameServer", "전투 사건 인코딩 실패 (%d개)", count);
			continue;
		}

		char frame[TCP_MAX_FRAME];
		const int frameLen = BuildTcpFrame(msg_CombatEvent, payload, payloadLen, frame, sizeof(frame));
		if (frameLen <= 0)
			continue;

		for (int clientId : clientIds)
			SendToClient(m_tcpChannel, clientId, frame, frameLen);
	}
}

void GameServer::BroadcastLobbyState()
{
	std::vector<LobbyPlayerInfo> players;
	m_sessionManager.GetLobbyEntries(players);

	char payload[TCP_MAX_PAYLOAD];
	const int payloadLen = EncodeLobbyState(players, payload, sizeof(payload));
	if (payloadLen < 0)
		return;

	char frame[TCP_MAX_FRAME];
	const int frameLen = BuildTcpFrame(msg_LobbyState, payload, payloadLen, frame, sizeof(frame));
	if (frameLen <= 0)
		return;

	std::vector<int> clientIds;
	m_sessionManager.GetLobbyClientIds(clientIds);
	for (int clientId : clientIds)
		SendToClient(m_tcpChannel, clientId, frame, frameLen);
}

void GameServer::BroadcastShieldState(const std::vector<RoundUdpTarget>& targets)
{
	static_assert(SHIELD_STATE_HEADER_SIZE + GAME_MAX_SHIELDS * SHIELD_STATE_ENTRY_SIZE <=
		UDP_MAX_PAYLOAD);

	// 방패가 0개인 스냅샷도 보내 클라이언트가 이전 방패를 지울 수 있게 한다.
	ShieldSnapshot snapshot{};
	snapshot.serverTick = m_serverTick;
	for (const ShieldState& shield : m_world.GetShields())
	{
		if (snapshot.count >= GAME_MAX_SHIELDS)
			break;

		snapshot.shields[snapshot.count++] = shield.pose;
	}
	char* encoded = nullptr;
	const std::uint16_t payloadLen = UdpCodecEncode(&snapshot, msg_ShieldState, encoded);
	std::unique_ptr<char[]> payload(encoded);
	if (payloadLen == 0 || !payload)
	{
		net::Log("GameServer", "Shield state encode failed: tick=%u", snapshot.serverTick);
		return;
	}

	for (const RoundUdpTarget& target : targets)
	{
		UdpSendRequest req{};
		req.to.sin_family = AF_INET;
		req.to.sin_addr.s_addr = target.ip;
		req.to.sin_port = target.port;
		req.len = BuildUdpPacket(msg_ShieldState, snapshot.serverTick, target.token,
			payload.get(), payloadLen, req.data, sizeof(req.data));

		// [11/20] 상태 패킷은 송신 보관함: 받는 사람·개체별 최신 1개만 (UDP 스레드가 늦어도 쌓이지 않음)
		if (req.len < 0 || !m_udpChannel.sendBox.Replace(
			UdpStateKey(msg_ShieldState, UdpTargetDiscriminator(target.clientId, 0)), req, snapshot.serverTick))
			net::Log("GameServer", "Shield state send request failed: clientId=%d", target.clientId);
	}
}

void GameServer::BroadcastRangedBullet(const std::vector<RoundUdpTarget>& targets)
{
	for (const RangedBullet& bullet : m_world.GetRangedBullets())
	{
		MsgProjectileDisp message{};
		message.m_Time = m_serverTick;
		message.m_Id = bullet.projectileId;
		std::copy(bullet.pos.begin(), bullet.pos.end(), message.m_Pos);
		message.m_Rot = 0.0f;
		message.m_Type = EntityType::Projectile;

		char* encoded = nullptr;
		const std::uint16_t payloadLen =
			UdpCodecEncode(&message, msg_ProjectileState, encoded);
		std::unique_ptr<char[]> payload(encoded);

		if (payloadLen == 0 || !payload)
		{
			net::Log("GameServer", "Projectile encode failed: id=%u",
				static_cast<unsigned int>(bullet.projectileId));
			continue;
		}

		const std::uint32_t seq = ++m_projectileSeq;
		for (const RoundUdpTarget& target : targets)
		{
			UdpSendRequest req{};
			req.to.sin_family = AF_INET;
			req.to.sin_addr.s_addr = target.ip;
			req.to.sin_port = target.port;

			req.len = BuildUdpPacket(
				msg_ProjectileState, seq, target.token,
				payload.get(), payloadLen, req.data, sizeof(req.data));

			// [11/20] 상태 패킷은 송신 보관함: 받는 사람·개체별 최신 1개만 (UDP 스레드가 늦어도 쌓이지 않음)
			if (req.len < 0 || !m_udpChannel.sendBox.Replace(
				UdpStateKey(msg_ProjectileState, UdpTargetDiscriminator(target.clientId, bullet.projectileId)), req, seq))
			{
				net::Log("GameServer",
					"Projectile send request failed: id=%u, clientId=%d",
					static_cast<unsigned int>(bullet.projectileId),
					target.clientId);
			}
		}
	}
}
// ===========================================================

void GameServer::EndRound(msgEnum_GameState result, const std::vector<RoundUdpTarget>& targets)
{
	if (m_roundEnded || (result != state_gameover && result != state_gameclear))
		return;

	// [11/27] 결과 통계를 결과 통지보다 먼저 보낸다 (같은 TCP 라 클라는 통계를 받은 뒤 결과 화면으로 전환)
	m_world.PushResultEvents(m_serverTick);
	BroadcastEvents(targets);

	MsgGameStateChange message{ result };
	char payload[TCP_MAX_PAYLOAD];
	const int payloadLen = TcpCodecEncode(&message, msg_Gamestatechange, payload);
	if (payloadLen != 1)
	{
		net::Log("GameServer", "Game result encoding failed");
		return;
	}
	char frame[TCP_MAX_FRAME];
	const int frameLen = BuildTcpFrame(msg_Gamestatechange, payload, payloadLen, frame, sizeof(frame));
	if (frameLen <= 0)
	{
		net::Log("GameServer", "Game result frame creation failed");
		return;
	}

	m_roundEnded = true;
	for (const RoundUdpTarget& target : targets)
		SendToClient(m_tcpChannel, target.clientId, frame, frameLen);
	net::Log("GameServer", "Round ended: result=%s tick=%u",
		result == state_gameover ? "gameover" : "gameclear", m_serverTick);

	// [11/30] 로비에 나가 있던 참가자(로비로 복귀·재접속 대기)에게 재접속이 끝났음을 알린다
	for (int clientId : m_sessionManager.GetRejoinableClientIds())
		SendStateChange(clientId, state_rejoin_closed);

	m_world.Reset();					// 이번 판의 월드 객체와 시스템 상태 정리
	m_sessionManager.ReturnToLobby();	// 세션을 로비로 복귀시키고 준비 상태 초기화
	BroadcastLobbyState();				// 초기화된 로비 목록 전송
}

// 6장: 스레드 1개의 종료를 기다리고 핸들을 닫는다 (이 파일 안에서만 사용)
static bool WaitAndCloseThread(HANDLE& h, const char* name)
{
	if (h == NULL)
		return true; // 시작되지 않았거나 이미 정리된 스레드

	DWORD result = WaitForSingleObject(h, 3000);
	if (result == WAIT_TIMEOUT)
	{
		net::Log("GameServer", "%s 스레드 종료 지연: 종료될 때까지 추가 대기", name);
		result = WaitForSingleObject(h, INFINITE);
	}

	if (result == WAIT_FAILED)
	{
		const DWORD error = GetLastError();
		net::Log("GameServer", "%s 스레드 종료 대기 실패: %lu", name, error);
		return false; // 종료를 확인하지 못했으므로 핸들을 유지한다.
	}
	if (result != WAIT_OBJECT_0)
	{
		net::Log("GameServer", "%s 스레드 대기 결과 오류: %lu", name, result);
		return false;
	}

	DWORD exitCode = 0;
	if (GetExitCodeThread(h, &exitCode))
		net::Log("GameServer", "%s 스레드 종료 확인 (종료 코드 %lu)", name, exitCode);
	else
	{
		const DWORD error = GetLastError();
		net::Log("GameServer", "%s 스레드 종료는 확인됐으나 종료 코드 조회 실패: %lu", name, error);
	}

	if (!CloseHandle(h))
	{
		const DWORD error = GetLastError();
		net::Log("GameServer", "%s 스레드 핸들 정리 실패: %lu", name, error);
		return false;
	}
	h = NULL;
	return true;
}

bool GameServer::StartThreads()
{
	// (1) UDP 먼저: 클라가 TCP 로 토큰을 받자마자 UDP 로 BIND 를 보내므로 미리 받을 준비가 되어 있어야 한다
	m_hUdpThread = CreateThread(NULL, 0, UdpThreadProc, &m_udpChannel, 0, NULL);
	if (m_hUdpThread == NULL)
	{
		net::Log("GameServer", "UDP 스레드 생성 실패: %lu", GetLastError());
		return false;                                       // 아직 켠 것이 없으므로 정리할 것도 없음
	}

	// (2) TCP: 이제부터 클라 접속을 받는다
	m_hTcpThread = CreateThread(NULL, 0, TcpThreadProc, &m_tcpChannel, 0, NULL);
	if (m_hTcpThread == NULL)
	{
		net::Log("GameServer", "TCP 스레드 생성 실패: %lu", GetLastError());
		StopThreads();                                   // 먼저 켠 UDP 스레드 정리
		return false;
	}
	return true;
}

void GameServer::BeginShutdown(const char* reason)
{
	net::Log("GameServer", "종료 시작 (%s) → 클라이언트에 종료 안내", reason);

	// TCP 스레드가 살아 있으면 마지막 안내를 보내고 끊는다 (TCP 스레드가 FlushBeforeClose 로 최대 1초 전송)
	FlushPendingSends();                    // [11/27] 밀린 송신을 먼저 (그래도 남으면 종료 안내는 대기열 뒤에 붙음)
	char frame[TCP_MAX_FRAME];
	int n = BuildTcpFrame(MSG_SHUTDOWN, nullptr, 0, frame, sizeof(frame));
	if (n > 0)
		SendToClient(m_tcpChannel, NET_ALL_CLIENTS, frame, n, true);

	// 두 채널 모두에 신호를 먼저 준다 → 두 스레드가 동시에 정리를 시작
	m_udpChannel.stop.Request();
	m_tcpChannel.stop.Request();
}

void GameServer::StopThreads()
{
	// 어떤 경로로 왔든 신호는 반드시 켜져 있게 (Request 는 여러 번 불러도 안전)
	m_udpChannel.stop.Request();
	m_tcpChannel.stop.Request();

	const bool udpStopped = WaitAndCloseThread(m_hUdpThread, "UDP");   // UDP 소켓 정리 후 종료
	const bool tcpStopped = WaitAndCloseThread(m_hTcpThread, "TCP");   // 종료 알림 송신·FIN 정리 후 종료
	if (!udpStopped || !tcpStopped)
	{
		// 그대로 반환하면 소유 객체와 Channels가 파괴될 수 있다.
		// 정리 실패 시에는 스택 해제를 거치지 않고 프로세스를 비정상 종료한다.
		net::Log("GameServer", "통신 스레드 종료 정리 실패: 정상 종료를 중단함");
		std::abort();
	}
}


void GameServer::SendToClient(TcpChannel& ch, int clientId, const char* data, int len, bool closeAfterSend)
{
	NetSendRequest req;
	memset(&req, 0, sizeof(req));
	req.clientId = clientId;
	if (len > NET_MAX_DATA) {
		net::Log("GameServer", "송신 데이터가 너무 큼 (%d바이트) → 보내지 않음", len);
		return;
	}
	req.len = len;
	if (len > 0 && data != nullptr)                 // [11/30] len 0 = 닫기 요청만
		memcpy(req.data, data, req.len);
	req.closeAfterSend = closeAfterSend;

	// [11/27] 큐가 가득 차도 버리지 않는다: TCP 는 사건·결과 통지가 하나라도 빠지면 클라 상태가 어긋난다.
	//   이미 밀린 요청이 있으면 순서를 지키려고 뒤에 붙이고, 매 틱 FlushPendingSends 가 다시 넣는다
	if (&ch == &m_tcpChannel && !m_pendingSends.empty()) {
		if (m_pendingSends.size() >= PENDING_SEND_LIMIT) {
			net::Log("GameServer", "송신 대기 %zu개 초과: 요청 버림 (id %d)", m_pendingSends.size(), clientId);
			return;
		}
		m_pendingSends.push_back(req);
		FlushPendingSends();
		return;
	}
	if (!ch.sendQueue.Push(req)) {
		if (&ch != &m_tcpChannel) {
			net::Log("GameServer", "송신 큐가 가득 참: 요청 버림 (id %d)", clientId);
			return;
		}
		m_pendingSends.push_back(req);
		net::Log("GameServer", "송신 큐가 가득 참: 다음 틱에 다시 보냄 (id %d)", clientId);
	}
}

// [11/27] 밀린 송신 요청을 순서대로 큐에 넣는다. 큐가 다시 가득 차면 거기서 멈추고 다음 틱에 이어서
void GameServer::FlushPendingSends()
{
	while (!m_pendingSends.empty()) {
		if (!m_tcpChannel.sendQueue.Push(m_pendingSends.front()))
			return;
		m_pendingSends.pop_front();
	}
}

void GameServer::SendText(TcpChannel& ch, int clientId, const char* text, bool closeAfterSend)
{
	char frame[TCP_MAX_FRAME];
	int n = BuildTcpFrame(MSG_TEST_TEXT, text, (int)strlen(text), frame, sizeof(frame));
	if (n < 0) { net::Log("GameServer", "프레임 생성 실패 (너무 김)"); return; }
	SendToClient(ch, clientId, frame, n, closeAfterSend);
}

void GameServer::HandleTcpPacket(NetEvent& ev)
{
	switch (ev.msgType)
	{
	case MSG_LEAVE:
		HandleLeaveRound(ev.clientId);      // [11/30]
		break;

	case msg_Ping:                          // [11/30] 단절 감지
		HandlePing(ev);
		break;

	case msg_Hello:
		HandleHelloMessage(ev);
		break;

	case msg_Ready:
		HandleReadyMessage(ev);
		break;

	case msg_BaselineAck:
		HandleBaselineAckMessage(ev);
		break;

	case msg_ActionRequest:
		HandleActionRequestMessage(ev);
		break;

	case msg_UpgradeSelect:
		HandleUpgradeSelectMessage(ev);
		break;

	default:
		net::Log("GameServer", "id %d 메시지(type %u) %d바이트: %s",
			ev.clientId, static_cast<unsigned int>(ev.msgType),
			ev.len, ev.data);

		char frame[TCP_MAX_FRAME];
		const int frameLen = BuildTcpFrame(
			ev.msgType, ev.data, ev.len, frame, sizeof(frame));

		if (frameLen > 0)
			SendToClient(m_tcpChannel, ev.clientId, frame, frameLen);

		break;
	}
}

// [11/30] ESC 메뉴 '로비로 복귀': 판에서 빠져 로비로. 탱크는 판이 끝날 때까지 그 자리에 남는다 (입력만 비움)
//   이 사람에게는 더 이상 판의 UDP·사건을 보내지 않는다 (GetRoundUdpTargets 는 InGame 만)
void GameServer::HandleLeaveRound(int clientId)
{
	if (m_roundEnded || !m_sessionManager.DetachFromRound(clientId))
	{
		net::Log("GameServer", "로비로 복귀 무시: clientId=%d (진행 중인 판 참가자가 아님)", clientId);
		return;
	}
	int playerId = 0;
	if (m_sessionManager.TryGetPlayerId(clientId, playerId))
	{
		m_world.ResetInput(playerId);
		m_world.SetPlayerConnected(playerId, false);   // [12/03] 부활 아이템 대상에서 제외
	}
	net::Log("GameServer", "로비로 복귀: clientId=%d playerId=%d (탱크 유지)", clientId, playerId);
	BroadcastLobbyState();
	SendStateChange(clientId, state_rejoinable);    // 로비에 '재접속' 버튼
}

// =============================================================================
// [11/30] 단절 감지: PING → PONG, PING_TIMEOUT_MS 동안 조용한 연결은 서버가 끊는다
//   (케이블이 빠지거나 클라가 멈추면 FIN 이 오지 않아 TCP 만으로는 끊김을 모른다)
// =============================================================================
void GameServer::HandlePing(NetEvent& ev)
{
	if (ev.len != PING_PAYLOAD_LEN)
		return;
	char frame[TCP_MAX_FRAME];
	const int n = BuildTcpFrame(msg_Pong, ev.data, ev.len, frame, sizeof(frame));
	if (n > 0)
		SendToClient(m_tcpChannel, ev.clientId, frame, n);
}

// =============================================================================
// [11/30] 단절 통지 (계획서: 단절 통지는 유실되지 않도록 별도로 보관, 일반 요청보다 먼저 처리)
//   TCP 스레드가 소켓을 정리하고 closeBox 에 넣는다 (수신 큐가 가득 차도 빠지지 않음)
//   메인은 매 틱 수신 큐보다 먼저 꺼내 세션·월드를 정리하고, 큐에 남은 그 연결의 사건은 버린다
//   (끊기기 직전의 LEAVE·READY 등이 버려질 수 있지만, 끊김 자체가 '로비로 복귀/퇴장'과 같은 처리라 결과가 같다)
// =============================================================================
void GameServer::ProcessDisconnects()
{
	std::vector<NetEvent> closed;
	m_tcpChannel.closeBox.TakeAll(closed);
	for (const NetEvent& ev : closed)
		HandleDisconnect(ev);

	// 정리 기록은 10초 뒤 지운다 (그때까지 큐에 남은 그 연결의 사건은 다 꺼내졌다: 틱당 64개)
	const double now = NetNowMs();
	for (auto it = m_closedClientIds.begin(); it != m_closedClientIds.end();) {
		if (now - it->second > 10000.0) it = m_closedClientIds.erase(it);
		else ++it;
	}
}

void GameServer::HandleDisconnect(const NetEvent& ev)
{
	if (m_closedClientIds.count(ev.clientId))
		return;                                  // 같은 연결의 단절을 두 번 처리하지 않음
	m_closedClientIds[ev.clientId] = NetNowMs();

	SessionState state{};
	if (!m_sessionManager.TryGetState(ev.clientId, state)) {
		// 접속 통지가 아직 큐 뒤쪽에 있던 연결 (세션이 없음) → 접속 통지도 위에서 버려진다
		m_lastRecvMs.erase(ev.clientId);
		m_timeoutKicked.erase(ev.clientId);
		net::Log("GameServer", "id %d 연결 종료 (세션 생성 전)", ev.clientId);
		return;
	}

	const bool hadRoundParticipants = m_sessionManager.HasRoundParticipants();
	// 세션을 지우기 전에 ACK 대기 중의 참가자 이탈인지 확인한다.
	const bool baselineCancelled = m_sessionManager.CancelBaselineOnDisconnect(ev.clientId);
	int playerId = 0;
	const bool hasPlayer = m_sessionManager.TryGetPlayerId(ev.clientId, playerId);
	// [11/30] 진행 중인 판의 참가자: 판이 끝날 때까지 탱크·자리 유지 (같은 닉네임으로 재접속 가능)
	if (!m_roundEnded && m_sessionManager.DetachOnDisconnect(ev.clientId))
	{
		if (hasPlayer)
		{
			m_world.ResetInput(playerId);
			m_world.SetPlayerConnected(playerId, false);   // [12/03] 부활 아이템 대상에서 제외
		}
		net::Log("GameServer", "판 참가자 연결 끊김: clientId=%d playerId=%d (탱크 유지, 재접속 대기)", ev.clientId, playerId);
	}
	else if (hasPlayer)
		m_world.RemovePlayer(playerId, m_serverTick);

	m_sessionManager.BeginClosing(ev.clientId);
	m_sessionManager.OnChannelCleaned(ev.clientId, SessionChannel::Tcp);
	m_sessionManager.OnChannelCleaned(ev.clientId, SessionChannel::Udp);

	if (baselineCancelled)
	{
		m_roundEnded = true;
		m_world.Reset();
		net::Log("GameServer", "BASELINE cancelled: participant disconnected (clientId=%d)", ev.clientId);
	}
	// 마지막 참가자가 나가면 UpdateGame이 조기 반환하므로 여기서 판 정보를 정리한다.
	else if (hadRoundParticipants && !m_sessionManager.HasRoundParticipants())
	{
		m_roundEnded = true;
		m_world.Reset();
		m_sessionManager.ReturnToLobby();
		net::Log("GameServer", "Round cleared: all participants disconnected");
	}

	m_lastRecvMs.erase(ev.clientId);        // [11/30]
	m_timeoutKicked.erase(ev.clientId);
	net::Log("GameServer", "id %d 연결 종료", ev.clientId);
	if (m_lastClientId == ev.clientId)
		m_lastClientId = 0;
	BroadcastLobbyState();              // [11/15] 남은 참가자에게 목록 갱신
	// 미준비자의 퇴장으로 남은 인원이 전원 READY가 될 수 있으므로 항상 시작 조건을 다시 확인한다.
	TryBeginBaseline();
}

void GameServer::CheckPingTimeouts()
{
	const double now = NetNowMs();
	for (const auto& [clientId, lastMs] : m_lastRecvMs)
	{
		if (now - lastMs < PING_TIMEOUT_MS || m_timeoutKicked[clientId])
			continue;
		m_timeoutKicked[clientId] = true;
		net::Log("GameServer", "PING 시간 초과: clientId=%d (%.1f초 동안 응답 없음) → 연결 끊기", clientId, (now - lastMs) / 1000.0);
		SendToClient(m_tcpChannel, clientId, nullptr, 0, true);   // 보낼 것 없이 닫기 요청 (TCP 스레드가 소켓 정리 → NET_DISCONNECTED)
	}
}

// [11/30] GAME_STATE_CHANGE 1개를 한 사람에게
void GameServer::SendStateChange(int clientId, msgEnum_GameState desc)
{
	MsgGameStateChange message{ desc };
	char payload[TCP_MAX_PAYLOAD];
	const int payloadLen = TcpCodecEncode(&message, msg_Gamestatechange, payload);
	if (payloadLen != 1)
		return;
	char frame[TCP_MAX_FRAME];
	const int frameLen = BuildTcpFrame(msg_Gamestatechange, payload, payloadLen, frame, sizeof(frame));
	if (frameLen > 0)
		SendToClient(m_tcpChannel, clientId, frame, frameLen);
}

// [11/30] 재접속: 판은 그대로 두고, 지금 월드(모든 탱크의 현재 위치·HP)로 BASELINE 을 이 사람에게만 보낸다
//   ACK 가 오면 InGame 으로 바꾸고 시작 통지 + 따라잡기 사건(경험치·증강·구슬·아이템·보스 등)을 보낸다
void GameServer::TryRejoin(int clientId)
{
	const std::uint32_t baselineId = m_nextBaselineId++;
	if (m_roundEnded || !m_sessionManager.BeginRejoin(clientId, baselineId))
	{
		net::Log("GameServer", "재접속 거절: clientId=%d (진행 중인 판 참가자가 아니거나 UDP 미연결)", clientId);
		return;
	}
	net::Log("GameServer", "재접속 BASELINE: clientId=%d baselineId=%u", clientId, baselineId);
	SendWorldBaseline({ clientId }, baselineId);
}

void GameServer::HandleUdpPacket(const UdpEvent& uev)
{
	char addr[INET_ADDRSTRLEN];
	inet_ntop(AF_INET, &uev.from.sin_addr, addr, sizeof(addr));
	const uint32_t ip = uev.from.sin_addr.s_addr;    // 네트워크 순서 그대로 (세션 저장값과 비교)
	const uint16_t port = uev.from.sin_port;

	// (1) UDP_BIND: 검증된 주소를 등록하고 같은 UDP 경로로 ACK
	if (uev.type == msg_UdpBind)
	{
		SessionIdentity id;
		id.token = uev.token;
		if (!DecodeUdpBind(uev.payload, uev.len, id.playerId))
		{
			net::Log("GameServer", "UDP_BIND 형식 오류 (%s:%d)", addr, ntohs(port));
			return;
		}

		int clientId = 0;
		if (!m_sessionManager.OnUdpBound(id, ip, port, clientId))
		{
			net::Log("GameServer", "UDP_BIND 거절: 맞는 세션 없음 (%s:%d, playerId=%d)",
				addr, ntohs(port), id.playerId);
			return;
		}

		net::Log("GameServer", "UDP_BIND 확인: clientId=%d playerId=%d ← %s:%d",
			clientId, id.playerId, addr, ntohs(port));

		// 중복 BIND에도 다시 응답해 ACK 유실을 클라이언트의 재전송으로 복구한다.
		UdpSendRequest req{};
		req.to = uev.from;
		req.len = BuildUdpPacket(msg_UdpBindAck, uev.seq, id.token,
			nullptr, 0, req.data, sizeof(req.data));
		if (req.len < 0 || !m_udpChannel.sendQueue.Push(req))
			net::Log("GameServer", "UDP_BIND_ACK 송신 요청 실패: clientId=%d", clientId);
		return;
	}

	// (2) 그 외: BIND 된 세션(token + 주소 일치)의 패킷만 받는다
	int clientId = 0;
	if (!m_sessionManager.TryGetClientByUdp(uev.token, ip, port, clientId))
	{
		// [11/30] 끊긴 클라가 계속 INPUT 을 보내면 1초에 30줄씩 찍혀 다른 로그가 묻혔다 → 같은 주소는 3초에 한 번, 버린 개수와 함께
		struct DropLog { double lastMs = -1e9; unsigned count = 0; };
		static std::map<unsigned long long, DropLog> s_dropLogs;
		const unsigned long long key = (static_cast<unsigned long long>(ip) << 16) | port;
		DropLog& d = s_dropLogs[key];
		d.count++;
		const double now = NetNowMs();
		if (now - d.lastMs >= 3000.0) {
			net::Log("GameServer", "UDP 버림: 등록되지 않은 송신자 (%s:%d type=%u, 최근 %u개)",
				addr, ntohs(port), uev.type, d.count);
			d.lastMs = now;
			d.count = 0;
		}
		if (s_dropLogs.size() > 256) s_dropLogs.clear();   // 주소가 계속 바뀌어도 무한히 늘지 않게
		return;
	}


	// (3) INPUT: validate the session, then store the latest input in the world.
	if (uev.type == msg_UserInput)
	{
		SessionState state;
		if (m_roundEnded || !m_sessionManager.TryGetState(clientId, state) ||
			state != SessionState::InGame)
		{
			return;
		}

		int playerId = 0;
		if (!m_sessionManager.TryGetPlayerId(clientId, playerId))
			return;

		uint8_t keyBits = 0;
		if (!DecodeInput(uev.payload, uev.len, keyBits))
		{
			net::Log("GameServer", "INPUT 형식 오류: clientId=%d len=%d", clientId, uev.len);
			return;
		}

		uint8_t before = 0;
		if (!m_world.TryGetInput(playerId, before))
			return;
		if (!m_world.SetInput(playerId, keyBits, uev.seq))
			return;

		if (keyBits != before)                       // 30Hz 로그 폭주 방지: 바뀔 때만 출력
			net::Log("GameServer", "INPUT clientId=%d seq=%u keys=[%c%c%c%c%c]",
				clientId, uev.seq,
				(keyBits & INPUT_FORWARD) ? 'W' : '-',
				(keyBits & INPUT_BACKWARD) ? 'S' : '-',
				(keyBits & INPUT_LEFT) ? 'A' : '-',
				(keyBits & INPUT_RIGHT) ? 'D' : '-',
				(keyBits & INPUT_JUMP) ? 'J' : '-');
		return;
	}

	net::Log("GameServer", "UDP 알 수 없는 종류: clientId=%d type=%u", clientId, uev.type);
}


// ============================================================
//  [Message Handle 함수] 
// ============================================================
void GameServer::HandleHelloMessage(NetEvent& ev)
{
	if (ev.len != 17)
	{
		net::Log("GameServer",
			"HELLO 길이 오류: clientId=%d, len=%d",
			ev.clientId, ev.len);
		return;
	}

	MsgGeneral* decoded = nullptr;
	bool decodedOk = TcpCodecTryDecode(msg_Hello, ev.data, decoded);
	std::unique_ptr<MsgGeneral> message(decoded);

	if (!decodedOk)
	{
		net::Log("GameServer",
			"HELLO 디코딩 실패: clientId=%d", ev.clientId);
		return;
	}

	auto* hello = dynamic_cast<MsgEnterLobby*>(message.get());
	if (hello == nullptr)
		return;

	const char* nameBegin = hello->nickname;
	const char* nameEnd = std::find(
		hello->nickname,
		hello->nickname + sizeof(hello->nickname),
		'\0');

	std::string nickname(nameBegin, nameEnd);

	HelloResult result = m_sessionManager.HandleHello(
		ev.clientId, hello->protocolVersion, nickname);

	if (result != HelloResult::Accepted)
	{
		MsgError error;
		switch (result)
		{
		case HelloResult::DuplicateName:
			error.code = MsgErrorCode::DuplicateName;
			break;
		case HelloResult::VersionMismatch:
			error.code = MsgErrorCode::VersionMismatch;
			break;
		case HelloResult::LobbyFull:
			error.code = MsgErrorCode::LobbyFull;
			break;
		case HelloResult::InvalidName:
			error.code = MsgErrorCode::InvalidName;
			break;
		case HelloResult::InvalidSession:
			error.code = MsgErrorCode::InvalidSession;
			break;
		case HelloResult::InternalError:
		default:
			error.code = MsgErrorCode::InternalError;
			break;
		}

		const bool closeAfterSend = error.code != MsgErrorCode::DuplicateName;
		net::Log("GameServer", "로비 입장 거절: clientId=%d name=%s error=%u close=%s",
			ev.clientId, nickname.c_str(), static_cast<unsigned int>(error.code),
			closeAfterSend ? "true" : "false");

		char payload[ERROR_PAYLOAD_SIZE];
		const int payloadLen = TcpCodecEncode(&error, msg_Error, payload);
		char frame[TCP_MAX_FRAME];
		const int frameLen = BuildTcpFrame(msg_Error, payload, payloadLen, frame, sizeof(frame));
		if (payloadLen > 0 && frameLen > 0)
		{
			if (closeAfterSend)
				m_sessionManager.BeginClosing(ev.clientId);
			SendToClient(m_tcpChannel, ev.clientId, frame, frameLen, closeAfterSend);
		}
		else
		{
			net::Log("GameServer", "ERROR 메시지 생성 실패: clientId=%d", ev.clientId);
			if (closeAfterSend)
			{
				m_sessionManager.BeginClosing(ev.clientId);
				SendToClient(m_tcpChannel, ev.clientId, nullptr, 0, true);
			}
		}
		return;
	}

	net::Log("GameServer",
		"닉네임 등록: clientId=%d, name=%s",
		ev.clientId, nickname.c_str());

	SessionIdentity identity{};
	if (!m_sessionManager.TryGetIdentity(ev.clientId, identity))
		return;

	char payload[WELCOME_LEN];
	int payloadLen = EncodeWelcome(
		identity.playerId, identity.token, payload);

	char welcomeFrame[TCP_MAX_FRAME];
	int frameLen = BuildTcpFrame(
		msg_Welcome,
		payload,
		payloadLen,
		welcomeFrame,
		sizeof(welcomeFrame));

	if (frameLen > 0)
		SendToClient(m_tcpChannel, ev.clientId, welcomeFrame, frameLen);

	BroadcastLobbyState();                  // [11/15] 새 참가자 포함 목록을 전원에게

	// [11/30] 끊긴 자리로 돌아온 사람: 로비에 '재접속' 버튼
	if (m_sessionManager.IsRejoinable(ev.clientId))
	{
		net::Log("GameServer", "재접속 가능: clientId=%d playerId=%d name=%s", ev.clientId, identity.playerId, nickname.c_str());
		SendStateChange(ev.clientId, state_rejoinable);
	}
}

void GameServer::HandleReadyMessage(NetEvent& ev)
{
	if (ev.len != 1)
	{
		net::Log("GameServer",
			"READY 길이 오류: clientId=%d, len=%d",
			ev.clientId, ev.len);
		return;
	}

	MsgGeneral* decoded = nullptr;
	bool decodedOk = TcpCodecTryDecode(msg_Ready, ev.data, decoded);
	std::unique_ptr<MsgGeneral> message(decoded);

	if (!decodedOk)
	{
		net::Log("GameServer",
			"READY 디코딩 실패: clientId=%d", ev.clientId);
		return;
	}

	auto* readyMessage = dynamic_cast<MsgReady*>(message.get());
	if (readyMessage == nullptr)
	{
		net::Log("GameServer",
			"READY 타입 오류: clientId=%d", ev.clientId);
		return;
	}

	// [11/30] 혼자 플레이: 로비를 거치지 않고 이 1명으로 바로 판을 연다
	if (readyMessage->ready == READY_SOLO)
	{
		TryBeginSolo(ev.clientId);
		return;
	}
	if (readyMessage->ready == READY_REJOIN)        // [11/30] 재접속
	{
		TryRejoin(ev.clientId);
		return;
	}

	const bool ready = (readyMessage->ready == READY_ON);

	if (!m_sessionManager.SetReady(ev.clientId, ready))
	{
		net::Log("GameServer",
			"준비 변경 거절: clientId=%d", ev.clientId);
		return;
	}

	net::Log("GameServer",
		"준비 상태 변경: clientId=%d ready=%d",
		ev.clientId, static_cast<int>(ready));

	BroadcastLobbyState();                  // [11/15] 변경된 로비 상태를 참가자들에게 전송

	TryBeginBaseline();
}

void GameServer::TryBeginBaseline()
{
	if (!m_sessionManager.AllReady())
		return;

	const std::uint32_t baselineId = m_nextBaselineId++;

	// 이번 판 참가자를 확정하고, 초기 상태를 보낼 TCP 연결 목록을 받는다.
	std::vector<int> clientIds =
		m_sessionManager.BeginBaseline(baselineId);

	if (clientIds.empty())
		return;

	SendBaseline(clientIds, baselineId);
}

// [11/30] 혼자 플레이: 진행 중인 판이 없으면 요청한 1명으로 참가자를 확정하고 같은 BASELINE 절차를 밟는다
void GameServer::TryBeginSolo(int clientId)
{
	const std::uint32_t baselineId = m_nextBaselineId++;
	std::vector<int> clientIds = m_sessionManager.BeginSoloBaseline(clientId, baselineId);
	if (clientIds.empty())
	{
		net::Log("GameServer", "혼자 시작 거절: clientId=%d (진행 중인 판 또는 UDP 미연결)", clientId);
		return;
	}
	net::Log("GameServer", "혼자 시작: clientId=%d", clientId);
	BroadcastLobbyState();
	SendBaseline(clientIds, baselineId);
}

void GameServer::SendBaseline(const std::vector<int>& clientIds, std::uint32_t baselineId)
{
	// TCP 연결을 구분하는 clientId에서 월드가 사용할 playerId를 조회.
	std::vector<PlayerId> playerIds;
	playerIds.reserve(clientIds.size());

	for (int clientId : clientIds)
	{
		SessionIdentity identity{};
		if (!m_sessionManager.TryGetIdentity(clientId, identity))
		{
			net::Log("GameServer",
				"Missing identity for baseline: clientId=%d", clientId);
			return;
		}

		playerIds.push_back(identity.playerId);
	}

	// 이번 판의 맵 시드를 정하고 지형과 플레이어 초기 상태를 생성.
	const auto terrainSeed = static_cast<std::uint32_t>(std::random_device{}());
	m_world.PrepareRound(terrainSeed, playerIds);

	// 월드의 플레이어 수가 BASELINE 규약에서 허용하는 범위인지 확인.
	const auto& tanks = m_world.GetTanks();
	if (tanks.size() < 1 || tanks.size() > BASELINE_MAX_PLAYERS)   // [11/30] 혼자 플레이 1명 허용
	{
		net::Log("GameServer",
			"BASELINE 참가 인원 오류: %zu명", tanks.size());
		return;
	}

	SendWorldBaseline(clientIds, baselineId);
}

// [11/30] 현재 월드의 탱크 상태로 BASELINE 을 만들어 보낸다 (새 판 시작·재접속 공통)
void GameServer::SendWorldBaseline(const std::vector<int>& clientIds, std::uint32_t baselineId)
{
	const auto& tanks = m_world.GetTanks();

	// 서버가 실제로 생성한 맵 시드와 플레이어 상태를 메시지에 작성.
	MsgBaseline baseline{};
	baseline.m_baselineId = baselineId;
	baseline.m_terrainSeed = m_world.GetTerrainSeed();
	// 서버 틱은 판 사이에도 유지한다. 새 판 UDP는 다음 틱부터 생성된다.
	baseline.m_startServerTick = m_serverTick + 1;
	baseline.m_playerCount = static_cast<std::uint8_t>(tanks.size());

	for (int i = 0; i < baseline.m_playerCount; ++i)
	{
		const Tank& tank = tanks[i];
		const PlayerState& state = tank.GetState();
		BaselinePlayer& target = baseline.m_players[i];

		target.playerId = static_cast<std::uint32_t>(state.playerId);
		target.pos[0] = state.pos[0];
		target.pos[1] = state.pos[1];
		target.pos[2] = state.pos[2];
		target.yaw = state.yaw;
		target.hp = state.hp;
	}

	// 참가자 전원에게 보낼 BASELINE 본문을 한 번만 인코딩.
	char payload[TCP_MAX_PAYLOAD];
	const int payloadLen = TcpCodecEncode(&baseline, msg_Baseline, payload);
	if (payloadLen <= 0)
	{
		net::Log("GameServer", "BASELINE 인코딩 실패");
		return;
	}

	// 본문에 전체 길이와 메시지 타입을 담은 TCP 헤더 추가.
	char frame[TCP_MAX_FRAME];
	const int frameLen = BuildTcpFrame(
		msg_Baseline, payload, payloadLen, frame, sizeof(frame));

	if (frameLen <= 0)
	{
		net::Log("GameServer", "BASELINE 프레임 생성 실패");
		return;
	}

	net::Log("GameServer",
		"초기 상태 전송 요청: baselineId=%u, 참가자=%zu",
		static_cast<unsigned int>(baselineId),
		clientIds.size());

	// 확정된 참가자에게 같은 프레임을 보내도록 TCP 송신 큐에 등록.
	for (int clientId : clientIds)
	{
		SendToClient(m_tcpChannel, clientId, frame, frameLen);
	}
}

void GameServer::HandleBaselineAckMessage(NetEvent& ev)
{
	if (ev.len != 4)
	{
		net::Log("GameServer",
			"BASELINE_ACK 길이 오류: clientId=%d, len=%d",
			ev.clientId, ev.len);
		return;
	}

	MsgGeneral* decoded = nullptr;
	const bool decodedOk = TcpCodecTryDecode(msg_BaselineAck, ev.data, decoded);
	std::unique_ptr<MsgGeneral> message(decoded);

	const auto* ack = dynamic_cast<const MsgBaselineAck*>(message.get());
	if (!decodedOk || ack == nullptr)
	{
		net::Log("GameServer",
			"BASELINE_ACK 디코딩 실패: clientId=%d", ev.clientId);
		return;
	}

	// [11/30] 재접속 ACK: 이 사람만 InGame → 시작 통지 → 따라잡기 사건 (같은 TCP 라 이 순서로 도착)
	if (m_sessionManager.OnRejoinAck(ev.clientId, ack->m_baselineId))
	{
		int rejoinPlayerId = 0;
		if (m_sessionManager.TryGetPlayerId(ev.clientId, rejoinPlayerId))
			m_world.SetPlayerConnected(rejoinPlayerId, true);   // [12/03] 다시 부활 아이템 대상
		SendStateChange(ev.clientId, state_gamestart);
		std::vector<CombatEvent> catchUp;
		m_world.BuildCatchUpEvents(m_serverTick, catchUp);
		SendEventFrames(catchUp, { ev.clientId });
		net::Log("GameServer", "재접속 완료: clientId=%d (따라잡기 사건 %zu개)", ev.clientId, catchUp.size());
		BroadcastLobbyState();
		return;
	}

	if (!m_sessionManager.OnBaselineAck(ev.clientId, ack->m_baselineId))
		return;

	net::Log("GameServer", "전원 초기 상태 적용 완료: baselineId=%u",
		static_cast<unsigned int>(ack->m_baselineId));

	// 이번 판 참가자에게 게임 시작 통지를 보낸다.
	MsgGameStateChange startMessage{ state_gamestart };
	char payload[TCP_MAX_PAYLOAD];
	const int payloadLen = TcpCodecEncode(&startMessage, msg_Gamestatechange, payload);

	if (payloadLen != 1)
	{
		net::Log("GameServer", "게임 시작 메시지 인코딩 실패");
		return;
	}

	char frame[TCP_MAX_FRAME];
	const int frameLen = BuildTcpFrame(msg_Gamestatechange, payload, payloadLen, frame, sizeof(frame));

	if (frameLen <= 0)
	{
		net::Log("GameServer", "게임 시작 프레임 생성 실패");
		return;
	}

	m_roundEnded = false;
	// 같은 시작 통지를 이번 판 참가자 전원에게 보낸다.
	for (const auto& target : m_sessionManager.GetRoundUdpTargets())
	{
		SendToClient(m_tcpChannel, target.clientId, frame, frameLen);
	}

	BroadcastLobbyState();				// [12/03] 판 밖 로비 인원에게 참가자들이 '게임 중'으로 바뀐 것을 알림
}

// 플레이어의 발사·대시 행동 요청을 처리한다.
void GameServer::HandleActionRequestMessage(NetEvent& ev)
{
	if (ev.len != 2)
	{
		net::Log("GameServer", "ACTION_REQUEST 길이 오류: clientId=%d, len=%d", ev.clientId, ev.len);
		return;
	}

	MsgGeneral* decoded = nullptr;
	const bool decodedOk = TcpCodecTryDecode(msg_ActionRequest, ev.data, decoded);
	std::unique_ptr<MsgGeneral> message(decoded);
	const auto* request = dynamic_cast<const MsgActionRequest*>(message.get());
	if (!decodedOk || request == nullptr || request->permit != permit_request)
		return;

	// 게임 중인 참가자만
	SessionState state;
	int playerId = 0;
	if (m_roundEnded || !m_sessionManager.TryGetState(ev.clientId, state) || state != SessionState::InGame ||
		!m_sessionManager.TryGetPlayerId(ev.clientId, playerId))
		return;

	switch (request->m_Type)
	{
	case action_shoot:
		if (m_world.TryFire(playerId, m_serverTick))
			return;
		break;

	case action_dash:
		if (m_world.TryStartDash(playerId))
			return;
		break;

	default:
		return;
	}

	// 거절된 행동의 종류를 요청한 클라이언트에게 돌려준다.
	MsgActionRequest deny(
		static_cast<msgEnum_PlayerAction>(request->m_Type), permit_deny);
	char payload[TCP_MAX_PAYLOAD];
	const int payloadLen = TcpCodecEncode(&deny, msg_ActionRequest, payload);
	char frame[TCP_MAX_FRAME];
	const int frameLen = BuildTcpFrame(msg_ActionRequest, payload, payloadLen, frame, sizeof(frame));
	if (frameLen > 0)
		SendToClient(m_tcpChannel, ev.clientId, frame, frameLen);
}


// [11/18] 업그레이드 선택 관련 메세지
void GameServer::HandleUpgradeSelectMessage(NetEvent& ev)
{
	if (m_roundEnded)
		return;

	if (ev.len != 6)
	{
		net::Log("GameServer", "UPGRADE_SELECT 길이 오류: clientId=%d, len=%d", ev.clientId, ev.len);
		return;
	}
	MsgGeneral* decoded = nullptr;
	const bool decodedOk = TcpCodecTryDecode(msg_UpgradeSelect, ev.data, decoded);
	std::unique_ptr<MsgGeneral> message(decoded);
	const auto* msg = dynamic_cast<const MsgUpgradeSelect*>(message.get());

	if (!decodedOk || msg == nullptr)
		return;
	net::Log("GameServer", "UPGRADE_SELECT: %d, %d", msg->ulevel, msg->Choice);

	// 게임 중인 참가자만
	SessionState state;
	int playerId = 0;
	if (m_sessionManager.TryGetState(ev.clientId, state) && state == SessionState::InGame && m_sessionManager.TryGetPlayerId(ev.clientId, playerId))
	{
		if (m_world.AttemptUpgrade(playerId, msg->ulevel, msg->Choice, m_serverTick))
		{
			m_world.TryAnotherUpgrade(playerId, m_serverTick);
		}
	}
}
// ============================================================
