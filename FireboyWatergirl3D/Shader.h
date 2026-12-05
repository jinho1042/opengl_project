#pragma once
#include <GL/glew.h>
#include <gl/glm/glm.hpp>

// 셰이더 프로그램 하나를 담는 클래스
// 사용법: shader.load("shaders/vertex.glsl", "shaders/fragment.glsl");
//         shader.use();  shader.setMat4("model", m);
class Shader
{
public:
    GLuint id = 0;

    bool load(const char* vertexPath, const char* fragmentPath);   // 파일 읽기 + 컴파일 + 링크
    void use() const;

    // 셰이더의 uniform 변수에 값 보내기
    void setMat4(const char* name, const glm::mat4& value) const;
    void setVec2(const char* name, const glm::vec2& value) const;
    void setVec3(const char* name, const glm::vec3& value) const;
    void setFloat(const char* name, float value) const;
    void setInt(const char* name, int value) const;
};
