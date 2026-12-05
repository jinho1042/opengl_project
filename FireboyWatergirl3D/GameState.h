#pragma once
#include <gl/glm/glm.hpp>
#include <vector>
#include "Character.h"

struct Level;

// ---------------------------------------------------------------
// 게임 진행 상태 + 위험 지형(웅덩이) + 출구   (송진호)
//
//   Title       : 시작 화면.       GAME START → StageSelect, EXIT GAME → QuitConfirm   (Menu.cpp)
//   StageSelect : 스테이지 선택.   카드 결정 → Playing                                  (Menu.cpp)
//   Playing     : 플레이 중.       액체에 빠지면 GameOver, 둘 다 출구에 서면 Clear, ESC → Paused
//   Paused      : 일시정지 메뉴.   RESUME / RESTART / STAGE SELECT / MAIN MENU           (Menu.cpp)
//   QuitConfirm : 종료 확인.       YES → 종료, NO → 이전 화면                            (Menu.cpp)
//   GameOver    : 게임 오버 화면.  RETRY / R → 처음부터, STAGE SELECT, MAIN MENU / ESC → Title (Menu.cpp)
//   Clear       : 클리어 화면.     Enter → 다음 스테이지 (마지막이면 종료), ESC → Title
//
// 위치(position)는 Level과 똑같이 "바닥면 가운데" 기준
// ---------------------------------------------------------------

enum class GameMode { Title, StageSelect, Playing, Paused, QuitConfirm, GameOver, Clear };

enum class HazardType { Lava, Water, Poison };

// 웅덩이: 바닥에 깔린 납작한 액체
struct Hazard
{
    HazardType type = HazardType::Lava;
    glm::vec3 position = glm::vec3(0.0f);
    glm::vec2 size = glm::vec2(2.0f, 2.0f);   // 가로(x), 세로(z)
};

// 출구 문: 문 앞 바닥에 서 있으면 도착 (자기 색 캐릭터만)
// 문은 -z 쪽(시작 위치 쪽)을 바라봄
struct Exit
{
    CharacterType owner = CharacterType::Fire;
    glm::vec3 position = glm::vec3(0.0f);
    bool occupied = false;     // 지금 주인이 문 앞에 서 있는지 (문이 밝게 빛남)
};

// 이 캐릭터가 이 액체에 닿으면 죽는지
//   파이어보이: 물, 독액   /   워터걸: 용암, 독액
bool isDeadly(HazardType hazard, CharacterType character);

struct Game
{
    GameMode mode = GameMode::Title;
    int stage = 1;
    static const int LAST_STAGE = 3;    // 스테이지를 늘리면 이 숫자도 올리기 (Stages.cpp에 함수 추가)
    float bannerTime = 0.0f;            // 스테이지 시작 때 "STAGE n" 안내를 띄우는 남은 시간 (초)

    std::vector<Hazard> hazards;
    Exit exits[2];                      // [0] 파이어보이 출구, [1] 워터걸 출구

    // 게임 오버 원인: 누가 무엇에 빠졌는지 (게임 오버 화면의 문구를 고를 때 씀, Menu.cpp)
    bool deathKnown = false;
    CharacterType deadCharacter = CharacterType::Fire;
    HazardType deadHazard = HazardType::Water;

    // 지금 스테이지를 처음 상태로: 맵, 캐릭터 위치, 웅덩이, 출구 (mode는 안 바꿈)
    void resetStage(Character& fireboy, Character& watergirl, Level& level);

    // Playing 중 매 프레임 (캐릭터와 Level이 움직인 다음): 게임 오버 / 클리어 판정
    void update(const Character& fireboy, const Character& watergirl);

private:
    // 죽는 액체에 닿았으면 true, 그 액체 종류를 hit에 넣어줌
    bool touchesDeadlyLiquid(const Character& c, HazardType& hit) const;
    bool isAtExit(const Character& c, const Exit& exit) const;
};
