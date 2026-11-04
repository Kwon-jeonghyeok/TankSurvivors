#ifndef TCPCODEC_H
#define TCPCODEC_H
#include "Codec/CodecShare.h"
#pragma once

int Codec_TestFunc();
std::string TcpCodecHeaderEncode(MessageType msgType, std::uint32_t m_OtherTime, std::uint32_t m_Size);
std::uint32_t TcpCodecEncode(void* pData, MessageType msgType, char* pResult, std::uint32_t time);
bool TcpCodecTryDecode(char* pInput, MessageStruct** pOutput);

#endif