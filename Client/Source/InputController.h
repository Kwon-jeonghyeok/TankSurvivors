#pragma once
#include <cstdint>

// =============================================================================
// InputController - 키 상태를 INPUT 비트로 모은다 (계획서: InputController)
//   - 키보드 콜백이 OnKeyDown / OnKeyUp 으로 알려 주고,
//     ClientNet 이 INPUT 을 보낼 때 BuildInput() 으로 현재 비트를 가져간다.
//   - 게임 객체(myTank)는 건드리지 않는다. 로컬 탱크 조작은 ClientApp 이 따로 한다.
// =============================================================================
class InputController
{
public:
	void OnKeyDown(unsigned char key);          // w/s/a/d/space 면 해당 비트 켜기
	void OnKeyUp(unsigned char key);            // w/s/a/d/space 면 해당 비트 끄기
	std::uint8_t BuildInput() const { return m_bits; }
	void Clear() { m_bits = 0; }

private:
	static std::uint8_t KeyToBit(unsigned char key);   // 해당 없는 키는 0
	std::uint8_t m_bits = 0;                           // InputBit 조합 (Game/GameTypes.h)
};
