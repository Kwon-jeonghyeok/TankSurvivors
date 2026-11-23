#include "Codec/UdpCodec.h"
#include "Net/ByteStream.h"
#include <cmath>

namespace
{
	bool IsValidBossState(const MsgBossDisp& message)
	{
		return message.m_Type == EntityType::Boss && message.m_Id != 0 &&
			std::isfinite(message.m_Size) && message.m_Size > 0.0f &&
			std::isfinite(message.m_Rot) && std::isfinite(message.m_Pos[0]) &&
			std::isfinite(message.m_Pos[1]) && std::isfinite(message.m_Pos[2]);
	}
}
#pragma once

std::uint16_t UdpCodecEncode(std::uint8_t Data, MessageType msgType, char*& pResult)		//override:std::uint8_t 자료형 전용
{
	std::uint16_t returnSize = 0;
	try
	{
		std::string resultStr;
		std::uint16_t m_Size = 1;
		switch (msgType)
		{
		case msg_UserInput:		//std::uint8_t* 입력받음
		{
			m_Size = 1;

			pResult = new char[m_Size];
			std::memcpy(pResult, &Data, 1);
			//pResult[0] = static_cast<char>(pDataDerived[0]);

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
		returnSize = m_Size;
	}
	catch (const std::invalid_argument& e)		//나중에 오류 관리 중앙화 필요...
	{
		std::cout << "exception - std::invalid_argument : " << __FILE__ << ", line " << __LINE__ << e.what();
	}
	return returnSize;
};

bool UdpCodecTryDecode(enum MessageType type, char* pInput, std::uint8_t* Output)		//override :std::uint8_t 자료형 전용
{
	try
	{
		switch (type)
		{
		case msg_UserInput:							//InputBit(std::uint8_t) 출력
		{
			*Output = (std::uint8_t)pInput[0];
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


std::uint16_t UdpCodecEncode(PoseSnapshot* pData, char*& pResult)//크기 반환
{
	std::uint16_t m_Size;
	try
	{
		std::string resultStr;
		{
			m_Size = 8 + (pData->count) * 24;

			resultStr.resize(m_Size);
			std::uint32_t serverTick_n = htonf(pData->serverTick);
			std::uint8_t count = (std::uint8_t)pData->count;

			std::memcpy(&resultStr[0], &serverTick_n, 4);
			std::memcpy(&resultStr[4], &count, 1);

			for (int i = 0; i < count; i++)
			{
				std::uint32_t Id_n = htonf(pData->players[i].playerId);
				std::uint32_t m_Pos_n[3];
				for (int j = 0; j < 3; j++)
				{
					m_Pos_n[j] = htonf((pData->players[i].pos[j]));
				}
				std::uint32_t m_Rot_n = htonf((pData->players[i].yaw));
				std::uint32_t LastInputSeq_n = htonf(pData->players[i].lastInputSeq);

				std::memcpy(&resultStr[5 + i * 24], &Id_n, 4);
				for (int j = 0; j < 3; j++) std::memcpy(&resultStr[9 + i * 24 + j * 4], &m_Pos_n[j], 4);
				std::memcpy(&resultStr[21 + i * 24], &m_Rot_n, 4);
				std::memcpy(&resultStr[25 + i * 24], &LastInputSeq_n, 4);
			}
			pResult = new char[m_Size];
			std::memcpy(pResult, resultStr.data(), m_Size);
		}
	}
	catch (const std::invalid_argument& e)
	{
		std::cout << "exception - std::invalid_argument : " << __FILE__ << ", line " << __LINE__ << e.what();
	}
	return m_Size;
};

bool UdpCodecTryDecode(char* pInput, PoseSnapshot*& pOutput)
{
	try
	{
		pOutput = new PoseSnapshot();
		uint32_t serverTick_n, Id_n, LastInputSeq_n, pos_n[3], yaw_n;
		float pos[3], yaw;

		std::memcpy((&serverTick_n), &pInput[0], 4);
		std::memcpy((&pOutput->count), &pInput[4], 1);
		for (int i = 0; i < pOutput->count; i++)
		{
			std::memcpy((&Id_n), &pInput[5 + i * 24], 4);
			pOutput->players[i].playerId = ntohf(Id_n);
			for (int j = 0; j < 3; j++)
			{
				std::memcpy((&pos_n[j]), &pInput[9 + i * 24 + j * 4], 4);
				pos[j] = ntohf(pos_n[j]);
				std::memcpy(&(pOutput->players[i].pos[j]), &pos[j], 4);
			}
			std::memcpy((&yaw_n), &pInput[21 + i * 24], 4);
			std::memcpy((&LastInputSeq_n), &pInput[25 + i * 24], 4);
			yaw = ntohf(yaw_n);
			std::memcpy(&(pOutput->players[i].yaw), &yaw, 4);
			pOutput->players[i].lastInputSeq = ntohf(LastInputSeq_n);
		}
		return true;
	}
	catch (const std::invalid_argument& e)
	{
		std::cout << "exception - std::invalid_argument : " << __FILE__ << ", line " << __LINE__ << e.what();
		return false;
	}
	return false;
};

std::uint16_t UdpCodecEncode(void* pData, MessageType msgType, char*& pResult)//크기 반환
{
	std::uint16_t returnSize = 0;
	try
	{
		std::string resultStr;
		std::uint16_t m_Size=1;
		switch (msgType)
		{
		case msg_UserInput:		//std::uint8_t* 입력받음
		{
			auto* pDataDerived = static_cast<std::uint8_t*>(pData);
			m_Size = 1;

			pResult = new char[m_Size];
			std::memcpy(pResult, pDataDerived, 1);
			//pResult[0] = static_cast<char>(pDataDerived[0]);

			returnSize = m_Size;
			break;
		}
		case msg_PlayerPose:		//PoseSnapShot* 입력받음
		{
			PoseSnapshot* pDataDerived = static_cast<PoseSnapshot*>(pData);
			m_Size = 8 + (pDataDerived->count)*24;

			resultStr.resize(m_Size);
			std::uint32_t serverTick_n = htonf(pDataDerived->serverTick);
			std::uint8_t count = (std::uint8_t)pDataDerived->count;

			std::memcpy(&resultStr[0], &serverTick_n, 4);
			std::memcpy(&resultStr[4], &count, 1);

			for (int i=0;i<count;i++)
			{
				std::uint32_t Id_n = htonf(pDataDerived->players[i].playerId);
				std::uint32_t m_Pos_n[3];
				for (int j = 0; j < 3; j++)
				{
					m_Pos_n[j] = htonf((pDataDerived->players[i].pos[j]));
				}
				std::uint32_t m_Rot_n = htonf((pDataDerived->players[i].yaw));
				std::uint32_t LastInputSeq_n = htonf(pDataDerived->players[i].lastInputSeq);
				
				std::memcpy(&resultStr[5 + i * 24], &Id_n, 4);
				for (int j = 0; j < 3; j++) std::memcpy(&resultStr[9+ i*24 + j * 4], &m_Pos_n[j], 4);
				std::memcpy(&resultStr[21 + i * 24], &m_Rot_n, 4);
				std::memcpy(&resultStr[25 + i * 24], &LastInputSeq_n, 4);
			}
			pResult = new char[m_Size];
			std::memcpy(pResult, resultStr.data(), m_Size);
			break;
		}
		case msg_MonsterState:
		{
			MsgMonsterDisp* pDataDerived = static_cast<MsgMonsterDisp*>(pData);
			if (pDataDerived == nullptr)
				return 0;

			m_Size = MONSTER_STATE_PAYLOAD_SIZE;
			resultStr.resize(m_Size);
			ByteWriter writer(&resultStr[0], m_Size);
			writer.WriteU32(pDataDerived->m_Time);
			writer.WriteU32(pDataDerived->m_Id);
			for (int i = 0; i < 3; i++)
				writer.WriteF32(pDataDerived->m_Pos[i]);
			writer.WriteF32(pDataDerived->m_Rot);
			writer.WriteU8(static_cast<std::uint8_t>(pDataDerived->m_Type));
			writer.WriteU8(static_cast<std::uint8_t>(pDataDerived->m_MonsterType));
			writer.WriteU8(static_cast<std::uint8_t>(pDataDerived->m_DashPhase));
			if (!writer.Ok())
				return 0;

			pResult = new char[m_Size];
			std::memcpy(pResult, resultStr.data(), m_Size);
			break;
		}
		case msg_BossState:
		{
			const auto* message = static_cast<const MsgBossDisp*>(pData);
			if (message == nullptr || !IsValidBossState(*message))
				return 0;

			m_Size = BOSS_STATE_PAYLOAD_SIZE;
			resultStr.resize(m_Size);
			ByteWriter writer(&resultStr[0], m_Size);
			writer.WriteU32(message->m_Time);
			writer.WriteU32(message->m_Id);
			for (float pos : message->m_Pos)
				writer.WriteF32(pos);
			writer.WriteF32(message->m_Rot);
			writer.WriteU8(static_cast<std::uint8_t>(message->m_Type));
			writer.WriteF32(message->m_Size);
			if (!writer.Ok())
				return 0;

			pResult = new char[m_Size];
			std::memcpy(pResult, resultStr.data(), m_Size);
			break;
		}
		case msg_ProjectileState:
		{
			const auto* projectile = static_cast<const MsgProjectileDisp*>(pData);
			if (projectile == nullptr || projectile->m_Type != EntityType::Projectile)
				return 0;

			m_Size = 25;
			resultStr.resize(m_Size);
			ByteWriter writer(&resultStr[0], m_Size);
			writer.WriteU32(projectile->m_Time);
			writer.WriteU32(projectile->m_Id);
			for (float pos : projectile->m_Pos)
				writer.WriteF32(pos);
			writer.WriteF32(projectile->m_Rot);
			writer.WriteU8(static_cast<std::uint8_t>(projectile->m_Type));
			if (!writer.Ok())
				return 0;

			pResult = new char[m_Size];
			std::memcpy(pResult, resultStr.data(), m_Size);
			break;
		}
		case msg_ShieldState:
		{
			const auto* snapshot = static_cast<const ShieldSnapshot*>(pData);
			if (snapshot == nullptr || snapshot->count < 0 || snapshot->count > GAME_MAX_SHIELDS)
				return 0;

			m_Size = static_cast<std::uint16_t>(
				SHIELD_STATE_HEADER_SIZE + snapshot->count * SHIELD_STATE_ENTRY_SIZE);
			resultStr.resize(m_Size);
			ByteWriter writer(&resultStr[0], m_Size);
			writer.WriteU32(snapshot->serverTick);
			writer.WriteU8(static_cast<std::uint8_t>(snapshot->count));
			for (int i = 0; i < snapshot->count; ++i)
			{
				const ShieldPose& shield = snapshot->shields[i];
				if (shield.shieldIndex >= GAME_MAX_SHIELDS_PER_PLAYER)
					return 0;

				writer.WriteU32(shield.ownerPlayerId);
				writer.WriteU8(shield.shieldIndex);
				for (float pos : shield.pos)
					writer.WriteF32(pos);
				writer.WriteF32(shield.yaw);
			}
			if (!writer.Ok())
				return 0;

			pResult = new char[m_Size];
			std::memcpy(pResult, resultStr.data(), m_Size);
			break;
		}
		default:
		{
			returnSize = 0;
			std::string errMsg = std::string(", UdpCodecEncode: 이 함수는 ") + std::to_string(msgType) + std::string("을 처리할 수 없습니다.");
			throw std::invalid_argument(errMsg);
		}
		};
		returnSize = m_Size;
	}
	catch (const std::invalid_argument& e)		//나중에 오류 관리 중앙화 필요...
	{
		std::cout << "exception - std::invalid_argument : " << __FILE__ << ", line " << __LINE__ << e.what();
	}
	return returnSize;
};


bool UdpCodecTryDecode(enum MessageType type, char* pInput, void*& pOutput)
{
	try
	{
		switch (type)
		{
		case msg_PlayerPose:						//PoseSnapshot 출력
		{
			pOutput = new PoseSnapshot();
			PoseSnapshot* downCastMain = static_cast<PoseSnapshot*>(pOutput);
			uint32_t serverTick_n,Id_n,LastInputSeq_n,pos_n[3],yaw_n;
			float pos[3], yaw;

			std::memcpy((&serverTick_n), &pInput[0], 4);
			std::memcpy((&downCastMain->count), &pInput[4], 1);
			for (int i = 0; i < downCastMain->count; i++)
			{
				std::memcpy((&Id_n), &pInput[5 + i * 24], 4);
				downCastMain->players[i].playerId = ntohf(Id_n);
				for (int j=0;j<3;j++)
				{
					std::memcpy((&pos_n[j]), &pInput[9 + i * 24+ j * 4], 4);
					pos[j] = ntohf(pos_n[j]);
					std::memcpy(&(downCastMain->players[i].pos[j]),&pos[j],4);
				}
				std::memcpy((&yaw_n), &pInput[21 + i * 24], 4);
				std::memcpy((&LastInputSeq_n), &pInput[25 + i * 24], 4);
				yaw = ntohf(yaw_n);
				std::memcpy(&(downCastMain->players[i].yaw),&yaw,4);
				downCastMain->players[i].lastInputSeq = ntohf(LastInputSeq_n);
			}
			return true;
		}
		case msg_MonsterState:
		{
			if (pInput == nullptr)
				return false;

			MsgMonsterDisp decoded{};
			ByteReader reader(pInput, MONSTER_STATE_PAYLOAD_SIZE);
			reader.ReadU32(decoded.m_Time);
			reader.ReadU32(decoded.m_Id);
			for (int i = 0; i < 3; i++)
				reader.ReadF32(decoded.m_Pos[i]);
			reader.ReadF32(decoded.m_Rot);
			std::uint8_t entityType = 0;
			std::uint8_t monsterType = 0;
			std::uint8_t dashPhase = 0;
			reader.ReadU8(entityType);
			reader.ReadU8(monsterType);
			reader.ReadU8(dashPhase);
			if (!reader.Ok())
				return false;

			if (entityType != static_cast<std::uint8_t>(EntityType::Monster))
				return false;
			if (monsterType > static_cast<std::uint8_t>(MonsterType::Dash) ||
				dashPhase > static_cast<std::uint8_t>(DashPhase::Recovery))
			{
				return false;
			}

			decoded.m_Type = static_cast<EntityType>(entityType);
			decoded.m_MonsterType = static_cast<MonsterType>(monsterType);
			decoded.m_DashPhase = static_cast<DashPhase>(dashPhase);

			if (decoded.m_MonsterType != MonsterType::Dash && decoded.m_DashPhase != DashPhase::None)
				return false;

			pOutput = new MsgMonsterDisp(decoded);
			return true;
		}
		case msg_BossState:
		{
			if (pInput == nullptr)
				return false;

			// 본문 길이는 호출부에서 29바이트인지 먼저 검사한다.
			MsgBossDisp decoded{};
			ByteReader reader(pInput, BOSS_STATE_PAYLOAD_SIZE);
			reader.ReadU32(decoded.m_Time);
			reader.ReadU32(decoded.m_Id);
			for (float& pos : decoded.m_Pos)
				reader.ReadF32(pos);
			reader.ReadF32(decoded.m_Rot);
			std::uint8_t entityType = 0;
			reader.ReadU8(entityType);
			reader.ReadF32(decoded.m_Size);
			if (!reader.Ok() || entityType != static_cast<std::uint8_t>(EntityType::Boss))
				return false;

			decoded.m_Type = EntityType::Boss;
			if (!IsValidBossState(decoded))
				return false;

			pOutput = new MsgBossDisp(decoded);
			return true;
		}
		case msg_ProjectileState:
		{
			if (pInput == nullptr)
				return false;

			MsgProjectileDisp decoded{};
			ByteReader reader(pInput, 25);
			reader.ReadU32(decoded.m_Time);
			reader.ReadU32(decoded.m_Id);
			for (float& pos : decoded.m_Pos)
				reader.ReadF32(pos);
			reader.ReadF32(decoded.m_Rot);
			std::uint8_t entityType = 0;
			reader.ReadU8(entityType);
			if (!reader.Ok() ||
				entityType != static_cast<std::uint8_t>(EntityType::Projectile))
				return false;

			decoded.m_Type = EntityType::Projectile;
			pOutput = new MsgProjectileDisp(decoded);
			return true;
		}
		case msg_ShieldState:
		{
			if (pInput == nullptr)
				return false;

			ShieldSnapshot decoded{};
			ByteReader header(pInput, SHIELD_STATE_HEADER_SIZE);
			std::uint8_t count = 0;
			if (!header.ReadU32(decoded.serverTick) || !header.ReadU8(count) ||
				count > GAME_MAX_SHIELDS)
				return false;

			// The caller has verified the received size against the count.
			ByteReader reader(pInput + SHIELD_STATE_HEADER_SIZE, count * SHIELD_STATE_ENTRY_SIZE);
			decoded.count = count;
			for (int i = 0; i < decoded.count; ++i)
			{
				ShieldPose& shield = decoded.shields[i];
				if (!reader.ReadU32(shield.ownerPlayerId) || !reader.ReadU8(shield.shieldIndex) ||
					shield.shieldIndex >= GAME_MAX_SHIELDS_PER_PLAYER)
					return false;

				for (float& pos : shield.pos)
					reader.ReadF32(pos);
				reader.ReadF32(shield.yaw);
			}
			if (!reader.Ok())
				return false;

			pOutput = new ShieldSnapshot(decoded);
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
