#include "Codec/UdpCodec.h"
#pragma once

#define CODECHEADER_SIZE 4//안 쓰일 예정이나 일단은...

// ----------------------------------------
// TcpCodecEncode
// *pResult에 앞의 96비트(=12바이트)가 버퍼, 이후엔 데이터가 기록된다.
// 
// pData에게서 스스로 msgType를 가져오도록 바꿀 수 있을지도?
// ----------------------------------------


std::uint16_t UdpCodecEncode(void* pData, MessageType msgType, char* pResult)//크기 반환
{
	std::uint16_t returnSize = 0;
	try
	{
		delete[] pResult;
		pResult = new char[TCP_BUFSIZE];
		std::string resultStr;
		switch (msgType)
		{
		case msg_UserInput:
		{
			MsgUserInput* pDataDerived = static_cast<MsgUserInput*>(pData);
			std::uint16_t m_Size = 5;

			resultStr.resize(m_Size);
			std::uint32_t m_SequenceNumber_n = htonf(pDataDerived->m_SequenceNumber);
			std::memcpy(&resultStr[0], &m_SequenceNumber_n, 4);
			
			std::uint8_t mergedControl = pDataDerived->getbools();
			std::memcpy(&resultStr[4], &mergedControl, 1);
			std::memcpy(pResult, resultStr.data(), m_Size);
			returnSize = m_Size;
			break;
		}
		case msg_PlayerState:
		{
			MsgPlayerDisp* pDataDerived = static_cast<MsgPlayerDisp*>(pData);
			std::uint16_t m_Size = 29;

			resultStr.resize(m_Size);
			std::uint32_t m_Time_n = htonf(pDataDerived->m_Time);
			std::uint32_t m_Id_n = htonf(pDataDerived->m_Id);
			std::uint32_t m_Pos_n[3];
			for (int i = 0; i < 3;i++) m_Pos_n[i] = htonf(pDataDerived->m_Pos[i]);
			std::uint32_t m_Rot_n = htonf(pDataDerived->m_Rot);
			std::uint32_t m_TurretRot_n = htonf(pDataDerived->m_TurretRot);

			std::memcpy(&resultStr[0], &m_Time_n, 4);
			std::memcpy(&resultStr[4], &m_Id_n, 4);
			for (int i = 0; i < 3; i++) std::memcpy(&resultStr[8+i*4], &m_Pos_n[i], 4);
			std::memcpy(&resultStr[20], &m_Rot_n, 4);
			std::memcpy(&resultStr[24], &m_TurretRot_n, 4);
			std::memcpy(&resultStr[28], &(pDataDerived->m_Type), 1);

			std::memcpy(pResult, resultStr.data(), m_Size);
			returnSize = m_Size;
			break;
		}
		case msg_MonsterState:
		{
			MsgMonsterDisp* pDataDerived = static_cast<MsgMonsterDisp*>(pData);
			std::uint16_t m_Size = 25;

			resultStr.resize(m_Size);
			std::uint32_t m_Time_n = htonf(pDataDerived->m_Time);
			std::uint32_t m_Id_n = htonf(pDataDerived->m_Id);
			std::uint32_t m_Pos_n[3];
			for (int i = 0; i < 3; i++) m_Pos_n[i] = htonf(pDataDerived->m_Pos[i]);
			std::uint32_t m_Rot_n = htonf(pDataDerived->m_Rot);

			std::memcpy(&resultStr[0], &m_Time_n, 4);
			std::memcpy(&resultStr[4], &m_Id_n, 4);
			for (int i = 0; i < 3; i++) std::memcpy(&resultStr[8 + i * 4], &m_Pos_n[i], 4);
			std::memcpy(&resultStr[20], &m_Rot_n, 4);
			std::memcpy(&resultStr[24], &(pDataDerived->m_Type), 1);

			std::memcpy(pResult, resultStr.data(), m_Size);
			returnSize = m_Size;
			break;
		}
		case msg_BossState:
		{
			MsgBossDisp* pDataDerived = static_cast<MsgBossDisp*>(pData);
			std::uint16_t m_Size = 25;

			resultStr.resize(m_Size);
			std::uint32_t m_Time_n = htonf(pDataDerived->m_Time);
			std::uint32_t m_Id_n = htonf(pDataDerived->m_Id);
			std::uint32_t m_Pos_n[3];
			for (int i = 0; i < 3; i++) m_Pos_n[i] = htonf(pDataDerived->m_Pos[i]);
			std::uint32_t m_Rot_n = htonf(pDataDerived->m_Rot);

			std::memcpy(&resultStr[0], &m_Time_n, 4);
			std::memcpy(&resultStr[4], &m_Id_n, 4);
			for (int i = 0; i < 3; i++) std::memcpy(&resultStr[8 + i * 4], &m_Pos_n[i], 4);
			std::memcpy(&resultStr[20], &m_Rot_n, 4);
			std::memcpy(&resultStr[24], &(pDataDerived->m_Type), 1);

			std::memcpy(pResult, resultStr.data(), m_Size);
			returnSize = m_Size;
			break;
		}
		case msg_ProjectileState:
		{
			MsgProjectileDisp* pDataDerived = static_cast<MsgProjectileDisp*>(pData);
			std::uint16_t m_Size = 25;

			resultStr.resize(m_Size);
			std::uint32_t m_Time_n = htonf(pDataDerived->m_Time);
			std::uint32_t m_Id_n = htonf(pDataDerived->m_Id);
			std::uint32_t m_Pos_n[3];
			for (int i = 0; i < 3; i++) m_Pos_n[i] = htonf(pDataDerived->m_Pos[i]);
			std::uint32_t m_Rot_n = htonf(pDataDerived->m_Rot);

			std::memcpy(&resultStr[0], &m_Time_n, 4);
			std::memcpy(&resultStr[4], &m_Id_n, 4);
			for (int i = 0; i < 3; i++) std::memcpy(&resultStr[8 + i * 4], &m_Pos_n[i], 4);
			std::memcpy(&resultStr[20], &m_Rot_n, 4);
			std::memcpy(&resultStr[24], &(pDataDerived->m_Type), 1);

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

bool UdpCodecTryDecode(enum MessageType type, char* pInput, MsgGeneral*& pOutput,std::uint16_t size)
//size는 일반적으로 무시되며 MsgEntityQueue(구현되지 않음)에서만 사용된다.
{
	//std::cin.read(pInput, 512);
	std::string InputStr = std::string(pInput, 512);
	if (pOutput != nullptr) delete pOutput;
	pOutput = new MsgGeneral;
	try
	{
		switch (type)
		{
		case msg_UserInput:
		{
			pOutput = new MsgUserInput();
			MsgUserInput* downCastMain = dynamic_cast<MsgUserInput*>(pOutput);
			uint32_t m_SequenceNumber_n;
			uint8_t mergedControl;
			std::memcpy((&m_SequenceNumber_n), &InputStr[0], 4);
			std::memcpy((&mergedControl), &InputStr[4], 1);

			downCastMain->m_SequenceNumber = ntohf(m_SequenceNumber_n);
			if (downCastMain->setbools(mergedControl)) return true;
			throw(std::invalid_argument("UdpCodecTryDecode: case msg_UserInput: 수신받은 mergedControl이 범위를 벗어납니다."));
		}
		case msg_PlayerState:
		{
			pOutput = new MsgPlayerDisp();
			MsgPlayerDisp* downCastMain = dynamic_cast<MsgPlayerDisp*>(pOutput);
			uint32_t m_Time_n, m_Id_n, m_Rot_n, m_TurretRot_n;
			uint32_t m_Pos_n[3];

			std::memcpy((&m_Time_n), &InputStr[0], 4);
			std::memcpy((&m_Id_n), &InputStr[4], 4);
			for (int i = 0; i < 3; i++)
			{
				std::memcpy((&m_Pos_n[i]), &InputStr[8 + i * 4], 4);
				downCastMain->m_Pos[i] = ntohf(m_Pos_n[i]);
			}
			std::memcpy((&m_Rot_n), &InputStr[20], 4);
			std::memcpy((&m_TurretRot_n), &InputStr[24], 4);
			std::memcpy(&(downCastMain->m_Type), &InputStr[28], 1);

			downCastMain->m_Time = ntohf(m_Time_n);
			downCastMain->m_Id = ntohf(m_Id_n);
			downCastMain->m_Rot = ntohf(m_Rot_n);
			downCastMain->m_TurretRot = ntohf(m_TurretRot_n);
			return true;
		}
		case msg_MonsterState:
		{
			pOutput = new MsgMonsterDisp();
			MsgMonsterDisp* downCastMain = dynamic_cast<MsgMonsterDisp*>(pOutput);
			uint32_t m_Time_n, m_Id_n, m_Rot_n;
			uint32_t m_Pos_n[3];

			std::memcpy((&m_Time_n), &InputStr[0], 4);
			std::memcpy((&m_Id_n), &InputStr[4], 4);
			for (int i = 0; i < 3; i++)
			{
				std::memcpy((&m_Pos_n[i]), &InputStr[8 + i * 4], 4);
				downCastMain->m_Pos[i] = ntohf(m_Pos_n[i]);
			}
			std::memcpy((&m_Rot_n), &InputStr[20], 4);
			std::memcpy(&(downCastMain->m_Type), &InputStr[24], 1);

			downCastMain->m_Time = ntohf(m_Time_n);
			downCastMain->m_Id = ntohf(m_Id_n);
			downCastMain->m_Rot = ntohf(m_Rot_n);
			return true;
		}
		case msg_BossState:
		{
			pOutput = new MsgBossDisp();
			MsgBossDisp* downCastMain = dynamic_cast<MsgBossDisp*>(pOutput);
			uint32_t m_Time_n, m_Id_n, m_Rot_n;
			uint32_t m_Pos_n[3];

			std::memcpy((&m_Time_n), &InputStr[0], 4);
			std::memcpy((&m_Id_n), &InputStr[4], 4);
			for (int i = 0; i < 3; i++)
			{
				std::memcpy((&m_Pos_n[i]), &InputStr[8 + i * 4], 4);
				downCastMain->m_Pos[i] = ntohf(m_Pos_n[i]);
			}
			std::memcpy((&m_Rot_n), &InputStr[20], 4);
			std::memcpy(&(downCastMain->m_Type), &InputStr[24], 1);

			downCastMain->m_Time = ntohf(m_Time_n);
			downCastMain->m_Id = ntohf(m_Id_n);
			downCastMain->m_Rot = ntohf(m_Rot_n);
			return true;
		}
		case msg_ProjectileState:

		{
			pOutput = new MsgProjectileDisp();
			MsgProjectileDisp* downCastMain = dynamic_cast<MsgProjectileDisp*>(pOutput);
			uint32_t m_Time_n, m_Id_n, m_Rot_n;
			uint32_t m_Pos_n[3];

			std::memcpy((&m_Time_n), &InputStr[0], 4);
			std::memcpy((&m_Id_n), &InputStr[4], 4);
			for (int i = 0; i < 3; i++)
			{
				std::memcpy((&m_Pos_n[i]), &InputStr[8 + i * 4], 4);
				downCastMain->m_Pos[i] = ntohf(m_Pos_n[i]);
			}
			std::memcpy((&m_Rot_n), &InputStr[20], 4);
			std::memcpy(&(downCastMain->m_Type), &InputStr[24], 1);

			downCastMain->m_Time = ntohf(m_Time_n);
			downCastMain->m_Id = ntohf(m_Id_n);
			downCastMain->m_Rot = ntohf(m_Rot_n);
			return true;
		}
		case msg_DropState:
		{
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
