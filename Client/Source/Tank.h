#pragma once

#include <iostream>
#include <vector>
#include <gl/glew.h>
#include <gl/freeglut.h>
#include <gl/glm/glm.hpp>

#include "Game/GameTypes.h"

class TankPart;
struct Model;
class LocalMonster;

class Tank
{
public:
	// model : data(vertex, face, normal)
	Tank(Model* bottomModel, Model* midModel, Model* topModel, Model* barrelModel, bool ownsCamera = true);
	~Tank();
	// set member from keyboard or mouse
	void SetIsFront(bool value);
	void SetIsBack(bool value);
	void SetIsLeft(bool value);
	void SetIsRight(bool value);
	void SetIsJumping(bool value);
	// update
	void Update();
	// 네트워크 모드: 서버가 정한 위치·방향(도, 0도 = +Z)을 목표로 설정. 한 번 부르면 로컬 이동 계산을 멈춘다
	void SetNetTarget(const glm::vec3& pos, float yawDeg);
	void SetTransMat();
	void SetRotateMat();
	void SetViewRotMat();
	void SetModelMat();
	void SetRemaining();
	// draw
	void DrawAllPart(std::string str);
	// pass center to Monsters
	glm::vec3 GetCenter();
	// pass neartest monster to bulletW
	LocalMonster* GetNearest();
	glm::mat4 GetModelMat();

	void attack();
	LocalMonster* NearestMonster();
	glm::vec3 GetBulletInitLoc();

	// [11/15] 네트워크 전투 표시
	void SetAimPoint(const glm::vec3& point);   // 포탑이 바라볼 지점 (서버 몬스터). 설정하면 LocalMonster 조준 대신 사용
	void ClearAimPoint();
	void PlayRecoil();                          // 발사 반동: 포신이 뒤로 밀렸다가 돌아옴
	glm::vec3 GetCenter() const { return this->center; }
	void TakeDamage(float attack);
	float GetHP() { return this->hp; }

	void Respawn();

	bool CollisionWithStage(float x, float z);
	void ApplyKnockback();
	void Frozen();
	// [11/18] 업그레이드 반영.
	bool ApplyUpgrade(UpgradeType type);
	const int* GetUpgradeLevels() const { return upgrades; }   // [11/20] 증강 단계 6개 (스탯 패널 표시용, 순서는 upgrades 와 같음)
	// [11/21] 무적돌진 상태효과
	bool ifStarActive() { return isStared; }
	void StarEffect(bool apply);
	// [11/24] 서버가 알려 준 생사 (PlayerDead·PlayerRevive). 죽은 탱크는 잔해색으로 그린다
	void SetNetDead(bool dead) { this->netDead = dead; }
	bool IsNetDead() const { return this->netDead; }
	// [11/24] 서버가 알려 준 빙결 (PlayerFreeze). 얼어 있는 동안 얼음색으로 그린다
	void SetNetFrozen(bool frozen) { this->netFrozen = frozen; }

private:
	bool isFront, isBack;
	bool isLeft, isRight;
	bool isJumping, isOnGround;

	TankPart* bottom; // (bottom->mid->top->barrel)
	TankPart* mid;
	TankPart* top;
	TankPart* barrel;

	glm::vec3 center; // for updating camera vec
	glm::vec3 frontVec; // for updating camera vec
	glm::vec3 viewPoint;

	glm::mat4 transMat; // press 'w' or 's' (Apply to bottom, mid, top, barrel)
	glm::mat4 rotateMat; // press 'a' or 'd' (Apply to bottom, mid, top, barrel)
	glm::mat4 modelMat; // transMat * rotateMat (final transformation matrix)
	
	float viewRotSpeed;
	glm::mat4 viewRotateMat;

	float maxSpeed;
	float acceleration;
	float deceleration;
	float currentSpeed;

	float rVelocity; // rotation velocity
	float rRadians; // rotation radians

	float yVelocity;
	float jumpForce;
	float gravity;

	float barrelLen;

	LocalMonster* nearest;

	float atk;
	float hp;
	bool isDestroyed;

	float width;
	float depth;
	
	bool ifUpgrUI = false;
	UpgradeType upgradeselection[3]{};
	int upgrades[6] = { 0, };	// 멀티샷, 회전방패, 대시, 공격력, 체력, 이동속도 순.

	bool isStared;			//색 변경을 위한 효과 적용 여부 확인.
	bool isFrozen;
	float frozenTime;

	void SetNetTransMat();      // 현재 → 목표(netPos·netYaw) 차이로 transMat·rotateMat 계산

	bool ownsCamera;            // true: 이 탱크가 메인 카메라를 만들고 움직임 (내 탱크)
	bool netControlled;         // true: 서버 위치를 따라감 (SetNetTarget 이후)
	bool netDead = false;       // [11/24] true: 서버 판에서 사망 (잔해색, 부활하면 false)
	bool netFrozen = false;     // [11/24] true: 서버 판에서 빙결 중 (얼음색)
	glm::vec3 netPos;           // 서버 목표 위치
	float netYaw;               // 서버 목표 방향 (도)

	void ApplyRecoil(float currTime);
	bool hasAimPoint;           // true: aimPoint 를 조준
	glm::vec3 aimPoint;
	float recoilStart;          // 반동 시작 시각 (초, <0 = 없음)
	float recoilApplied;        // 지금 포신에 적용된 반동 거리
};

