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

static void addBox(Level& level, float x, float y, float z)
{
    Box b;
    b.position = glm::vec3(x, y, z);
    level.boxes.push_back(b);
}

static void addSwitch(Level& level, LinkColor color, float x, float y, float z)
{
    Switch s;
    s.color = color;
    s.position = glm::vec3(x, y, z);
    level.switches.push_back(s);
}

// 움직이는 발판/문 (bottomCenter = 바닥면 가운데)
static void addPlatform(Level& level, LinkColor color, glm::vec3 bottomCenter, glm::vec3 size,
                        glm::vec3 moveDir, float distance, float speed, bool loop)
{
    Platform p;
    p.color = color;
    p.startPos = bottomCenter;
    p.size = size;
    p.moveDir = moveDir;
    p.distance = distance;
    p.speed = speed;
    p.loop = loop;
    level.platforms.push_back(p);
}

static void addRoom(Level& level, float halfX, float halfZ, float wallHeight)
{
    addBlock(level, -halfX - 1, halfX + 1, -0.5f, 0, -halfZ - 1, halfZ + 1, Material::StoneFloor);   // 바닥
    addBlock(level, -halfX - 1, halfX + 1, 0, wallHeight,  halfZ,      halfZ + 1);   // 뒤 벽
    addBlock(level, -halfX - 1, halfX + 1, 0, wallHeight, -halfZ - 1, -halfZ);       // 앞 벽
    addBlock(level, -halfX - 1, -halfX,    0, wallHeight, -halfZ, halfZ);            // 왼쪽 벽
    addBlock(level,  halfX,      halfX + 1, 0, wallHeight, -halfZ, halfZ);           // 오른쪽 벽
}

static void setExits(Game& game, glm::vec3 firePos, glm::vec3 waterPos)
{
    game.exits[0].owner = CharacterType::Fire;   game.exits[0].position = firePos;
    game.exits[1].owner = CharacterType::Water;  game.exits[1].position = waterPos;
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
    fireboy.position   = glm::vec3(-4.0f, 0.0f, -13.0f);
    watergirl.position = glm::vec3( 4.0f, 0.0f, -13.0f);

    // ===== 방: 바닥 38 x 30, 벽 높이 14 =====
    addBlock(level, -19, 19, -0.5f, 0, -15, 15, Material::StoneFloor);   // 바닥 (윗면 y = 0)
    addBlock(level, -19, 19, 0, 14,  14,  15);   // 뒤 벽
    addBlock(level, -19, 19, 0, 14, -15, -14);   // 앞 벽
    addBlock(level, -19, -18, 0, 14, -14, 14);   // 왼쪽 벽
    addBlock(level,  18,  19, 0, 14, -14, 14);   // 오른쪽 벽

    // ===== 1구역: 시작하는 두 갈래 길 (z -14 ~ -2) =====
    addBlock(level, -18, -7, 0, 5, -14, -2);     // 왼쪽 길 바깥 채움
    addBlock(level,   7, 18, 0, 5, -14, -2);     // 오른쪽 길 바깥 채움
    addBlock(level,  -1,  1, 0, 5, -14, -2);     // 가운데 칸막이

    // 왼쪽 길 (파이어보이): 용암을 건너 분홍 레버 → 독액은 점프
    addHazard(game, HazardType::Lava,   -7, -1, 0, -11.0f, -7.5f);
    addLever (level, LinkColor::Pink,   -5.5f, 0, -6.5f);
    addHazard(game, HazardType::Poison, -7, -1, 0, -5.5f, -4.0f);

    // 오른쪽 길 (워터걸): 물을 건너 노란 레버 → 독액은 점프
    addHazard(game, HazardType::Water,   1, 7, 0, -11.0f, -7.5f);
    addLever (level, LinkColor::Yellow,  5.5f, 0, -6.5f);
    addHazard(game, HazardType::Poison,  1, 7, 0, -5.5f, -4.0f);

    // 길 끝의 문: 상대방 길의 레버로 열림 (위로 올라감)
    Platform door;
    door.moveDir = glm::vec3(0.0f, 1.0f, 0.0f);
    door.distance = 3.6f;
    door.speed = 2.5f;
    door.size = glm::vec3(6.0f, 3.5f, 0.5f);
    door.color = LinkColor::Yellow;  door.startPos = glm::vec3(-4.0f, 0.0f, -2.5f);  level.platforms.push_back(door);
    door.color = LinkColor::Pink;    door.startPos = glm::vec3( 4.0f, 0.0f, -2.5f);  level.platforms.push_back(door);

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
    addBlock(level,  14, 18, 0, 3, 6, 14);       // 오른쪽 계단 위 좁은 2층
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
    addBlock(level,  4.1f,  4.9f, 6, 10, 13.1f, 13.9f);
    addBlock(level, -0.4f,  0.4f, 6, 9,  13.1f, 13.9f);   // 두 문 사이 기둥

    game.exits[0].owner = CharacterType::Fire;
    game.exits[0].position = glm::vec3(-2.5f, 6.0f, 13.85f);
    game.exits[1].owner = CharacterType::Water;
    game.exits[1].position = glm::vec3( 2.5f, 6.0f, 13.85f);

    mirrorX(level, game, fireboy, watergirl);
}


// ---------------------------------------------------------------
// 2스테이지: "물의 사원" - 서로 문 잡아 주기, 독액 호수 나룻배 릴레이, 상자 떨어뜨리기
//
//  위에서 본 모습 (아래가 앞)
//  z=16 ┌──────────────────────────────────────────────┐
//       │ [5: 뒤 선반]   빨간 문  파란 문      상자(선반 위) │
//       │ 용암+노란 엘리베이터   물+노란 스위치  보라S  [3.3 중간 턱]│
//  z=9.5├─────────── 독액 (뒤) ───── 나룻배B ─────────────┤
//       │      섬 (보라 스위치)                          │
//  z=3  ├────── 나룻배A ───── 독액 (앞) ──────────────────┤
//  z=-1 │ 물가: 보라 스위치                  분홍 스위치    │
//  z=-5 ├──[분홍 문]────── 벽 ──────────[하늘 문]──┤
//       │ 하늘 스위치                                    │
//  z=-16│ 파이어보이 시작              워터걸 시작        │
//
//  풀이 순서
//   1. 한 명이 하늘 스위치를 밟고 있으면 오른쪽 하늘 문이 열림 → 다른 한 명이 지나가서
//      분홍 스위치를 밟으면 왼쪽 분홍 문이 열림 → 남은 한 명도 지나감
//   2. 독액 호수: 보라 스위치를 누가 밟고 있는 동안만 나룻배 2척이 왕복
//      물가 스위치 → 한 명이 섬으로 / 섬 스위치 → 남은 한 명도 섬으로
//      섬 스위치 → 한 명이 건너편으로 / 건너편 스위치 → 남은 한 명도 건너편으로
//   3. 워터걸이 물 속 노란 스위치를 밟고 있으면 용암 속 엘리베이터가 올라감 → 파이어보이가 선반(높이 5)으로
//   4. 파이어보이가 선반 위 상자를 앞으로 밀어 떨어뜨림
//   5. 워터걸이 떨어진 상자를 중간 턱(높이 3.3) 옆으로 밀고 → 상자 → 중간 턱 → 선반으로 점프
// ---------------------------------------------------------------
void buildStage2(Level& level, Game& game, Character& fireboy, Character& watergirl)
{
    fireboy.position   = glm::vec3(-5.0f, 0.0f, -14.0f);
    watergirl.position = glm::vec3( 5.0f, 0.0f, -14.0f);

    addRoom(level, 20, 16, 16);

    // ===== 1구역: 시작 방 + 문 두 개 있는 벽 (z -5) =====
    addBlock(level, -20, -12, 0, 6, -6, -5);
    addBlock(level,  -8,   8, 0, 6, -6, -5);
    addBlock(level,  12,  20, 0, 6, -6, -5);
    addPlatform(level, LinkColor::Pink, glm::vec3(-10, 0, -5.5f), glm::vec3(4, 4, 1), glm::vec3(0, 1, 0), 4.2f, 2.5f, false);
    addPlatform(level, LinkColor::Cyan, glm::vec3( 10, 0, -5.5f), glm::vec3(4, 4, 1), glm::vec3(0, 1, 0), 4.2f, 2.5f, false);
    addSwitch(level, LinkColor::Cyan, -5, 0, -10);    // 시작 방: 오른쪽 문을 엶
    addSwitch(level, LinkColor::Pink, 10, 0, -3);     // 문 너머 물가: 왼쪽 문을 엶
    addHazard(game, HazardType::Lava,  -18, -14, 0, -14, -10);   // 장식 웅덩이
    addHazard(game, HazardType::Water,  14,  18, 0, -14, -10);

    // ===== 2구역: 독액 호수 (앞 z -1 ~ 2.5, 섬 z 2.5 ~ 6, 뒤 z 6 ~ 9.5) =====
    addHazard(game, HazardType::Poison, -20, 20, 0, -1, 2.5f);   // 깊이 3.5 → 점프로 못 건넘
    addHazard(game, HazardType::Poison, -20, 20, 0,  6, 9.5f);
    addHazard(game, HazardType::Lava,  -15, -11, 0, 3.5f, 5.5f);   // 섬 장식
    addHazard(game, HazardType::Water,  11,  15, 0, 3.5f, 5.5f);

    // 나룻배: 보라 스위치가 하나라도 눌려 있는 동안 왕복 (윗면 높이 0.3 → 걸어서 올라탐)
    addPlatform(level, LinkColor::Purple, glm::vec3(-7, 0, -1.0f), glm::vec3(2.5f, 0.3f, 2.5f), glm::vec3(0, 0, 1), 5.25f, 2.0f, true);
    addPlatform(level, LinkColor::Purple, glm::vec3( 7, 0,  4.5f), glm::vec3(2.5f, 0.3f, 2.5f), glm::vec3(0, 0, 1), 6.5f,  2.0f, true);
    addSwitch(level, LinkColor::Purple, -3, 0, -3);    // 물가
    addSwitch(level, LinkColor::Purple,  0, 0, 4.25f); // 섬
    addSwitch(level, LinkColor::Purple,  3, 0, 11.5f); // 건너편

    // ===== 3구역: 뒤 선반 (높이 5) =====
    addBlock(level, -20, 20, 0, 5, 13.5f, 16);

    // 파이어보이 길: 용암 속 노란 엘리베이터 (워터걸이 노란 스위치를 밟고 있는 동안 올라감)
    addHazard(game, HazardType::Lava, -20, -10, 0, 10, 13.5f);
    addPlatform(level, LinkColor::Yellow, glm::vec3(-14, 0, 12.25f), glm::vec3(2.5f, 0.3f, 2.5f), glm::vec3(0, 1, 0), 4.7f, 2.0f, false);
    addHazard(game, HazardType::Water, -7, -1, 0, 11.5f, 13.5f);
    addSwitch(level, LinkColor::Yellow, -4, 0, 12.5f);    // 물 속 (파이어보이는 못 밟음)

    // 워터걸 길: 중간 턱(3.3) ← 상자(1.65)로 올라감. 상자는 선반 위에 있어서 파이어보이가 떨어뜨려 줘야 함
    addBlock(level, 11, 16, 0, 3.3f, 11.5f, 13.5f);
    addBox(level, 17.5f, 5.0f, 14.3f);

    // 선반 위 장식 기둥 + 출구
    addBlock(level, -0.4f, 0.4f, 5, 8, 15.1f, 15.9f);
    addBlock(level, -6.4f, -5.6f, 5, 9, 15.1f, 15.9f);
    addBlock(level,  5.6f,  6.4f, 5, 9, 15.1f, 15.9f);
    setExits(game, glm::vec3(-3, 5, 15.85f), glm::vec3(3, 5, 15.85f));

    mirrorX(level, game, fireboy, watergirl);
}


// ---------------------------------------------------------------
// 3스테이지: "쌍둥이 탑" - 계단식 탑 오르기, 건너편 탑 레버, 꼭대기 다리 교대
//
//  앞에서 본 모습                     위에서 본 모습 (아래가 앞)
//        [출구 2개]                    z=16 ┌────┬───────────┬────┐
//   ┌─┐   ┌───┐   ┌─┐  7.2               │L4  │ 독액   [중앙] │ L4 │  ← 꼭대기끼리 다리
//   │ │ ← │가운│ → │ │                   │L3  │  구덩이   │ L3 │  ← 문 (상대 탑 레버로 열림)
//   │ │   │ 데 │   │ │                   │L2  │   x       │ L2 │  ← 레버
//   │ │   │    │   │ │                   │L1  │ -10 ~ 10  │ L1 │
//   └─┘   └───┘   └─┘                    │L0  │           │ L0 │  ← 시작
//  파이어보이 탑   워터걸 탑         z=-16 └────┴───────────┴────┘
//
//  탑은 한 층에 1.8씩 높아짐 (점프 2.2로 올라감). 가운데 바닥은 전부 독액
//  풀이 순서
//   1. 각자 탑을 오르다가 2층에서 레버를 켬 → 건너편 탑의 문이 열림
//   2. 꼭대기(7.2)에서 파이어보이가 보라 스위치를 밟고 있으면 → 워터걸 쪽 다리가 왕복 → 워터걸이 가운데로
//   3. 워터걸이 가운데 노란 스위치를 밟고 있으면 → 파이어보이 쪽 다리가 왕복 → 파이어보이도 가운데로
// ---------------------------------------------------------------
void buildStage3(Level& level, Game& game, Character& fireboy, Character& watergirl)
{
    fireboy.position   = glm::vec3(-15.0f, 0.0f, -14.0f);
    watergirl.position = glm::vec3( 15.0f, 0.0f, -14.0f);

    addRoom(level, 20, 16, 18);

    // 가운데 바닥 전체 독액 (탑에서 떨어지면 끝)
    addHazard(game, HazardType::Poison, -10, 10, 0, -16, 16);

    const float RISE = 1.8f;
    for (int side = -1; side <= 1; side += 2) {   // -1 = 왼쪽(파이어보이) 탑, +1 = 오른쪽(워터걸) 탑
        float x0 = (side < 0) ? -20.0f : 10.0f;
        float x1 = (side < 0) ? -10.0f : 20.0f;
        float cx = (x0 + x1) * 0.5f;
        bool fire = (side < 0);

        // 층 깊이는 "앞으로 점프해서 한 층 올라가면 약 2.7칸 앞에 착지"하는 것을 기준으로 잡음
        // → 착지하는 곳에는 웅덩이가 없고, 그다음에 웅덩이를 점프로 넘으면 다음 층 벽에 막혀 안전하게 내려옴
        addBlock(level, x0, x1, 0, RISE * 1, -8,   -1);     // L1
        addBlock(level, x0, x1, 0, RISE * 2, -1,    4);     // L2 (레버, 문)
        addBlock(level, x0, x1, 0, RISE * 3,  4,  10.5f);   // L3
        addBlock(level, x0, x1, 0, RISE * 4, 10.5f, 16);    // L4 (꼭대기)

        // L1: 상대 액체 띠 (폭 2, 점프로 넘기)
        addHazard(game, fire ? HazardType::Water : HazardType::Lava, x0, x1, RISE * 1, -4.5f, -2.5f);
        // L3: 상대 액체 띠 한 번 더 (폭 1.7)
        addHazard(game, fire ? HazardType::Water : HazardType::Lava, x0, x1, RISE * 3, 7.3f, 9.0f);
        // 시작 지점 앞 자기 액체 (장식, 지나가도 됨)
        addHazard(game, fire ? HazardType::Lava : HazardType::Water, x0, x1, 0, -12.0f, -9.5f);

        // L2 → L3 사이 문: 건너편 탑의 레버로 열림 (왼쪽 탑 문 = 하늘색, 오른쪽 탑 문 = 분홍)
        addPlatform(level, fire ? LinkColor::Cyan : LinkColor::Pink,
                    glm::vec3(cx, RISE * 2, 3.75f), glm::vec3(10, 3.5f, 0.5f), glm::vec3(0, 1, 0), 4.0f, 2.5f, false);
        // L2 레버: 건너편 문을 엶 (왼쪽 탑엔 분홍 레버, 오른쪽 탑엔 하늘 레버)
        // (탑 바깥쪽 벽 가까이 → 올라가는 길을 막지 않음)
        addLever(level, fire ? LinkColor::Pink : LinkColor::Cyan, cx + side * 3.5f, RISE * 2, 1.0f);

        // 꼭대기 장식 기둥
        addBlock(level, cx - 0.5f, cx + 0.5f, RISE * 4, RISE * 4 + 4, 15, 16);
    }

    // 가운데 출구 기둥 (x -2.5 ~ 2.5, 높이 7.2)
    addBlock(level, -2.5f, 2.5f, 0, RISE * 4, 11, 16);
    addBlock(level, -0.3f, 0.3f, RISE * 4, RISE * 4 + 3, 15.2f, 16);   // 두 문 사이 기둥

    // 꼭대기 다리: 탑 끝(x = ±10)과 가운데(x = ±2.5) 사이 7.5칸을 왕복 (점프로는 못 건넘)
    addPlatform(level, LinkColor::Yellow, glm::vec3(-9, RISE * 4 - 0.3f, 13), glm::vec3(2, 0.3f, 2.5f), glm::vec3( 1, 0, 0), 5.5f, 2.0f, true);
    addPlatform(level, LinkColor::Purple, glm::vec3( 9, RISE * 4 - 0.3f, 13), glm::vec3(2, 0.3f, 2.5f), glm::vec3(-1, 0, 0), 5.5f, 2.0f, true);
    addSwitch(level, LinkColor::Purple, -17.5f, RISE * 4, 14.0f); // 파이어보이 탑 꼭대기 구석 → 워터걸 다리
    addSwitch(level, LinkColor::Yellow,   0, RISE * 4, 12.0f); // 가운데 → 파이어보이 다리

    setExits(game, glm::vec3(-1.3f, RISE * 4, 15.85f), glm::vec3(1.3f, RISE * 4, 15.85f));

    mirrorX(level, game, fireboy, watergirl);
}
