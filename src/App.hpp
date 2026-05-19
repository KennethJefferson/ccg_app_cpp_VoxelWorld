#pragma once
#include "Camera.hpp"
#include "VulkanRenderer.hpp"
#include "World.hpp"
#include <memory>

class App {
public:
    App();
    ~App();

    void run();

private:
    GLFWwindow* m_window = nullptr;
    std::unique_ptr<VulkanRenderer> m_renderer;
    World m_world;
    Camera m_camera;
    bool m_cursorCaptured = true;
    bool m_firstMouse = true;
    double m_lastX = 0.0;
    double m_lastY = 0.0;

    static void mouseCallback(GLFWwindow* window, double x, double y);
    static void resizeCallback(GLFWwindow* window, int width, int height);
    void onMouse(double x, double y);
    void updateTitle(float dt, int visibleChunks, int triangles);
};