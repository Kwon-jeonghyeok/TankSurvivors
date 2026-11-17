#pragma once
// =============================================================================
// SnapshotBuffer.h - 서버 틱 기준 보간 (11/17 권정혁, 움직임 끊김 수정)
//
// [예전 방식] prev·latest 2개 + "받은 시각" 으로 진행률 계산
//   - 받은 시각이 부정확(GetTickCount64 16ms 단위, 메인이 꺼낸 시각)하면 속도가 들쭉날쭉
//   - 다음 패킷이 조금만 늦어도 latest 에서 멈췄다가 튐, 한 프레임에 2개 오면 순간이동
//
// [지금 방식] 서버 틱 번호로 시간축을 만든다
//   1. ServerClock: "서버 틱 T 는 내 시계로 언제쯤인가" 를 추정 (패킷 도착 시각으로 보정)
//   2. 화면은 RENDER_DELAY_MS 만큼 "과거" 의 서버 틱(renderTick)을 그린다
//   3. SnapshotBuffer: 엔티티별 최근 8개 위치 중 renderTick 을 감싸는 두 개를 보간
//   → 패킷이 조금 늦거나 몰려 와도, 하나가 빠져도 이미 받아 둔 앞뒤 값으로 부드럽게 이어진다
//   (대가: 모든 엔티티가 RENDER_DELAY_MS 만큼 늦게 보임. 내 탱크도 서버 위치를 따르므로 같음)
// =============================================================================
#include <array>
#include <cmath>
#include <cstdint>

#include "Game/GameTypes.h"      // GAME_TICK_MS

namespace interp
{
	constexpr double TICK_MS = GAME_TICK_MS;        // 서버 틱 간격 (GameTypes.h 의 GAME_TICK_HZ)
	constexpr double RENDER_DELAY_MS = 70.0;        // 약 2틱 뒤를 그림. LAN 에서 끊기면 100 으로 늘려 볼 것

	// 짧은 방향으로 각도 보간 (도, 결과 0~360)
	inline float LerpAngleDeg(float a, float b, float t)
	{
		float diff = std::fmod(b - a, 360.0f);
		if (diff > 180.0f)  diff -= 360.0f;
		if (diff < -180.0f) diff += 360.0f;
		float r = a + diff * t;
		if (r < 0.0f)    r += 360.0f;
		if (r >= 360.0f) r -= 360.0f;
		return r;
	}

	// ---------------------------------------------------------------------------
	// ServerClock: 서버 틱 ↔ 내 시계
	//   기준점(anchorTick 이 anchorMs 에 도착) + 틱 간격(tickMs) 으로 "틱 T 가 도착할 시각" 을 예측
	//   - 예측보다 일찍 온 패킷 → 기준점을 그 패킷으로 (지연이 가장 작은 패킷이 진짜 기준에 가깝다)
	//   - 늦게 온 패킷 → 기준점을 조금만 늦춤 (일시적인 지연에 흔들리지 않게)
	//   - 틱 간격도 도착 간격으로 천천히 보정 (서버가 정확히 GAME_TICK_HZ 가 아니어도 따라감)
	// ---------------------------------------------------------------------------
	class ServerClock
	{
	public:
		void Reset() { m_valid = false; }
		bool Valid() const { return m_valid; }
		double TickMs() const { return m_tickMs; }

		void OnSample(std::uint32_t serverTick, double arrivalMs)
		{
			// 이미 기준점보다 과거 틱 = 늦게 온 패킷 → 무시 (예전 코드는 여기서 시계를 통째로 초기화해 화면이 튐)
			//   크게 과거(100틱 이상)면 서버가 새 판을 시작한 것으로 보고 다시 맞춘다
			if (m_valid && serverTick < m_anchorTick)
			{
				if (m_anchorTick - serverTick < 100)
					return;
				m_valid = false;
			}
			if (!m_valid)
			{
				m_anchorTick = serverTick; m_anchorMs = arrivalMs; m_tickMs = TICK_MS;
				m_lastTick = serverTick; m_lastMs = arrivalMs; m_valid = true;
				return;
			}

			// 틱 간격 추정 (같은 틱 패킷·역순은 건너뜀, 범위 제한)
			if (serverTick > m_lastTick)
			{
				const double measured = (arrivalMs - m_lastMs) / double(serverTick - m_lastTick);
				if (measured > 5.0 && measured < 200.0)
				{
					m_tickMs += (measured - m_tickMs) * 0.02;
					if (m_tickMs < TICK_MS * 0.8) m_tickMs = TICK_MS * 0.8;
					if (m_tickMs > TICK_MS * 2.0) m_tickMs = TICK_MS * 2.0;
				}
				m_lastTick = serverTick; m_lastMs = arrivalMs;
			}

			// 기준점 보정
			const double predicted = m_anchorMs + double(serverTick - m_anchorTick) * m_tickMs;
			const double error = arrivalMs - predicted;
			if (error < 0.0) { m_anchorTick = serverTick; m_anchorMs = arrivalMs; }
			else             { m_anchorMs += error * 0.05; }
		}

		// 지금 화면에 그릴 서버 시점 (소수 틱)
		double RenderTick(double nowMs) const
		{
			return m_anchorTick + (nowMs - m_anchorMs - RENDER_DELAY_MS) / m_tickMs;
		}

	private:
		std::uint32_t m_anchorTick = 0, m_lastTick = 0;
		double m_anchorMs = 0.0, m_lastMs = 0.0;
		double m_tickMs = TICK_MS;
		bool   m_valid = false;
	};

	// ---------------------------------------------------------------------------
	// SnapshotBuffer: 엔티티 1개의 최근 위치 (틱 오름차순)
	// ---------------------------------------------------------------------------
	struct Snap
	{
		std::uint32_t        tick = 0;
		std::array<float, 3> pos{};
		float                yawDeg = 0.0f;
	};

	class SnapshotBuffer
	{
	public:
		static constexpr int CAPACITY = 8;          // 8틱 = 약 266ms 분량

		// 시작 위치(BASELINE·생성 사건). 다음 실제 위치가 오면 이 값은 버린다 (틱 0 → 수백 틱 사이를 미끄러지지 않게)
		void Seed(const Snap& s) { m_snaps[0] = s; m_count = 1; m_seedOnly = true; }

		// 새 위치. 이미 받은 틱 이하(늦게 온 패킷·중복)는 무시 → false
		bool Push(const Snap& s)
		{
			if (m_seedOnly) { m_snaps[0] = s; m_count = 1; m_seedOnly = false; return true; }
			if (m_count > 0 && s.tick <= m_snaps[m_count - 1].tick)
				return false;
			if (m_count == CAPACITY)
			{
				for (int i = 1; i < CAPACITY; ++i) m_snaps[i - 1] = m_snaps[i];
				--m_count;
			}
			m_snaps[m_count++] = s;
			return true;
		}

		// renderTick 시점의 위치·방향. 반환: renderTick 이 가장 새 값보다 앞서 있으면(= 데이터 부족, 멈춤) false
		bool Sample(double renderTick, std::array<float, 3>& pos, float& yawDeg) const
		{
			if (m_count == 0)
				return true;

			const Snap& first = m_snaps[0];
			const Snap& last = m_snaps[m_count - 1];
			if (m_count == 1 || renderTick <= first.tick)
			{
				pos = first.pos;                    // 1개뿐이거나 가장 오래된 값보다 과거 → 첫 값
				yawDeg = first.yawDeg;
				return true;
			}
			if (renderTick >= last.tick)
			{
				pos = last.pos;                     // 다음 값이 아직 없음 → 마지막 위치에 멈춤 (예측해서 앞질러 가지 않음)
				yawDeg = last.yawDeg;
				return renderTick - last.tick < 1.0;   // 1틱 넘게 모자라면 "부족" 으로 센다
			}

			for (int i = 1; i < m_count; ++i)
			{
				const Snap& b = m_snaps[i];
				if (renderTick > b.tick)
					continue;
				const Snap& a = m_snaps[i - 1];
				const float t = static_cast<float>((renderTick - a.tick) / double(b.tick - a.tick));
				for (int k = 0; k < 3; ++k)
					pos[k] = a.pos[k] + (b.pos[k] - a.pos[k]) * t;
				yawDeg = LerpAngleDeg(a.yawDeg, b.yawDeg, t);
				break;
			}
			return true;
		}

		bool Empty() const { return m_count == 0; }
		std::uint32_t NewestTick() const { return m_count ? m_snaps[m_count - 1].tick : 0; }
		const Snap& Newest() const { return m_snaps[m_count ? m_count - 1 : 0]; }

	private:
		Snap m_snaps[CAPACITY];
		int  m_count = 0;
		bool m_seedOnly = false;
	};
}
