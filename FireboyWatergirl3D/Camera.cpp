#include "Camera.h"
#include <gl/glm/gtc/matrix_transform.hpp>
#include <cmath>

void Camera::follow(const glm::vec3& characterPos, float characterYaw)
{
    target = characterPos;
    yaw = characterYaw;
}

glm::vec3 Camera::eyePosition() const
{
    // 캐릭터 앞쪽 방향 = (sin(yaw), 0, cos(yaw))
    // 카메라는 그 반대쪽(뒤)으로 distance만큼, 위로 height만큼
    glm::vec3 forward(sinf(yaw), 0.0f, cosf(yaw));
    return target - forward * distance + glm::vec3(0.0f, height, 0.0f);
}

glm::mat4 Camera::viewMatrix() const
{
    // 캐릭터 발밑이 아니라 머리쯤(위로 1)을 바라보게
    glm::vec3 lookAtPoint = target + glm::vec3(0.0f, 1.0f, 0.0f);
    return glm::lookAt(eyePosition(), lookAtPoint, glm::vec3(0.0f, 1.0f, 0.0f));
}

glm::mat4 Camera::projectionMatrix(float aspect) const
{
    return glm::perspective(glm::radians(fov), aspect, 0.1f, 200.0f);
}
