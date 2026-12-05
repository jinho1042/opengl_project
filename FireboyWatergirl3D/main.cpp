#define _USE_MATH_DEFINES
#include <GL/glew.h>                       // glfw보다 먼저!
#include <GL/glfw3.h>
#include <gl/glm/glm.hpp>
#include <gl/glm/gtc/matrix_transform.hpp>
#include <iostream>

#include "Shader.h"
#include "Mesh.h"
#include "Camera.h"
#include "Character.h"
#include "Level.h"

// ---------------------------------------------------------------
// 2단계: 바닥 + 파이어보이 + 워터걸 (계층 모델)
// 화면 왼쪽 = 파이어보이 카메라, 오른쪽 = 워터걸 카메라
// 조작: 파이어보이 = W/S 앞뒤, A/D 회전, Space 점프
//       워터걸     = ↑/↓ 앞뒤, ←/→ 회전, 오른쪽 Shift 점프
// 맵 물체(상자, 블록, 발판, 레버, 스위치)는 Level.h / Level.cpp
// ---------------------------------------------------------------

Shader gShader;
Mesh   gCube;

glm::vec3 gLightPos(3.0f, 8.0f, -4.0f);

// 큐브 하나 그리기: 위치, 크기, 회전(y축, 라디안), 색
void drawBox(const glm::vec3& pos, const glm::vec3& size, float rotY, const glm::vec3& color)
{
    glm::mat4 model(1.0f);
    model = glm::translate(model, pos);
    model = glm::rotate(model, rotY, glm::vec3(0.0f, 1.0f, 0.0f));
    model = glm::scale(model, size);

    gShader.setMat4("model", model);
    gShader.setVec3("objectColor", color);
    gCube.draw();
}

// 장면 전체 그리기 (화면 반쪽마다 한 번씩 호출됨)
void drawScene(const Camera& cam, float aspect, const Character& fireboy, const Character& watergirl, const Level& level)
{
    gShader.use();
    gShader.setMat4("view", cam.viewMatrix());
    gShader.setMat4("projection", cam.projectionMatrix(aspect));
    gShader.setVec3("viewPos", cam.eyePosition());
    gShader.setVec3("lightPos", gLightPos);
    gShader.setVec3("lightColor", glm::vec3(1.0f, 1.0f, 1.0f));

    // 캐릭터 (두 화면 모두 두 캐릭터를 다 그림 - 서로 보여야 하니까)
    fireboy.draw(gShader, gCube);
    watergirl.draw(gShader, gCube);
    // 용암 웅덩이 자리 (주황, 납작)
    drawBox(glm::vec3(-2.0f, 0.01f, 4.0f), glm::vec3(3.0f, 0.05f, 2.0f), 0.0f, glm::vec3(1.0f, 0.4f, 0.0f));
    // 물 웅덩이 자리 (하늘색, 납작)
    drawBox(glm::vec3(2.0f, 0.01f, 4.0f), glm::vec3(3.0f, 0.05f, 2.0f), 0.0f, glm::vec3(0.2f, 0.6f, 1.0f));
    // 바닥, 벽, 상자, 블록, 발판, 레버, 스위치
    level.draw(gShader, gCube);
}

int main()
{
    if (!glfwInit()) {
        std::cout << "GLFW 초기화 실패\n";
        return -1;
    }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_MAXIMIZED, GLFW_TRUE);   // 창 모드 그대로, 화면에 꽉 차게 최대화해서 시작

    GLFWwindow* window = glfwCreateWindow(1280, 720, "Fireboy & Watergirl 3D", NULL, NULL);
    if (!window) {
        std::cout << "창 만들기 실패\n";
        glfwTerminate();
        return -1;
    }
    glfwMakeContextCurrent(window);

    glewExperimental = GL_TRUE;
    if (glewInit() != GLEW_OK) {
        std::cout << "GLEW 초기화 실패\n";
        return -1;
    }

    glEnable(GL_DEPTH_TEST);   // 가까운 물체가 먼 물체를 가리도록

    // 셰이더 경로는 프로젝트 폴더(.vcxproj 있는 곳) 기준
    if (!gShader.load("shaders/vertex.glsl", "shaders/fragment.glsl")) {
        std::cout << "셰이더 로드 실패 - shaders 폴더 위치를 확인하세요\n";
        return -1;
    }
    gCube = createCube();

    Character fireboy;
    fireboy.type = CharacterType::Fire;
    fireboy.position = glm::vec3(-2.0f, 0.0f, 0.0f);

    Character watergirl;
    watergirl.type = CharacterType::Water;
    watergirl.position = glm::vec3(2.0f, 0.0f, 0.0f);

    Level level;
    level.buildTestLevel();   // 테스트용: 바닥 + 바깥 벽, 상자 1, 높은 턱 1, 노란 레버 → 노란 가로 발판, 보라 스위치 2 → 보라 엘리베이터

    Camera fireCam;    // 왼쪽 화면
    Camera waterCam;   // 오른쪽 화면

    float lastTime = (float)glfwGetTime();

    while (!glfwWindowShouldClose(window)) {
        if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
            glfwSetWindowShouldClose(window, true);

        // 프레임 사이 시간 (컴퓨터 속도와 상관없이 같은 속도로 움직이게)
        float now = (float)glfwGetTime();
        float deltaTime = now - lastTime;
        lastTime = now;
        // 창을 끌거나 멈췄다가 돌아오면 deltaTime이 너무 커져서 순간이동하므로 제한
        if (deltaTime > 0.05f) deltaTime = 0.05f;

        // 키 입력 → 캐릭터 이동 / 점프
        auto pressed = [window](int key) { return glfwGetKey(window, key) == GLFW_PRESS; };
        fireboy.move(pressed(GLFW_KEY_W), pressed(GLFW_KEY_S),
                     pressed(GLFW_KEY_A), pressed(GLFW_KEY_D),
                     pressed(GLFW_KEY_SPACE), deltaTime, level, watergirl);
        watergirl.move(pressed(GLFW_KEY_UP), pressed(GLFW_KEY_DOWN),
                       pressed(GLFW_KEY_LEFT), pressed(GLFW_KEY_RIGHT),
                       pressed(GLFW_KEY_RIGHT_SHIFT), deltaTime, level, fireboy);

        // 레버 / 스위치 → 발판 이동 → 상자 중력
        level.update(deltaTime, fireboy, watergirl);

        fireboy.update(deltaTime);
        watergirl.update(deltaTime);

        // 카메라가 각 캐릭터를 따라감 + 벽이 사이에 있으면 벽 앞으로 당김
        std::vector<AABB> cameraWalls = level.cameraBlockers();
        fireCam.follow(fireboy.position, fireboy.yaw);
        fireCam.avoidWalls(cameraWalls);
        waterCam.follow(watergirl.position, watergirl.yaw);
        waterCam.avoidWalls(cameraWalls);

        // 창 크기가 바뀌어도 맞도록 매 프레임 크기를 받아옴
        int width, height;
        glfwGetFramebufferSize(window, &width, &height);
        if (width == 0 || height == 0) {   // 창 최소화 상태
            glfwPollEvents();
            continue;
        }
        int halfWidth = width / 2;
        float aspect = (float)halfWidth / (float)height;   // 절반 너비 기준! (안 그러면 늘어나 보임)

        // 화면 전체 지우기
        glViewport(0, 0, width, height);
        glClearColor(0.08f, 0.06f, 0.05f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        // 왼쪽 절반: 파이어보이 시점
        glViewport(0, 0, halfWidth, height);
        drawScene(fireCam, aspect, fireboy, watergirl, level);

        // 오른쪽 절반: 워터걸 시점
        glViewport(halfWidth, 0, width - halfWidth, height);
        drawScene(waterCam, aspect, fireboy, watergirl, level);

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    glfwTerminate();
    return 0;
}
