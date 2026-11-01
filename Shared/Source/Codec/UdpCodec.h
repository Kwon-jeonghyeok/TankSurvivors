#include "string.h"
#include "MessageType.h"

template <typename T,char* pResult>
void UdpCodecEncode(T *pData, const char* pResult);
bool UdpCodecTryDecode(char* pInputQueue, std::queue<MsgMain>*);