#pragma once
#include <gl/glm/glm.hpp>

struct Camera;
struct Character;
struct Level;
struct Game;

// 장면 그리기 담당 (셰이더, 텍스처, 조명, 웅덩이, 출구, 시작/게임오버/클리어 화면)   (송진호)
// main.cpp는 initScene() 한 번, drawScene()을 화면 반쪽마다 한 번,
// 마지막에 drawOverlay()를 화면 전체에 한 번 부르기만 하면 됨

bool initScene();   // glewInit() 다음에 한 번 호출. 실패하면 false

void drawScene(const Camera& cam, float aspect,
               const Character& fireboy, const Character& watergirl,
               const Level& level, const Game& game,
               float time);   // time: 용암 흐름, 불빛 깜빡임용 (glfwGetTime())

// 시작 / 게임 오버 / 클리어 / 전체 클리어 화면, 스테이지 시작 안내를 화면 전체에 덮어 그림
// (플레이 중이고 안내 시간이 끝났으면 아무것도 안 함)
// 부르기 전에 glViewport를 창 전체로 맞춰야 함
void drawOverlay(const Game& game);
