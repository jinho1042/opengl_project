#include "Menu.h"
#include "GameState.h"
#include "Character.h"
#include "Level.h"
#include "Shader.h"
#include "Mesh.h"
#include "Texture.h"
#include <GL/glew.h>
#include <GL/glfw3.h>
#include <gl/glm/gtc/matrix_transform.hpp>
#include <string>
#include <iostream>
#include <cmath>

// ---------------- 가상 화면 / 에셋 위치 ----------------
static const float VW = 1920.0f;   // 가상 화면 크기 (SPEC.md 좌표 기준)
static const float VH = 1080.0f;
static const std::string UI_DIR = "menu_ui/assets/ui/";

// 이미지 한 장: 텍스처 + 원본 크기(px). 가상 화면에서 원본 크기 그대로 그림
struct Image
{
    GLuint id = 0;
    float w = 0.0f, h = 0.0f;
};

// 메뉴 항목 하나: 평소 / 선택 이미지 + 가운데 좌표 (두 이미지 폭이 달라서 가운데 기준으로 배치)
struct Item
{
    Image normal, selected;
    glm::vec2 center = glm::vec2(0.0f);
};

// ---------------- 이미지 ----------------
static Image imgBg, imgTitle, imgControls;
static Image imgSelectHeader, imgHintStage, imgStageLocked;
static Image imgPanelPause, imgPausedHeader, imgHintMenu;
static Image imgPanelConfirm, imgQuitHeader, imgQuitMessage, imgHintConfirm;
static Image imgPanelGameOver, imgGameOverHeader, imgHintGameOver;
// 게임 오버 원인 문구
static Image imgReasonFireWater, imgReasonFirePoison, imgReasonWaterLava, imgReasonWaterPoison, imgReasonUnknown;

static const int TITLE_COUNT = 2;   // GAME START, EXIT GAME
static const int STAGE_CARDS = 5;   // 카드 이미지는 5장 준비됨 (Game::LAST_STAGE 이후는 잠김)
static const int PAUSE_COUNT = 4;   // RESUME, RESTART, STAGE SELECT, MAIN MENU
static const int QUIT_COUNT = 2;    // YES, NO
static const int OVER_COUNT = 3;    // RETRY, STAGE SELECT, MAIN MENU
static Item titleItems[TITLE_COUNT];
static Item stageCards[STAGE_CARDS];
static Item pauseItems[PAUSE_COUNT];
static Item quitItems[QUIT_COUNT];
static Item overItems[OVER_COUNT];

static Shader uiShader;   // 기존 셰이더(vertex/fragment.glsl)를 emissive = 1로 써서 조명 없이 그림 색 그대로
static Mesh   uiQuad;

// ---------------- 메뉴 상태 ----------------
static int selTitle = 0;
static int selStage = 0;
static int selPause = 0;
static int selOver = 0;
static int selQuit = 1;                       // 기본은 NO (실수로 꺼지지 않게)
static GameMode quitReturn = GameMode::Title; // 종료 확인에서 NO / ESC면 돌아갈 화면

// ---------------- 입력 (이번 프레임에 "새로" 눌렸는지) ----------------
struct MenuInput
{
    bool up = false, down = false, left = false, right = false;
    bool confirm = false, back = false;
    bool retry = false;            // R (게임 오버에서 RETRY 단축키)
    bool click = false;            // 왼쪽 버튼을 누른 순간
    bool mouseMoved = false;       // 지난 프레임보다 커서가 움직였는지 (가만히 있는 커서가 키보드 선택을 덮어쓰지 않게)
    glm::vec2 mouse = glm::vec2(-1.0f);   // 커서 위치 (가상 화면 좌표)
};

// ===============================================================
// 이미지 읽기
// ===============================================================
static Image loadImage(const std::string& name)
{
    Image img;
    img.id = loadTexture((UI_DIR + name).c_str());
    if (img.id == 0) return img;

    glBindTexture(GL_TEXTURE_2D, img.id);
    GLint w = 0, h = 0;
    glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &w);
    glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_HEIGHT, &h);
    // loadTexture()는 반복(REPEAT)으로 만드는데, UI는 가장자리 색이 반대편으로 번지지 않게 CLAMP
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_2D, 0);

    img.w = (float)w;
    img.h = (float)h;
    return img;
}

static Item makeItem(const std::string& name, float cx, float cy)
{
    Item item;
    item.normal = loadImage("labels/" + name + "_normal.png");
    item.selected = loadImage("labels/" + name + "_selected.png");
    item.center = glm::vec2(cx, cy);
    return item;
}

bool initMenu()
{
    if (!uiShader.load("shaders/vertex.glsl", "shaders/fragment.glsl"))
        return false;
    uiQuad = createQuad();

    // 공통
    imgBg = loadImage("bg_menu.png");

    // 시작 화면
    imgTitle = loadImage("title.png");
    imgControls = loadImage("controls_panel.png");
    titleItems[0] = makeItem("game_start", 960, 428);
    titleItems[1] = makeItem("exit_game", 960, 522);

    // 스테이지 선택: 카드 5장, 가로로 328px 간격 (가운데 x = 304 + 328 * i, y = 400 + 274 / 2)
    imgSelectHeader = loadImage("labels/select_stage_header.png");
    imgHintStage = loadImage("hint_stage.png");
    imgStageLocked = loadImage("stages/stage_locked.png");
    for (int i = 0; i < STAGE_CARDS; ++i) {
        std::string n = std::to_string(i + 1);
        stageCards[i].normal = loadImage("stages/stage_" + n + "_normal.png");
        stageCards[i].selected = loadImage("stages/stage_" + n + "_selected.png");
        stageCards[i].center = glm::vec2(304.0f + 328.0f * i, 537.0f);
    }

    // 일시정지
    imgPanelPause = loadImage("panel_pause.png");
    imgPausedHeader = loadImage("labels/paused_header.png");
    imgHintMenu = loadImage("hint_menu.png");
    pauseItems[0] = makeItem("resume", 960, 454);
    pauseItems[1] = makeItem("restart", 960, 550);
    pauseItems[2] = makeItem("stage_select", 960, 644);
    pauseItems[3] = makeItem("main_menu", 960, 740);

    // 종료 확인
    imgPanelConfirm = loadImage("panel_confirm.png");
    imgQuitHeader = loadImage("labels/quit_title_header.png");
    imgQuitMessage = loadImage("labels/quit_message.png");
    imgHintConfirm = loadImage("hint_confirm.png");
    quitItems[0] = makeItem("yes", 720, 634);
    quitItems[1] = makeItem("no", 1200, 634);

    // 게임 오버 (가운데 좌표 = SPEC 표의 x + w/2, y + h/2)
    imgPanelGameOver = loadImage("panel_gameover.png");
    imgGameOverHeader = loadImage("labels/game_over_header.png");
    imgHintGameOver = loadImage("hint_gameover.png");
    imgReasonFireWater = loadImage("labels/reason_fireboy_water.png");
    imgReasonFirePoison = loadImage("labels/reason_fireboy_poison.png");
    imgReasonWaterLava = loadImage("labels/reason_watergirl_lava.png");
    imgReasonWaterPoison = loadImage("labels/reason_watergirl_poison.png");
    imgReasonUnknown = loadImage("labels/reason_wrong_liquid.png");
    overItems[0] = makeItem("retry", 960, 544);
    overItems[1] = makeItem("stage_select", 960, 640);
    overItems[2] = makeItem("main_menu", 960, 735);

    if (imgBg.id == 0 || imgTitle.id == 0)
        std::cout << "메뉴 이미지 일부를 못 읽음 - " << UI_DIR << " 폴더 위치를 확인하세요\n";
    return true;
}

// ===============================================================
// 입력
// ===============================================================

// 창 크기에 맞춘 가상 화면의 배율과 위치 (비율 유지, 남는 곳은 검은 띠)
static void letterbox(int width, int height, float& scale, float& offX, float& offY)
{
    scale = fminf(width / VW, height / VH);
    offX = (width - VW * scale) * 0.5f;
    offY = (height - VH * scale) * 0.5f;
}

static MenuInput readInput(GLFWwindow* window)
{
    // 키마다 지난 프레임 상태를 기억 → "지금 눌림 && 지난번엔 안 눌림"일 때만 한 번 반응
    static const int KEYS[] = {
        GLFW_KEY_UP, GLFW_KEY_DOWN, GLFW_KEY_LEFT, GLFW_KEY_RIGHT,
        GLFW_KEY_W, GLFW_KEY_S, GLFW_KEY_A, GLFW_KEY_D,
        GLFW_KEY_ENTER, GLFW_KEY_KP_ENTER, GLFW_KEY_ESCAPE, GLFW_KEY_R,
    };
    static const int KEY_COUNT = sizeof(KEYS) / sizeof(KEYS[0]);
    static bool prevKey[KEY_COUNT] = {};
    static bool prevMouse = false;
    static glm::vec2 prevCursor(-1.0f);

    bool hit[KEY_COUNT];
    for (int i = 0; i < KEY_COUNT; ++i) {
        bool down = glfwGetKey(window, KEYS[i]) == GLFW_PRESS;
        hit[i] = down && !prevKey[i];
        prevKey[i] = down;   // 상태가 바뀌는 프레임에도 갱신 → 다음 화면에서 Enter가 연달아 먹히지 않음
    }

    MenuInput in;
    in.up      = hit[0] || hit[4];   // ↑, W
    in.down    = hit[1] || hit[5];   // ↓, S
    in.left    = hit[2] || hit[6];   // ←, A
    in.right   = hit[3] || hit[7];   // →, D
    in.confirm = hit[8] || hit[9];   // Enter, 숫자패드 Enter
    in.back    = hit[10];            // ESC
    in.retry   = hit[11];            // R

    bool mouseDown = glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS;
    in.click = mouseDown && !prevMouse;
    prevMouse = mouseDown;

    // 커서 위치(창 좌표) → 프레임버퍼 좌표 → 가상 화면 좌표
    double cx, cy;
    glfwGetCursorPos(window, &cx, &cy);
    int winW, winH, fbW, fbH;
    glfwGetWindowSize(window, &winW, &winH);
    glfwGetFramebufferSize(window, &fbW, &fbH);
    if (winW > 0 && winH > 0 && fbW > 0 && fbH > 0) {
        float scale, offX, offY;
        letterbox(fbW, fbH, scale, offX, offY);
        float fx = (float)cx * fbW / winW;
        float fy = (float)cy * fbH / winH;
        in.mouse = glm::vec2((fx - offX) / scale, (fy - offY) / scale);
    }
    in.mouseMoved = (in.mouse != prevCursor);
    prevCursor = in.mouse;
    return in;
}

// 항목 위에 커서가 있는지 (평소/선택 중 큰 이미지 크기 기준)
static bool isInside(const glm::vec2& p, const glm::vec2& center, float w, float h)
{
    return p.x >= center.x - w * 0.5f && p.x <= center.x + w * 0.5f &&
           p.y >= center.y - h * 0.5f && p.y <= center.y + h * 0.5f;
}

// 목록에서 선택 이동 + 마우스 처리. 결정됐으면 true
//   prevKey / nextKey: 이 화면에서 앞/뒤로 움직이는 키 (세로 목록은 위/아래, 가로 목록은 왼쪽/오른쪽)
static bool navigate(int& sel, int count, bool prevKey, bool nextKey, const MenuInput& in,
                     const Item* items)
{
    if (prevKey) sel = (sel + count - 1) % count;   // 끝에서 누르면 반대쪽 끝으로
    if (nextKey) sel = (sel + 1) % count;

    for (int i = 0; i < count; ++i) {
        float w = fmaxf(items[i].normal.w, items[i].selected.w);
        float h = fmaxf(items[i].normal.h, items[i].selected.h);
        if (!isInside(in.mouse, items[i].center, w, h)) continue;
        if (in.mouseMoved) sel = i;
        if (in.click) { sel = i; return true; }
    }
    return in.confirm;
}

// 스테이지를 처음 상태로 불러와서 플레이 시작
static void startStage(int stage, Game& game, Character& fireboy, Character& watergirl, Level& level)
{
    game.stage = stage;
    game.resetStage(fireboy, watergirl, level);
    game.mode = GameMode::Playing;
}

static void openQuitConfirm(Game& game)
{
    quitReturn = game.mode;
    selQuit = 1;   // 기본 NO
    game.mode = GameMode::QuitConfirm;
}

void updateMenu(GLFWwindow* window, Game& game, Character& fireboy, Character& watergirl, Level& level)
{
    MenuInput in = readInput(window);   // 메뉴가 아닌 상태에서도 매 프레임 읽어서 키 기록을 최신으로

    switch (game.mode) {
    case GameMode::Title:
        if (in.back) { openQuitConfirm(game); break; }
        if (navigate(selTitle, TITLE_COUNT, in.up, in.down, in, titleItems)) {
            if (selTitle == 0) {   // GAME START
                selStage = game.stage - 1;
                game.mode = GameMode::StageSelect;
            } else {               // EXIT GAME
                openQuitConfirm(game);
            }
        }
        break;

    case GameMode::StageSelect:
        if (in.back) { game.mode = GameMode::Title; break; }
        if (navigate(selStage, STAGE_CARDS, in.left || in.up, in.right || in.down, in, stageCards)) {
            if (selStage < Game::LAST_STAGE)   // 아직 없는 스테이지(잠김)는 결정 안 됨
                startStage(selStage + 1, game, fireboy, watergirl, level);
        }
        break;

    case GameMode::Playing:
        if (in.back) {
            selPause = 0;
            game.mode = GameMode::Paused;
        }
        break;

    case GameMode::GameOver:
        if (in.back) { selTitle = 0; game.mode = GameMode::Title; break; }
        if (in.retry) { selOver = 0; startStage(game.stage, game, fireboy, watergirl, level); break; }
        if (navigate(selOver, OVER_COUNT, in.up, in.down, in, overItems)) {
            switch (selOver) {
            case 0: startStage(game.stage, game, fireboy, watergirl, level); break;      // RETRY
            case 1: selStage = game.stage - 1; game.mode = GameMode::StageSelect; break; // STAGE SELECT
            case 2: selTitle = 0; game.mode = GameMode::Title; break;                   // MAIN MENU
            }
            selOver = 0;   // 다음 게임 오버 때는 다시 RETRY부터
        }
        break;

    case GameMode::Paused:
        if (in.back) { game.mode = GameMode::Playing; break; }
        if (navigate(selPause, PAUSE_COUNT, in.up, in.down, in, pauseItems)) {
            switch (selPause) {
            case 0: game.mode = GameMode::Playing; break;                              // RESUME
            case 1: startStage(game.stage, game, fireboy, watergirl, level); break;     // RESTART
            case 2: selStage = game.stage - 1; game.mode = GameMode::StageSelect; break; // STAGE SELECT
            case 3: selTitle = 0; game.mode = GameMode::Title; break;                   // MAIN MENU
            }
        }
        break;

    case GameMode::QuitConfirm:
        if (in.back) { game.mode = quitReturn; break; }
        if (navigate(selQuit, QUIT_COUNT, in.left || in.up, in.right || in.down, in, quitItems)) {
            if (selQuit == 0) glfwSetWindowShouldClose(window, true);   // YES
            else              game.mode = quitReturn;                    // NO
        }
        break;

    case GameMode::Clear:
        if (in.back) { selTitle = 0; game.mode = GameMode::Title; }
        break;
    }
}

bool menuHidesScene(const Game& game)
{
    return game.mode == GameMode::Title || game.mode == GameMode::StageSelect ||
           game.mode == GameMode::QuitConfirm;
}

// ===============================================================
// 그리기
// ===============================================================

// UI 그리기 준비: 직교 투영(y가 아래로 커짐 → SPEC 좌표 그대로), 깊이 검사 끄고 투명도 켜기
static void beginUI()
{
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    uiShader.use();
    uiShader.setMat4("view", glm::mat4(1.0f));
    uiShader.setMat4("projection", glm::ortho(0.0f, VW, VH, 0.0f, -1.0f, 1.0f));
    uiShader.setFloat("emissive", 1.0f);   // 조명 무시 (셰이더가 빛나는 면을 ×1.15 하므로 색에서 상쇄)
    uiShader.setVec2("uvScale", glm::vec2(1.0f));
    uiShader.setVec2("uvOffset", glm::vec2(0.0f));
    uiShader.setInt("tex", 0);
    uiShader.setInt("numPointLights", 0);
    glActiveTexture(GL_TEXTURE0);
}

static void endUI()
{
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDisable(GL_BLEND);
    glEnable(GL_DEPTH_TEST);
}

// 이미지를 왼쪽 위 (x, y)에 원본 크기로 그림.  brightness: 1 = 그대로
static void drawImage(const Image& img, float x, float y, float brightness = 1.0f)
{
    if (img.id == 0) return;
    // 사각형(-0.5 ~ 0.5)을 이미지 크기로 키워 가운데에 놓음.
    // 화면 y가 아래로 커지므로 세로를 -로 뒤집어야 그림이 거꾸로 안 나옴
    glm::mat4 model = glm::translate(glm::mat4(1.0f), glm::vec3(x + img.w * 0.5f, y + img.h * 0.5f, 0.0f));
    model = glm::scale(model, glm::vec3(img.w, -img.h, 1.0f));
    uiShader.setMat4("model", model);
    uiShader.setInt("useTexture", 1);
    uiShader.setVec3("objectColor", glm::vec3(brightness / 1.15f));
    glBindTexture(GL_TEXTURE_2D, img.id);
    uiQuad.draw();
}

static void drawCentered(const Image& img, const glm::vec2& c, float brightness = 1.0f)
{
    drawImage(img, c.x - img.w * 0.5f, c.y - img.h * 0.5f, brightness);
}

static void drawItems(const Item* items, int count, int sel)
{
    for (int i = 0; i < count; ++i)
        drawCentered(i == sel ? items[i].selected : items[i].normal, items[i].center);
}

// 게임 오버 원인 문구: 누가 무엇에 빠졌는지에 맞는 이미지 (모르면 "맞지 않는 액체")
static const Image& reasonImage(const Game& game)
{
    if (game.deathKnown) {
        if (game.deadCharacter == CharacterType::Fire) {
            if (game.deadHazard == HazardType::Water)  return imgReasonFireWater;
            if (game.deadHazard == HazardType::Poison) return imgReasonFirePoison;
        } else {
            if (game.deadHazard == HazardType::Lava)   return imgReasonWaterLava;
            if (game.deadHazard == HazardType::Poison) return imgReasonWaterPoison;
        }
    }
    return imgReasonUnknown;
}

// 지금 뷰포트 전체를 color 색으로 덮음 (alpha: 0 = 그대로, 1 = 그 색으로 꽉 참). 기본은 검은색 = 어둡게
// 셰이더가 색만 칠할 때는 알파가 항상 1이라서, 블렌딩의 "고정 알파"로 투명도를 줌
static void drawDim(float alpha, const glm::vec3& color = glm::vec3(0.0f))
{
    glBlendColor(0.0f, 0.0f, 0.0f, alpha);
    glBlendFunc(GL_CONSTANT_ALPHA, GL_ONE_MINUS_CONSTANT_ALPHA);
    glm::mat4 model = glm::translate(glm::mat4(1.0f), glm::vec3(VW * 0.5f, VH * 0.5f, 0.0f));
    model = glm::scale(model, glm::vec3(VW, VH, 1.0f));
    uiShader.setMat4("model", model);
    uiShader.setInt("useTexture", 0);
    uiShader.setVec3("objectColor", color / 1.15f);   // 셰이더의 빛남 밝기(×1.15) 상쇄
    uiQuad.draw();
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
}

void drawMenu(const Game& game, int width, int height)
{
    GameMode m = game.mode;
    if (m != GameMode::Title && m != GameMode::StageSelect &&
        m != GameMode::Paused && m != GameMode::QuitConfirm && m != GameMode::GameOver)
        return;

    float scale, offX, offY;
    letterbox(width, height, scale, offX, offY);

    // 화면 전체를 덮는 메뉴는 창 전체를 검게 지움 (비율이 안 맞아 남는 곳 = 검은 띠)
    if (menuHidesScene(game)) {
        glViewport(0, 0, width, height);
        glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    }

    beginUI();

    // 일시정지: 멈춘 게임 화면(이미 그려져 있음) 위를 창 전체 어둡게
    if (m == GameMode::Paused) {
        glViewport(0, 0, width, height);
        drawDim(0.55f);
    }
    // 게임 오버: 멈춘 게임 화면 위를 검게 0.6 + 붉은색 (90, 0, 0) 알파 60/255
    if (m == GameMode::GameOver) {
        glViewport(0, 0, width, height);
        drawDim(0.6f);
        drawDim(60.0f / 255.0f, glm::vec3(90.0f / 255.0f, 0.0f, 0.0f));
    }

    // 여기부터는 1920x1080 가상 화면 영역에 그림
    glViewport((int)offX, (int)offY, (int)(VW * scale), (int)(VH * scale));

    switch (m) {
    case GameMode::Title:
        drawImage(imgBg, 0, 0);
        drawImage(imgTitle, 156, 30);
        drawItems(titleItems, TITLE_COUNT, selTitle);
        drawImage(imgControls, 288, 654);
        break;

    case GameMode::StageSelect:
        drawImage(imgBg, 0, 0);
        drawImage(imgSelectHeader, 523, 90);
        for (int i = 0; i < STAGE_CARDS; ++i) {
            bool selected = (i == selStage);
            if (i < Game::LAST_STAGE)
                drawCentered(selected ? stageCards[i].selected : stageCards[i].normal, stageCards[i].center);
            else   // 아직 없는 스테이지: 잠긴 카드 (선택하면 조금 밝게)
                drawCentered(imgStageLocked, stageCards[i].center, selected ? 1.35f : 1.0f);
        }
        drawImage(imgHintStage, 511, 960);
        break;

    case GameMode::Paused:
        drawImage(imgPanelPause, 460, 200);
        drawImage(imgPausedHeader, 704, 240);
        drawItems(pauseItems, PAUSE_COUNT, selPause);
        drawImage(imgHintMenu, 474, 960);
        break;

    case GameMode::QuitConfirm:
        drawImage(imgBg, 0, 0);
        drawDim(0.5f);
        drawImage(imgPanelConfirm, 410, 290);
        drawImage(imgQuitHeader, 576, 325);
        drawImage(imgQuitMessage, 509, 485);
        drawItems(quitItems, QUIT_COUNT, selQuit);
        drawImage(imgHintConfirm, 449, 960);
        break;

    case GameMode::GameOver:
        drawImage(imgPanelGameOver, 460, 180);
        drawImage(imgGameOverHeader, 484, 210);
        drawCentered(reasonImage(game), glm::vec2(960, 421));   // 문구 길이가 달라도 가운데 정렬
        drawItems(overItems, OVER_COUNT, selOver);
        drawImage(imgHintGameOver, 472, 960);
        break;

    default:
        break;
    }

    endUI();
    glViewport(0, 0, width, height);
}
