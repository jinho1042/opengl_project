#define _USE_MATH_DEFINES
#include <GL/glew.h>                       // glfw보다 먼저!
#include <GL/glfw3.h>
#include <gl/glm/glm.hpp>
#include <iostream>

#include "Camera.h"
#include "Character.h"
#include "Level.h"
#include "Scene.h"
#include "GameState.h"

// ---------------------------------------------------------------
// 화면 왼쪽 = 파이어보이 카메라, 오른쪽 = 워터걸 카메라
// 조작: 파이어보이 = W/S 앞뒤, A/D 회전, Space 점프
//       워터걸     = ↑/↓ 앞뒤, ←/→ 회전, 오른쪽 Shift 점프
// 맵 물체(바닥, 벽, 상자, 블록, 발판, 레버, 스위치)는 Level.h / Level.cpp
// 그리기(셰이더, 텍스처, 조명, 웅덩이, 출구, 화면)는 Scene.h / Scene.cpp
// 게임 상태(시작/플레이/게임오버/클리어), 웅덩이·출구 판정은 GameState.h / GameState.cpp
//   Enter: 시작 / 다음 스테이지,  R: 게임 오버 후 다시 시작,  ESC: 종료
//   레버: 파이어보이 E, 워터걸 / (몸으로 밀어도 됨)
// ---------------------------------------------------------------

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

    // 셰이더, 큐브, 텍스처 준비 (Scene.cpp)
    if (!initScene())
        return -1;

    Character fireboy;
    Character watergirl;
    Level level;   // 스테이지 배치는 Stages.cpp (resetStage()가 채움)

    // 게임 상태: 시작 화면에서 출발. 캐릭터 위치, 맵, 웅덩이, 출구는 resetStage()가 채움
    Game game;
    game.resetStage(fireboy, watergirl, level);

    Camera fireCam;    // 왼쪽 화면
    Camera waterCam;   // 오른쪽 화면

    float lastTime = (float)glfwGetTime();

    // "이번 프레임에 새로 눌렸는지" 확인용 (꾹 누르고 있어도 한 번만 처리되게)
    bool prevEnter = false, prevR = false, prevFireUse = false, prevWaterUse = false;

    while (!glfwWindowShouldClose(window)) {
        if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
            glfwSetWindowShouldClose(window, true);

        // 프레임 사이 시간 (컴퓨터 속도와 상관없이 같은 속도로 움직이게)
        float now = (float)glfwGetTime();
        float deltaTime = now - lastTime;
        lastTime = now;
        // 창을 끌거나 멈췄다가 돌아오면 deltaTime이 너무 커져서 순간이동하므로 제한
        if (deltaTime > 0.05f) deltaTime = 0.05f;

        auto pressed = [window](int key) { return glfwGetKey(window, key) == GLFW_PRESS; };

        bool enterDown = pressed(GLFW_KEY_ENTER) || pressed(GLFW_KEY_KP_ENTER);
        bool rDown = pressed(GLFW_KEY_R);
        bool enterHit = enterDown && !prevEnter;
        bool rHit = rDown && !prevR;
        prevEnter = enterDown;
        prevR = rDown;

        // ---------------- 상태별 처리 ----------------
        switch (game.mode) {
        case GameMode::Title:      // 시작 화면: Enter로 시작
            if (enterHit) game.mode = GameMode::Playing;
            break;

        case GameMode::Playing:
            // 키 입력 → 캐릭터 이동 / 점프
            fireboy.move(pressed(GLFW_KEY_W), pressed(GLFW_KEY_S),
                         pressed(GLFW_KEY_A), pressed(GLFW_KEY_D),
                         pressed(GLFW_KEY_SPACE), deltaTime, level, watergirl);
            watergirl.move(pressed(GLFW_KEY_UP), pressed(GLFW_KEY_DOWN),
                           pressed(GLFW_KEY_LEFT), pressed(GLFW_KEY_RIGHT),
                           pressed(GLFW_KEY_RIGHT_SHIFT), deltaTime, level, fireboy);

            // 레버 켜고 끄기: 파이어보이 E, 워터걸 / (슬래시, 오른쪽 Shift 옆)
            {
                bool fireUse = pressed(GLFW_KEY_E);
                bool waterUse = pressed(GLFW_KEY_SLASH) || pressed(GLFW_KEY_RIGHT_CONTROL) || pressed(GLFW_KEY_KP_0);
                if (fireUse && !prevFireUse)   level.toggleNearestLever(fireboy.position);
                if (waterUse && !prevWaterUse) level.toggleNearestLever(watergirl.position);
                prevFireUse = fireUse;
                prevWaterUse = waterUse;
            }

            // 레버 / 스위치 → 발판 이동 → 상자 중력
            level.update(deltaTime, fireboy, watergirl);

            // 웅덩이에 빠졌는지, 둘 다 출구에 왔는지
            game.update(fireboy, watergirl);
            if (game.bannerTime > 0.0f) game.bannerTime -= deltaTime;   // "STAGE n" 안내 시간
            break;

        case GameMode::GameOver:   // 게임 오버: R로 처음부터
            if (rHit) {
                game.resetStage(fireboy, watergirl, level);
                game.mode = GameMode::Playing;
            }
            break;

        case GameMode::Clear:      // 클리어: Enter로 다음 스테이지, 마지막이면 종료
            if (enterHit) {
                if (game.stage >= Game::LAST_STAGE) {
                    glfwSetWindowShouldClose(window, true);
                } else {
                    game.stage++;
                    game.resetStage(fireboy, watergirl, level);
                    game.mode = GameMode::Playing;
                }
            }
            break;
        }

        // 플레이 중이 아니면 팔다리 흔들림을 멈춤 (게임 오버 순간 걷던 자세 그대로 계속 걷지 않게)
        if (game.mode != GameMode::Playing)
            fireboy.isMoving = watergirl.isMoving = false;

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
        drawScene(fireCam, aspect, fireboy, watergirl, level, game, now);

        // 오른쪽 절반: 워터걸 시점
        glViewport(halfWidth, 0, width - halfWidth, height);
        drawScene(waterCam, aspect, fireboy, watergirl, level, game, now);

        // 시작 / 게임 오버 / 클리어 화면을 화면 전체에 덮어 그림
        glViewport(0, 0, width, height);
        drawOverlay(game);

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    glfwTerminate();
    return 0;
}
