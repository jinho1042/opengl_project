#pragma once
#include <gl/glm/glm.hpp>
#include <vector>

struct AABB;

// 캐릭터 뒤에서 따라다니는 3인칭 카메라
// 매 프레임 follow()로 캐릭터 위치와 바라보는 방향을 넘겨주고,
// avoidWalls()로 벽에 막히게 하면 된다 (벽이 사이에 있으면 카메라가 캐릭터 쪽으로 당겨짐)
struct Camera
{
    glm::vec3 target = glm::vec3(0.0f);   // 바라볼 캐릭터 위치
    float yaw = 0.0f;                     // 캐릭터가 바라보는 방향 (라디안, 0이면 +z쪽)
    float distance = 6.0f;                // 캐릭터 뒤로 얼마나 떨어질지
    float height = 3.0f;                  // 캐릭터보다 얼마나 위에 있을지
    float fov = 45.0f;                    // 시야각 (도)

    glm::vec3 eye = glm::vec3(0.0f);      // 실제 카메라 위치 (follow → avoidWalls 순서로 계산)

    void follow(const glm::vec3& characterPos, float characterYaw);
    // 캐릭터 머리 → 카메라 사이에 벽이 있으면 벽 바로 앞으로 카메라를 당김
    void avoidWalls(const std::vector<AABB>& walls);

    glm::vec3 eyePosition() const;               // 카메라 실제 위치 (조명 계산에 필요)
    glm::mat4 viewMatrix() const;                // 뷰 변환
    glm::mat4 projectionMatrix(float aspect) const;   // 투영 변환 (aspect = 뷰포트 너비 / 높이)
};
#pragma once
