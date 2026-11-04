#ifndef TCPCODEC_H
#define TCPCODEC_H
#include "Codec/CodecShare.h"
#pragma once

int Codec_TestFunc();
std::uint16_t TcpCodecEncode(void* pData, MessageType msgType, char* pResult);
bool TcpCodecTryDecode(enum MessageType type, uint16_t size, char* pInput, MsgGeneral*& pOutput);

#endif