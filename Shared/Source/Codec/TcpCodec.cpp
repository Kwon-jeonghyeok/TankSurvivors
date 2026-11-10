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
		//delete[] pResult;
		//pResult = new char[TCP_BUFSIZE];
		std::string resultStr;
		switch (msgType)
		{
		case msg_Ping_Timecheck:
		{

			Ping_Timecheck* pDataDerived = static_cast<Ping_Timecheck*>(pData);
			std::uint16_t m_Size = 4;

			resultStr.resize(m_Size);
			std::uint32_t m_Sendertime_n = htonf(pDataDerived->m_Sendertime);
			std::memcpy(&resultStr[0], &m_Sendertime_n, 4);

			std::memcpy(pResult, resultStr.data(), m_Size);
			returnSize = m_Size;
			break;
		}
		case msg_Hello:
		{
			MsgEnterLobby* pDataDerived = static_cast<MsgEnterLobby*>(pData);
			std::uint16_t m_Size = 17;	// 닉네임 16바이트 + 버전 1바이트

			std::string resultStr;
			resultStr.resize(m_Size);
			std::memcpy(&resultStr[0], pDataDerived->nickname, 16);
			std::memcpy(&resultStr[16], &pDataDerived->protocolVersion, 1);
			
			//std::memcpy(&resultStr[16], &(pDataDerived->progName), 16);
			//std::memcpy(&resultStr[32], &(pDataDerived->progName), 1);
			

			std::memcpy(pResult, resultStr.data(), m_Size);
			returnSize = m_Size;
			break;
		}
		case msg_Ready:
		{
			MsgReady* pDataDerived = static_cast<MsgReady*>(pData);
			std::uint16_t m_Size = 1;

			if (pDataDerived->ready > 1)
				return 0;

			resultStr.resize(m_Size);
			std::memcpy(&resultStr[0], &(pDataDerived->ready), 1);

			std::memcpy(pResult, resultStr.data(), m_Size);
			returnSize = m_Size;
			break;
		}
		case msg_Baseline:
		{
			MsgBaseline* pDataDerived = static_cast<MsgBaseline*>(pData);

			if (pDataDerived == nullptr || pResult == nullptr)
				return 0;

			int nPlayer = pDataDerived->m_playerCount;
			if (nPlayer < 2 || nPlayer > BASELINE_MAX_PLAYERS)
				return 0;

			//baselineId + terrainSeed + playerCount : 9byte
			//각 플레이어마다 BaselinePlayer : 24byte
			std::uint16_t m_Size = 9 + 24 * nPlayer;
			resultStr.resize(m_Size);

			const std::uint32_t baselineId_n = htonl(pDataDerived->m_baselineId);
			const std::uint32_t terrainSeed_n = htonl(pDataDerived->m_terrainSeed);

			std::memcpy(&resultStr[0], &baselineId_n, 4);
			std::memcpy(&resultStr[4], &terrainSeed_n, 4);
			std::memcpy(&resultStr[8], &pDataDerived->m_playerCount, 1);

			for (int i = 0; i < nPlayer; ++i)
			{
				const BaselinePlayer& player = pDataDerived->m_players[i];
				const int offset = 9 + 24 * i;

				const std::uint32_t playerId_n = htonl(player.playerId);
				const std::uint32_t pos_n[3] = {
					htonf(player.pos[0]),
					htonf(player.pos[1]),
					htonf(player.pos[2])
				};
				const std::uint32_t yaw_n = htonf(player.yaw);
				const std::uint32_t hp_n = htonf(player.hp);

				std::memcpy(&resultStr[offset], &playerId_n, 4);
				std::memcpy(&resultStr[offset + 4], pos_n, sizeof(pos_n));
				std::memcpy(&resultStr[offset + 16], &yaw_n, 4);
				std::memcpy(&resultStr[offset + 20], &hp_n, 4);
			}

			std::memcpy(pResult, resultStr.data(), m_Size);
			returnSize = m_Size;
			break;
		}
		case msg_Gamestatechange:
		{
			MsgGameStateChange* pDataDerived = static_cast<MsgGameStateChange*>(pData);
			std::uint16_t m_Size = 1;

			resultStr.resize(m_Size);
			std::memcpy(&resultStr[0], &(pDataDerived->m_Desc), 1);

			std::memcpy(pResult, resultStr.data(), m_Size);
			returnSize = m_Size;
			break;
		}
		case msg_ActionRequest:
		{
			MsgActionRequest* pDataDerived = static_cast<MsgActionRequest*>(pData);
			std::uint16_t m_Size = 2;

			resultStr.resize(m_Size);
			std::memcpy(&resultStr[0], &(pDataDerived->m_Type), 1);
			std::memcpy(&resultStr[1], &(pDataDerived->permit), 1);

			std::memcpy(pResult, resultStr.data(), m_Size);
			returnSize = m_Size;
			break;
		}
		case msg_Particle:
		{
			MsgParticle* pDataDerived = static_cast<MsgParticle*>(pData);
			std::uint16_t m_Size = 30;

			resultStr.resize(m_Size);
			float m_Pos_n, m_Vel_n;
			for (int i = 0; i < 3; i++)
			{
				m_Pos_n = htonf(pDataDerived->m_Pos[i]);
				m_Vel_n = htonf(pDataDerived->m_Vel[i]);
				std::memcpy(&resultStr[(i * 4)], &(m_Pos_n), 4);
				std::memcpy(&resultStr[12+(i * 4)], &(m_Pos_n), 4);
			}
			std::uint32_t m_ExpireTime_n = htonf(pDataDerived->m_ExpireTime);
			std::memcpy(&resultStr[24], &(m_ExpireTime_n), 4);
			std::memcpy(&resultStr[28], &(pDataDerived->m_ParticleType), 1);
			std::memcpy(&resultStr[29], &(pDataDerived->m_ExtraInfo), 1);

			std::memcpy(pResult, resultStr.data(), m_Size);
			returnSize = m_Size;
			break;
		}
		case msg_Pickedup:
		{
			MsgPickedUp* pDataDerived = static_cast<MsgPickedUp*>(pData);
			std::uint16_t m_Size = 9;
			resultStr.resize(m_Size);

			std::uint32_t m_Id_n = htonf(pDataDerived->m_Id);
			std::memcpy(&resultStr[0], &(m_Id_n), 4);
			std::uint32_t m_Time_n = htonf(pDataDerived->m_Time);
			std::memcpy(&resultStr[4], &(m_Time_n), 4);
			std::memcpy(&resultStr[8], &(pDataDerived->m_Type), 1);

			std::memcpy(pResult, resultStr.data(), m_Size);
			returnSize = m_Size;
			break;
		}
		case msg_HpChange:
		{
			MsgHpChange* pDataDerived = static_cast<MsgHpChange*>(pData);
			std::uint16_t m_Size = 9;
			resultStr.resize(m_Size);

			std::uint32_t m_Id_n = htonf(pDataDerived->m_Id);
			std::memcpy(&resultStr[0], &(m_Id_n), 4);
			std::uint32_t m_Health_n = htonf(pDataDerived->m_Health);
			std::memcpy(&resultStr[4], &(m_Health_n), 4);
			std::memcpy(&resultStr[8], &(pDataDerived->m_Alive), 1);

			std::memcpy(pResult, resultStr.data(), m_Size);
			returnSize = m_Size;
			break;
		}
		case msg_ExpChange:
		{
			MsgExpChange* pDataDerived = static_cast<MsgExpChange*>(pData);
			std::uint16_t m_Size = 9;
			resultStr.resize(m_Size);

			std::uint32_t m_Id_n = htonf(pDataDerived->m_Id);
			std::memcpy(&resultStr[0], &(m_Id_n), 4);
			std::uint32_t m_Exp_n = htonf(pDataDerived->m_Exp);
			std::memcpy(&resultStr[4], &(m_Exp_n), 4);
			std::memcpy(&resultStr[8], &(pDataDerived->m_Level), 1);

			std::memcpy(pResult, resultStr.data(), m_Size);
			returnSize = m_Size;
			break;
		}
		case msg_Upgrade:
		{
			MsgUpgrade* pDataDerived = static_cast<MsgUpgrade*>(pData);
			std::uint16_t m_Size = 3;
			resultStr.resize(m_Size);

			for (int i = 0; i < 3; i++)
			{
				std::memcpy(&resultStr[i], &(pDataDerived->Choice[i]), 1);
			}
			
			std::memcpy(pResult, resultStr.data(), m_Size);
			returnSize = m_Size;
			break;
		}
		case msg_UpgradeSelect:
		{
			MsgUpgradeSelect* pDataDerived = static_cast<MsgUpgradeSelect*>(pData);
			std::uint16_t m_Size = 1;

			resultStr.resize(m_Size);
			std::memcpy(&resultStr[0], &(pDataDerived->Choice), 1);

			std::memcpy(pResult, resultStr.data(), m_Size);
			returnSize = m_Size;
			break;
		}
		case msg_Welcome:
		{
			MsgWelcome* pDataDerived = static_cast<MsgWelcome*>(pData);
			std::uint16_t m_Size = 12;
			resultStr.resize(m_Size);

			std::uint32_t m_UserId_n = htonf(pDataDerived->m_userId);
			std::uint64_t token_n = htonll((pDataDerived->token));
			std::memcpy(&resultStr[0], &m_UserId_n, 4);
			std::memcpy(&resultStr[4], &token_n, 8);

			std::memcpy(pResult, resultStr.data(), m_Size);
			returnSize = m_Size;
			break;
		}
		case msg_UdpBind:
		{
			MsgUdpBind* pDataDerived = static_cast<MsgUdpBind*>(pData);
			std::uint16_t m_Size = 4;

			std::uint32_t m_UserId_n = htonf(pDataDerived->m_UserId);
			std::memcpy(&resultStr[0], &m_UserId_n, 4);

			std::memcpy(pResult, resultStr.data(), m_Size);
			returnSize = m_Size;
			break;
		}
		case msg_DropState:
		{
			MsgDropDisp* pDataDerived = static_cast<MsgDropDisp*>(pData);
			std::uint16_t m_Size = 29;

			resultStr.resize(m_Size);
			std::uint32_t m_Time_n = htonf(pDataDerived->m_Time);
			std::uint32_t m_ExpireTime_n = htonf(pDataDerived->m_ExpireTime);
			std::uint32_t m_Id_n = htonf(pDataDerived->m_Id);
			std::uint32_t m_Pos_n[3];
			for (int i = 0; i < 3; i++) m_Pos_n[i] = htonf(pDataDerived->m_Pos[i]);
			std::uint32_t m_Rot_n = htonf(pDataDerived->m_Yaw);

			std::memcpy(&resultStr[0], &m_Time_n, 4);
			std::memcpy(&resultStr[4], &m_ExpireTime_n, 4);
			std::memcpy(&resultStr[8], &m_Id_n, 4);
			for (int i = 0; i < 3; i++) std::memcpy(&resultStr[12 + i * 4], &m_Pos_n[i], 4);
			std::memcpy(&resultStr[24], &m_Rot_n, 4);
			std::memcpy(&resultStr[28], &(pDataDerived->m_Type), 1);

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

bool TcpCodecTryDecode (enum MessageType type, char* pInput, MsgGeneral*& pOutput)
{
	//std::cin.read(pInput, 512);
	std::string InputStr = std::string(pInput, 512);
	if (pOutput != nullptr) delete pOutput;
	pOutput = new MsgGeneral;
	try
	{
		switch (type)
		{
		case msg_Ping_Timecheck:
		{
			pOutput = new Ping_Timecheck();
			Ping_Timecheck* downCastMain = dynamic_cast<Ping_Timecheck*>(pOutput);
			uint32_t m_Sendertime_n;
			std::memcpy((&m_Sendertime_n), &InputStr[0], 4);

			downCastMain->m_Sendertime = ntohf(m_Sendertime_n);
			return true;
		}
		case msg_Hello:
		{
			pOutput = new MsgEnterLobby();
			MsgEnterLobby* downCastMain = dynamic_cast<MsgEnterLobby*>(pOutput);
			std::memcpy(downCastMain->nickname, &InputStr[0], 16);
			std::memcpy(&downCastMain->protocolVersion, &InputStr[16], 1);
			//std::memcpy(&(downCastMain->Version), &InputStr[32], 1);
			

			return true;
		}
		case msg_Ready:
		{
			pOutput = new MsgReady();
			MsgReady* downCastMain = dynamic_cast<MsgReady*>(pOutput);

			std::memcpy(&(downCastMain->ready), &InputStr[0], 1);

			if (downCastMain->ready > 1)
				return false;

			return true;
		}
		case msg_Baseline:
		{
			//플레이어 인원 수 먼저 체크
			std::uint8_t playerCount;
			std::memcpy(&playerCount, &InputStr[8], 1);

			if (playerCount < 2 || playerCount > BASELINE_MAX_PLAYERS)
				return false;

			pOutput = new MsgBaseline();
			MsgBaseline* downCastMain = dynamic_cast<MsgBaseline*>(pOutput);

			std::uint32_t baselineId_n, terrainSeed_n;
			std::memcpy(&baselineId_n, &InputStr[0], 4);
			std::memcpy(&terrainSeed_n, &InputStr[4], 4);

			downCastMain->m_baselineId = ntohl(baselineId_n);
			downCastMain->m_terrainSeed = ntohl(terrainSeed_n);
			downCastMain->m_playerCount = playerCount;

			for (int i = 0; i < playerCount; ++i)
			{
				BaselinePlayer& player = downCastMain->m_players[i];
				const int offset = 9 + 24 * i;

				std::uint32_t playerId_n, yaw_n, hp_n;
				std::uint32_t pos_n[3];
				std::memcpy(&playerId_n, &InputStr[offset], 4);
				std::memcpy(pos_n, &InputStr[offset + 4], sizeof(pos_n));
				std::memcpy(&yaw_n, &InputStr[offset + 16], 4);
				std::memcpy(&hp_n, &InputStr[offset + 20], 4);

				player.playerId = ntohl(playerId_n);
				player.pos[0] = ntohf(pos_n[0]);
				player.pos[1] = ntohf(pos_n[1]);
				player.pos[2] = ntohf(pos_n[2]);
				player.yaw = ntohf(yaw_n);
				player.hp = ntohf(hp_n);
			}

			return true;
		}
		case msg_Gamestatechange:
		{
			pOutput = new MsgGameStateChange();
			MsgGameStateChange* downCastMain = dynamic_cast<MsgGameStateChange*>(pOutput);
			std::memcpy(&(downCastMain->m_Desc), &InputStr[0], 1);

			return true;
		}
		case msg_ActionRequest:
		{
			pOutput = new MsgActionRequest();
			MsgActionRequest* downCastMain = dynamic_cast<MsgActionRequest*>(pOutput);
			std::memcpy(&(downCastMain->permit), &InputStr[0], 1);
			std::memcpy(&(downCastMain->m_Type), &InputStr[1], 1);

			return true;
		}
		case msg_Particle:
		{
			pOutput = new MsgParticle();
			MsgParticle* downCastMain = dynamic_cast<MsgParticle*>(pOutput);

			float Pos_n,Vel_n;
			for (int i = 0; i < 3; i++)
			{
				std::memcpy(&Pos_n, &InputStr[(i * 4)], 4);
				std::memcpy(&Vel_n, &InputStr[12+(i * 4)], 4);
				downCastMain->m_Pos[i] = ntohf(Pos_n);
				downCastMain->m_Vel[i] = ntohf(Vel_n);
			}

			uint32_t m_Expiretime_n;
			std::memcpy((&m_Expiretime_n), &InputStr[24], 4);
			downCastMain->m_ExpireTime = ntohf(m_Expiretime_n);
			std::memcpy(&(downCastMain->m_ParticleType), &InputStr[28], 1);
			std::memcpy(&(downCastMain->m_ExtraInfo), &InputStr[29], 1);
			
			return true;
		}
		case msg_Pickedup:
		{
			pOutput = new MsgPickedUp();
			MsgPickedUp* downCastMain = dynamic_cast<MsgPickedUp*>(pOutput);


			uint32_t m_Id_n, m_Time_n;
			std::memcpy((&m_Id_n), &InputStr[0], 4);
			std::memcpy((&m_Time_n), &InputStr[4], 4);

			downCastMain->m_Id = ntohf(m_Id_n);
			downCastMain->m_Time = ntohf(m_Time_n);
			std::memcpy(&(downCastMain->m_Type), &InputStr[8], 1);

			return true;
		}
		case msg_Delobj:
		{
			pOutput = new MsgPickedUp();
			MsgPickedUp* downCastMain = dynamic_cast<MsgPickedUp*>(pOutput);

			uint32_t m_Id_n, m_Time_n;
			std::memcpy((&m_Id_n), &InputStr[0], 4);
			std::memcpy((&m_Time_n), &InputStr[4], 4);

			downCastMain->m_Id = ntohf(m_Id_n);
			downCastMain->m_Time = ntohf(m_Time_n);

			return true;
		}
		case msg_HpChange:
		{
			pOutput = new MsgHpChange();
			MsgHpChange* downCastMain = dynamic_cast<MsgHpChange*>(pOutput);

			uint32_t m_Id_n, m_Health_n;
			std::memcpy((&m_Id_n), &InputStr[0], 4);
			std::memcpy((&m_Health_n), &InputStr[4], 4);

			downCastMain->m_Id = ntohf(m_Id_n);
			downCastMain->m_Health = ntohf(m_Health_n);

			std::uint8_t aliveuint;
			std::memcpy(&(aliveuint), &InputStr[8], 1);
			downCastMain->m_Alive = aliveuint%2;

			//m_Alive=false <=> m_Health = 0 을 만족하지 않을 때 경고?
			return true;
		}
		case msg_ExpChange:
		{
			pOutput = new MsgExpChange();
			MsgExpChange* downCastMain = dynamic_cast<MsgExpChange*>(pOutput);

			uint32_t m_Id_n, m_Exp_n;
			std::memcpy((&m_Id_n), &InputStr[0], 4);
			std::memcpy((&m_Exp_n), &InputStr[4], 4);

			downCastMain->m_Id = ntohf(m_Id_n);
			downCastMain->m_Exp = ntohf(m_Exp_n);

			std::memcpy(&(downCastMain->m_Level), &InputStr[8], 1);

			return true;
		}
		case msg_Upgrade:
		{
			pOutput = new MsgUpgrade();
			MsgUpgrade* downCastMain = dynamic_cast<MsgUpgrade*>(pOutput);

			for (int i=0;i<3;i++)
			{
				std::memcpy((&downCastMain->Choice[i]), &InputStr[i], 1);
			}

			return true;
		}
		case msg_UpgradeSelect:
		{
			pOutput = new MsgUpgradeSelect();
			MsgUpgradeSelect* downCastMain = dynamic_cast<MsgUpgradeSelect*>(pOutput);
			std::memcpy(&(downCastMain->Choice), &InputStr[0], 1);

			return true;
		}
		case msg_Welcome:
		{
			std::uint32_t m_Id_n;
			std::uint64_t token_n;

			std::memcpy(&(m_Id_n), &InputStr[0], 4);
			std::memcpy(&(token_n), &InputStr[4], 8);
			std::uint32_t m_id = ntohf(m_Id_n);
			std::uint64_t tok = ntohll(token_n);

			pOutput = new MsgWelcome(m_id, tok);
			return true;
		}
		case msg_UdpBind:
		{

			pOutput = new MsgUdpBind();
			MsgUdpBind* downCastMain = dynamic_cast<MsgUdpBind*>(pOutput);

			std::uint32_t m_Id_n;
			std::memcpy((&m_Id_n), &InputStr[0], 4);

			downCastMain->m_UserId = ntohf(m_Id_n);

			return true;
		}
		case msg_DropState:

		{
			pOutput = new MsgDropDisp();
			MsgDropDisp* downCastMain = dynamic_cast<MsgDropDisp*>(pOutput);
			uint32_t m_Time_n, m_Id_n, m_Rot_n, m_ExpireTime_n;
			uint32_t m_Pos_n[3];

			std::memcpy((&m_Time_n), &InputStr[0], 4);
			std::memcpy((&m_ExpireTime_n), &InputStr[4], 4);
			std::memcpy((&m_Id_n), &InputStr[8], 4);
			for (int i = 0; i < 3; i++)
			{
				std::memcpy((&m_Pos_n[i]), &InputStr[12 + i * 4], 4);
				downCastMain->m_Pos[i] = ntohf(m_Pos_n[i]);
			}
			std::memcpy((&m_Rot_n), &InputStr[24], 4);
			std::memcpy(&(downCastMain->m_Type), &InputStr[28], 1);

			downCastMain->m_Time = ntohf(m_Time_n);
			downCastMain->m_Id = ntohf(m_Id_n);
			downCastMain->m_Yaw = ntohf(m_Rot_n);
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
