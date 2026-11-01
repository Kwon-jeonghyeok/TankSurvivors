#include "string.h"
#include "MessageType.h"

template <typename T>
void TcpCodecEncode(T* pData, const char* pResult);
template <typename T>
bool TcpCodecTryDecode(char* pInputQueue, std::queue<T>*);

