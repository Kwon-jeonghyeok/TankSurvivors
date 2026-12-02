#pragma once

#include <array>
#include <cstdint>
#include <map>
#include <tuple>
#include <vector>
#include <unordered_map>

#include "Game/GameTypes.h"
#include "Game/CollisionTypes.h"
#include "Projectile.h"
#include "RangedBullet.h"
#include "Cage.h"

class Tank;
class Monster;
class Boss;
struct BossAttackRequest;
struct BossConfig;
class Terrain;

// 서버가 관리하는 방패 상태. 송신할 때 pose만 스냅샷에 담는다.
struct ShieldState
{
    ShieldPose pose{};
    OrientedBox collisionBox{};
};

// =============================================================================
// CombatSystem - 발사·명중·피해 판정 (계획서 6장: TryFire / ResolveHits / ApplyDamage)
//   - 자동 조준: 사거리 안에서 가장 가까운 살아 있는 몬스터·보스를 표적으로 고른다
//   - 클릭 발사: 클라의 발사 요청(msg_ActionRequest)마다 발사 간격을 검사하고 포탄 생성
//   - 포탄은 표적을 따라가다 닿으면 피해 → 처치되면 MonsterKill
//   - 몬스터는 Attack 상태에서 공격 간격마다 대상 탱크에 피해 → PlayerHit / PlayerDead
//   - 판정 결과는 모두 CombatEvent 로 events 에 쌓는다 (GameServer 가 틱 끝에 TCP 로 전송)
// =============================================================================
class CombatSystem
{
public:
    // 판정 수치 (기존 클라 게임 값 기준: 탱크 공격력 10, 포탄 속도 60, 몬스터 HP 20)
    static constexpr float FIRE_INTERVAL_SECONDS = 1.0f;   // 발사 간격
    static constexpr float FIRE_RANGE            = 80.0f;  // 자동 조준 사거리
    static constexpr float PROJECTILE_SPEED      = 60.0f;
    static constexpr float PROJECTILE_LIFE       = 3.0f;   // 초
    static constexpr float HIT_RADIUS            = 1.0f;   // 포탄 중심 ~ 몬스터 중심 명중 거리
    static constexpr float MUZZLE_HEIGHT         = 1.0f;   // 탱크 바닥 기준 포탄 생성 높이
    static constexpr float MONSTER_CENTER_HEIGHT = 0.5f;
    static constexpr float SHIELD_DAMAGE = 10.0f;
    static constexpr std::uint32_t SHIELD_HIT_INTERVAL_TICKS =
        (GAME_TICK_HZ + 1) / 2; // 동일 플레이어의 동일 표적 타격 간격: 약 0.5초

    // 발사 요청 1회. 발사했으면 true (Fire 이벤트 추가), 거절이면 false
    bool TryFire(Tank& shooter, const std::unordered_map<std::uint32_t, Monster>& monsters, const Boss* boss,
        std::uint32_t serverTick, std::vector<CombatEvent>& events);

    // 한 틱: 쿨다운 감소, 포탄 이동·명중(ResolveHits), 몬스터 근접 공격
    void Update(std::vector<Tank>& tanks,
        std::unordered_map<std::uint32_t, Monster>& monsters,
        Boss* boss,
        const Terrain& terrain,
        float deltaSeconds, std::uint32_t serverTick,
        std::vector<CombatEvent>& events);

    // 얼음탄을 생성하고 기존 EnemyFire 사건에 등록한다.
    bool TryCreateBossIceProjectile(const BossAttackRequest& request, const BossConfig& config,
        std::uint32_t serverTick, std::vector<CombatEvent>& events);
    // targetPos는 생성 위치의 지면 좌표다. 기존 케이지가 있으면 생성하지 않는다.
    bool TryCreateBossCage(const BossAttackRequest& request, const BossConfig& config,
        std::uint32_t serverTick, std::vector<CombatEvent>& events);
    // 이동 갱신 전에 호출해 만료된 감금 영역을 정리한다.
    void UpdateCage(float deltaSeconds, std::uint32_t serverTick, std::vector<CombatEvent>& events);

    void Reset();   // 새 판: 포탄·ID 초기화

    std::size_t GetProjectileCount() const { return m_projectiles.size(); }

    const std::vector<RangedBullet>& GetRangedBullets() const { return m_rangedBullets; }
    const std::vector<ShieldState>& GetShields() const { return m_shields; }
    const CageState* GetCage() const { return m_cage.cageId != 0 ? &m_cage : nullptr; }

private:
    bool SelectTarget(
        const Tank& shooter,
        const std::unordered_map<std::uint32_t, Monster>& monsters,
        const Boss* boss,
        CombatTarget& outTarget) const;

    // 종류·ID·생존 여부를 확인하고 유도 기준인 몸통 중심을 구한다.
    bool TryGetTargetPosition(const CombatTarget& target,
        const std::unordered_map<std::uint32_t, Monster>& monsters,
        const Boss* boss, std::array<float, 3>& outPosition) const;


    // 플레이어 포탄 한 발을 생성해 고유 ID를 부여하고 Fire 이벤트를 등록한다.
    void SpawnPlayerProjectile(const Tank& shooter, const CombatTarget& target,
        std::uint32_t serverTick, std::vector<CombatEvent>& events);

    // 매 틱 연발 예약을 확인해 2틱 간격으로 후속탄을 쏜다.
    // 발사자나 표적이 죽거나 사라지거나, 발사자가 빙결되면 남은 발사를 취소한다.
    void UpdatePendingBursts(const std::vector<Tank>& tanks,
        const std::unordered_map<std::uint32_t, Monster>& monsters, const Boss* boss,
        std::uint32_t serverTick, std::vector<CombatEvent>& events);

    // 이번 틱의 탱크 위치를 기준으로 방패의 위치, 방향, 충돌박스를 갱신한다.
    void UpdateShieldPoses(const std::vector<Tank>& tanks, std::uint32_t serverTick);


    // 방패 OBB와 몬스터·보스의 구를 검사한다. 같은 소유자의 방패들은 타격 간격을 공유한다.
    void ResolveShieldHits(std::unordered_map<std::uint32_t, Monster>& monsters, Boss* boss,
        std::uint32_t serverTick, std::vector<CombatEvent>& events);

    //무적돌진 상태에서 플레이어에게 너무 가까이 오는 모든 몬스터에게 피해를 입힌다.
    void StarRamming(std::unordered_map<std::uint32_t, Monster>& monsters, const Tank& target, std::uint32_t serverTick, std::vector<CombatEvent>& events);

    void ResolveHits(std::unordered_map<std::uint32_t, Monster>& monsters, Boss* boss, float deltaSeconds,
        std::uint32_t serverTick, std::vector<CombatEvent>& events);

    // 유도 대상이 없거나 죽었으면 false. 속력을 유지하며 현재 대상의 몸통 중심을 향한다.
    bool UpdateHomingDirection(RangedBullet& bullet, const std::vector<Tank>& tanks);

    void UpdateRangedBullets(std::vector<Tank>& tanks,
        const Terrain& terrain,
        float deltaSeconds, std::uint32_t serverTick,
        std::vector<CombatEvent>& events);

    void ResolveDashHits(std::vector<Tank>& tanks,
        std::unordered_map<std::uint32_t, Monster>& monsters, const Terrain& terrain,
        std::uint32_t serverTick, std::vector<CombatEvent>& events);

    void UpdateMonsterAttacks(std::vector<Tank>& tanks,
        std::unordered_map<std::uint32_t, Monster>& monsters,
        float deltaSeconds, std::uint32_t serverTick,
        std::vector<CombatEvent>& events);

    // 패턴 중에는 접촉 공격을 하지 않으며, 쿨타임 감소는 BossSystem에서만 처리한다.
    void UpdateBossAttack(Boss* boss, std::vector<Tank>& tanks,
        std::uint32_t serverTick, std::vector<CombatEvent>& events);

    bool TryFireRangedBullet(Monster& monster, const Tank& target,
        std::uint32_t serverTick, std::vector<CombatEvent>& events);

    // 몬스터 피해. 이번 피해로 처치되면 true
    bool ApplyDamage(Monster& monster, float damage);

    // 보스 피해. 사망 상태 처리는 Boss::SetHp()에 위임한다.
    bool ApplyDamage(Boss& boss, float damage);

    // 한 번의 다중공격에서 첫발을 쏜 뒤 남은 후속탄의 예약.
    // 발사자는 ID로, 표적은 종류와 ID로 다시 조회한다.
    struct PendingBurst
    {
        int playerId;
        CombatTarget target{};
        std::uint32_t lastFireTick;
        int remainingShots;
    };

    std::vector<ShieldState>    m_shields;
    // 같은 ID의 보스와 몬스터도 별도의 타격 간격으로 관리한다.
    using ShieldHitKey = std::tuple<std::uint32_t, EntityType, std::uint32_t>;
    std::map<ShieldHitKey, std::uint32_t> m_shieldLastHitTicks;
    std::vector<PendingBurst>   m_pendingBursts;
    std::vector<Projectile>     m_projectiles;
    std::vector<RangedBullet>   m_rangedBullets;
    std::uint32_t               m_nextProjectileId = 1;

    CageState       m_cage{};
    std::uint32_t   m_nextCageId = 1;
};
