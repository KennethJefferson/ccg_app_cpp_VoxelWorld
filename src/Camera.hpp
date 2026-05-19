#pragma once
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>

class Camera {
public:
    glm::vec3 position{128.0f, 24.0f, 128.0f};
    float yaw = -90.0f;
    float pitch = -15.0f;
    float moveSpeed = 45.0f;
    float mouseSensitivity = 0.12f;

    glm::mat4 view() const;
    glm::vec3 forward() const;
    void addMouseDelta(float dx, float dy);
    void update(GLFWwindow* window, float dt);
};