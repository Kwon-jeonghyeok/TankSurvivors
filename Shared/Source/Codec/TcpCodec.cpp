#include "Codec/TcpCodec.h"
#pragma once

std::uint16_t TcpCodecEncode(void* pData, MessageType msgType, char* pResult)//크기 반환
{
	std::uint16_t returnSize = 0;
	try
	{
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

			std::memcpy(pResult, resultStr.data(), m_Size);
			returnSize = m_Size;
			break;
		}
		case msg_Error:
		{
			const MsgError* error = static_cast<const MsgError*>(pData);
			if (error == nullptr || pResult == nullptr)
				return 0;

			const std::uint8_t code = static_cast<std::uint8_t>(error->code);
			if (code < static_cast<std::uint8_t>(MsgErrorCode::DuplicateName) ||
				code > static_cast<std::uint8_t>(MsgErrorCode::InvalidSession))
				return 0;
			std::memcpy(pResult, &code, ERROR_PAYLOAD_SIZE);
			returnSize = ERROR_PAYLOAD_SIZE;
			break;
		}
		case msg_Ready:
		{
			MsgReady* pDataDerived = static_cast<MsgReady*>(pData);
			std::uint16_t m_Size = 1;

			if (pDataDerived->ready > READY_MAX)      // [11/30] 2 = 혼자 시작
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
			if (nPlayer < 1 || nPlayer > BASELINE_MAX_PLAYERS)   // [11/30] 혼자 플레이 1명 허용
				return 0;

			//baselineId + terrainSeed + startServerTick + playerCount : 13byte
			//각 플레이어마다 BaselinePlayer : 24byte
			std::uint16_t m_Size = BASELINE_HEADER_SIZE + BASELINE_PLAYER_SIZE * nPlayer;
			resultStr.resize(m_Size);

			const std::uint32_t baselineId_n = htonl(pDataDerived->m_baselineId);
			const std::uint32_t terrainSeed_n = htonl(pDataDerived->m_terrainSeed);
			const std::uint32_t startServerTick_n = htonl(pDataDerived->m_startServerTick);

			std::memcpy(&resultStr[0], &baselineId_n, 4);
			std::memcpy(&resultStr[4], &terrainSeed_n, 4);
			std::memcpy(&resultStr[8], &startServerTick_n, 4);
			std::memcpy(&resultStr[BASELINE_HEADER_SIZE - 1], &pDataDerived->m_playerCount, 1);

			for (int i = 0; i < nPlayer; ++i)
			{
				const BaselinePlayer& player = pDataDerived->m_players[i];
				const int offset = BASELINE_HEADER_SIZE + BASELINE_PLAYER_SIZE * i;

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
		case msg_BaselineAck:
		{
			MsgBaselineAck* pDataDerived = static_cast<MsgBaselineAck*>(pData);
			std::uint16_t m_Size = 4;

			resultStr.resize(m_Size);

			std::uint32_t baselineId_n = htonl(pDataDerived->m_baselineId);
			std::memcpy(&resultStr[0], &baselineId_n, 4);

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
			std::uint16_t m_Size = 8;
			resultStr.resize(m_Size);

			std::uint32_t id_n = htonf(pDataDerived->id);
			std::memcpy(&resultStr[0], &(id_n), 4);
			std::memcpy(&resultStr[4], &(pDataDerived->ulevel), 1);
			for (int i = 0; i < 3; i++)
			{
				std::memcpy(&resultStr[5+i], &(pDataDerived->Choice[i]), 1);
			}
			
			std::memcpy(pResult, resultStr.data(), m_Size);
			returnSize = m_Size;
			break;
		}
		case msg_UpgradeSelect:
		{
			MsgUpgradeSelect* pDataDerived = static_cast<MsgUpgradeSelect*>(pData);
			std::uint16_t m_Size = 6;
			resultStr.resize(m_Size);

			std::uint32_t id_n = htonf(pDataDerived->id);
			std::memcpy(&resultStr[0], &(id_n), 4);
			std::memcpy(&resultStr[4], &(pDataDerived->ulevel), 1);
			std::memcpy(&resultStr[5], &(pDataDerived->Choice), 1);
			//std::memcpy(&resultStr[6], &(pDataDerived->Type), 1);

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
	pOutput = nullptr;      // [11/30] 예전: 여기서 new MsgGeneral 을 만든 뒤 아래 case 가 덮어써서 디코드마다 8바이트 누수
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
		case msg_Error:
		{
			std::uint8_t code = 0;
			std::memcpy(&code, &InputStr[0], ERROR_PAYLOAD_SIZE);
			if (code < static_cast<std::uint8_t>(MsgErrorCode::DuplicateName) ||
				code > static_cast<std::uint8_t>(MsgErrorCode::InvalidSession))
				return false;

			MsgError* error = new MsgError();
			error->code = static_cast<MsgErrorCode>(code);
			pOutput = error;
			return true;
		}
		case msg_Ready:
		{
			pOutput = new MsgReady();
			MsgReady* downCastMain = dynamic_cast<MsgReady*>(pOutput);

			std::memcpy(&(downCastMain->ready), &InputStr[0], 1);

			if (downCastMain->ready > READY_MAX)      // [11/30]
				return false;

			return true;
		}
		case msg_Baseline:
		{
			//플레이어 인원 수 먼저 체크
			std::uint8_t playerCount;
			std::memcpy(&playerCount, &InputStr[BASELINE_HEADER_SIZE - 1], 1);

			if (playerCount < 1 || playerCount > BASELINE_MAX_PLAYERS)   // [11/30]
				return false;

			pOutput = new MsgBaseline();
			MsgBaseline* downCastMain = dynamic_cast<MsgBaseline*>(pOutput);

			std::uint32_t baselineId_n, terrainSeed_n, startServerTick_n;
			std::memcpy(&baselineId_n, &InputStr[0], 4);
			std::memcpy(&terrainSeed_n, &InputStr[4], 4);
			std::memcpy(&startServerTick_n, &InputStr[8], 4);

			downCastMain->m_baselineId = ntohl(baselineId_n);
			downCastMain->m_terrainSeed = ntohl(terrainSeed_n);
			downCastMain->m_startServerTick = ntohl(startServerTick_n);
			downCastMain->m_playerCount = playerCount;

			for (int i = 0; i < playerCount; ++i)
			{
				BaselinePlayer& player = downCastMain->m_players[i];
				const int offset = BASELINE_HEADER_SIZE + BASELINE_PLAYER_SIZE * i;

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
		case msg_BaselineAck:
		{
			pOutput = new MsgBaselineAck();
			MsgBaselineAck* downCastMain = dynamic_cast<MsgBaselineAck*>(pOutput);

			std::uint32_t baselineId_n;
			std::memcpy(&baselineId_n, &InputStr[0], 4);

			downCastMain->m_baselineId = ntohl(baselineId_n);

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
			// [수정 11/15 권정혁] 인코딩 순서([0] 종류, [1] 허가 상태)와 맞춤 (기존: 두 바이트가 뒤바뀌어 디코딩됨)
			std::memcpy(&(downCastMain->m_Type), &InputStr[0], 1);
			std::memcpy(&(downCastMain->permit), &InputStr[1], 1);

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

			std::uint32_t id_n;
			std::memcpy(&id_n, &InputStr[0], 4);
			downCastMain->id = ntohf(id_n);
			std::memcpy((&downCastMain->ulevel), &InputStr[4], 1);
			for (int i=0;i<3;i++)
			{
				std::memcpy((&downCastMain->Choice[i]), &InputStr[i+5], 1);
			}

			return true;
		}
		case msg_UpgradeSelect:
		{
			pOutput = new MsgUpgradeSelect();
			MsgUpgradeSelect* downCastMain = dynamic_cast<MsgUpgradeSelect*>(pOutput);
			std::uint32_t id_n;
			std::memcpy(&id_n, &InputStr[0], 4);
			downCastMain->id = ntohf(id_n);
			std::memcpy((&downCastMain->ulevel), &InputStr[4], 1);
			std::memcpy(&(downCastMain->Choice), &InputStr[5], 1);
			//std::memcpy(&(downCastMain->Type), &InputStr[6], 1);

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
