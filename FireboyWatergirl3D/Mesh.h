#pragma once
#include <GL/glew.h>

// GPU에 올라간 도형 하나 (VAO + VBO)
// 정점 하나 = 위치(3) + 법선(3) + 텍스처 좌표(2) = float 8개
//   location 0: 위치, location 1: 법선, location 2: 텍스처 좌표
struct Mesh
{
    GLuint vao = 0;
    GLuint vbo = 0;
    int vertexCount = 0;

    void draw() const;
};

// 가운데가 원점이고 한 변의 길이가 1인 큐브
// 크기는 모델 행렬의 scale로 조절 (예: 바닥 = scale(20, 0.2, 20))
Mesh createCube();

// 가운데가 원점이고 한 변이 1인 사각형 하나 (z = 0 평면, +z를 바라봄)
// 시작/게임오버/클리어 화면처럼 화면 전체에 그림 한 장을 띄울 때 사용
Mesh createQuad();
