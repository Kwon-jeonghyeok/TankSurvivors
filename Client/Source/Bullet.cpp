#include <iostream>
#include <vector>
#include <algorithm>
#include <gl/glew.h>
#include <gl/freeglut.h>
#include <gl/freeglut_ext.h>
#include <gl/glm/glm.hpp>
#include <gl/glm/ext.hpp>
#include <gl/glm/gtc/matrix_transform.hpp>
#include "MyUtils.h"
#include "MyExtern.h"
#include "MyStruct.h"
#include "CameraMain.h"
#include "Bullet.h"
#include "LocalMonster.h"
#include "LocalBoss.h"

// 탱크가 attack 시에 생성자 호출
Bullet::Bullet(Model* model, LocalMonster* target, glm::vec3 loc, float attack)
	: VAO(0), VBO_pos(0), VBO_nol(0), EBO(0) {
	// 변수 초기화
	this->model = model;
	this->vCount = model->vertex_count, this->fCount = model->face_count;
	this->uColor = glm::vec3(0.0f, 0.0f, 0.0f);
	this->uAlpha = 1.0f;
	this->uLightColorLoc = 0, this->uLightPosLoc = 0, this->uViewPosLoc = 0, this->uObjColorLoc = 0;
	this->uProjLoc = 0, this->uViewLoc = 0, this->uModelLoc = 0;
	this->velocity = 60.0f;
	this->center = loc;
	this->viewPoint = glm::vec3(0, 0, 0);
	this->target = target;
	this->modelMat = glm::translate(glm::mat4(1.0), this->center) * glm::scale(glm::mat4(1.0), glm::vec3(5, 5, 5));
	this->transMat = glm::mat4(1.0);

	this->atk = attack;
	this->isDestroyed = false;
	this->boundRadius = 0.05;

	// 노말 데이터가 있는지 확인
	if (model->normals == nullptr) {
		std::cerr << "ERROR: Model normals are not loaded!" << std::endl;
		return;
	}

	InitBuffers(VAO, VBO_pos, VBO_nol, EBO, model->vertices, model->normals,
		model->faces, vCount, fCount, model->normal_count);
	SetColor();
	SetViewPoint();
	SetCenter();
	SetModelMat();

	glUseProgram(shaderProgramID);

	this->uLightPosLoc = glGetUniformLocation(shaderProgramID, "lightPos");
	this->uLightColorLoc = glGetUniformLocation(shaderProgramID, "lightColor");


	this->uModelLoc = glGetUniformLocation(shaderProgramID, "model");
	this->uViewLoc = glGetUniformLocation(shaderProgramID, "view");
	this->uProjLoc = glGetUniformLocation(shaderProgramID, "projection");

	this->uViewPosLoc = glGetUniformLocation(shaderProgramID, "viewPos");
	this->uObjColorLoc = glGetUniformLocation(shaderProgramID, "objectColor");

	this->uAlphaLoc = glGetUniformLocation(shaderProgramID, "alpha");
	// std::cout << "bullet loc: " << this->center.x << " " << this->center.y << std::endl;
}

Bullet::~Bullet() {
	glDeleteVertexArrays(1, &VAO);
	glDeleteBuffers(1, &VBO_pos);
	glDeleteBuffers(1, &VBO_nol);
	glDeleteBuffers(1, &EBO);
	if (this->model != nullptr) {
		if (this->model->vertices) free(this->model->vertices);
		if (this->model->normals) free(this->model->normals);
		if (this->model->faces) free(this->model->faces);
		delete this->model;
		this->model = nullptr;
	}
}

void Bullet::SetColor() {
	this->uColor = glm::vec3(1, 0, 0);
}

void Bullet::SetViewPoint() {
	if (this->target != nullptr) {
		// 일반 몬스터 타겟
		glm::vec3 targetCenter = this->target->GetCenter();
		this->viewPoint = glm::normalize(targetCenter - this->center);
	}
	else {
		// 보스 타겟 (보스가 존재할 때만 계산)
		if (myBoss != nullptr) {
			glm::vec3 targetCenter = myBoss->GetCenter();
			glm::vec3 targetVec = glm::vec3(0, 0, 0);
			targetVec.x = targetCenter.x - this->center.x;
			targetVec.y = targetCenter.y - this->center.y + (myBoss->GetSize() / 2.0f);
			targetVec.z = targetCenter.z - this->center.z;
			this->viewPoint = glm::normalize(targetVec);
		}
		else {
			// [추가] 타겟도 없고 보스도 없으면(재시작 직후 등) 그냥 정면으로 날아가거나 제자리 유지
			this->viewPoint = glm::vec3(0, 0, 1);
			// 혹은 즉시 파괴
			this->isDestroyed = true;
		}
	}
}

void Bullet::SetModelMat() {
	// 다음 움직임을 적용하는 행렬 결정
	glm::vec3 deltaMove = this->velocity * this->viewPoint * gDeltaTime;
	this->transMat = glm::translate(glm::mat4(1.0), deltaMove);
	this->modelMat = this->transMat * this->modelMat;
}

void Bullet::SetCenter() {
	// 다음 움직임을 적용하는 행렬을 현재 위치에 적용 -> center 업데이트
	glm::vec4 vector = glm::vec4(this->center, 1);
	vector = this->transMat * vector;
	this->center = glm::vec3(vector);
}

void Bullet::Update() {
	if (target != nullptr) {
		auto it = std::find(myMonsters.begin(), myMonsters.end(), this->target);
		if (it != myMonsters.end()) {
			if (CollisionWithTarget()) { // monster 와 충돌
				this->target->TakeDamage(this->atk);
				this->isDestroyed = true;
			}

			// 순서가 중요
			SetViewPoint(); // target 의 움직임에 따라 시선을 업데이트
			SetModelMat(); // 업데이트된 시선과 속도에 따라 변환 행렬 업데이트
			SetCenter(); // 업데이트된 행렬에 따라 위치값 업데이트
		}
		else {
			this->isDestroyed = true;
		}
	}
	else {
		// myBoss가 존재할 때만 충돌 검사 수행
		if (myBoss != nullptr) {
			if (CollisionWithBoss()) {
				myBoss->TakeDamage(this->atk);
				this->isDestroyed = true;
			}
			// ... (SetViewPoint 등 이동 로직) ...
			SetViewPoint();
			SetModelMat();
			SetCenter();
		}
		else {
			// 보스가 없는데 보스 타겟 탄환이면 그냥 파괴하거나 날아가게 둠
			this->isDestroyed = true;
		}
	}
}

glm::vec3 Bullet::GetCenter() {
	return this->center;
}

void Bullet::Draw(std::string camera) {
	glUseProgram(shaderProgramID);
	glBindVertexArray(VAO);

	//glUniform3f(uLightPosLoc, 0.0, 200.0, 100.0);
	//glUniform3f(uLightColorLoc, 1.0, 1.0, 1.0);
	glUniform3f(uLightPosLoc, lightPos.x, lightPos.y, lightPos.z);
	glUniform3f(uLightColorLoc, lightColor.x, lightColor.y, lightColor.z);

	glUniformMatrix4fv(uModelLoc, 1, GL_FALSE, glm::value_ptr(modelMat));
	glUniformMatrix4fv(uViewLoc, 1, GL_FALSE, glm::value_ptr(gViewMat));
	glUniformMatrix4fv(uProjLoc, 1, GL_FALSE, glm::value_ptr(gProjMat));

	glm::vec3 cameraPos = glm::vec3(0, 0, 0);
	if (camera == "main")
		cameraPos = myMainCamera->GetEye();

	glUniform3f(uViewPosLoc, cameraPos.x, cameraPos.y, cameraPos.z);
	glUniform3fv(uObjColorLoc, 1, glm::value_ptr(uColor));
	glUniform1f(uAlphaLoc, uAlpha);
	glDrawElements(GL_TRIANGLES, fCount * 3, GL_UNSIGNED_INT, (void*)(0));
	glBindVertexArray(0);
}

bool Bullet::GetDestroyed() {
	return this->isDestroyed;
}

bool Bullet::CollisionWithTarget() {
	// collision 구현
	float tr = this->target->GetBoundRadius(); // tr : target bound radius
	glm::vec3 tc = this->target->GetCenter(); // tc : target center
	glm::vec3 c = this->center; // c : this object center
	float distance =
		(c.x - tc.x) * (c.x - tc.x) +
		(c.y - tc.y) * (c.y - tc.y) +
		(c.z - tc.z) * (c.z - tc.z);
	if (distance <= (tr + this->boundRadius) * tr + this->boundRadius) {
		return true;
	}
	return false;
}

bool Bullet::CollisionWithBoss() {
	/*glm::mat4 targetModelMat = myBoss->GetModelMat();
	glm::mat4 inverseMat = glm::inverse(targetModelMat);
	glm::vec4 vec = inverseMat * glm::vec4(this->center, 1);
	glm::vec3 localCenter = glm::vec3(vec);
	glm::vec3 nearestPoint = glm::vec3(0, 0, 0);
	float bossSize = myBoss->GetSize();
	nearestPoint.x = glm::clamp(localCenter.x, -bossSize / 2.0f, bossSize / 2.0f);
	nearestPoint.y = glm::clamp(localCenter.y, -bossSize / 2.0f, bossSize / 2.0f);
	nearestPoint.z = glm::clamp(localCenter.z, -bossSize / 2.0f, bossSize / 2.0f);

	float distance =
		(nearestPoint.x - localCenter.x) * (nearestPoint.x - localCenter.x) +
		(nearestPoint.y - localCenter.y) * (nearestPoint.y - localCenter.y) +
		(nearestPoint.z - localCenter.z) * (nearestPoint.z - localCenter.z);

	if (distance <= this->boundRadius * this->boundRadius) {

		return true;
	}
	return false;*/
	float targetSize = myBoss->GetSize();
	glm::vec3 targetCenter = myBoss->GetCenter();
	float currDistance =
		(targetCenter.x - this->center.x) * (targetCenter.x - this->center.x) +
		(targetCenter.y - this->center.y) * (targetCenter.y - this->center.y) +
		(targetCenter.z - this->center.z) * (targetCenter.z - this->center.z);
	float dis = (this->boundRadius + targetSize / 2.0f) * (this->boundRadius + targetSize / 2.0f);
	if (currDistance <= dis) {
		return true;
	}
	return false;
}