#ifndef UDPCODEC_H
#define UDPCODEC_H
#include "Codec/CodecShare.h"
#include "Game/GameTypes.h"
#pragma once

//11-12 신승민
//UDP 코덱의 입출력 양식이 변하면서 downcasting을 사용하기 난감해지기도 했고, 사용도 어려워서
//현재 NetControl.h/NetControl.cpp에서 정의된 것과 같이 입력 자료형마다 이름이 같은 하나의 함수를 override하는 것이 좋을 듯.

//override : std::uint8_t 자료형
std::uint16_t UdpCodecEncode(uint8_t Data, MessageType msgType, char*& pResult);
bool UdpCodecTryDecode(enum MessageType type, char* pInput, uint8_t* Output);

std::uint16_t UdpCodecEncode(PoseSnapshot* pData, char*& pResult);
bool UdpCodecTryDecode(char* pInput, PoseSnapshot*& pOutput);

// [u32 serverTick][u8 count], then [u32 ownerPlayerId][u8 shieldIndex][f32 x/y/z][f32 yaw].
constexpr int SHIELD_STATE_HEADER_SIZE = 5;
constexpr int SHIELD_STATE_ENTRY_SIZE = 21;

// 소유자 ID(4) + 방패 인덱스(1) + 중심(12) + 세 축(36) + 반크기(12). (테스트 후 삭제 예정)
constexpr int SHIELD_COLLISION_DEBUG_PAYLOAD_SIZE = 65;

std::uint16_t UdpCodecEncode(void* pData, MessageType msgType, char*& pResult);
// For msg_ShieldState, validate the packet length against its count before calling.
// On success, pOutput points to a newly allocated ShieldSnapshot.
bool UdpCodecTryDecode(enum MessageType type, char* pInput, void*& pOutput);

#endif