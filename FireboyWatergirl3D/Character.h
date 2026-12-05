#pragma once
#include <gl/glm/glm.hpp>

class Shader;
struct Mesh;
struct Level;

enum class CharacterType { Fire, Water };

// 파이어보이 / 워터걸
// 계층 구조: 몸 전체(위치, 방향) → 몸통 → 머리, 팔 2개, 다리 2개
//
// [방민 담당 쪽에서 바꾸는 값]
//   position  : 발바닥 가운데 좌표 (y = 0 이면 바닥에 서 있음)
//   yaw       : 바라보는 방향 (라디안, 0 이면 +z쪽, 카메라도 이 값을 따라감)
//   velocity  : 속도 (점프, 중력용 - 모델링 코드에서는 안 씀)
//   onGround  : 바닥에 닿아 있는지 (모델링 코드에서는 안 씀)
//   isMoving  : 이동 키를 누르고 있으면 true → 팔다리가 흔들림
//
// [크기] 너비 약 0.9 x 높이 약 1.65 x 깊이 약 0.4 (충돌 박스 만들 때 참고)
// 상자 / 블록 / 발판 / 레버 / 스위치는 Level.h

struct Character
{
    CharacterType type = CharacterType::Fire;

    glm::vec3 position = glm::vec3(0.0f);
    float yaw = 0.0f;
    glm::vec3 velocity = glm::vec3(0.0f);
    bool onGround = true;
    bool isMoving = false;

    // 애니메이션용 (직접 바꿀 필요 없음)
    float animTime = 0.0f;     // 걷는 동안 흐르는 시간
    float swingAmount = 0.0f;  // 0 = 가만히, 1 = 최대로 흔들림 (부드럽게 변함)
    bool movingBackward = false;  // 뒷걸음질 중이면 팔다리를 반대로 흔듦

    bool jumpHeld = false;     // 지난 프레임에 점프 키가 눌려 있었는지 (꾹 누르고 있을 때 연속 점프 방지)

    // 매 프레임 호출: 키 입력대로 회전 / 앞뒤 이동 / 점프 + 중력 / 상자 밀기 / 벽·발판 충돌
    //   forward/backward : 바라보는 방향으로 앞으로 / 뒷걸음질
    //   turnLeft/turnRight : 제자리에서 방향 바꾸기
    //   jump : 바닥(또는 상자·발판 위)에 있을 때 새로 누른 순간에만 점프
    //   level : 맵 (상자, 블록, 발판),  other : 다른 캐릭터 (서로 막힘, 상자가 막히는지 / 같이 태워 갈지 판단)
    void move(bool forward, bool backward, bool turnLeft, bool turnRight, bool jump, float deltaTime,
              Level& level, Character& other);
    void update(float deltaTime);                           // 매 프레임 호출: 애니메이션 진행
    void draw(const Shader& shader, const Mesh& cube) const;  // 매 프레임 호출: 그리기

private:
    // 한 축(0 = x, 1 = y, 2 = z)으로 이동하고 겹친 물체가 있으면 그 면에 붙임 (move에서 x → z → y 순서로 사용)
    void moveAlongAxis(int axis, float delta, bool canPush, Level& level, Character& other);
    // 다른 캐릭터 머리 위로 떨어져 겹쳤으면 옆으로 밀어냄 (머리 위에는 서지 못함)
    void slideOffFrom(Character& other, Level& level, float deltaTime);
};

