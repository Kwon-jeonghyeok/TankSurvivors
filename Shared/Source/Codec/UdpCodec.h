#include <string>
#include "MessageType.h"

//TcpCodec.h를 참고하여 재작업 예정 

template <typename T>
int UdpCodecEncode(T *pData, char* pResult);
template <typename T>
bool UdpCodecTryDecode(char* pInputQueue, std::queue<T>*);