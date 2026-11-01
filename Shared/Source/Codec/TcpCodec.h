#include "string.h"
#include "MessageType.h"

template <typename T,char* pResult>
void TcpCodecEncode(T* pData, const char* pResult);
bool TcpCodecTryDecode(char* pInputQueue, std::queue<MsgMain>*);

