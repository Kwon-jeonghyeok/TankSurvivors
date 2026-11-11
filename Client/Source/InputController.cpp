#include "InputController.h"
#include "Game/GameTypes.h"

std::uint8_t InputController::KeyToBit(unsigned char key)
{
	switch (key) {
	case 'w': return INPUT_FORWARD;
	case 's': return INPUT_BACKWARD;
	case 'a': return INPUT_LEFT;
	case 'd': return INPUT_RIGHT;
	case ' ': return INPUT_JUMP;
	}
	return 0;
}

void InputController::OnKeyDown(unsigned char key)
{
	m_bits |= KeyToBit(key);
}

void InputController::OnKeyUp(unsigned char key)
{
	m_bits &= (std::uint8_t)~KeyToBit(key);
}
