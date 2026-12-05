#pragma once
#include <gl/glm/glm.hpp>
#include <vector>

struct AABB;

// 캐릭터 시선에 고정된 3인칭 카메라 (어깨 뒤에서 캐릭터가 보는 방향을 같이 봄)
//   - 항상 캐릭터 뒤 같은 거리, 같은 높이, 같은 각도 → 화면이 흔들리거나 솟구치지 않음
//   - 캐릭터 앞쪽 바닥(발판)과 머리 위쪽이 함께 보이도록 약간만 내려다봄
// 매 프레임 follow()로 캐릭터 위치와 바라보는 방향을 넘겨주고,
// avoidWalls()로 벽에 막히게 하면 된다 (벽이 사이에 있으면 캐릭터 쪽으로 당겨짐)
struct Camera
{
    glm::vec3 target = glm::vec3(0.0f);   // 따라갈 캐릭터 위치 (발바닥)
    float yaw = 0.0f;                     // 캐릭터가 바라보는 방향 (라디안, 0이면 +z쪽)

    float distance = 4.5f;                // 캐릭터 뒤로 얼마나 떨어질지
    float height = 2.8f;                  // 발바닥보다 얼마나 위에 있을지
    float lookAhead = 4.0f;               // 캐릭터 앞쪽 얼마나 먼 곳을 바라볼지
    float lookHeight = 1.0f;              // 바라보는 점의 높이 (발바닥 기준)
    float fov = 60.0f;                    // 시야각 (도) - 넓게 잡아서 발판과 위쪽이 같이 보이게

    glm::vec3 eye = glm::vec3(0.0f);      // 실제 카메라 위치 (follow → avoidWalls 순서로 계산)
    glm::vec3 look = glm::vec3(0.0f);     // 바라보는 점

    void follow(const glm::vec3& characterPos, float characterYaw);
    // 캐릭터 머리 → 카메라 사이에 벽이 있으면 벽 바로 앞으로 카메라를 당김
    // (많이 당겨지면 Scene에서 그 캐릭터를 안 그려서 1인칭처럼 보이게 함)
    void avoidWalls(const std::vector<AABB>& walls);

    glm::vec3 eyePosition() const;               // 카메라 실제 위치 (조명 계산에 필요)
    glm::mat4 viewMatrix() const;                // 뷰 변환
    glm::mat4 projectionMatrix(float aspect) const;   // 투영 변환 (aspect = 뷰포트 너비 / 높이)
};
