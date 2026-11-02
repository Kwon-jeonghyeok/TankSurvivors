#include "CodecShare.h"
#include "MessageType.h"

std::string TcpCodecHeaderEncode(MessageType msgType,std::uint32_t m_OtherTime,std::uint32_t m_Size);
std::uint32_t TcpCodecEncode(std::any pData, MessageType msgType, char* pResult, std::uint32_t time);
bool TcpCodecTryDecode(const char* pInput, MessageStruct* pOutput);

