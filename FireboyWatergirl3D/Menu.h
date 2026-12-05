#pragma once

struct GLFWwindow;
struct Game;
struct Character;
struct Level;

// ---------------------------------------------------------------
// 메뉴 화면: 시작 화면, 스테이지 선택, 일시정지, 종료 확인, 게임 오버
//   이미지와 좌표는 menu_ui/ (SPEC.md, layout.json, mockups/)
//   좌표는 모두 1920x1080 가상 화면 기준 → 창 크기에 맞게 비율 유지하며 확대/축소 (남는 곳은 검은 띠)
//
// 화면 이동
//   Title       : GAME START → StageSelect,  EXIT GAME / ESC → QuitConfirm
//   StageSelect : 카드 결정 → 그 스테이지 시작(Playing),  ESC → Title
//   Playing     : ESC → Paused
//   Paused      : RESUME / ESC → Playing,  RESTART → 같은 스테이지 처음부터,
//                 STAGE SELECT → StageSelect,  MAIN MENU → Title
//   QuitConfirm : YES → 종료,  NO / ESC → 이전 화면 (기본 선택은 NO)
//   GameOver    : RETRY / R → 같은 스테이지 처음부터,  STAGE SELECT → StageSelect,  MAIN MENU / ESC → Title
//                 (빠진 원인에 맞는 문구 표시: Game::deadCharacter, deadHazard)
//   Clear       : ESC → Title  (Enter 처리는 main.cpp 그대로)
//
// 조작: 위/아래(W/S), 왼쪽/오른쪽(A/D)으로 선택, Enter로 결정, ESC로 뒤로
//       마우스: 항목 위에 올리면 선택, 왼쪽 클릭으로 결정
// ---------------------------------------------------------------

bool initMenu();   // initScene() 다음에 한 번 호출 (메뉴 이미지 읽기)

// 매 프레임, 상태별 처리(switch)보다 먼저 호출: 메뉴 입력 처리 + 화면 이동
void updateMenu(GLFWwindow* window, Game& game, Character& fireboy, Character& watergirl, Level& level);

// 메뉴가 화면 전체를 덮는 상태인지 (Title, StageSelect, QuitConfirm → 게임 장면을 안 그려도 됨)
bool menuHidesScene(const Game& game);

// 매 프레임 마지막에 호출: 지금 상태의 메뉴를 창 전체에 그림 (메뉴 상태가 아니면 아무것도 안 함)
//   width, height: 프레임버퍼 크기 (glfwGetFramebufferSize)
void drawMenu(const Game& game, int width, int height);
