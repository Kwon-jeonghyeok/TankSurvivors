#include "Codec/TcpCodec.h"
#pragma once

int Codec_TestFunc()
{
	std::cout << "test";
	return 1;
};

#define CODECHEADER_SIZE 4//안 쓰일 예정이나 일단은...

// ----------------------------------------
// TcpCodecEncode
// *pResult에 앞의 96비트(=12바이트)가 버퍼, 이후엔 데이터가 기록된다.
// 
// pData에게서 스스로 msgType를 가져오도록 바꿀 수 있을지도?
// ----------------------------------------

std::uint16_t TcpCodecEncode(void* pData, MessageType msgType, char* pResult)//크기 반환
{
	std::uint16_t returnSize = 0;
	try
	{
		delete[] pResult;
		pResult = new char[TCP_BUFSIZE];
		switch (msgType)
		{
		case MSG_PINGPONG_TIMECHECK:
		{

			PingPong_Timecheck* pDataDerived = static_cast<PingPong_Timecheck*>(pData);
			std::uint16_t m_Size = 4;

			std::string resultStr;
			resultStr.resize(m_Size);
			std::uint32_t m_Sendertime_n = htonf(pDataDerived->m_Sendertime);
			std::memcpy(&resultStr[0], &m_Sendertime_n, 4);
			
			std::memcpy(pResult, resultStr.data(), m_Size);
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
	}
	return returnSize;
};

bool TcpCodecTryDecode (enum MessageType type, uint16_t size, char* pInput, MsgGeneral*& pOutput)
{
	//std::cin.read(pInput, 512);
	std::string InputStr = std::string(pInput, 512);
	if (pOutput != nullptr) delete pOutput;
	pOutput = new MsgGeneral;
	try
	{
		switch (type)
		{
		case MSG_PINGPONG_TIMECHECK:
		{ 
			pOutput = new PingPong_Timecheck();
			PingPong_Timecheck* downCastMain = dynamic_cast<PingPong_Timecheck*>(pOutput);
			uint32_t m_Sendertime_n;
			std::memcpy((&m_Sendertime_n), &InputStr[0], 4);

			downCastMain->m_Sendertime = ntohf(m_Sendertime_n);
			return true;
		}
		default:
		{
			std::string errMsg = std::string(", TcpCodecTryDecode: 이 함수는 ") + std::to_string(type) + std::string("을 처리할 수 없습니다.");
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