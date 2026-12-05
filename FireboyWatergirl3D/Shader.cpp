#include "Shader.h"
#include <gl/glm/gtc/type_ptr.hpp>
#include <fstream>
#include <sstream>
#include <string>
#include <iostream>

// 파일 전체를 문자열로 읽기
static std::string readFile(const char* path)
{
    std::ifstream file(path);
    if (!file.is_open()) {
        std::cout << "[Shader] 파일을 열 수 없음: " << path << "\n";
        return "";
    }
    std::stringstream ss;
    ss << file.rdbuf();
    return ss.str();
}

// 셰이더 하나(정점 또는 프래그먼트) 컴파일
static GLuint compile(GLenum type, const std::string& source, const char* path)
{
    GLuint shader = glCreateShader(type);
    const char* src = source.c_str();
    glShaderSource(shader, 1, &src, NULL);
    glCompileShader(shader);

    GLint ok;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[1024];
        glGetShaderInfoLog(shader, 1024, NULL, log);
        std::cout << "[Shader] 컴파일 에러 (" << path << ")\n" << log << "\n";
    }
    return shader;
}

bool Shader::load(const char* vertexPath, const char* fragmentPath)
{
    std::string vsSource = readFile(vertexPath);
    std::string fsSource = readFile(fragmentPath);
    if (vsSource.empty() || fsSource.empty()) return false;

    GLuint vs = compile(GL_VERTEX_SHADER, vsSource, vertexPath);
    GLuint fs = compile(GL_FRAGMENT_SHADER, fsSource, fragmentPath);

    id = glCreateProgram();
    glAttachShader(id, vs);
    glAttachShader(id, fs);
    glLinkProgram(id);

    GLint ok;
    glGetProgramiv(id, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[1024];
        glGetProgramInfoLog(id, 1024, NULL, log);
        std::cout << "[Shader] 링크 에러\n" << log << "\n";
    }

    // 프로그램에 붙였으니 개별 셰이더는 지워도 됨
    glDeleteShader(vs);
    glDeleteShader(fs);
    return ok == GL_TRUE;
}

void Shader::use() const
{
    glUseProgram(id);
}

void Shader::setMat4(const char* name, const glm::mat4& value) const
{
    glUniformMatrix4fv(glGetUniformLocation(id, name), 1, GL_FALSE, glm::value_ptr(value));
}

void Shader::setVec2(const char* name, const glm::vec2& value) const
{
    glUniform2fv(glGetUniformLocation(id, name), 1, glm::value_ptr(value));
}

void Shader::setVec3(const char* name, const glm::vec3& value) const
{
    glUniform3fv(glGetUniformLocation(id, name), 1, glm::value_ptr(value));
}

void Shader::setFloat(const char* name, float value) const
{
    glUniform1f(glGetUniformLocation(id, name), value);
}

void Shader::setInt(const char* name, int value) const
{
    glUniform1i(glGetUniformLocation(id, name), value);
}
