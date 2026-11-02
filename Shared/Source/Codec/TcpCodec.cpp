#include "TcpCodec.h"
#define TCPCODEC_PRINT_RESULT

std::string TcpCodecHeaderEncode(MessageType msgType, std::uint32_t m_OtherTime, std::uint32_t m_Size)
{
	std::bitset<96> result(htonf((float)m_Size));
	result = result^std::bitset<96>(htonf((float)m_OtherTime)) << 32;
	result = result^std::bitset<96>(htonf((float)msgType)) << 64;
	return result.to_string();
}
// ----------------------------------------
// TcpCodecEncode
// pData는 MsgGeneral의 자식 class를 가리키는 포인터를 요구함
// *pResult에 앞의 96비트(=12바이트)가 버퍼, 이후엔 데이터가 기록된다.
// 
// pData에게서 스스로 msgType를 가져오도록 바꿀 수 있을지도?
// ----------------------------------------

std::uint32_t TcpCodecEncode(std::any pData, MessageType msgType, char* pResult, std::uint32_t time)//크기 반환
{
	std::uint32_t returnSize = 0;
	try
	{
		switch (msgType)
		{
		case msg_Pingpong:
		{
			PingPong* pDataDerived = std::any_cast<PingPong*>(pData);
			std::uint32_t m_Size = 5;
			pResult = new char[TCP_BUFSIZE];
			std::string resultStr = TcpCodecHeaderEncode(msgType, time, m_Size);
			resultStr += (char)pDataDerived->m_Type;
			resultStr += (char*)htonf((float)(pDataDerived->m_Sendertime));
			resultStr += "\0";
#ifdef TCPCODEC_PRINT_RESULT
			std::cout << resultStr;
#endif
			strcpy_s(pResult, TCP_BUFSIZE, resultStr.c_str());
			returnSize = m_Size;
		}
		default:
		{
			returnSize = -1;
			std::string errMsg = std::string(", TcpCodecEncode: 이 함수는 ")+std::to_string(msgType)+std::string("을 처리할 수 없습니다.");
			throw std::invalid_argument(errMsg);
		}
		};
	}
	catch(const std::invalid_argument& e)		//나중에 오류 관리 중앙화 필요...
	{
		std::cout << "exception - std::invalid_argument : " << __FILE__ << ", line " << __LINE__  << e.what();
		exit(1);
	}
	catch(const std::bad_any_cast& e)
	{
		std::cout << "exception - std::bad_any_cast : " << __FILE__ << ", line " << __LINE__ << "TcpCodecEncode : 캐스팅 실패 - pData가 msgType과 일치하지 않거나, 함수가 pData의 해석에 실패했을 수 있습니다." << e.what();
		exit(1);
	}
	return returnSize;
};

bool TcpCodecTryDecode (const char* pInput, MessageStruct* pOutput)
{
	std::string InputStr = pInput;
	try
	{
		pOutput->Head.msgType = (MessageType) ntohf((uint32_t)(InputStr.substr(0, 4).c_str()));
		pOutput->Head.m_OtherTime = ntohf((uint32_t)(InputStr.substr(4, 4).c_str()));
		pOutput->Head.m_Size = ntohf((uint32_t)(InputStr.substr(8, 4).c_str()));
	}
	catch (const std::exception& e)
	{
		std::cout << "exception" << __FILE__ << ", line " << __LINE__ << "TcpCodecTryDecode : 헤더를 읽지 못했습니다." << e.what();
		return false;
	}
	try
	{
		switch (pOutput->Head.msgType)
		{
		case msg_Pingpong:
		{
			PingPong *newMain = new PingPong();
			newMain->m_Type= (uint8_t)(InputStr.substr(12, 1).c_str());
			newMain->m_Sendertime = (float)ntohf((uint32_t)(InputStr.substr(13, 4).c_str()));
			pOutput->Main = newMain;
			break;
		}
		default:
		{
			std::string errMsg = std::string(", TcpCodecTryDecode: 이 함수는 ") + std::to_string(pOutput->Head.msgType) + std::string("을 처리할 수 없습니다.");
		};
		}
	}
	catch (const std::invalid_argument& e)		//나중에 오류 관리 중앙화 필요...
	{
		std::cout << "exception - std::invalid_argument : " << __FILE__ << ", line " << __LINE__ << e.what();
		exit(1);
	}
	catch (const std::bad_any_cast& e)
	{
		std::cout << "exception - std::bad_any_cast : " << __FILE__ << ", line " << __LINE__ << "TcpCodecTryDecode." << e.what();
		return false;
	}
};