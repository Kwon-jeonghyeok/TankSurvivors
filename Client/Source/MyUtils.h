#pragma once

#include <cstdint>
#include <vector>
#include <gl/glew.h>
#include <gl/freeglut.h>

struct Model;
struct Vertex;
struct Face;

class LocalMonster;
class Ice;
class Bullet;
class Tank;

void read_newline(char* str);
void read_obj_file(const char* filename, Model* model);
void print_model_info(const Model* model);
void InitBuffers(GLuint& VAO, GLuint& VBO_pos, GLuint& VBO_nol, GLuint& EBO,
    Vertex* vData, Vertex* vNormal, Face* fData, size_t vCount, size_t fCount, size_t nCount);

// [11/24] 모델 재질색 (선정팩 모델이 가진 부품별 색)
//   objFile 이 "tank_top.obj" 이면 "tank_top.materials.json" 을 읽어 구간별 색을 out 에 채운다
//   파일이 없거나 구간이 인덱스 범위(totalIndexCount)를 벗어나면 false → 호출한 쪽은 기존 단색으로 그린다
struct MaterialRange;
bool LoadMaterialRanges(const char* objFile, GLsizei totalIndexCount, std::vector<MaterialRange>& out);
// VAO 가 바인드된 상태에서 구간마다 objectColor 를 바꿔 그린다
void DrawMaterialRanges(const std::vector<MaterialRange>& ranges, GLint objColorLoc);

char* filetobuf(const char* file);
void make_vertexShaders();
void make_fragmentShaders();
GLuint make_shaderProgram();

void SetProjMatMain(); // set projection matrix for main screen

void CreateTank();
Tank* CreateTankObject(bool ownsCamera);   // 탱크 모델 4개를 읽어 새 Tank 생성 (ownsCamera: 내 탱크만 true)
void CreateMonster(glm::vec3 initLoc, bool isThrown);
void CreateBoss();
void CreateStage(glm::vec3 initLoc);



GLuint LoadBitmapTexture(const char* imagepath);
GLuint CreateColorCubemap(int r, int g, int b);
std::string LoadShaderSource(const char* filename);
GLuint CreateShaderProgram(const char* vsFile, const char* fsFile);
void SetupObjects();
void BuildRenderList();
void BuildTerrainMesh();   // [11/17] renderList → 정점 버퍼 하나 (지형을 그리기 명령 1번으로)
void InitMap(std::uint32_t seed);
bool IsValidIndex(int x, int z);
float GetTerrainHeight(float x, float z);
void Init();
bool CheckCollision(float targetX, float targetZ, float footY, float size_w, float size_d);

template<typename T>
void RemoveDestroyed(std::vector<T*>& myVec) {
    for (auto it = myVec.begin(); it != myVec.end();) {
        if ((*it)->GetDestroyed()) {
            delete* it;
            it = myVec.erase(it);
        }
        else {
            it++;
        }
    }
}

bool AllAssembled();

void ResetGame();

// 몬스터 스폰 관리 함수
void ManageMonsterSpawning();
glm::vec3 GetRandomSpawnPos();