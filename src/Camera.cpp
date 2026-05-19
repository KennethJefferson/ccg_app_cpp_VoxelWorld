#include "Camera.hpp"
#include <algorithm>
#define GLM_ENABLE_EXPERIMENTAL
#include <glm/ext/matrix_transform.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtx/norm.hpp>

static float radians(float degrees) {
    return degrees * glm::pi<float>() / 180.0f;
}

glm::vec3 Camera::forward() const {
    const float cy = std::cos(radians(yaw));
    const float sy = std::sin(radians(yaw));
    const float cp = std::cos(radians(pitch));
    const float sp = std::sin(radians(pitch));
    return glm::normalize(glm::vec3{cy * cp, sp, sy * cp});
}

glm::mat4 Camera::view() const {
    return glm::lookAt(position, position + forward(), {0.0f, 1.0f, 0.0f});
}

void Camera::addMouseDelta(float dx, float dy) {
    yaw += dx * mouseSensitivity;
    pitch = std::clamp(pitch - dy * mouseSensitivity, -89.0f, 89.0f);
}

void Camera::update(GLFWwindow* window, float dt) {
    const glm::vec3 f = forward();
    const glm::vec3 right = glm::normalize(glm::cross(f, {0.0f, 1.0f, 0.0f}));
    glm::vec3 dir(0.0f);

    if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS) dir += glm::normalize(glm::vec3{f.x, 0.0f, f.z});
    if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS) dir -= glm::normalize(glm::vec3{f.x, 0.0f, f.z});
    if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS) dir += right;
    if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS) dir -= right;
    if (glfwGetKey(window, GLFW_KEY_SPACE) == GLFW_PRESS) dir.y += 1.0f;
    if (glfwGetKey(window, GLFW_KEY_LEFT_CONTROL) == GLFW_PRESS || glfwGetKey(window, GLFW_KEY_RIGHT_CONTROL) == GLFW_PRESS) dir.y -= 1.0f;

    if (glm::length2(dir) > 0.0f) position += glm::normalize(dir) * moveSpeed * dt;
}