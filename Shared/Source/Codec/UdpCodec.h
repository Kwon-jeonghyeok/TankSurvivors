#ifndef TCPCODEC_H
#define TCPCODEC_H
#include "Codec/CodecShare.h"
#pragma once

std::uint16_t UdpCodecEncode(void* pData, MessageType msgType, char* pResult);
bool UdpCodecTryDecode(enum MessageType type, char* pInput, MsgGeneral*& pOutput,std::uint16_t size=0);

#endif