#include "Codec/UdpCodec.h"
#pragma once

std::uint16_t UdpCodecEncode(void* pData, MessageType msgType, std::vector<std::byte>* pResult)//크기 반환
{
	std::uint16_t returnSize = 0;
	try
	{
		delete[] pResult;
		std::string resultStr;
		switch (msgType)
		{
		case msg_UserInput:		//std::uint8_t값 입력받음
		{
			std::uint16_t m_Size = 1;
			pResult = new std::vector<std::byte>(m_Size);

			std::memcpy(&resultStr[0], &pData, 1);
			std::memcpy(pResult, resultStr.data(), m_Size);
			returnSize = m_Size;
			break;
		}
		case msg_PlayerPose:		//PoseSnapShot 입력받음
		{
			PoseSnapshot* pDataDerived = static_cast<PoseSnapshot*>(pData);		//int 타입들은 일단은 NetControl에서 바꾸는 대로 바꾸겠습니다
			std::uint16_t m_Size = 8 + (pDataDerived->count)*20;

			resultStr.resize(m_Size);
			std::uint32_t serverTick_n = htonf(pDataDerived->serverTick);
			std::uint8_t count = (std::uint8_t)pDataDerived->count;

			std::memcpy(&resultStr[0], &serverTick_n, 4);
			std::memcpy(&resultStr[4], &count, 1);

			for (int i=0;i<count;i++)
			{
				std::uint32_t Id_n = htonf(pDataDerived->players[i].playerId);
				float m_Pos_n[3];
				for (int j = 0; j < 3; j++)
				{
					m_Pos_n[i] = htonf(pDataDerived->players[i].pos[j]);
				}
				float m_Rot_n = htonf(pDataDerived->players[i].yaw);
				std::uint32_t LastInputSeq_n = htonf(pDataDerived->players[i].lastInputSeq);
				
				std::memcpy(&resultStr[5 + i * 20], &Id_n, 4);
				for (int j = 0; j < 3; j++) std::memcpy(&resultStr[9+ i*20 + j * 4], &m_Pos_n[i], 4);
				std::memcpy(&resultStr[16 + i * 20], &m_Rot_n, 4);
				std::memcpy(&resultStr[20 + i * 20], &m_Rot_n, 4);
			}

			std::memcpy(pResult, resultStr.data(), m_Size);
			returnSize = m_Size;
			break;
		}
		default:
		{
			returnSize = 0;
			std::string errMsg = std::string(", UdpCodecEncode: 이 함수는 ") + std::to_string(msgType) + std::string("을 처리할 수 없습니다.");
			throw std::invalid_argument(errMsg);
		}
		};
	}
	catch (const std::invalid_argument& e)		//나중에 오류 관리 중앙화 필요...
	{
		std::cout << "exception - std::invalid_argument : " << __FILE__ << ", line " << __LINE__ << e.what();
	}
	return returnSize;
};

//잘못된 입력에 대해 대비책 준비가 필요해 보임
bool UdpCodecTryDecode(enum MessageType type, std::vector<std::byte>* pInput, void*& pOutput)
{
//	std::string InputStr = "";
//	InputStr.resize(512);
//	std::memcpy(&InputStr, &pInput, pInput->size());

	if (pOutput != nullptr) delete pOutput;
	try
	{
		switch (type)
		{
		case msg_UserInput:							//InputBit(std::uint8_t) 출력
		{
			pOutput = new InputBit;
			std::memcpy(&(pOutput), &pInput[0], 1);
			return true;
		}
		case msg_PlayerPose:						//PoseSnapshot 출력
		{
			pOutput = new PoseSnapshot();
			PoseSnapshot* downCastMain = static_cast<PoseSnapshot*>(pOutput);
			uint32_t serverTick_n,Id_n,LastInputSeq_n;
			float pos_n[3],yaw_n;

			std::memcpy((&serverTick_n), &pInput[0], 4);
			std::memcpy((&downCastMain->count), &pInput[4], 1);
			for (int i = 0; i < downCastMain->count; i++)
			{
				std::memcpy((&Id_n), &pInput[5 + i * 20], 4);
				downCastMain->players[i].playerId = ntohf(Id_n);
				for (int j=0;j<3;j++)
				{
					std::memcpy((&pos_n[i]), &pInput[9 + i * 20+ j * 4], 4);
					downCastMain->players[i].pos[j] = ntohf(pos_n[j]);
				}
				std::memcpy((&yaw_n), &pInput[21 + i * 20], 4);
				std::memcpy((&LastInputSeq_n), &pInput[25 + i * 20], 4);
			}
			return true;
		}
		default:
		{
			std::string errMsg = std::string(", UdpCodecTryDecode: 이 함수는 ") + std::to_string(type) + std::string("을 처리할 수 없습니다.");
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
