#pragma once

#include <cstddef>
#include <memory>
#include <string>
#include <vector>
#include <gl/glew.h>
#include <gl/freeglut.h>

struct Model;
struct Vertex;
struct Face;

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
// 컴파일한 셰이더 핸들을 반환하며 실패 시 0을 반환한다.
GLuint make_vertexShaders();
GLuint make_fragmentShaders();
// 두 셰이더는 링크 후 해제한다. 반환된 프로그램은 호출자가 해제한다.
GLuint make_shaderProgram(GLuint vertexShader, GLuint fragmentShader);

std::unique_ptr<Tank> CreateTankObject(GLuint shaderProgram); // 호출자에게 탱크 소유권을 넘긴다.



GLuint LoadBitmapTexture(const char* imagepath);
GLuint CreateColorCubemap(int r, int g, int b);
std::string LoadShaderSource(const char* filename);
GLuint CreateShaderProgram(const char* vsFile, const char* fsFile);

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
