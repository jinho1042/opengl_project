#pragma once

struct Level;
struct Game;
struct Character;

// ---------------------------------------------------------------
// 스테이지 배치   (송진호)
//   한 함수가 한 스테이지 전체를 채움:
//   방(바닥/벽), 지형, 상자, 레버, 스위치, 발판(Level) + 웅덩이, 출구(Game) + 캐릭터 시작 위치
//   Game::resetStage()가 스테이지 번호에 맞는 함수를 부름
// ---------------------------------------------------------------

void buildStage1(Level& level, Game& game, Character& fireboy, Character& watergirl);   // 숲의 사원
void buildStage2(Level& level, Game& game, Character& fireboy, Character& watergirl);   // 물의 사원
void buildStage3(Level& level, Game& game, Character& fireboy, Character& watergirl);   // 쌍둥이 탑
