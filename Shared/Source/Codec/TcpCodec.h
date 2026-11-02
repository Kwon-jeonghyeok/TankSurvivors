#include <string>
#include <bitset>
#include <any>
#include <stdexcept>
#include "MessageType.h"

std::string TcpCodecHeaderEncode(MessageType msgType,std::uint32_t pOtherTime,std::uint32_t pSize);
std::uint32_t TcpCodecEncode(std::any* pData, MessageType msgType, char* pResult, std::uint32_t time);
template <typename T>
bool TcpCodecTryDecode(char* pInputQueue, std::queue<T>*);

