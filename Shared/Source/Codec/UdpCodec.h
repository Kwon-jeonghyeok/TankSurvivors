#ifndef UDPCODEC_H
#define UDPCODEC_H
#include "Codec/CodecShare.h"
#include "Game/GameTypes.h"
#pragma once

std::uint16_t UdpCodecEncode(uint8_t Data, MessageType msgType, char*& pResult);		//override : std::uint8_t 자료형 전용
bool UdpCodecTryDecode(enum MessageType type, char* pInput, uint8_t* Output);			//override : std::uint8_t 자료형 전용

std::uint16_t UdpCodecEncode(void* pData, MessageType msgType, char*& pResult);
bool UdpCodecTryDecode(enum MessageType type, char* pInput, GameSharedTypes*& pOutput);

#endif