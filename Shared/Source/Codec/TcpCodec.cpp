#include "TcpCodec.h"

std::string TcpCodecHeaderEncode(MessageType msgType, std::uint32_t pOtherTime, std::uint32_t pSize)
{
	std::bitset<12> result(pSize);
	result^ std::bitset<12>(pOtherTime) << 4;
	result^ std::bitset<12>(msgType) << 8;
	return result.to_string();
}
// ----------------------------------------
// TcpCodecEncode
// pData는 MsgGeneral의 자식 class를 가리켜야 함
// 
// ----------------------------------------
std::uint32_t TcpCodecEncode(std::any* pData, MessageType msgType, char* pResult, std::uint32_t time)//크기 반환
{
	std::uint32_t returnSize = 0;
	try
	{
		switch (msgType)	//송신 입장에서 편하도록 any
		{
		case msg_Pingpong:
		{

			break;
		}
		default:
		{
			returnSize = -1;
			throw std::invalid_argument("TcpCodecEncode:해당 MessageType를 사용할 수 없습니다.");
		}
		};
	}
};