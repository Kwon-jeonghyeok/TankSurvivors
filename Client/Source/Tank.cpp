#include <iostream>
#include <vector>
#include <cmath>
#include <gl/glew.h>
#include <gl/freeglut.h>
#include <gl/freeglut_ext.h>
#include <gl/glm/glm.hpp>
#include <gl/glm/ext.hpp>
#include <gl/glm/gtc/matrix_transform.hpp>
#include "Tank.h"
#include "TankPart.h"
#include "CameraMain.h"
#include "MyUtils.h"
#include "MyExtern.h"
#include "MyStruct.h"
#include "LocalMonster.h"
#include "Bullet.h"
#include "Stage.h"
#include "LocalBoss.h"
#include "Game/GameTypes.h"

Tank::Tank(Model* bottomModel, Model* midModel, Model* topModel, Model* barrelModel, bool ownsCamera) {
    // create tank part
    this->bottom = new TankPart(bottomModel, "bottom");
    this->mid = new TankPart(midModel, "mid");
    this->top = new TankPart(topModel, "top");
    this->barrel = new TankPart(barrelModel, "barrel");

    // connect tank part
    this->bottom->SetChild(this->mid); // bottom -> mid
    this->mid->SetChild(this->top); // mid -> top
    this->top->SetChild(this->barrel); // top -> barrel

    this->isFront = false, this->isBack = false;
    this->isLeft = false, this->isRight = false;
    this->isJumping = false, this->isOnGround = true;

    this->center = glm::vec3(0, 0, 0);
    this->frontVec = glm::vec3(0, 0, 1);
    this->transMat = glm::mat4(1.0);
    this->rotateMat = glm::mat4(1.0);
    this->modelMat = glm::mat4(1.0);
    this->viewPoint = this->frontVec;
    this->viewRotSpeed = 8.0f;
    this->viewRotateMat = glm::mat4(1.0);

    // init speed and acceleration (translation)
    this->maxSpeed = 0.5f;
    this->acceleration = 1.0f; // per frame
    this->deceleration = 1.0f; // per frame
    this->currentSpeed = 0.0f;

    // init speed and radians (rotation)
    this->rRadians = 0.15f;
    this->rVelocity = this->currentSpeed / this->rRadians;

    this->yVelocity = 0.0f;
    this->jumpForce = 20.0f;
    this->gravity = -1.0f;

    this->barrelLen = 1.36f;                 // [11/24] 새 포신 모델 끝 (13.58 × 0.1)

    this->nearest = nullptr;
    this->atk = 10.0f;
    this->hp = 100.0f;
    this->isDestroyed = false;

    this->width = gTankSize_width;
    this->depth = gTankSize_depth;

    this->isFrozen = false;
    
    this->isStared = false;

    this->ownsCamera = ownsCamera;
    this->netControlled = false;
    this->netPos = this->center;
    this->netYaw = 0.0f;
    this->hasAimPoint = false;
    this->aimPoint = glm::vec3(0.0f);
    this->recoilStart = -1.0f;
    this->recoilApplied = 0.0f;

    // setting camera (myExtern) - 내 탱크만. 다른 플레이어 탱크가 카메라를 덮어쓰지 않게
    if (this->ownsCamera)
        myMainCamera = new CameraMain(this->center, this->frontVec);
}
Tank::~Tank() {
    if (this->bottom) {
        delete this->bottom;
        this->bottom = nullptr;
    }
    if (this->mid) {
        delete this->mid;
        this->mid = nullptr;
    }
    if (this->top) {
        delete this->top;
        this->top = nullptr;
    }
    if (this->barrel) {
        delete this->barrel;
        this->barrel = nullptr;
    }
}

void Tank::SetIsFront(bool value) { this->isFront = value; }
void Tank::SetIsBack(bool value) { this->isBack = value; }
void Tank::SetIsLeft(bool value) { this->isLeft = value; }
void Tank::SetIsRight(bool value) { this->isRight = value; }
void Tank::SetIsJumping(bool value) { this->isJumping = value; }

void Tank::Update() {
    float currTime = (float)glutGet(GLUT_ELAPSED_TIME) / 1000.0f;
    if (gAssembleTime) {
        this->atk = currTime - boss_time;
    }
    if (!this->netControlled && this->center.y < -30.0f) {   // [네트워크] 낙하 리스폰은 서버가 판단
        Respawn();
    }
    // find & update nearest monster
    this->nearest = NearestMonster();

    if (this->netControlled) {
        SetNetTransMat();                    // [네트워크] 서버 위치·방향으로 (로컬 이동 계산 대신)
        if (this->netDead)                   // [11/24] 사망: 잔해색이 별·기본색보다 먼저
        {
            this->bottom->SetWreckColor();
            this->mid->SetWreckColor();
            this->top->SetWreckColor();
            this->barrel->SetWreckColor();
        }
        else if (this->netFrozen)            // [11/24] 빙결: 잔해 다음, 별보다 먼저
        {
            this->bottom->SetFrozenColor();
            this->mid->SetFrozenColor();
            this->top->SetFrozenColor();
            this->barrel->SetFrozenColor();
        }
        else if (this->isStared)
        {   
            this->bottom->SetStaredColor(currTime);
            this->mid->SetStaredColor(currTime);
            this->top->SetStaredColor(currTime);
            this->barrel->SetStaredColor(currTime);
        }
        else
        {
            this->bottom->SetColor();
            this->mid->SetColor();
            this->top->SetColor();
            this->barrel->SetColor();
        }
    }
    else if (this->isFrozen) {
        if (currTime - this->frozenTime > 3.0f) {
            this->isFrozen = false;
            this->bottom->SetColor();
            this->mid->SetColor();
            this->top->SetColor();
            this->barrel->SetColor();
        }
        else {
            this->transMat = glm::mat4(1.0);
            this->rotateMat = glm::mat4(1.0);
        }
    }
    else {
        // update matrix
        SetTransMat();
        SetRotateMat();
    }

    SetViewRotMat();
    SetModelMat();

    this->top->SetModelMat(this->viewRotateMat);

    // from bottom to barrel (recursion)
    glm::mat4 transformMat = this->transMat * this->rotateMat;
    this->bottom->SetModelMat(transformMat);

    // update camera
    SetRemaining();
    if (this->ownsCamera)                    // [네트워크] 다른 플레이어 탱크는 카메라를 건드리지 않음
        myMainCamera->SetModelMat(transformMat);

    ApplyRecoil(currTime);                   // [11/15] 발사 반동 (포신만)
}

void Tank::SetAimPoint(const glm::vec3& point) {
    this->hasAimPoint = true;
    this->aimPoint = point;
}

void Tank::ClearAimPoint() {
    this->hasAimPoint = false;
}

void Tank::PlayRecoil() {
    this->recoilStart = (float)glutGet(GLUT_ELAPSED_TIME) / 1000.0f;
}

// 포신을 포탑 방향 반대로 잠깐 밀었다가 되돌린다.
// 탱크 부품 행렬은 누적 방식이라 "이번 프레임 목표 거리 - 이미 적용한 거리" 만큼만 옮긴다
void Tank::ApplyRecoil(float currTime) {
    constexpr float RECOIL_DIST = 0.6f;       // 최대 밀림 거리
    constexpr float RECOIL_TIME = 0.15f;      // 되돌아오는 시간 (초)

    float kick = 0.0f;
    if (this->recoilStart >= 0.0f) {
        float t = currTime - this->recoilStart;
        if (t < RECOIL_TIME) kick = RECOIL_DIST * (1.0f - t / RECOIL_TIME);
        else this->recoilStart = -1.0f;
    }

    float delta = kick - this->recoilApplied;
    if (std::fabs(delta) < 1e-5f) return;

    glm::vec3 dir(this->viewPoint.x, 0.0f, this->viewPoint.z);
    if (glm::length(dir) < 1e-4f) return;
    dir = glm::normalize(dir);

    this->barrel->SetModelMat(glm::translate(glm::mat4(1.0), -dir * delta));
    this->recoilApplied = kick;
}

void Tank::SetTransMat() {
    float targetSpeed = 0.0f;
    glm::vec3 transVec = glm::vec3(0, 0, 0);
    glm::vec3 jumpVec = glm::vec3(0, 0, 0);

    // go forward => target speed : plus max speed
    if (isFront && !isBack) targetSpeed = this->maxSpeed;
    // go backward => target speed : minus max speed
    else if (!isFront && isBack) targetSpeed = -1.0f * this->maxSpeed;
    // standing => target speed : 0
    else targetSpeed = 0.0f;

    // acceleration or deceleration
    if (this->currentSpeed < targetSpeed) {
        // acceleration
        this->currentSpeed += this->acceleration * gDeltaTime;
        if (targetSpeed < this->currentSpeed) {
            this->currentSpeed = targetSpeed;
        }
    }
    else if (targetSpeed < this->currentSpeed) {
        // deceleration
        this->currentSpeed -= (targetSpeed == 0.0f) ? this->deceleration * gDeltaTime : this->acceleration * gDeltaTime;
        if (this->currentSpeed < targetSpeed) {
            this->currentSpeed = targetSpeed;
        }
    }

    // current speed : nearly 0 => 0 (standing)
    if (glm::abs(this->currentSpeed) < 0.001f) {
        this->currentSpeed = 0.0f;
        transVec = glm::vec3(0, 0, 0);
    }
    else {
        glm::vec3 frontVector = glm::normalize(this->frontVec);
        transVec = this->currentSpeed * frontVector;

        float currentFootY = this->center.y;
        float nextX = this->center.x + transVec.x;
        if (CheckCollision(nextX, this->center.z, currentFootY, this->width, this->depth)) {
            transVec.x = 0.0f; // 충돌 있으면 이동 적용 x
        }
        else if (myStage && CollisionWithStage(nextX, this->center.z)) {
            transVec.x = 0.0f;
        }
        float nextZ = this->center.z + transVec.z;
        if (CheckCollision(this->center.x, nextZ, currentFootY, this->width, this->depth)) {
            transVec.z = 0.0f; // 충돌 있으면 이동 적용 x
        }
        else if (myStage && CollisionWithStage(this->center.x, nextZ)) {
            transVec.z = 0.0f;
        }
    }

    if (isJumping) {
        if (isOnGround) {
            this->isOnGround = false;
            this->yVelocity = this->jumpForce;
        }
    }
    this->yVelocity += this->gravity;
    float nextY = this->center.y + (this->yVelocity * gDeltaTime);
    if (nextY <= GetTerrainHeight(this->center.x, this->center.z)) {
        nextY = GetTerrainHeight(this->center.x, this->center.z);
        this->isOnGround = true;
        this->isJumping = false;
        this->yVelocity = 0.0f;
    }
    float deltaY = nextY - this->center.y;
    jumpVec = glm::vec3(0, deltaY, 0);
    glm::vec3 move = transVec + jumpVec;
    this->transMat = glm::translate(glm::mat4(1.0), move);
}

void Tank::SetRotateMat() {
    // isLeft == isRight => not rotating
    if (this->isLeft == this->isRight) {
        this->rotateMat = glm::mat4(1.0);
    }
    // rotating
    else {
        if (this->isLeft) {
            this->rVelocity = this->currentSpeed / this->rRadians;
        }
        if (this->isRight) {
            this->rVelocity = -1.0f * this->currentSpeed / this->rRadians;
        }
        glm::mat4 t1 = glm::translate(glm::mat4(1.0), -1.0f * this->center);
        glm::mat4 r = glm::rotate(glm::mat4(1.0), (float)glm::radians(this->rVelocity), glm::vec3(0, 1, 0));
        glm::mat4 t2 = glm::translate(glm::mat4(1.0), this->center);
        this->rotateMat = t2 * r * t1;
    }
}

void Tank::SetNetTarget(const glm::vec3& pos, float yawDeg) {
    this->netPos = pos;
    this->netYaw = yawDeg;
    this->netControlled = true;
}

void Tank::SetNetTransMat() {
    // 1. 회전: 현재 앞 방향의 yaw → 목표 yaw, 짧은 쪽으로
    //    frontVec 이 (sin, 0, cos) 이므로 atan2(x, z) 가 서버와 같은 기준(0도 = +Z, 왼쪽이 +)의 yaw
    float currYaw = glm::degrees(std::atan2(this->frontVec.x, this->frontVec.z));
    float diff = std::fmod(this->netYaw - currYaw, 360.0f);
    if (diff > 180.0f)  diff -= 360.0f;
    if (diff < -180.0f) diff += 360.0f;

    glm::mat4 t1 = glm::translate(glm::mat4(1.0), -1.0f * this->center);
    glm::mat4 r = glm::rotate(glm::mat4(1.0), glm::radians(diff), glm::vec3(0, 1, 0));
    glm::mat4 t2 = glm::translate(glm::mat4(1.0), this->center);
    this->rotateMat = t2 * r * t1;           // 현재 중심을 축으로 회전 (SetRotateMat 과 같은 방식)

    // 2. 이동: 현재 중심 → 목표 위치 (점프·낙하 높이도 서버 값 그대로)
    this->transMat = glm::translate(glm::mat4(1.0), this->netPos - this->center);
}

void Tank::SetViewRotMat() {
    glm::vec3 targetVec = glm::vec3(0, 0, 0);

    if (this->hasAimPoint) {                 // [11/15] 서버 몬스터 조준 (네트워크 모드)
        targetVec.x = this->aimPoint.x - this->center.x;
        targetVec.y = 0.0f;
        targetVec.z = this->aimPoint.z - this->center.z;
    }
    else if (this->nearest == nullptr) {
        if (myBoss == nullptr) {
            targetVec = this->frontVec;
        }
        else {
            glm::vec3 bc = myBoss->GetCenter();
            targetVec.x = bc.x - this->center.x;
            targetVec.y = 0.0f;
            targetVec.z = bc.z - this->center.z;
        }
    }
    else {
        glm::vec3 nc = this->nearest->GetCenter();

        targetVec.x = nc.x - this->center.x;
        targetVec.y = 0.0f;
        targetVec.z = nc.z - this->center.z;
    }
    float len = 
        (targetVec.x * targetVec.x) +
        (targetVec.y * targetVec.y) +
        (targetVec.z * targetVec.z);
    if (len < 0.001f) {
        this->viewRotateMat = glm::mat4(1.0);
        return;
    }

    glm::vec3 normViewPoint = glm::normalize(this->viewPoint);
    glm::vec3 normTargetVec = glm::normalize(targetVec);
    float cosTheta = glm::dot(normViewPoint, normTargetVec);
    float degree = acos(glm::clamp(cosTheta, -1.0f, 1.0f));
    // (+) : left side, (-) : right side
    float dirSign = glm::cross(normViewPoint, normTargetVec).y;
    float viewRotRadian = 0.0f;
    if (dirSign > 0.0f) {
        viewRotRadian = degree * this->viewRotSpeed;
    }
    else if (dirSign < 0.0f) {
        viewRotRadian = -degree * this->viewRotSpeed;
    }
    else {
        viewRotRadian = 0.0f;
    }

    glm::mat4 t1 = glm::translate(glm::mat4(1.0), -this->center);
    glm::mat4 r = glm::rotate(
        glm::mat4(1.0), glm::radians(viewRotRadian), glm::vec3(0, 1, 0));
    glm::mat4 t2 = glm::translate(glm::mat4(1.0), this->center);

    this->viewRotateMat = t2 * r * t1;
}
void Tank::SetModelMat() {
    this->modelMat = this->transMat * this->rotateMat * this->modelMat;
}

void Tank::SetRemaining() {
    // updating center
    glm::vec4 vector = glm::vec4(this->center, 1); // order : 3 -> 4
    vector = this->transMat * vector;
    this->center = glm::vec3(vector); // order : 4 -> 3

    // updating frontVec
    vector = glm::vec4(this->frontVec, 0); // order : 3 -> 4
    vector = this->rotateMat * vector;
    this->frontVec = glm::normalize(glm::vec3(vector)); // order : 4 -> 3

    // updating view point
    vector = glm::vec4(this->viewPoint, 0);
    vector = this->rotateMat * this->viewRotateMat * vector;
    this->viewPoint = glm::normalize(glm::vec3(vector));
}

void Tank::DrawAllPart(std::string str) {
    // from bottom to barrel (recursion)
    this->bottom->DrawPart(str);
}

glm::vec3 Tank::GetCenter() {
    return this->center;
}
LocalMonster* Tank::GetNearest() {
    return nearest;
}
glm::mat4 Tank::GetModelMat() {
    return this->modelMat;
}

void Tank::attack() {
    // 가장 가까운 기본 몬스터가 없고 보스 생성 시간이 안되었으면
    if (this->nearest == nullptr && !gAssembleTime) return;
    // GetBulletInitLoc() : 현재 위치에서 포탄이 생성될 위치 (포구 바로 앞)
    glm::vec3 location = GetBulletInitLoc();
    Model* bulletModel = new Model;
    read_obj_file("bullet.obj", bulletModel);
    Bullet* newBullet = new Bullet(bulletModel, this->nearest, location, this->atk);
    myBullets.push_back(newBullet);
}

LocalMonster* Tank::NearestMonster() {
    LocalMonster* nearest = nullptr;
    float minDis = (float)1e9;
    for (int i = 0; i < myMonsters.size(); i++) {
        // tc: tank center, mc: monster center
        glm::vec3 tc = this->center;
        glm::vec3 mc = myMonsters[i]->GetCenter();
        // 크기만 비교하므로 루트를 씌우지 x
        float currDis =
            (tc.x - mc.x) * (tc.x - mc.x) +
            (tc.y - mc.y) * (tc.y - mc.y) +
            (tc.z - mc.z) * (tc.z - mc.z);
        if (currDis < minDis) {
            minDis = currDis;
            nearest = myMonsters[i];
        }
    }
    // 가장 가까운 몬스터 반환, 몬스터가 없다면 null 반환
    return nearest;
}

glm::vec3 Tank::GetBulletInitLoc() {
    glm::vec3 loc = glm::vec3(0, 0, 0);
    // [11/24] 새 포신 모델 기준 포구: 탱크 발 위치에서 위로 약 0.70, 포탑 방향으로 약 1.36
    //         (예전: 높이 없이 발 높이에서 1.3 앞 → 포탄이 바닥에서 나옴)
    constexpr float MUZZLE_HEIGHT = 0.70f;
    loc = this->center + glm::vec3(0.0f, MUZZLE_HEIGHT, 0.0f) + (this->barrelLen * this->viewPoint);
    return loc;
}

void Tank::TakeDamage(float attack) {
    if (this->hp - attack <= 0.0f) {
        this->hp = 0.0f;
        this->isDestroyed = true;
    }
    else {
        this->hp -= attack;
    }
    std::cout << this->hp << " ";
}

void Tank::Respawn() {
    // update frontVec, center
    this->center = glm::vec3(0, 0, 0);
    this->frontVec = glm::vec3(0, 0, 1);
    this->transMat = glm::mat4(1.0);
    this->rotateMat = glm::mat4(1.0);
    this->modelMat = glm::mat4(1.0);
    this->viewRotateMat = glm::mat4(1.0);
    this->viewPoint = this->frontVec;

    this->currentSpeed = 0.0f;
    this->yVelocity = 0.0f;
    this->isJumping = false;
    this->isOnGround = true;

    this->bottom->ResetModelMat();
    this->mid->ResetModelMat();
    this->top->ResetModelMat();
    this->barrel->ResetModelMat();
}

bool Tank::CollisionWithStage(float x, float z) {
    glm::vec3 stageCenter = myStage->GetCenter();
    float stageSize = myStage->GetSize();
    float halfStageSize = stageSize / 2.0f;

    // 스테이지의 경계 계산
    float minX = stageCenter.x - halfStageSize;
    float maxX = stageCenter.x + halfStageSize;
    float minZ = stageCenter.z - halfStageSize;
    float maxZ = stageCenter.z + halfStageSize;

    float boundary = 1.0f;
    // 탱크의 다음 위치(x, z)가 스테이지 경계 밖에 있는지 확인
    if (x - boundary < minX || x + boundary > maxX ||
        z - boundary < minZ || z + boundary > maxZ) {
        return true; // 경계 밖임 (충돌)
    }

    return false; // 경계 안임 (충돌 아님)
}

void Tank::Frozen() {
    this->isFrozen = true;
    this->frozenTime = (float)glutGet(GLUT_ELAPSED_TIME) / 1000.0f;

    this->bottom->SetFrozenColor();
    this->mid->SetFrozenColor();
    this->top->SetFrozenColor();
    this->barrel->SetFrozenColor();
}

void Tank::StarEffect(bool apply){
    this->isStared = apply;
    if (apply == true)
    {
        this->bottom->SetColor();
        this->mid->SetColor();
        this->top->SetColor();
        this->barrel->SetColor();
    }
}

bool Tank::ApplyUpgrade(UpgradeType type)
{
    if (type <= UpgradeType::upgr_Null || type > UpgradeType::upgr_Speed)
        return false;

    int maxLevel = 4;

    switch (type)
    {
    case UpgradeType::upgr_Multishot:
    case UpgradeType::upgr_Shield:
        maxLevel = 3;
        break;

    case UpgradeType::upgr_Dash:
        maxLevel = 2;
        break;

    default:
        break;
    }

    const int index = static_cast<int>(type) - 1;
    if (upgrades[index] >= maxLevel)
        return false;

    ++upgrades[index];
    std::cout<< "[Tank] LocalTank : Client 측 업그레이드 적용, 현재 [" << upgrades[0] << "," << upgrades[1] << "," << upgrades[2] << "," << upgrades[3] << "," << upgrades[4] << "," << upgrades[5] << "]\n";
    return true;
}