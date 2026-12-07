#ifndef UDPCODEC_H
#define UDPCODEC_H
#include "Codec/CodecShare.h"
#include "Game/GameTypes.h"
#pragma once

// 몬스터·보스·투사체·방패 상태의 본문 코덱. INPUT과 POSE는 NetControl에서 처리한다.

// [u32 serverTick][u8 count], then [u32 ownerPlayerId][u8 shieldIndex][f32 x/y/z][f32 yaw].
constexpr int SHIELD_STATE_HEADER_SIZE = 5;
constexpr int SHIELD_STATE_ENTRY_SIZE = 21;

std::uint16_t UdpCodecEncode(void* pData, MessageType msgType, char*& pResult);
// msg_BossState는 BOSS_STATE_PAYLOAD_SIZE와 받은 길이가 같은지 호출 전 확인한다.
// For msg_ShieldState, validate the packet length against its count before calling.
// On success, pOutput points to a newly allocated ShieldSnapshot.
bool UdpCodecTryDecode(enum MessageType type, char* pInput, void*& pOutput);

#endif