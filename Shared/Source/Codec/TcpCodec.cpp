#include "Codec/TcpCodec.h"
#pragma once

int Codec_TestFunc()
{
	std::cout << "test";
	return 1;
};

#define CODECHEADER_SIZE 12

std::string TcpCodecHeaderEncode(MessageType msgType, std::uint32_t m_OtherTime, std::uint32_t m_Size)
{
	std::string result;
	result.resize(CODECHEADER_SIZE);

	std::uint32_t msgType_n = htonf(msgType);
	std::uint32_t m_OtherTime_n = htonf(m_OtherTime);
	std::uint32_t m_Size_n = htonf(m_Size);

	std::memcpy(&result[0], (&msgType_n), 4);
	std::memcpy(&result[4], (&m_OtherTime_n), 4);
	std::memcpy(&result[8], (&m_Size_n), 4);
	return (std::string) result;
}
// ----------------------------------------
// TcpCodecEncode
// *pResult에 앞의 96비트(=12바이트)가 버퍼, 이후엔 데이터가 기록된다.
// 
// pData에게서 스스로 msgType를 가져오도록 바꿀 수 있을지도?
// ----------------------------------------

std::uint32_t TcpCodecEncode(void* pData, MessageType msgType, char* pResult, std::uint32_t time)//크기 반환
{
	std::uint32_t returnSize = 0;
	try
	{
		delete[] pResult;
		pResult = new char[TCP_BUFSIZE];
		switch (msgType)
		{
		case msg_Pingpong:
		{

			PingPong* pDataDerived = static_cast<PingPong*>(pData);
			std::uint32_t m_Size = 4;

			std::string resultStr;

			//std::string header_n = TcpCodecHeaderEncode(msgType, time, m_Size);
			std::uint32_t time_n = htonf(time);

			//std::memcpy(&resultStr[0], (&header_n), CODECHEADER_SIZE);
			std::string headStr= TcpCodecHeaderEncode(msgType, time, CODECHEADER_SIZE);
			resultStr=headStr;
			resultStr.resize(CODECHEADER_SIZE + m_Size);

			std::uint32_t m_Sendertime_n = htonf(pDataDerived->m_Sendertime);
			std::memcpy(&resultStr[CODECHEADER_SIZE], &m_Sendertime_n, 4);
			
			std::memcpy(pResult, resultStr.data(), CODECHEADER_SIZE + m_Size);
			returnSize = m_Size;
			break;
		}
		default:
		{
			returnSize = 0;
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
	return returnSize;
};

bool TcpCodecTryDecode (char* pInput, MessageStruct** pOutput)
{
	//std::cin.read(pInput, 512);
	std::string InputStr = std::string(pInput, 512);
	if (*pOutput != nullptr) delete *pOutput;
	*pOutput = new MessageStruct;
	try
	{
		uint32_t msgType_n;
		std::memcpy((&msgType_n),&InputStr[0], 4);
		uint32_t m_OtherTime_n;
		std::memcpy((&m_OtherTime_n), &InputStr[4], 4);
		uint32_t msgSize_n;
		std::memcpy((&msgSize_n) ,&InputStr[8], 4);

		(*pOutput)->Head.msgType = (MessageType)ntohf(msgType_n);
		(*pOutput)->Head.m_OtherTime = ntohf(m_OtherTime_n);
		(*pOutput)->Head.m_Size = ntohf(msgSize_n);
		switch ((*pOutput)->Head.msgType)
		{
		case msg_Pingpong:
		{ 
			(*pOutput)->Main = new PingPong();
			PingPong* downCastMain = dynamic_cast<PingPong*>((*pOutput)->Main);
			uint32_t m_Sendertime_n;
			std::memcpy((&m_Sendertime_n), &InputStr[CODECHEADER_SIZE], 4);

			downCastMain->m_Sendertime = ntohf(m_Sendertime_n);
			return true;
		}
		default:
		{
			std::string errMsg = std::string(", TcpCodecTryDecode: 이 함수는 ") + std::to_string((*pOutput)->Head.msgType) + std::string("을 처리할 수 없습니다.");
		};
		}
	}
	catch (const std::invalid_argument& e)		//나중에 오류 관리 중앙화 필요...
	{
		std::cout << "exception - std::invalid_argument : " << __FILE__ << ", line " << __LINE__ << e.what();
		return false;
	}
	return false;
};