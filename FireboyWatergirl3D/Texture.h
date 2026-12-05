#pragma once
#include <GL/glew.h>

// 이미지 파일(png, jpg)을 읽어서 OpenGL 텍스처를 만든다
// 실패하면 0을 돌려주고 콘솔에 이유를 출력
// 경로는 프로젝트 폴더(.vcxproj 있는 곳) 기준. 예: loadTexture("textures/lava.png")
GLuint loadTexture(const char* path);
