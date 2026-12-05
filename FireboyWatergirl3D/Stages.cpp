#include "Stages.h"
#include "Level.h"
#include "GameState.h"
#include "Character.h"

// ---------------------------------------------------------------
// 배치를 편하게 하는 도우미
//   모든 크기를 "x 범위, y 범위, z 범위"(최소 ~ 최대)로 적음 → 도면 보고 옮겨 적기 쉬움
// ---------------------------------------------------------------
static void addBlock(Level& level, float x0, float x1, float y0, float y1, float z0, float z1,
    Material material = Material::StoneWall)
{
    StaticBlock b;
    b.position = glm::vec3((x0 + x1) * 0.5f, y0, (z0 + z1) * 0.5f);   // Level은 바닥면 가운데 기준
    b.size = glm::vec3(x1 - x0, y1 - y0, z1 - z0);
    b.material = material;
    level.blocks.push_back(b);
}

static void addHazard(Game& game, HazardType type, float x0, float x1, float y, float z0, float z1)
{
    Hazard h;
    h.type = type;
    h.position = glm::vec3((x0 + x1) * 0.5f, y, (z0 + z1) * 0.5f);
    h.size = glm::vec2(x1 - x0, z1 - z0);
    game.hazards.push_back(h);
}

static void addLever(Level& level, LinkColor color, float x, float y, float z)
{
    Lever l;
    l.color = color;
    l.position = glm::vec3(x, y, z);
    l.axis = 0;
    level.levers.push_back(l);
}

// 도면은 "x가 오른쪽으로 커지는" 보통 그림 기준으로 적었는데,
// 카메라가 +z를 바라보면 화면에서는 +x가 왼쪽에 보임 → 마지막에 x를 뒤집어서
// 도면의 왼쪽(파이어보이 길, 빨간 문)이 화면에서도 왼쪽에 오게 함
static void mirrorX(Level& level, Game& game, Character& fireboy, Character& watergirl)
{
    auto flip = [](glm::vec3& v) { v.x = -v.x; };
    for (StaticBlock& b : level.blocks)  flip(b.position);
    for (Box& b : level.boxes)           flip(b.position);
    for (Platform& p : level.platforms) { flip(p.startPos); flip(p.moveDir); }
    for (Lever& l : level.levers)        flip(l.position);
    for (Switch& s : level.switches)     flip(s.position);
    for (Hazard& h : game.hazards)       flip(h.position);
    for (Exit& e : game.exits)           flip(e.position);
    flip(fireboy.position);
    flip(watergirl.position);
}

// ---------------------------------------------------------------
// 1스테이지: "숲의 사원"
//
//  위에서 본 모습 (z는 아래가 앞, 위가 뒤 / 숫자는 바닥 높이)
//
//  z=14 ┌───────────────────────────────────────────────┐
//       │ [3]   용암   [3]      [6: 제단]  출구 2개   통로│[구덩이:물]│[3]   │
//       │       띠            상자2→                     │  흰 발판 ←→  │ 물  │
//       │ 엘리베이터        독액   흰 레버                │           │ 웅덩이│
//  z=6  ├───────────────────────────────────────────────┤ 계단(오른쪽) ┤
//       │ [0] 큰 방: 상자1 → 보라 스위치, 가운데 독액            │
//  z=-2 ├────[노란 문]────┬────[분홍 문]────┤
//       │ 왼쪽 길: 용암     │ 오른쪽 길: 물     │
//       │ 분홍 레버, 독액   │ 노란 레버, 독액   │
//  z=-14│ 파이어보이 시작   │ 워터걸 시작       │
//
//  풀이 순서
//   1. 각자 길에서 자기 액체를 건너 레버를 켬 → 상대방 길의 문이 열림 (파이어보이 E, 워터걸 /)
//      독액은 점프로 넘기
//   2. 큰 방: 한 명이 보라 스위치를 밟거나 상자1을 밀어 올려 두면 왼쪽 엘리베이터가 올라감
//      → 파이어보이가 타고 2층(높이 3)으로
//   3. 워터걸은 오른쪽 계단 → 물 웅덩이(파이어보이는 못 지나감) → 구덩이 앞
//      파이어보이가 흰 레버를 켜면 흰 발판이 구덩이 위를 왕복 → 워터걸이 타고 건넘
//   4. 파이어보이가 상자2를 용암 띠 너머 제단까지 밀어 붙임 (워터걸은 용암 때문에 못 밂)
//   5. 둘 다 상자를 밟고 제단(높이 6)으로 올라가 각자 출구로
//
//  점프 기준 (방민 Character 값): 높이 약 2.2, 같은 높이에서 거리 약 3.7
//   → 넘어야 하는 웅덩이/틈은 2 ~ 2.5, 못 넘게 막을 곳은 4 이상으로 잡음
// ---------------------------------------------------------------
void buildStage1(Level& level, Game& game, Character& fireboy, Character& watergirl)
{
    // ===== 캐릭터 시작 위치 =====
    fireboy.position = glm::vec3(-4.0f, 0.0f, -13.0f);
    watergirl.position = glm::vec3(4.0f, 0.0f, -13.0f);

    // ===== 방: 바닥 38 x 30, 벽 높이 14 =====
    addBlock(level, -19, 19, -0.5f, 0, -15, 15, Material::StoneFloor);   // 바닥 (윗면 y = 0)
    addBlock(level, -19, 19, 0, 14, 14, 15);   // 뒤 벽
    addBlock(level, -19, 19, 0, 14, -15, -14);   // 앞 벽
    addBlock(level, -19, -18, 0, 14, -14, 14);   // 왼쪽 벽
    addBlock(level, 18, 19, 0, 14, -14, 14);   // 오른쪽 벽

    // ===== 1구역: 시작하는 두 갈래 길 (z -14 ~ -2) =====
    addBlock(level, -18, -7, 0, 5, -14, -2);     // 왼쪽 길 바깥 채움
    addBlock(level, 7, 18, 0, 5, -14, -2);     // 오른쪽 길 바깥 채움
    addBlock(level, -1, 1, 0, 5, -14, -2);     // 가운데 칸막이

    // 왼쪽 길 (파이어보이): 용암을 건너 분홍 레버 → 독액은 점프
    addHazard(game, HazardType::Lava, -7, -1, 0, -11.0f, -7.5f);
    addLever(level, LinkColor::Pink, -5.5f, 0, -6.5f);
    addHazard(game, HazardType::Poison, -7, -1, 0, -5.5f, -4.0f);

    // 오른쪽 길 (워터걸): 물을 건너 노란 레버 → 독액은 점프
    addHazard(game, HazardType::Water, 1, 7, 0, -11.0f, -7.5f);
    addLever(level, LinkColor::Yellow, 5.5f, 0, -6.5f);
    addHazard(game, HazardType::Poison, 1, 7, 0, -5.5f, -4.0f);

    // 길 끝의 문: 상대방 길의 레버로 열림 (위로 올라감)
    Platform door;
    door.moveDir = glm::vec3(0.0f, 1.0f, 0.0f);
    door.distance = 3.6f;
    door.speed = 2.5f;
    door.size = glm::vec3(6.0f, 3.5f, 0.5f);
    door.color = LinkColor::Yellow;  door.startPos = glm::vec3(-4.0f, 0.0f, -2.5f);  level.platforms.push_back(door);
    door.color = LinkColor::Pink;    door.startPos = glm::vec3(4.0f, 0.0f, -2.5f);  level.platforms.push_back(door);

    // ===== 2구역: 큰 방 (z -2 ~ 6, 높이 0) =====
    // 상자1 → 보라 스위치에 올려 두면 엘리베이터가 계속 올라가 있음
    Box box1;
    box1.position = glm::vec3(-12.0f, 0.0f, 0.5f);
    level.boxes.push_back(box1);

    Switch sw;
    sw.color = LinkColor::Purple;
    sw.position = glm::vec3(-8.0f, 0.0f, 0.5f);
    level.switches.push_back(sw);

    // 왼쪽 구석 엘리베이터: 2층(높이 3)까지
    Platform elevator;
    elevator.color = LinkColor::Purple;
    elevator.startPos = glm::vec3(-15.5f, 0.0f, 4.75f);
    elevator.moveDir = glm::vec3(0.0f, 1.0f, 0.0f);
    elevator.distance = 2.7f;
    elevator.size = glm::vec3(3.0f, 0.3f, 2.5f);
    level.platforms.push_back(elevator);

    // 가운데 독액 (피해서 다니기)
    addHazard(game, HazardType::Poison, -3, 3, 0, 2.0f, 4.0f);

    // 오른쪽 계단: 11칸으로 높이 3까지 (한 칸 0.27 → 걸어서 올라감, STEP_UP 0.3 이하)
    const int STEPS = 11;
    const float RISE = 3.0f / STEPS, DEPTH = 0.65f;
    for (int i = 0; i < STEPS; ++i) {
        float z0 = 6.0f - DEPTH * (STEPS - i);
        addBlock(level, 14, 18, 0, RISE * (i + 1), z0, 6.0f, Material::StoneFloor);
    }

    // ===== 3구역: 2층 (z 6 ~ 14, 높이 3) =====
    addBlock(level, -18, 7, 0, 3, 6, 14);        // 가운데 넓은 2층
    addBlock(level, 14, 18, 0, 3, 6, 14);       // 오른쪽 계단 위 좁은 2층
    // x 7 ~ 14 는 구덩이 (바닥 높이 0, 물이 차 있음 → 파이어보이는 빠지면 죽음)
    addHazard(game, HazardType::Water, 7, 14, 0, 6.0f, 14.0f);

    // 계단 위 물 웅덩이: 길이 4.2 → 파이어보이는 점프로도 못 건넘 (워터걸 전용 길)
    addHazard(game, HazardType::Water, 14, 18, 3, 6.3f, 10.5f);

    // 흰 발판: 구덩이 오른쪽 끝에서 대기 → 흰 레버를 켜면 구덩이 위를 계속 왕복 (타고 있으면 같이 이동)
    Platform bridge;
    bridge.color = LinkColor::White;
    bridge.startPos = glm::vec3(13.0f, 2.7f, 12.25f);
    bridge.moveDir = glm::vec3(-1.0f, 0.0f, 0.0f);
    bridge.distance = 5.0f;
    bridge.speed = 2.0f;
    bridge.size = glm::vec3(2.0f, 0.3f, 2.5f);
    bridge.loop = true;          // 레버가 켜져 있는 동안 계속 왕복 (양 끝에서 1.5초씩 멈춤)
    level.platforms.push_back(bridge);

    // 흰 레버: 가운데 2층, 구덩이 가장자리 앞쪽
    addLever(level, LinkColor::White, 5.5f, 3, 7.5f);

    // 2층 독액 (흰 레버 옆, 돌아서 접근)
    addHazard(game, HazardType::Poison, 0, 4, 3, 6.5f, 9.0f);

    // 용암 띠: 폭 2 → 워터걸은 점프로 넘음, 상자는 그 위로 밀려 지나감 (파이어보이만 밀 수 있음)
    addHazard(game, HazardType::Lava, -10, -8, 3, 6.0f, 14.0f);

    // 상자2: 제단까지 5칸 이상 떨어져 있음 → 밀어서 제단 옆에 붙여야 밟고 올라갈 수 있음
    Box box2;
    box2.position = glm::vec3(-12.0f, 3.0f, 11.5f);
    level.boxes.push_back(box2);

    // ===== 4구역: 제단 (x -5 ~ 5, z 10 ~ 14, 높이 6) + 출구 =====
    // 제단 오른쪽 x 5 ~ 7 은 흰 발판에서 내려와 앞으로 나오는 통로
    addBlock(level, -5, 5, 3, 6, 10, 14);
    addBlock(level, -4.9f, -4.1f, 6, 10, 13.1f, 13.9f);   // 장식 기둥
    addBlock(level, 4.1f, 4.9f, 6, 10, 13.1f, 13.9f);
    addBlock(level, -0.4f, 0.4f, 6, 9, 13.1f, 13.9f);   // 두 문 사이 기둥

    game.exits[0].owner = CharacterType::Fire;
    game.exits[0].position = glm::vec3(-2.5f, 6.0f, 13.85f);
    game.exits[1].owner = CharacterType::Water;
    game.exits[1].position = glm::vec3(2.5f, 6.0f, 13.85f);

    mirrorX(level, game, fireboy, watergirl);
}
