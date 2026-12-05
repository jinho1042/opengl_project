#include "Texture.h"
#include <iostream>

// stb_image는 헤더 하나짜리 라이브러리
// 이 define은 프로젝트 전체에서 딱 한 .cpp 파일에만 있어야 함 (여기)
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

GLuint loadTexture(const char* path)
{
    // 이미지 파일은 위쪽 줄부터 저장되지만 OpenGL 텍스처 좌표는 아래가 0
    // → 뒤집어서 읽어야 텍스처가 거꾸로 안 나옴
    stbi_set_flip_vertically_on_load(true);

    int width, height, channels;
    unsigned char* data = stbi_load(path, &width, &height, &channels, 0);
    if (!data) {
        std::cout << "[Texture] 이미지를 읽을 수 없음: " << path << "\n";
        return 0;
    }

    GLenum format = GL_RGB;
    if (channels == 4) format = GL_RGBA;
    else if (channels == 1) format = GL_RED;

    GLuint id;
    glGenTextures(1, &id);
    glBindTexture(GL_TEXTURE_2D, id);

    // 너비가 4의 배수가 아닌 RGB 이미지도 깨지지 않게
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, format, width, height, 0, format, GL_UNSIGNED_BYTE, data);
    glGenerateMipmap(GL_TEXTURE_2D);   // 멀리 있는 면이 지글거리지 않게 작은 버전도 만들어 둠

    // 텍스처 좌표가 1을 넘으면 반복 (큰 바닥에 타일처럼 깔기)
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    stbi_image_free(data);
    glBindTexture(GL_TEXTURE_2D, 0);
    return id;
}
