#include "CodecShare.h"
#include "MessageType.h"

//TcpCodec.h를 참고하여 재작업 필요
//TcpCodec와 달리 정보를 묶어보내는 것 시도해볼 예정

template <typename T>
int UdpCodecEncode(T *pData, char* pResult);
template <typename T>
bool UdpCodecTryDecode(char* pInputQueue, std::queue<T>*);