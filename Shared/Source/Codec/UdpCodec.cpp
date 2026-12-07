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

std::uint16_t UdpCodecEncode(void* pData, MessageType msgType, char*& pResult)//크기 반환
{
	std::uint16_t returnSize = 0;
	try
	{
		std::string resultStr;
		std::uint16_t m_Size=1;
		switch (msgType)
		{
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
