#include "Level.h"
#include "Character.h"
#include "Shader.h"
#include "Mesh.h"
#include <gl/glm/gtc/matrix_transform.hpp>
#include <cmath>

static const float EPS = 0.001f;           // 면끼리 딱 붙은 걸 겹친 걸로 잘못 판단하지 않도록 여유
static const float GRAVITY = 20.0f;        // Character와 같은 중력
static const float LEVER_MAX_ANGLE = 0.6f;    // 손잡이 최대 기울기 (라디안)
static const float LEVER_BASE_HEIGHT = 0.25f; // 받침 높이 (캐릭터가 걸어서 올라설 수 있는 높이)
static const float LEVER_BASE_LONG = 0.8f;    // 받침 길이 (미는 축 방향)
static const float LEVER_BASE_WIDE = 0.5f;    // 받침 너비 (미는 축과 수직 방향)
static const float HANDLE_LENGTH = 0.85f;     // 손잡이 길이 (받침 윗면 ~ 끝)
static const float HANDLE_THICK = 0.1f;       // 손잡이 막대 두께 (충돌용)
static const float LEVER_RETURN_SPEED = 3.0f; // 안 밀 때 원래 쪽으로 돌아가는 / 넘어가는 속도 (초당 라디안)

// ---------------- 색 / 충돌 기본 함수 ----------------
glm::vec3 linkColorRGB(LinkColor color)
{
    switch (color) {
    case LinkColor::Yellow: return glm::vec3(0.95f, 0.80f, 0.10f);
    case LinkColor::Purple: return glm::vec3(0.65f, 0.25f, 0.85f);
    case LinkColor::Pink:   return glm::vec3(0.95f, 0.40f, 0.65f);
    case LinkColor::White:  return glm::vec3(0.90f, 0.90f, 0.88f);
    case LinkColor::Cyan:   return glm::vec3(0.20f, 0.85f, 0.85f);
    case LinkColor::Red:    return glm::vec3(0.85f, 0.15f, 0.15f);
    }
    return glm::vec3(1.0f);
}

AABB makeAABB(const glm::vec3& bottomCenter, const glm::vec3& size)
{
    glm::vec3 half(size.x * 0.5f, 0.0f, size.z * 0.5f);
    return { bottomCenter - half, bottomCenter + half + glm::vec3(0.0f, size.y, 0.0f) };
}

AABB characterAABB(const glm::vec3& feetPos)
{
    return makeAABB(feetPos, glm::vec3(CHAR_HALF * 2.0f, CHAR_HEIGHT, CHAR_HALF * 2.0f));
}

bool overlapXZ(const AABB& a, const AABB& b)
{
    return a.min.x < b.max.x - EPS && a.max.x > b.min.x + EPS &&
           a.min.z < b.max.z - EPS && a.max.z > b.min.z + EPS;
}

bool overlap3D(const AABB& a, const AABB& b)
{
    return overlapXZ(a, b) && a.min.y < b.max.y - EPS && a.max.y > b.min.y + EPS;
}

bool axisPushOut(const AABB& moving, int axis, float delta, const AABB& solid, float& fix)
{
    if (!overlap3D(moving, solid)) return false;
    if (delta > 0.0f) fix = solid.min[axis] - moving.max[axis];   // +방향으로 들어옴 → solid의 - 쪽 면에 붙임
    else              fix = solid.max[axis] - moving.min[axis];   // -방향으로 들어옴 → solid의 + 쪽 면에 붙임
    return true;
}

static AABB shifted(const AABB& a, const glm::vec3& d)
{
    return { a.min + d, a.max + d };
}

bool isStandingOn(const Character& c, const AABB& surface)
{
    return c.onGround && fabsf(c.position.y - surface.max.y) < 0.02f &&
           overlapXZ(characterAABB(c.position), surface);
}

static bool boxStandingOn(const Box& box, const AABB& surface)
{
    return box.onGround && fabsf(box.position.y - surface.max.y) < 0.02f &&
           overlapXZ(box.bounds(), surface);
}

// ---------------- 레버 모양 ----------------
// 받침: 바닥에 낮게 깔린 단단한 판 (STEP_UP 보다 낮아서 밀다 보면 올라섬)
AABB leverBaseAABB(const Lever& lever)
{
    glm::vec3 size = (lever.axis == 0) ? glm::vec3(LEVER_BASE_LONG, LEVER_BASE_HEIGHT, LEVER_BASE_WIDE)
                                       : glm::vec3(LEVER_BASE_WIDE, LEVER_BASE_HEIGHT, LEVER_BASE_LONG);
    return makeAABB(lever.position, size);
}

// 손잡이: 뿌리(받침 가운데) ~ 끝까지 기울어진 막대 전체를 감싸는 상자
//   기울어진 쪽에서 다가오면 손잡이 끝(가장 튀어나온 곳)에 닿고, 반대쪽에서는 뿌리에 막힘
AABB leverHandleAABB(const Lever& lever)
{
    glm::vec3 bottom = lever.position + glm::vec3(0.0f, LEVER_BASE_HEIGHT, 0.0f);
    float root = lever.position[lever.axis];
    float tip = root + HANDLE_LENGTH * sinf(lever.angle);
    float lo = fminf(root, tip) - HANDLE_THICK * 0.5f;
    float hi = fmaxf(root, tip) + HANDLE_THICK * 0.5f;
    bottom[lever.axis] = (lo + hi) * 0.5f;
    glm::vec3 size = (lever.axis == 0) ? glm::vec3(hi - lo, HANDLE_LENGTH, LEVER_BASE_WIDE)
                                       : glm::vec3(LEVER_BASE_WIDE, HANDLE_LENGTH, hi - lo);
    return makeAABB(bottom, size);
}

// ---------------- 테스트용 배치 ----------------
void Level::buildTestLevel()
{
    // 바닥: 20 x 20, 윗면이 y = 0
    StaticBlock floor;
    floor.position = glm::vec3(0.0f, -0.5f, 0.0f);
    floor.size = glm::vec3(20.0f, 0.5f, 20.0f);
    floor.color = glm::vec3(0.5f, 0.5f, 0.45f);
    floor.material = Material::StoneFloor;
    blocks.push_back(floor);

    // 바깥 벽 4개 (높이 6): 바닥 밖으로 떨어지지 않게 둘러쌈
    const float wallH = 6.0f;
    const glm::vec3 wallColor(0.38f, 0.36f, 0.30f);
    StaticBlock wall;
    wall.color = wallColor;
    wall.material = Material::StoneWall;
    wall.size = glm::vec3(22.0f, wallH, 1.0f);
    wall.position = glm::vec3(0.0f, 0.0f, 10.5f);   blocks.push_back(wall);   // 앞 (+z)
    wall.position = glm::vec3(0.0f, 0.0f, -10.5f);  blocks.push_back(wall);   // 뒤 (-z)
    wall.size = glm::vec3(1.0f, wallH, 20.0f);
    wall.position = glm::vec3(10.5f, 0.0f, 0.0f);   blocks.push_back(wall);   // 오른쪽 (+x)
    wall.position = glm::vec3(-10.5f, 0.0f, 0.0f);  blocks.push_back(wall);   // 왼쪽 (-x)

    // 상자 1: 웅덩이 너머 정면 (앞으로 밀면 보라 스위치 1 위에 올라감)
    Box box1;
    box1.position = glm::vec3(0.0f, 0.0f, 7.0f);
    boxes.push_back(box1);

    // 상자 2: 높은 턱 위 (엘리베이터로 올라가서 턱 끝(-z 쪽, z = 5)으로 밀면 아래로 떨어짐 - 낙하 테스트용)
    Box box2;
    box2.position = glm::vec3(7.5f, 3.0f, 6.5f);
    boxes.push_back(box2);

    // 높은 턱 (점프로는 못 올라감, 보라 엘리베이터로 올라가야 함)
    StaticBlock ledge;
    ledge.position = glm::vec3(7.0f, 0.0f, 7.0f);
    ledge.size = glm::vec3(4.0f, 3.0f, 4.0f);
    ledge.material = Material::StoneWall;
    blocks.push_back(ledge);

    // 보라 엘리베이터 (세로): 턱 바로 옆, 바닥(높이 0.3)에서 턱 높이(3.0)까지
    Platform elevator;
    elevator.color = LinkColor::Purple;
    elevator.startPos = glm::vec3(4.0f, 0.0f, 7.0f);
    elevator.moveDir = glm::vec3(0.0f, 1.0f, 0.0f);
    elevator.distance = 2.7f;
    elevator.size = glm::vec3(2.0f, 0.3f, 2.0f);
    platforms.push_back(elevator);

    // 보라 스위치 2개 (둘 중 하나만 눌려도 엘리베이터가 올라감)
    Switch s1;
    s1.color = LinkColor::Purple;
    s1.position = glm::vec3(0.0f, 0.0f, 9.0f);    // 상자를 앞으로 밀어서 올려놓는 자리
    switches.push_back(s1);
    Switch s2;
    s2.color = LinkColor::Purple;
    s2.position = glm::vec3(-3.0f, 0.0f, 8.0f);   // 캐릭터가 밟고 있는 자리
    switches.push_back(s2);

    // 노란 레버: x 방향 (처음엔 -x 쪽으로 기울어 꺼짐 → -x 쪽에서 +x 방향으로 중간 넘게 밀면 켜짐)
    Lever lever;
    lever.color = LinkColor::Yellow;
    lever.position = glm::vec3(-4.0f, 0.0f, 1.0f);
    lever.axis = 0;
    levers.push_back(lever);

    // 노란 발판 (가로): 공중에 떠서 z 방향으로 4칸 왕복, 점프로 올라탈 수 있음
    Platform bridge;
    bridge.color = LinkColor::Yellow;
    bridge.startPos = glm::vec3(-6.0f, 1.2f, 3.0f);
    bridge.moveDir = glm::vec3(0.0f, 0.0f, 1.0f);
    bridge.distance = 4.0f;
    bridge.size = glm::vec3(2.0f, 0.3f, 2.0f);
    platforms.push_back(bridge);
}

// ---------------- 충돌 계산 ----------------
std::vector<AABB> Level::walls() const
{
    std::vector<AABB> result;
    for (const StaticBlock& b : blocks)  result.push_back(b.bounds());
    for (const Platform& p : platforms)  result.push_back(p.bounds());
    for (const Lever& l : levers)        result.push_back(leverBaseAABB(l));
    return result;
}

std::vector<AABB> Level::cameraBlockers() const
{
    std::vector<AABB> result = walls();
    for (const Box& bx : boxes) result.push_back(bx.bounds());
    return result;
}

bool Level::pushBox(Box& box, int axis, float delta, Character& other)
{
    glm::vec3 d(0.0f);
    d[axis] = delta;
    AABB moved = shifted(box.bounds(), d);

    // 벽/발판/레버/다른 상자에 막히면 못 밈
    for (const AABB& w : walls())
        if (overlap3D(moved, w)) return false;
    for (const Lever& l : levers)
        if (overlap3D(moved, leverHandleAABB(l))) return false;
    for (const Box& otherBox : boxes)
        if (&otherBox != &box && overlap3D(moved, otherBox.bounds())) return false;

    // 밀려난 자리에 다른 캐릭터가 (상자 위가 아니라 옆에) 있으면 못 밈
    bool otherRiding = isStandingOn(other, box.bounds());
    if (!otherRiding && overlap3D(moved, characterAABB(other.position))) return false;

    box.position += d;
    if (otherRiding) other.position += d;   // 위에 탄 캐릭터도 같이
    return true;
}

bool Level::pushLever(Lever& lever, float delta)
{
    float pushSign = (delta > 0.0f) ? 1.0f : -1.0f;
    float sideSign = lever.on ? 1.0f : -1.0f;     // 지금 기울어 있는 쪽
    if (pushSign == sideSign) return false;        // 이미 그쪽으로 넘어가 있음 → 더 못 밂 (막힘)

    float maxTip = HANDLE_LENGTH * sinf(LEVER_MAX_ANGLE);
    float tip = HANDLE_LENGTH * sinf(lever.angle) + delta;
    tip = fmaxf(-maxTip, fminf(maxTip, tip));
    lever.angle = asinf(tip / HANDLE_LENGTH);
    lever.pushed = true;

    if (tip * pushSign > 0.0f) lever.on = (pushSign > 0.0f);   // 중간을 넘김 → 반대쪽으로 전환
    return true;
}

// ---------------- 매 프레임 갱신 ----------------
void Level::update(float deltaTime, Character& a, Character& b)
{
    Character* chars[2] = { &a, &b };

    // 1. 레버: 밀리는 중이 아니면 지금 상태 쪽 끝으로 이동
    //    (중간 전에 멈추면 원래 쪽으로 돌아가고, 중간을 넘겨 상태가 바뀌었으면 반대쪽으로 넘어감)
    //    밀기 자체는 캐릭터가 움직일 때 pushLever()에서 처리
    for (Lever& lever : levers) {
        if (!lever.pushed) {
            float target = lever.on ? LEVER_MAX_ANGLE : -LEVER_MAX_ANGLE;
            float step = LEVER_RETURN_SPEED * deltaTime;
            if (lever.angle < target) lever.angle = fminf(target, lever.angle + step);
            else                      lever.angle = fmaxf(target, lever.angle - step);
        }
        lever.pushed = false;   // 다음 프레임에 다시 판단
    }

    // 2. 스위치: 캐릭터나 상자의 중심이 스위치 위에 있으면 눌림 (가장자리에 살짝 걸친 건 안 침)
    for (Switch& sw : switches) {
        auto onPlate = [&](const glm::vec3& feet, bool grounded) {
            return grounded && fabsf(feet.y - sw.position.y) < 0.15f &&
                   fabsf(feet.x - sw.position.x) < sw.size.x * 0.5f &&
                   fabsf(feet.z - sw.position.z) < sw.size.y * 0.5f;
        };
        bool pressed = false;
        for (const Box& bx : boxes)
            if (onPlate(bx.position, bx.onGround)) pressed = true;
        for (Character* c : chars)
            if (onPlate(c->position, c->onGround)) pressed = true;
        sw.pressed = pressed;
        float target = pressed ? 1.0f : 0.0f;
        float step = 8.0f * deltaTime;
        if (sw.sink < target) sw.sink = fminf(target, sw.sink + step);
        else                  sw.sink = fmaxf(target, sw.sink - step);
    }

    // 3. 색별 연결: 같은 색 레버가 켜져 있거나 스위치가 하나라도 눌려 있으면 작동
    for (Platform& p : platforms) {
        p.active = false;
        for (const Lever& l : levers)    if (l.color == p.color && l.on)       p.active = true;
        for (const Switch& s : switches) if (s.color == p.color && s.pressed)  p.active = true;
    }

    // 4. 발판 이동: 지나갈 자리가 막히면 멈춤, 위에 탄 것들은 같이 이동
    const float LOOP_PAUSE = 1.5f;   // 왕복 발판이 끝에서 멈추는 시간 (타고 내리기 쉽게)
    for (Platform& p : platforms) {
        // [송진호 추가] 왕복 발판: 끝에 도착하면 잠깐 쉬었다가 방향을 바꿈
        if (!p.active) { p.returning = false; p.wait = 0.0f; }
        else if (p.loop) {
            bool atEnd = p.returning ? (p.offset <= 1e-4f) : (p.offset >= p.distance - 1e-4f);
            if (atEnd) {
                p.wait += deltaTime;
                if (p.wait >= LOOP_PAUSE) { p.returning = !p.returning; p.wait = 0.0f; }
            }
        }
        float target = p.active ? ((p.loop && p.returning) ? 0.0f : p.distance) : 0.0f;
        float maxStep = p.speed * deltaTime;
        float step = fmaxf(-maxStep, fminf(maxStep, target - p.offset));
        if (step == 0.0f) continue;

        glm::vec3 d = p.moveDir * step;
        AABB now = p.bounds();
        AABB next = shifted(now, d);

        // 발판 위에 탄 상자 / 캐릭터 (캐릭터는 발판 위의 상자 위에 서 있어도 같이 탐)
        std::vector<bool> boxRides(boxes.size());
        for (size_t k = 0; k < boxes.size(); ++k)
            boxRides[k] = boxStandingOn(boxes[k], now);
        bool rides[2];
        for (int i = 0; i < 2; ++i) {
            rides[i] = isStandingOn(*chars[i], now);
            for (size_t k = 0; k < boxes.size(); ++k)
                if (boxRides[k] && isStandingOn(*chars[i], boxes[k].bounds())) rides[i] = true;
        }

        // 타고 있지 않은 상자나 캐릭터가 지나갈 자리에 있으면 멈춤
        bool blocked = false;
        for (size_t k = 0; k < boxes.size(); ++k)
            if (!boxRides[k] && overlap3D(next, boxes[k].bounds())) blocked = true;
        for (int i = 0; i < 2; ++i)
            if (!rides[i] && overlap3D(next, characterAABB(chars[i]->position))) blocked = true;
        if (blocked) continue;

        p.offset += step;
        for (size_t k = 0; k < boxes.size(); ++k)
            if (boxRides[k]) boxes[k].position += d;
        for (int i = 0; i < 2; ++i)
            if (rides[i]) chars[i]->position += d;
    }

    // 5. 상자 중력: y축으로 이동한 뒤 겹치면 보정 (캐릭터와 같은 axisPushOut 사용)
    //    아래로 가다 부딪히면 착지, 아무것도 안 부딪히면 공중 (블록 끝에서 밀려나면 떨어짐)
    for (Box& box : boxes) {
        box.velocityY -= GRAVITY * deltaTime;
        float dy = box.velocityY * deltaTime;
        box.position.y += dy;
        box.onGround = false;

        std::vector<AABB> solids = walls();
        for (const Lever& l : levers)   solids.push_back(leverHandleAABB(l));
        for (Character* c : chars)      solids.push_back(characterAABB(c->position));   // 캐릭터 머리 위에도 얹힘
        for (const Box& otherBox : boxes)                                                // 다른 상자 위에도 쌓임
            if (&otherBox != &box) solids.push_back(otherBox.bounds());
        for (const AABB& s : solids) {
            float fix;
            if (axisPushOut(box.bounds(), 1, dy, s, fix)) {
                box.position.y += fix;
                if (dy < 0.0f) box.onGround = true;
                box.velocityY = 0.0f;
            }
        }
    }
}

// [송진호 추가] 키로 레버 켜고 끄기
bool Level::toggleNearestLever(const glm::vec3& pos)
{
    const float RANGE = 2.0f;      // 이 거리 안에 있는 레버만
    Lever* nearest = nullptr;
    float best = RANGE;
    for (Lever& l : levers) {
        if (fabsf(pos.y - l.position.y) > 1.0f) continue;   // 다른 층 레버는 제외
        float dx = pos.x - l.position.x, dz = pos.z - l.position.z;
        float dist = sqrtf(dx * dx + dz * dz);
        if (dist < best) { best = dist; nearest = &l; }
    }
    if (!nearest) return false;
    nearest->on = !nearest->on;    // 손잡이 각도는 update()에서 따라감
    return true;
}

// ---------------- 그리기 ----------------
static void drawPart(const Shader& shader, const Mesh& cube,
    const glm::mat4& matrix, const glm::vec3& size, const glm::vec3& color)
{
    shader.setMat4("model", glm::scale(matrix, size));
    shader.setVec3("objectColor", color);
    cube.draw();
}

// 바닥면 가운데 기준 상자 그리기
static void drawSolid(const Shader& shader, const Mesh& cube,
    const glm::vec3& bottomCenter, const glm::vec3& size, const glm::vec3& color)
{
    glm::mat4 m = glm::translate(glm::mat4(1.0f), bottomCenter + glm::vec3(0.0f, size.y * 0.5f, 0.0f));
    drawPart(shader, cube, m, size, color);
}

void Level::draw(const Shader& shader, const Mesh& cube) const
{
    // 상자들 (갈색)
    for (const Box& bx : boxes)
        drawSolid(shader, cube, bx.position, glm::vec3(bx.size), glm::vec3(0.55f, 0.35f, 0.15f));

    // 안 움직이는 블록
    // (텍스처가 있는 블록은 Scene.cpp에서 그리므로 여기서는 건너뜀)
    for (const StaticBlock& b : blocks) {
        if (b.material != Material::Color) continue;
        drawSolid(shader, cube, b.position, b.size, b.color);
    }

    // 움직이는 발판 (연결된 색)
    for (const Platform& p : platforms)
        drawSolid(shader, cube, p.position(), p.size, linkColorRGB(p.color));

    // 스위치: 어두운 받침 + 색깔 버튼 (눌리면 내려감)
    for (const Switch& s : switches) {
        glm::vec3 color = linkColorRGB(s.color);
        drawSolid(shader, cube, s.position, glm::vec3(s.size.x, 0.05f, s.size.y), color * 0.35f);
        float buttonHeight = 0.15f - 0.1f * s.sink;
        drawSolid(shader, cube, s.position + glm::vec3(0.0f, 0.05f, 0.0f),
                  glm::vec3(s.size.x * 0.6f, buttonHeight, s.size.y * 0.6f), color);
    }

    // 레버: 받침 → 손잡이(받침의 자식, 축 방향으로 기울어짐) → 손잡이 끝 공
    for (const Lever& l : levers) {
        glm::vec3 color = linkColorRGB(l.color);
        bool alongX = (l.axis == 0);
        AABB base = leverBaseAABB(l);
        drawSolid(shader, cube, l.position, base.max - base.min, color * 0.5f);

        glm::mat4 pivot = glm::translate(glm::mat4(1.0f), l.position + glm::vec3(0.0f, LEVER_BASE_HEIGHT, 0.0f));
        // +축 쪽으로 기울이기: x축 레버는 z축 기준 회전, z축 레버는 x축 기준 회전
        if (alongX) pivot = glm::rotate(pivot, -l.angle, glm::vec3(0.0f, 0.0f, 1.0f));
        else        pivot = glm::rotate(pivot,  l.angle, glm::vec3(1.0f, 0.0f, 0.0f));

        glm::mat4 stick = glm::translate(pivot, glm::vec3(0.0f, HANDLE_LENGTH * 0.5f, 0.0f));
        drawPart(shader, cube, stick, glm::vec3(0.08f, HANDLE_LENGTH, 0.08f), glm::vec3(0.6f, 0.6f, 0.6f));
        glm::mat4 knob = glm::translate(pivot, glm::vec3(0.0f, HANDLE_LENGTH, 0.0f));
        drawPart(shader, cube, knob, glm::vec3(0.2f), color);
    }
}
