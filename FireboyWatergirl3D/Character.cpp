#include "Character.h"
#include "Shader.h"
#include "Mesh.h"
#include "Level.h"
#include <gl/glm/gtc/matrix_transform.hpp>
#include <cmath>

// ---------------- 몸 치수 (발바닥 = y 0 기준) ----------------
static const float LEG_LENGTH = 0.6f;
static const float TORSO_HEIGHT = 0.6f;
static const float HEAD_SIZE = 0.45f;
static const float ARM_LENGTH = 0.55f;

static const float WALK_SPEED = 8.0f;    // 팔다리 흔드는 속도
static const float MAX_SWING = 0.7f;    // 최대 흔들림 각도 (라디안, 약 40도)

// ---------------- 이동 / 점프 ----------------
static const float MOVE_SPEED = 4.0f;          // 앞으로 걷는 속도 (초당 칸)
static const float BACK_SPEED = 2.0f;          // 뒷걸음질 속도 (앞보다 느리게)
static const float TURN_SPEED = 3.14159265f;   // 회전 속도 (초당 라디안, 180도)
static const float JUMP_SPEED = 9.4f;          // 점프 순간 위로 속도 (높이 약 2.2칸, 상자 위로 올라갈 수 있게)
static const float GRAVITY = 20.0f;            // 중력 가속도

// ---------------- 충돌 ----------------
static const float PUSH_FACTOR = 0.5f;   // 상자 / 레버를 밀 때 속도 비율 (걷기의 절반)
static const float STEP_UP = 0.3f;       // 이 높이 이하의 턱은 걸어서 올라감 (엘리베이터 바닥 등)
static const float SLIDE_SPEED = 6.0f;   // 다른 캐릭터 머리 위에 떨어졌을 때 옆으로 미끄러지는 속도 (초당 칸)

// [축별 이동 + 충돌 보정] axis(0 = x, 1 = y, 2 = z) 방향으로 delta만큼 이동한 뒤,
// 겹친 물체가 있으면 axisPushOut()으로 그 면에 딱 붙임
//   x, z : 벽/발판/레버 받침에 막힘, 상자·레버 손잡이는 canPush 이면 밂, 다른 캐릭터에도 막힘
//          0.3칸 이하의 낮은 턱은 막히는 대신 그 위로 올라섬
//   y    : 아래로 가다 부딪히면 착지(onGround), 위로 가다 부딪히면 머리 부딪힘
//          다른 캐릭터는 y에서 제외 → 머리 위에 서지 못함
//   x, z를 따로 처리하므로 비스듬히 부딪히면 옆면을 타고 미끄러짐
void Character::moveAlongAxis(int axis, float delta, bool canPush, Level& level, Character& other)
{
    if (delta == 0.0f) return;
    bool vertical = (axis == 1);
    // 이미 다른 캐릭터와 겹쳐 있으면 (머리 위로 떨어진 경우) 그 캐릭터는 막지 않음 - 빠져나갈 수 있게
    bool overlappedOther = overlap3D(characterAABB(position), characterAABB(other.position));
    position[axis] += delta;
    bool hit = false;

    // 낮은 턱인지 (서 있을 때 0.3칸 이하 → 옆으로 막지 않고 나중에 위로 올라섬)
    auto isStep = [&](const AABB& s) {
        return !vertical && onGround && s.max.y <= position.y + STEP_UP;
    };
    // 겹치면 면에 붙임. 붙였으면 true
    auto resolve = [&](const AABB& s) {
        float fix;
        if (!axisPushOut(characterAABB(position), axis, delta, s, fix)) return false;
        if (isStep(s)) return false;
        position[axis] += fix;
        hit = true;
        return true;
    };

    // 벽, 바닥, 발판, 레버 받침
    for (const AABB& w : level.walls())
        resolve(w);

    // 레버 손잡이: 레버 축 방향으로 밀면 손잡이가 같이 기울어짐 (중간을 넘기면 반대쪽으로 넘어감)
    for (Lever& lever : level.levers) {
        float fix;
        if (!vertical && canPush && axis == lever.axis &&
            axisPushOut(characterAABB(position), axis, delta, leverHandleAABB(lever), fix))
            level.pushLever(lever, delta * PUSH_FACTOR);
        resolve(leverHandleAABB(lever));   // 민 뒤의 손잡이 위치에 붙임
    }

    // 상자들: 밀 수 있으면 밀어 보고, 그다음 면에 붙임
    for (Box& box : level.boxes) {
        float fix;
        if (!vertical && canPush && axisPushOut(characterAABB(position), axis, delta, box.bounds(), fix))
            level.pushBox(box, axis, delta * PUSH_FACTOR, other);
        resolve(box.bounds());
    }

    // 다른 캐릭터: 옆으로만 막힘 (밀리지 않음)
    if (!vertical && !overlappedOther)
        resolve(characterAABB(other.position));

    // 낮은 턱 올라서기: 옆 방향 보정이 다 끝난 최종 위치에서도 턱과 겹쳐 있을 때만
    // (손잡이/상자에 밀려 턱에서 다시 물러났으면 올라서지 않음)
    if (!vertical) {
        for (const AABB& w : level.walls())
            if (isStep(w) && overlap3D(characterAABB(position), w))
                position.y = fmaxf(position.y, w.max.y);
    }

    // y축 결과: 아래로 가다 부딪힘 = 착지, 위로 가다 부딪힘 = 머리 부딪힘
    if (vertical) {
        onGround = hit && delta < 0.0f;
        if (hit) velocity.y = 0.0f;
    }
}

// 부모 행렬 * scale 로 큐브 하나 그리기
static void drawPart(const Shader& shader, const Mesh& cube,
    const glm::mat4& matrix, const glm::vec3& size, const glm::vec3& color)
{
    shader.setMat4("model", glm::scale(matrix, size));
    shader.setVec3("objectColor", color);
    cube.draw();
}

void Character::move(bool forward, bool backward, bool turnLeft, bool turnRight, bool jump, float deltaTime,
                     Level& level, Character& other)
{
    // 1. 방향 바꾸기: yaw가 커지면 화면 기준 왼쪽으로 돈다
    if (turnLeft)  yaw += TURN_SPEED * deltaTime;
    if (turnRight) yaw -= TURN_SPEED * deltaTime;

    // 2. 바라보는 방향으로만 앞/뒤 이동 (둘 다 누르면 제자리)
    glm::vec3 dir(sinf(yaw), 0.0f, cosf(yaw));   // Camera와 같은 앞쪽 방향
    float speed = 0.0f;
    if (forward && !backward)  speed = MOVE_SPEED;
    if (backward && !forward)  speed = -BACK_SPEED;

    isMoving = (speed != 0.0f);
    movingBackward = (speed < 0.0f);

    // 3. x축 → z축 이동 + 충돌 보정 - 땅에 서서 앞으로 걸을 때만 상자/레버를 밂
    bool canPush = onGround && speed > 0.0f;
    glm::vec3 step = dir * speed * deltaTime;
    moveAlongAxis(0, step.x, canPush, level, other);
    moveAlongAxis(2, step.z, canPush, level, other);

    // 4. 점프: 서 있고, 이번 프레임에 새로 눌렀을 때만 위쪽 속도를 줌
    if (jump && !jumpHeld && onGround)
        velocity.y = JUMP_SPEED;
    jumpHeld = jump;

    // 5. y축: 중력으로 속도를 줄이고 이동 + 충돌 보정 (서 있을 때도 매 프레임 조금씩 내려가 보고 바닥에 붙음)
    velocity.y -= GRAVITY * deltaTime;
    moveAlongAxis(1, velocity.y * deltaTime, false, level, other);

    // 6. 다른 캐릭터 머리 위로 떨어져 겹쳤으면 옆으로 미끄러져 내려옴
    slideOffFrom(other, level, deltaTime);
}

void Character::slideOffFrom(Character& other, Level& level, float deltaTime)
{
    AABB me = characterAABB(position);
    AABB them = characterAABB(other.position);
    if (!overlap3D(me, them)) return;
    if (position.y < other.position.y - 0.01f) return;   // 아래쪽 캐릭터는 가만히, 위(또는 같은 높이)쪽이 비킴

    // x, z 중 덜 겹친 쪽으로 밀어냄 (그쪽이 빠져나가기 가장 짧은 방향)
    float penX = fminf(me.max.x - them.min.x, them.max.x - me.min.x);
    float penZ = fminf(me.max.z - them.min.z, them.max.z - me.min.z);
    int axis = (penX < penZ) ? 0 : 2;
    float pen = (axis == 0) ? penX : penZ;
    float sign = (position[axis] >= other.position[axis]) ? 1.0f : -1.0f;
    float amount = fminf(pen + 0.002f, SLIDE_SPEED * deltaTime);
    moveAlongAxis(axis, sign * amount, false, level, other);   // 벽에는 그대로 막힘
}

void Character::update(float deltaTime)
{
    // 움직이면 흔들림을 1까지, 멈추면 0까지 부드럽게 (갑자기 뚝 멈추지 않도록)
    float target = isMoving ? 1.0f : 0.0f;
    float changeSpeed = 6.0f;
    if (swingAmount < target) swingAmount = fminf(target, swingAmount + changeSpeed * deltaTime);
    else                      swingAmount = fmaxf(target, swingAmount - changeSpeed * deltaTime);

    if (isMoving) animTime += movingBackward ? -deltaTime : deltaTime;   // 뒷걸음질은 반대로
}

void Character::draw(const Shader& shader, const Mesh& cube) const
{
    // 캐릭터별 색
    glm::vec3 bodyColor, darkColor, accent1, accent2;
    if (type == CharacterType::Fire) {
        bodyColor = glm::vec3(0.95f, 0.35f, 0.10f);
        darkColor = glm::vec3(0.55f, 0.15f, 0.05f);
        accent1 = glm::vec3(1.00f, 0.60f, 0.05f);   // 불꽃 (주황)
        accent2 = glm::vec3(1.00f, 0.90f, 0.20f);   // 불꽃 (노랑)
    }
    else {
        bodyColor = glm::vec3(0.20f, 0.55f, 0.95f);
        darkColor = glm::vec3(0.08f, 0.25f, 0.55f);
        accent1 = glm::vec3(0.45f, 0.80f, 1.00f);   // 물방울 머리
        accent2 = glm::vec3(0.70f, 0.92f, 1.00f);
    }
    const glm::vec3 eyeColor(0.05f, 0.05f, 0.05f);

    // 흔들림 각도: sin 으로 앞뒤 왕복
    float swing = sinf(animTime * WALK_SPEED) * MAX_SWING * swingAmount;
    // 걸을 때 몸이 살짝 위아래로 (발이 땅을 밟을 때마다)
    float bob = fabsf(sinf(animTime * WALK_SPEED)) * 0.05f * swingAmount;

    // ===== 1. 루트: 캐릭터 전체 위치 + 방향 =====
    glm::mat4 root(1.0f);
    root = glm::translate(root, position);
    root = glm::rotate(root, yaw, glm::vec3(0.0f, 1.0f, 0.0f));

    // ===== 2. 몸통 (루트의 자식) - 몸통 가운데를 기준점으로 =====
    glm::mat4 torso = glm::translate(root, glm::vec3(0.0f, LEG_LENGTH + TORSO_HEIGHT * 0.5f + bob, 0.0f));
    drawPart(shader, cube, torso, glm::vec3(0.6f, TORSO_HEIGHT, 0.35f), bodyColor);

    // ===== 3. 머리 (몸통의 자식) =====
    glm::mat4 head = glm::translate(torso, glm::vec3(0.0f, TORSO_HEIGHT * 0.5f + HEAD_SIZE * 0.5f, 0.0f));
    drawPart(shader, cube, head, glm::vec3(HEAD_SIZE), bodyColor);

    // 눈 (머리의 자식) - 앞쪽(+z) 면에 붙임
    float eyeZ = HEAD_SIZE * 0.5f + 0.01f;
    drawPart(shader, cube, glm::translate(head, glm::vec3(-0.1f, 0.03f, eyeZ)), glm::vec3(0.08f, 0.12f, 0.02f), eyeColor);
    drawPart(shader, cube, glm::translate(head, glm::vec3(0.1f, 0.03f, eyeZ)), glm::vec3(0.08f, 0.12f, 0.02f), eyeColor);

    // 머리 장식 (머리의 자식)
    if (type == CharacterType::Fire) {
        // 불꽃: 45도 돌린 큐브 3개를 위로 쌓음
        glm::mat4 flame = glm::translate(head, glm::vec3(0.0f, HEAD_SIZE * 0.5f + 0.1f, 0.0f));
        flame = glm::rotate(flame, glm::radians(45.0f), glm::vec3(0.0f, 1.0f, 0.0f));
        drawPart(shader, cube, flame, glm::vec3(0.32f, 0.2f, 0.32f), accent1);
        flame = glm::translate(flame, glm::vec3(0.0f, 0.17f, 0.0f));
        drawPart(shader, cube, flame, glm::vec3(0.2f, 0.18f, 0.2f), accent2);
        flame = glm::translate(flame, glm::vec3(0.0f, 0.14f, 0.0f));
        drawPart(shader, cube, flame, glm::vec3(0.09f, 0.14f, 0.09f), accent2);
    }
    else {
        // 물방울 머리: 위에 납작한 큐브 + 뒤로 늘어진 머리카락
        glm::mat4 drop = glm::translate(head, glm::vec3(0.0f, HEAD_SIZE * 0.5f + 0.06f, -0.02f));
        drawPart(shader, cube, drop, glm::vec3(0.5f, 0.12f, 0.5f), accent1);
        glm::mat4 tail = glm::translate(head, glm::vec3(0.0f, -0.02f, -HEAD_SIZE * 0.5f - 0.06f));
        tail = glm::rotate(tail, glm::radians(-15.0f) + swing * 0.3f, glm::vec3(1.0f, 0.0f, 0.0f));
        drawPart(shader, cube, glm::translate(tail, glm::vec3(0.0f, -0.12f, 0.0f)), glm::vec3(0.3f, 0.4f, 0.1f), accent2);
    }

    // ===== 4. 팔 (몸통의 자식) - 어깨를 축으로 회전 =====
    // 순서: 어깨 위치로 이동 → 회전 → 팔 길이 절반만큼 아래로 → 크기
    // (회전하기 전에 축을 어깨로 옮겨야 어깨에 붙어서 돈다)
    for (int side = -1; side <= 1; side += 2) {
        glm::mat4 arm = glm::translate(torso, glm::vec3(side * 0.4f, TORSO_HEIGHT * 0.5f - 0.05f, 0.0f));
        arm = glm::rotate(arm, swing * side, glm::vec3(1.0f, 0.0f, 0.0f));    // 왼팔, 오른팔 반대로
        arm = glm::translate(arm, glm::vec3(0.0f, -ARM_LENGTH * 0.5f, 0.0f));
        drawPart(shader, cube, arm, glm::vec3(0.18f, ARM_LENGTH, 0.18f), bodyColor);
    }

    // ===== 5. 다리 (몸통의 자식) - 엉덩이를 축으로 회전 =====
    for (int side = -1; side <= 1; side += 2) {
        glm::mat4 leg = glm::translate(torso, glm::vec3(side * 0.15f, -TORSO_HEIGHT * 0.5f, 0.0f));
        leg = glm::rotate(leg, -swing * side, glm::vec3(1.0f, 0.0f, 0.0f));   // 같은 쪽 팔과 반대로
        leg = glm::translate(leg, glm::vec3(0.0f, -LEG_LENGTH * 0.5f, 0.0f));
        drawPart(shader, cube, leg, glm::vec3(0.22f, LEG_LENGTH, 0.24f), darkColor);
    }
}
