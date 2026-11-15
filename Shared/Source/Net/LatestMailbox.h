#pragma once
#include "NetCommon.h"          // CRITICAL_SECTION (winsock2.h 를 windows.h 보다 먼저)
#include <cstdint>
#include <unordered_map>
#include <vector>

// =============================================================================
// LatestMailbox - 최신값 보관함 (계획서 5장: 입력·위치는 보관함, 연결 제어는 큐)
//
//   - 키마다 칸이 1개. 같은 키로 새 값이 오면 덮어쓴다 (Replace)
//     → 메인이 잠깐 멈춰도 쌓이지 않고, 꺼낼 때는 항상 키별 최신 1개만 나온다
//   - 큐와 달리 넘칠 일이 없다 (칸 수 = 키 수: 플레이어 수, 몬스터 수 정도)
//   - "상태"(지금 위치, 지금 눌린 키)에만 쓴다. 중간 값을 버리면 안 되는 "사건"은 TCP·큐로 보낸다
//   - seq 가 더 작은(늦게 도착한) 값은 덮어쓰지 않는다. 꺼낸 뒤의 순서 검사는 받는 쪽이 계속 한다
//
//   UDP 스레드: Replace(key, value, seq)     메인: TakeAll(out)
// =============================================================================
template <typename Key, typename Value>
class LatestMailbox
{
public:
	LatestMailbox() { InitializeCriticalSection(&cs); }
	~LatestMailbox() { DeleteCriticalSection(&cs); }

	LatestMailbox(const LatestMailbox&) = delete;
	LatestMailbox& operator=(const LatestMailbox&) = delete;

	// 키의 칸을 새 값으로 덮어쓴다. 이미 더 새로운(seq 가 큰) 값이 있으면 무시하고 false
	bool Replace(const Key& key, const Value& value, std::uint32_t seq)
	{
		EnterCriticalSection(&cs);
		bool replaced = true;
		auto it = slots.find(key);
		if (it == slots.end())
			slots.emplace(key, Slot{ seq, value });
		else if (seq >= it->second.seq)
			it->second = Slot{ seq, value };
		else
			replaced = false;
		LeaveCriticalSection(&cs);
		return replaced;
	}

	// 모든 칸의 값을 꺼내 out 에 덧붙이고 비운다. 꺼낸 개수를 돌려준다
	std::size_t TakeAll(std::vector<Value>& out)
	{
		EnterCriticalSection(&cs);
		const std::size_t n = slots.size();
		out.reserve(out.size() + n);
		for (auto& kv : slots)
			out.push_back(kv.second.value);
		slots.clear();
		LeaveCriticalSection(&cs);
		return n;
	}

private:
	struct Slot
	{
		std::uint32_t seq;
		Value         value;
	};

	CRITICAL_SECTION                  cs;
	std::unordered_map<Key, Slot>     slots;
};
