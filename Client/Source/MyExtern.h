#pragma once

#include <iostream>
#include <vector>
#include <gl/glew.h>
#include <gl/freeglut.h>
#include <gl/glm/glm.hpp>


class Bullet;
class LocalMonster;
class Tank;
class LocalBoss;
class Stage;
class Ice;
class CameraMain;

extern bool gIsRunning;

extern GLuint vertexShader;
extern GLuint fragmentShader;
extern GLuint shaderProgramID;

extern int minimap_size;

extern glm::mat4 gViewMat;
extern glm::mat4 gProjMat;

extern float gTankSize_width;
extern float gTankSize_height;
extern float gTankSize_depth;

//extern float gravity;

extern Tank* myTank;
extern std::vector<LocalMonster*> myMonsters;
extern std::vector<Bullet*> myBullets;
extern LocalBoss* myBoss;
extern Stage* myStage;
extern std::vector<Ice*> myIces;
extern CameraMain* myMainCamera;



struct RenderChunk;

// --- 전역 변수 ---
extern unsigned int SCR_WIDTH;
extern unsigned int SCR_HEIGHT;

// 맵 설정 (1000 x 1000)
extern const int MAP_SIZE;
extern const float BLOCK_SIZE;
extern int mapHeight[1000][1000]; // 물리 충돌용 맵 데이터

extern std::vector<RenderChunk> renderList;

extern glm::vec3 objectPos;
extern float objectSpeed;
extern float playerSize;

// 물리
//extern float verticalVelocity;
//extern float gravity;
//extern float jumpForce;
//extern bool isGrounded;
//extern bool keyState[256];

// 카메라
extern glm::vec3 cameraTarget;
extern float cameraDistance;
extern float yaw;
extern float pitch;

extern float lastX;
extern float lastY;
extern bool firstMouse;
extern float gDeltaTime;
extern float lastFrame;

// OpenGL 자원
extern GLuint mainShader, skyboxShader;
extern GLuint grassTexture, boxTexture, skyboxTexture;
extern GLuint cubeVAO, cubeVBO, skyboxVAO, skyboxVBO;
extern GLuint terrainVAO, terrainVBO;      // [11/17] 합친 지형 메시 (MyUtils.cpp BuildTerrainMesh)
extern GLsizei terrainVertexCount;

// 조명
extern glm::vec3 lightPos;
extern glm::vec3 lightColor;


extern bool gAssembleTime;
extern bool gAssembleActive;
extern int gAssembleCount;

extern float gStageStart;
extern float gStageDuration;

//TODO: 삭제
// [UI 시스템 추가]
//enum GameState {
//    STATE_TITLE,
//    STATE_PLAY,
//    STATE_FAILURE,
//    STATE_CLEAR
//};


//TODO: 삭제
//extern int currentScene;       // 현재 게임 상태
extern float gameStartTime;    // 게임이 실제로 시작된 시간 (타이틀에서 보낸 시간 제외)
extern GLuint titleTexture;    // 타이틀 화면 이미지
extern GLuint failTexture;
extern GLuint clearTexture;
extern GLuint lobbyTexture;     // [11/27] 로비 배경 (시안 02_lobby)
extern GLuint uIconTexture;		//증강 아이콘들

extern const int MAX_MONSTERS;
extern const float SPAWN_RADIUS_MIN;
extern const float SPAWN_RADIUS_MAX;
extern const int SPAWN_CHANCE;
extern const float boss_time;