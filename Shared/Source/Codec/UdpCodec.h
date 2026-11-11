#ifndef UDPCODEC_H
#define UDPCODEC_H
#include "Codec/CodecShare.h"
#include "Game/GameTypes.h"
#pragma once

std::uint16_t UdpCodecEncode(void* pData, MessageType msgType, std::vector<std::byte>* pResult);
bool UdpCodecTryDecode(enum MessageType type, std::vector<std::byte>* pInput, void*& pOutput);

#endif