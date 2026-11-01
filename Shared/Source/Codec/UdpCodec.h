#include "string.h"
#include "MessageType.h"

template <typename T>
void UdpCodecEncode(T *pData, const char* pResult);
template <typename T>
bool UdpCodecTryDecode(char* pInputQueue, std::queue<T>*);