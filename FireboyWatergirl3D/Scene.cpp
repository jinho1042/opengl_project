#include "Scene.h"
#include "Shader.h"
#include "Mesh.h"
#include "Texture.h"
#include "Camera.h"
#include "Character.h"
#include "Level.h"
#include "GameState.h"
#include <gl/glm/gtc/matrix_transform.hpp>
#include <cmath>
#include <iostream>
#include <string>

// ---------------- 이 파일 안에서만 쓰는 것들 ----------------
static Shader gShader;
static Mesh   gCube;
static Mesh   gQuad;

static GLuint texWall, texFloor, texLava, texWater, texPoison;
static GLuint texTitle, texGameOver, texClear, texAllClear;
static GLuint texStage[Game::LAST_STAGE];

static const glm::vec3 MAIN_LIGHT_POS(6.0f, 26.0f, -24.0f);   // 방 앞쪽 높은 곳 (계단식 지형 앞면이 잘 보이게)
static const glm::vec3 MAIN_LIGHT_COLOR(0.85f, 0.82f, 0.78f);   // 살짝 어둡게: 용암 빛이 잘 보이도록
static const int MAX_POINT_LIGHTS = 8;                          // fragment.glsl과 같은 값

// 텍스처 입힌 박스 하나 그리기 (center = 박스 한가운데)
//   uvScale : 텍스처 반복 횟수 (박스가 크면 크게 해야 안 늘어나 보임)
//   uvOffset: 텍스처를 밀어내는 양 (시간에 따라 바꾸면 흐르는 것처럼 보임)
//   emissive: 0 = 보통, 1 = 스스로 빛남
static void drawTexturedBox(const glm::vec3& center, const glm::vec3& size, GLuint texture,
                            const glm::vec2& uvScale, const glm::vec2& uvOffset = glm::vec2(0.0f),
                            float emissive = 0.0f)
{
    glm::mat4 model = glm::translate(glm::mat4(1.0f), center);
    model = glm::scale(model, size);

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, texture);

    gShader.setMat4("model", model);
    gShader.setVec3("objectColor", glm::vec3(1.0f));   // 텍스처 색 그대로
    gShader.setInt("useTexture", texture != 0 ? 1 : 0);
    gShader.setVec2("uvScale", uvScale);
    gShader.setVec2("uvOffset", uvOffset);
    gShader.setFloat("emissive", emissive);
    gCube.draw();
}

// 색만 칠한 박스 (center = 박스 한가운데)
static void drawColorBox(const glm::mat4& parent, const glm::vec3& offset, const glm::vec3& size,
                         const glm::vec3& color, float emissive = 0.0f)
{
    glm::mat4 model = glm::translate(parent, offset);
    model = glm::scale(model, size);
    gShader.setMat4("model", model);
    gShader.setVec3("objectColor", color);
    gShader.setInt("useTexture", 0);
    gShader.setFloat("emissive", emissive);
    gCube.draw();
}

// 블록 크기에 맞는 텍스처 반복 횟수 (2칸마다 텍스처 한 장)
// 큐브의 각 면은 자기 면의 두 축으로 0~1 텍스처 좌표를 가지므로,
// 가장 큰 두 축(= 눈에 잘 보이는 큰 면) 기준으로 맞춤
//   벽 (22 x 6 x 1)  → x, y  → (11, 3)
//   벽 (1 x 6 x 20)  → z, y  → (10, 3)
//   바닥 (20 x 0.5 x 20) → x, z → (10, 10)
static glm::vec2 uvScaleForSize(const glm::vec3& size)
{
    const float TILE = 2.0f;
    float u, v;
    if (size.x <= size.y && size.x <= size.z) { u = size.z; v = size.y; }   // x가 제일 얇음 → 옆면(z, y)
    else if (size.z <= size.y)                { u = size.x; v = size.y; }   // z가 제일 얇음 → 앞면(x, y)
    else                                      { u = size.x; v = size.z; }   // y가 제일 얇음 → 윗면(x, z)
    return glm::vec2(fmaxf(1.0f, u / TILE), fmaxf(1.0f, v / TILE));
}

// 출구 문: 색깔 문틀 + 안쪽 빛나는 판 + 위에 표식
// 주인이 문 앞에 서 있으면 판이 더 밝게 빛남
static void drawExit(const Exit& exit, float time)
{
    bool fire = (exit.owner == CharacterType::Fire);
    glm::vec3 frameColor = fire ? glm::vec3(0.85f, 0.25f, 0.08f) : glm::vec3(0.12f, 0.40f, 0.90f);
    glm::vec3 glowColor  = fire ? glm::vec3(1.00f, 0.55f, 0.15f) : glm::vec3(0.35f, 0.75f, 1.00f);

    const float W = 1.6f, H = 2.4f, D = 0.3f, T = 0.2f;   // 너비, 높이, 두께, 문틀 굵기
    glm::mat4 base = glm::translate(glm::mat4(1.0f), exit.position);

    // 문틀 (왼쪽 기둥, 오른쪽 기둥, 위 가로대)
    drawColorBox(base, glm::vec3(-(W - T) * 0.5f, H * 0.5f, 0.0f), glm::vec3(T, H, D), frameColor);
    drawColorBox(base, glm::vec3( (W - T) * 0.5f, H * 0.5f, 0.0f), glm::vec3(T, H, D), frameColor);
    drawColorBox(base, glm::vec3(0.0f, H - T * 0.5f, 0.0f), glm::vec3(W, T, D), frameColor);

    // 안쪽 판: 천천히 숨 쉬듯 밝아졌다 어두워짐, 도착하면 최대로
    float pulse = 0.45f + 0.15f * sinf(time * 3.0f);
    float glow = exit.occupied ? 1.0f : pulse;
    drawColorBox(base, glm::vec3(0.0f, (H - T) * 0.5f, 0.05f), glm::vec3(W - 2 * T, H - T, 0.08f), glowColor, glow);

    // 위 표식: 45도 돌린 작은 큐브가 천천히 회전
    glm::mat4 mark = glm::translate(base, glm::vec3(0.0f, H + 0.35f, 0.0f));
    mark = glm::rotate(mark, time * 1.5f, glm::vec3(0.0f, 1.0f, 0.0f));
    mark = glm::rotate(mark, glm::radians(45.0f), glm::vec3(0.0f, 0.0f, 1.0f));
    drawColorBox(mark, glm::vec3(0.0f), glm::vec3(0.3f), glowColor, 0.8f);
}

bool initScene()
{
    glEnable(GL_DEPTH_TEST);

    if (!gShader.load("shaders/vertex.glsl", "shaders/fragment.glsl")) {
        std::cout << "셰이더 로드 실패 - shaders 폴더 위치를 확인하세요\n";
        return false;
    }
    gCube = createCube();
    gQuad = createQuad();

    texWall     = loadTexture("textures/stone_wall.png");
    texFloor    = loadTexture("textures/stone_floor.png");
    texLava     = loadTexture("textures/lava.png");
    texWater    = loadTexture("textures/water.png");
    texPoison   = loadTexture("textures/poison.png");
    texTitle    = loadTexture("textures/screen_title.png");
    texGameOver = loadTexture("textures/screen_gameover.png");
    texClear    = loadTexture("textures/screen_clear.png");
    texAllClear = loadTexture("textures/screen_allclear.png");
    for (int i = 0; i < Game::LAST_STAGE; ++i) {
        std::string path = "textures/screen_stage" + std::to_string(i + 1) + ".png";
        texStage[i] = loadTexture(path.c_str());
    }
    if (!texWall || !texFloor || !texLava || !texWater || !texPoison)
        std::cout << "텍스처 일부를 못 읽음 - textures 폴더 위치를 확인하세요 (색만으로 그려짐)\n";

    gShader.use();
    gShader.setInt("tex", 0);   // 셰이더의 tex는 0번 텍스처 슬롯을 읽음
    return true;
}

void drawScene(const Camera& cam, float aspect,
               const Character& fireboy, const Character& watergirl,
               const Level& level, const Game& game, float time)
{
    gShader.use();
    gShader.setMat4("view", cam.viewMatrix());
    gShader.setMat4("projection", cam.projectionMatrix(aspect));
    gShader.setVec3("viewPos", cam.eyePosition());
    gShader.setVec3("lightPos", MAIN_LIGHT_POS);
    gShader.setVec3("lightColor", MAIN_LIGHT_COLOR);

    // ---- 점광원: 용암 위 붉은 빛(깜빡임), 독액 위 초록 빛 ----
    // 여러 sin을 섞으면 불규칙하게 깜빡이는 것처럼 보임
    float flicker = 2.6f + 0.4f * sinf(time * 7.0f) + 0.3f * sinf(time * 13.0f + 1.0f);
    int lightCount = 0;
    for (const Hazard& h : game.hazards) {
        if (lightCount >= MAX_POINT_LIGHTS) break;
        glm::vec3 color;
        if (h.type == HazardType::Lava)        color = glm::vec3(1.0f, 0.35f, 0.05f) * flicker;
        else if (h.type == HazardType::Poison) color = glm::vec3(0.3f, 0.9f, 0.1f) * 0.6f;
        else continue;   // 물은 빛 없음
        std::string idx = std::to_string(lightCount);
        gShader.setVec3(("pointLightPos[" + idx + "]").c_str(), h.position + glm::vec3(0.0f, 0.8f, 0.0f));
        gShader.setVec3(("pointLightColor[" + idx + "]").c_str(), color);
        lightCount++;
    }
    gShader.setInt("numPointLights", lightCount);

    // ---- 바닥, 벽, 턱 : 방민 Level의 블록 중 material 이 지정된 것에 텍스처를 입힘 ----
    for (const StaticBlock& b : level.blocks) {
        if (b.material == Material::Color) continue;   // 색만 쓰는 블록은 level.draw()가 그림
        GLuint tex = (b.material == Material::StoneFloor) ? texFloor : texWall;
        glm::vec3 center = b.position + glm::vec3(0.0f, b.size.y * 0.5f, 0.0f);   // Level은 바닥면 가운데 기준
        drawTexturedBox(center, b.size, tex, uvScaleForSize(b.size));
    }

    // ---- 웅덩이 (GameState의 hazards) : uvOffset을 시간에 따라 바꿔서 흐르게 ----
    for (const Hazard& h : game.hazards) {
        glm::vec3 size(h.size.x, 0.05f, h.size.y);
        glm::vec3 center = h.position + glm::vec3(0.0f, 0.035f, 0.0f);
        glm::vec2 uv(h.size.x * 0.5f, h.size.y * 0.5f);
        if (h.type == HazardType::Lava)
            drawTexturedBox(center, size, texLava, uv, glm::vec2(time * 0.03f, time * 0.015f), 0.7f);
        else if (h.type == HazardType::Water)
            drawTexturedBox(center, size, texWater, uv, glm::vec2(-time * 0.02f, time * 0.03f), 0.15f);
        else
            drawTexturedBox(center, size, texPoison, uv, glm::vec2(time * 0.01f, -time * 0.02f), 0.35f);
    }

    // ---- 여기부터는 텍스처 없이 색만 쓰는 물체 ----
    // 위에서 쓴 텍스처/빛남 설정이 남아 있으면 캐릭터와 상자까지 용암처럼 보이므로 초기화
    gShader.setInt("useTexture", 0);
    gShader.setFloat("emissive", 0.0f);
    gShader.setVec2("uvScale", glm::vec2(1.0f));
    gShader.setVec2("uvOffset", glm::vec2(0.0f));

    // 출구 2개
    for (const Exit& e : game.exits)
        drawExit(e, time);

    // 캐릭터 (두 화면 모두 둘 다 그림)
    // 단, 벽 때문에 카메라가 머리 바로 뒤까지 당겨졌으면 그 캐릭터는 안 그림
    // (몸이 화면을 꽉 채우는 대신 캐릭터 눈으로 보는 1인칭처럼 보임)
    gShader.setInt("useTexture", 0);
    gShader.setFloat("emissive", 0.0f);
    auto tooClose = [&](const Character& c) {
        return glm::length(cam.eyePosition() - (c.position + glm::vec3(0.0f, 1.4f, 0.0f))) < 2.3f;
    };
    if (!tooClose(fireboy))   fireboy.draw(gShader, gCube);
    if (!tooClose(watergirl)) watergirl.draw(gShader, gCube);

    // 상자, 색 블록, 발판, 레버, 스위치 (방민 Level.cpp)
    level.draw(gShader, gCube);
}

void drawOverlay(const Game& game)
{
    GLuint tex = 0;
    if (game.mode == GameMode::Title)         tex = texTitle;
    else if (game.mode == GameMode::GameOver) tex = texGameOver;
    else if (game.mode == GameMode::Clear)    tex = (game.stage >= Game::LAST_STAGE) ? texAllClear : texClear;
    else if (game.bannerTime > 0.0f && game.stage >= 1 && game.stage <= Game::LAST_STAGE)
        tex = texStage[game.stage - 1];      // 플레이 시작 직후 "STAGE n" 안내
    if (tex == 0) return;

    // 3D 장면 위에 덮어 그림: 깊이 검사 끄고, png 투명도(알파)로 뒤 화면이 비치게
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    gShader.use();
    // 뷰/투영을 단위 행렬로 → 화면 좌표(-1 ~ 1)에 바로 그림. 사각형(-0.5 ~ 0.5)을 2배로 키워 화면 전체를 덮음
    gShader.setMat4("view", glm::mat4(1.0f));
    gShader.setMat4("projection", glm::mat4(1.0f));
    gShader.setMat4("model", glm::scale(glm::mat4(1.0f), glm::vec3(2.0f, 2.0f, 1.0f)));
    gShader.setInt("useTexture", 1);
    gShader.setFloat("emissive", 1.0f);                         // 조명 무시하고 그림 색 그대로
    gShader.setVec3("objectColor", glm::vec3(1.0f / 1.15f));    // 셰이더의 빛남 밝기(×1.15) 상쇄
    gShader.setVec2("uvScale", glm::vec2(1.0f));
    gShader.setVec2("uvOffset", glm::vec2(0.0f));

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, tex);
    gQuad.draw();

    glDisable(GL_BLEND);
    glEnable(GL_DEPTH_TEST);
}
