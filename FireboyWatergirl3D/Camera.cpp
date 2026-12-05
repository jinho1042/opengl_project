#include "Camera.h"
#include "Level.h"
#include <gl/glm/gtc/matrix_transform.hpp>
#include <cmath>

static const float WALL_MARGIN = 0.3f;   // 벽에서 이만큼 떨어뜨림 (가까운 면(near plane)이 벽을 뚫지 않게)
static const float HEAD_HEIGHT = 1.4f;   // 벽 검사를 시작하는 캐릭터 머리 높이

// 선분 origin → origin + dir (t = 0 ~ 1) 이 상자와 처음 만나는 t (안 만나면 false)
// 슬랩(slab) 방식: x, y, z 축마다 상자 두 면 사이에 들어가는 t 구간을 구해 교집합을 냄
static bool segmentHitsAABB(const glm::vec3& origin, const glm::vec3& dir, const AABB& box, float& tHit)
{
    float tEnter = 0.0f, tExit = 1.0f;
    for (int i = 0; i < 3; ++i) {
        if (fabsf(dir[i]) < 1e-6f) {
            if (origin[i] < box.min[i] || origin[i] > box.max[i]) return false;   // 이 축으론 평행 + 밖
            continue;
        }
        float t1 = (box.min[i] - origin[i]) / dir[i];
        float t2 = (box.max[i] - origin[i]) / dir[i];
        if (t1 > t2) { float tmp = t1; t1 = t2; t2 = tmp; }
        tEnter = fmaxf(tEnter, t1);
        tExit = fminf(tExit, t2);
        if (tEnter > tExit) return false;
    }
    if (tEnter <= 0.0f) return false;   // 시작점이 이미 상자 안 (캐릭터가 서 있는 바닥 등) → 무시
    tHit = tEnter;
    return true;
}

void Camera::follow(const glm::vec3& characterPos, float characterYaw)
{
    target = characterPos;
    yaw = characterYaw;

    // 캐릭터 앞쪽 방향 = (sin(yaw), 0, cos(yaw))
    // 카메라: 뒤로 distance, 위로 height  /  바라보는 점: 앞으로 lookAhead, 위로 lookHeight
    glm::vec3 forward(sinf(yaw), 0.0f, cosf(yaw));
    eye = target - forward * distance + glm::vec3(0.0f, height, 0.0f);
    look = target + forward * lookAhead + glm::vec3(0.0f, lookHeight, 0.0f);
}

void Camera::avoidWalls(const std::vector<AABB>& walls)
{
    glm::vec3 from = target + glm::vec3(0.0f, HEAD_HEIGHT, 0.0f);
    glm::vec3 dir = eye - from;
    float length = glm::length(dir);
    if (length < 1e-4f) return;

    // 가장 먼저 부딪히는 벽 찾기
    float nearest = 1.0f;
    for (const AABB& w : walls) {
        float t;
        if (segmentHitsAABB(from, dir, w, t) && t < nearest) nearest = t;
    }
    if (nearest >= 1.0f) return;   // 사이에 벽 없음

    // 벽 바로 앞(여유만큼 캐릭터 쪽)으로 당김 - 바라보는 방향은 그대로라 시선이 흔들리지 않음
    float t = fmaxf(0.0f, nearest - WALL_MARGIN / length);
    eye = from + dir * t;
}

glm::vec3 Camera::eyePosition() const
{
    return eye;
}

glm::mat4 Camera::viewMatrix() const
{
    return glm::lookAt(eye, look, glm::vec3(0.0f, 1.0f, 0.0f));
}

glm::mat4 Camera::projectionMatrix(float aspect) const
{
    return glm::perspective(glm::radians(fov), aspect, 0.1f, 200.0f);
}
