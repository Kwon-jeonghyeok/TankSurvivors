#pragma once

#include <iostream>
#include <vector>
#include <gl/glew.h>
#include <gl/freeglut.h>
#include <gl/glm/glm.hpp>

#include "Game/GameTypes.h"

class TankPart;
struct Model;

class CameraMain;

class Tank
{
public:
	// model : data(vertex, face, normal)
	Tank(Model* bottomModel, Model* midModel, Model* topModel, Model* barrelModel, GLuint shaderProgram);
	~Tank();
	// update ([11/30] 키보드 로컬 이동 삭제: 위치·방향은 서버 값만 따른다)
	void Update();
	// 네트워크 모드: 서버가 정한 위치·방향(도, 0도 = +Z)을 목표로 설정. 한 번 부르면 로컬 이동 계산을 멈춘다
	void SetNetTarget(const glm::vec3& pos, float yawDeg);
	void SetViewRotMat();
	void SetModelMat();
	void SetRemaining();
	// draw
	void DrawAllPart(const CameraMain& camera,
        const glm::vec3& lightPos, const glm::vec3& lightColor);
	// pass center to Monsters
	glm::vec3 GetCenter();
	glm::mat4 GetModelMat();

	glm::vec3 GetBulletInitLoc();

	// [11/15] 네트워크 전투 표시
	void SetAimPoint(const glm::vec3& point);   // 포탑이 바라볼 지점 (서버 몬스터). 없으면 차체 앞 방향
	void ClearAimPoint();
	void PlayRecoil();                          // 발사 반동: 포신이 뒤로 밀렸다가 돌아옴
	glm::vec3 GetCenter() const { return this->center; }
	// [11/18] 업그레이드 반영.
	bool ApplyUpgrade(UpgradeType type);
	const int* GetUpgradeLevels() const { return upgrades; }
	// [11/30] 재접속: 서버가 알려 준 증강 단계 6개로 덮어쓴다 (PlayerUpgradeLevels)
	void SetUpgradeLevels(const int levels[6]) { for (int k = 0; k < 6; ++k) upgrades[k] = levels[k]; }   // [11/20] 증강 단계 6개 (스탯 패널 표시용, 순서는 upgrades 와 같음)
	// [11/21] 무적돌진 상태효과
	bool ifStarActive() { return isStared; }
	void StarEffect(bool apply);
	// [11/24] 서버가 알려 준 생사 (PlayerDead·PlayerRevive). 죽은 탱크는 잔해색으로 그린다
	void SetNetDead(bool dead) { this->netDead = dead; }
	bool IsNetDead() const { return this->netDead; }
	// [11/24] 서버가 알려 준 빙결 (PlayerFreeze). 얼어 있는 동안 얼음색으로 그린다
	void SetNetFrozen(bool frozen) { this->netFrozen = frozen; }

private:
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

	float barrelLen;

	bool ifUpgrUI = false;
	UpgradeType upgradeselection[3]{};
	int upgrades[6] = { 0, };	// 멀티샷, 회전방패, 대시, 공격력, 체력, 이동속도 순.

	bool isStared;			//색 변경을 위한 효과 적용 여부 확인.

	void SetNetTransMat();      // 현재 → 목표(netPos·netYaw) 차이로 transMat·rotateMat 계산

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

