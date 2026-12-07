#ifndef TCPCODEC_H
#define TCPCODEC_H
#include "Codec/CodecShare.h"
#pragma once

std::uint16_t TcpCodecEncode(void* pData, MessageType msgType, char* pResult);
bool TcpCodecTryDecode(enum MessageType type, char* pInput, MsgGeneral*& pOutput);

#endif