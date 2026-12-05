#pragma once
#include <gl/glm/glm.hpp>

class Shader;
struct Mesh;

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

    void update(float deltaTime);                           // 매 프레임 호출: 애니메이션 진행
    void draw(const Shader& shader, const Mesh& cube) const;  // 매 프레임 호출: 그리기
};

