#pragma once

#include <iostream>
#include <vector>
#include <gl/glew.h>
#include <gl/freeglut.h>
#include <gl/glm/glm.hpp>

struct Vertex {
	float x, y, z;
};

struct Face {
	unsigned int v1, v2, v3;
	unsigned int vn1, vn2, vn3;  // 노말 인덱스 추가
};

struct Model {
	Vertex* vertices;
	size_t vertex_count;
	Face* faces;
	size_t face_count;
	Vertex* normals;
	size_t normal_count;  // 노말 개수 추가
};

// [11/24] 모델 재질색 1구간: 인덱스 버퍼의 [first, first + count) 를 color 로 그린다
//   "이름.obj" 옆의 "이름.materials.json" 에서 읽는다 (LoadMaterialRanges). 파일이 없으면 기존 단색
struct MaterialRange {
	GLint     first = 0;     // 인덱스 버퍼 시작 위치 (면 번호 × 3)
	GLsizei   count = 0;     // 인덱스 개수 (면 수 × 3)
	glm::vec3 color{ 1.0f };
};

// [최적화] 렌더링용 구조체
struct RenderChunk {
	float x, z;      // 중심 좌표
	float w, d;      // 가로(Width), 세로(Depth) 크기
	int height;      // 층수
};