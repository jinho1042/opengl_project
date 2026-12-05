#include "GameState.h"
#include "Level.h"
#include "Stages.h"
#include <cmath>

// 웅덩이 가장자리를 살짝 밟은 건 봐줌 (이만큼 안쪽까지 들어와야 빠진 걸로 판정)
static const float HAZARD_MARGIN = 0.15f;
// 웅덩이 위로 이 높이보다 높이 있으면 (점프 중) 안 빠짐
static const float HAZARD_HEIGHT = 0.15f;
// 웅덩이보다 이만큼 아래에 있으면 다른 층 (위층 웅덩이 바로 밑을 지나가도 안 죽음)
static const float HAZARD_BELOW = 0.3f;
// 출구 판정 범위 (넉넉하게): 문 가운데에서 좌우, 문 앞쪽으로, 높이 차
static const float EXIT_HALF_WIDTH = 1.2f;
static const float EXIT_DEPTH = 2.5f;
static const float EXIT_HEIGHT = 0.6f;

bool isDeadly(HazardType hazard, CharacterType character)
{
    if (hazard == HazardType::Poison) return true;                      // 독액은 둘 다
    if (character == CharacterType::Fire) return hazard == HazardType::Water;
    return hazard == HazardType::Lava;
}

void Game::resetStage(Character& fireboy, Character& watergirl, Level& level)
{
    // 전부 새로 만들어서 처음 상태로 (상자, 레버, 발판, 캐릭터 속도/애니메이션까지)
    level = Level();
    hazards.clear();

    fireboy = Character();
    fireboy.type = CharacterType::Fire;
    watergirl = Character();
    watergirl.type = CharacterType::Water;

    // 스테이지 번호에 맞는 배치 (Stages.cpp). 스테이지를 늘리면 case 추가
    switch (stage) {
    case 2:  buildStage2(level, *this, fireboy, watergirl); break;
    case 3:  buildStage3(level, *this, fireboy, watergirl); break;
    case 1:
    default: buildStage1(level, *this, fireboy, watergirl); break;
    }

    exits[0].occupied = exits[1].occupied = false;
    deathKnown = false;
    bannerTime = 2.5f;   // 스테이지 이름 안내 2.5초
}

bool Game::touchesDeadlyLiquid(const Character& c, HazardType& hit) const
{
    AABB body = characterAABB(c.position);
    for (const Hazard& h : hazards) {
        if (!isDeadly(h.type, c.type)) continue;
        if (c.position.y > h.position.y + HAZARD_HEIGHT) continue;   // 점프로 넘어가는 중
        if (c.position.y < h.position.y - HAZARD_BELOW) continue;    // 아래층

        // 웅덩이를 가장자리 여유만큼 줄인 사각형과 발바닥이 겹치는지 (위에서 봤을 때)
        AABB pool;
        pool.min = h.position - glm::vec3(h.size.x * 0.5f - HAZARD_MARGIN, 0.0f, h.size.y * 0.5f - HAZARD_MARGIN);
        pool.max = h.position + glm::vec3(h.size.x * 0.5f - HAZARD_MARGIN, 0.1f, h.size.y * 0.5f - HAZARD_MARGIN);
        if (overlapXZ(body, pool)) { hit = h.type; return true; }
    }
    return false;
}

bool Game::isAtExit(const Character& c, const Exit& exit) const
{
    if (c.type != exit.owner) return false;
    glm::vec3 d = c.position - exit.position;
    return fabsf(d.x) < EXIT_HALF_WIDTH
        && d.z < 0.3f && d.z > -EXIT_DEPTH        // 문 앞쪽(-z) ~ 문틀 안
        && fabsf(d.y) < EXIT_HEIGHT;              // 같은 높이 (아래층에서 올려다보는 건 안 됨)
}

void Game::update(const Character& fireboy, const Character& watergirl)
{
    if (mode != GameMode::Playing) return;

    // 1. 게임 오버: 한 명이라도 맞지 않는 액체에 빠지면 (누가 무엇에 빠졌는지 기억)
    HazardType hit;
    const Character* dead = nullptr;
    if (touchesDeadlyLiquid(fireboy, hit))        dead = &fireboy;
    else if (touchesDeadlyLiquid(watergirl, hit)) dead = &watergirl;
    if (dead) {
        deathKnown = true;
        deadCharacter = dead->type;
        deadHazard = hit;
        mode = GameMode::GameOver;
        return;
    }

    // 2. 클리어: 두 명 모두 자기 출구 앞에 서 있으면
    exits[0].occupied = isAtExit(fireboy, exits[0]);
    exits[1].occupied = isAtExit(watergirl, exits[1]);
    if (exits[0].occupied && exits[1].occupied)
        mode = GameMode::Clear;
}
