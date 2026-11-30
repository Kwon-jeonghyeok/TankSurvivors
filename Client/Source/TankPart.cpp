#include <iostream>
#include <vector>
#include <gl/glew.h>
#include <gl/freeglut.h>
#include <gl/freeglut_ext.h>
#include <gl/glm/glm.hpp>
#include <gl/glm/ext.hpp>
#include <gl/glm/gtc/matrix_transform.hpp>
#include "TankPart.h"
#include "MyUtils.h"
#include "MyStruct.h"
#include "CameraMain.h"
#include <cmath>				//[11/21]TankPart::SetStaredColor()

TankPart::TankPart(Model* model, std::string name, GLuint shaderProgram)
    : VAO(0), VBO_pos(0), VBO_nol(0), EBO(0), m_shaderProgram(shaderProgram)
{
	this->model = model;
	this->vCount = model->vertex_count, this->fCount = model->face_count;
	//this->modelMat = glm::mat4(1.0);
	this->modelMat = glm::scale(glm::mat4(1.0), glm::vec3(0.1f, 0.1f, 0.1f));
	this->uColor = glm::vec3(0.0f, 0.0f, 0.0f);
	this->uAlpha = 1.0f;
	this->uLightColorLoc = 0, this->uLightPosLoc = 0, this->uViewPosLoc = 0, this->uObjColorLoc = 0;
	this->uProjLoc = 0, this->uViewLoc = 0, this->uModelLoc = 0;
	this->name = name;
	this->pChild = nullptr;
	// 노말 데이터가 있는지 확인
	if (model->normals == nullptr) {
		std::cerr << "ERROR: Model normals are not loaded!" << std::endl;
		return;
	}

	InitBuffers(VAO, VBO_pos, VBO_nol, EBO, model->vertices, model->normals,
		model->faces, vCount, fCount, model->normal_count);  // normal_count 추가
	// [11/24] 모델이 가진 부품별 색 (CreateTankObject 가 읽는 "tank_<name>.obj" 와 같은 이름의 재질 파일)
	LoadMaterialRanges(("tank_" + name + ".obj").c_str(), static_cast<GLsizei>(fCount * 3), m_materials);
	SetColor();

	glUseProgram(m_shaderProgram);

	this->uLightPosLoc = glGetUniformLocation(m_shaderProgram, "lightPos");
	this->uLightColorLoc = glGetUniformLocation(m_shaderProgram, "lightColor");


	this->uModelLoc = glGetUniformLocation(m_shaderProgram, "model");
	this->uViewLoc = glGetUniformLocation(m_shaderProgram, "view");
	this->uProjLoc = glGetUniformLocation(m_shaderProgram, "projection");

	this->uViewPosLoc = glGetUniformLocation(m_shaderProgram, "viewPos");
	this->uObjColorLoc = glGetUniformLocation(m_shaderProgram, "objectColor");

	this->uAlphaLoc = glGetUniformLocation(m_shaderProgram, "alpha");
}
TankPart::~TankPart() {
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

void TankPart::SetColor() {
	this->m_tintOverride = false;               // [11/24] 평소: 모델 재질색 (아래 uColor 는 재질 파일이 없을 때만 쓰임)
	if (name == "bottom") 
		this->uColor = glm::vec3(0.2f, 0.2f, 0.2f);
	else if (name == "mid") 
		this->uColor = glm::vec3(0.3f, 0.4f, 0.3f);
	else if (name == "top") 
		this->uColor = glm::vec3(0.4f, 0.6f, 0.4f);
	else if (name == "barrel") 
		this->uColor = glm::vec3(0.5f, 0.7f, 0.5f);
	else 
		std::cout << "error: wrong name" << std::endl;
}

void TankPart::SetFrozenColor() {
	this->m_tintOverride = true;                // [11/24] 얼음 효과: 탱크 전체를 한 색으로
	if (name == "bottom")
		this->uColor = glm::vec3(0.1f, 0.1f, 0.3f);
	else if (name == "mid")
		this->uColor = glm::vec3(0.2f, 0.3f, 0.5f);
	else if (name == "top")
		this->uColor = glm::vec3(0.3f, 0.4f, 0.7f);
	else if (name == "barrel")
		this->uColor = glm::vec3(0.4f, 0.5f, 0.9f);
}

// [11/24] 사망한 탱크: 재질색 대신 그을린 어두운 색 (부품마다 조금씩 달라 형태는 보이게)
void TankPart::SetWreckColor() {
	this->m_tintOverride = true;
	if (name == "bottom")
		this->uColor = glm::vec3(0.06f, 0.06f, 0.06f);
	else if (name == "mid")
		this->uColor = glm::vec3(0.10f, 0.09f, 0.08f);
	else if (name == "top")
		this->uColor = glm::vec3(0.14f, 0.12f, 0.10f);
	else if (name == "barrel")
		this->uColor = glm::vec3(0.18f, 0.15f, 0.12f);
}

void TankPart::SetStaredColor(float slider) {
	this->m_tintOverride = true;                // [11/24] 별(무적) 효과: 탱크 전체를 한 색으로
	if (name == "bottom")
		this->uColor = glm::vec3(0.1f + fmodf(slider, 1.0) * 0.9, 0.1f + fmodf(slider+0.33, 1.0) * 0.9, 0.3f + fmodf(slider + 0.66, 1.0) * 0.7);
	else if (name == "mid")
		this->uColor = glm::vec3(0.2f + fmodf(slider, 1.0) * 0.8, 0.3f + fmodf(slider + 0.33, 1.0) * 0.7, 0.5f + fmodf(slider + 0.66, 1.0) * 0.5);
	else if (name == "top")
		this->uColor = glm::vec3(0.3f + fmodf(slider, 1.0) * 0.7, 0.4f + fmodf(slider + 0.33, 1.0) * 0.6, 0.7f + fmodf(slider + 0.66, 1.0) * 0.3);
	else if (name == "barrel")
		this->uColor = glm::vec3(0.4f + fmodf(slider, 1.0) * 0.6, 0.5f + fmodf(slider + 0.33, 1.0) * 0.5, 0.9f + fmodf(slider + 0.66, 1.0) * 0.1);
}

void TankPart::SetModelMat(glm::mat4 m) { // recursion
	this->modelMat = m * this->modelMat;
	if (this->pChild == nullptr) return;
	this->pChild->SetModelMat(m);
}
void TankPart::ResetModelMat() {
	this->modelMat = glm::scale(glm::mat4(1.0), glm::vec3(0.1f, 0.1f, 0.1f));
}

void TankPart::DrawPart(const CameraMain& camera,
        const glm::vec3& lightPos, const glm::vec3& lightColor)
{ // recursion
	glUseProgram(m_shaderProgram);
	glBindVertexArray(VAO);

	//glUniform3f(uLightPosLoc, 0.0, 200.0, 100.0);
	//glUniform3f(uLightColorLoc, 1.0, 1.0, 1.0);
	glUniform3f(uLightPosLoc, lightPos.x, lightPos.y, lightPos.z);
	glUniform3f(uLightColorLoc, lightColor.x, lightColor.y, lightColor.z);

	glUniformMatrix4fv(uModelLoc, 1, GL_FALSE, glm::value_ptr(modelMat));
	glUniformMatrix4fv(uViewLoc, 1, GL_FALSE, glm::value_ptr(camera.GetViewMatrix()));
	glUniformMatrix4fv(uProjLoc, 1, GL_FALSE, glm::value_ptr(camera.GetProjectionMatrix()));

	const glm::vec3& cameraPos = camera.GetEye();
	
	glUniform3f(uViewPosLoc, cameraPos.x, cameraPos.y, cameraPos.z);
	glUniform1f(uAlphaLoc, uAlpha);
	if (!m_tintOverride && !m_materials.empty()) {
		DrawMaterialRanges(m_materials, uObjColorLoc);   // [11/24] 모델 재질색
	}
	else {
		glUniform3fv(uObjColorLoc, 1, glm::value_ptr(uColor));
		glDrawElements(GL_TRIANGLES, fCount * 3, GL_UNSIGNED_INT, (void*)(0));
	}
	glBindVertexArray(0);

	// recursion
	if (this->pChild == nullptr) return;
	this->pChild->DrawPart(camera, lightPos, lightColor);
}

void TankPart::SetChild(TankPart* child) {
	this->pChild = child;
}