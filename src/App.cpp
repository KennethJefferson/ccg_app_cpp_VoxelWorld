#include "App.hpp"
#include "GreedyMesher.hpp"
#include <chrono>
#include <format>
#include <glm/ext/matrix_clip_space.hpp>
#include <stdexcept>

App::App() {
    if (!glfwInit()) throw std::runtime_error("failed to initialize GLFW");
    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
    m_window = glfwCreateWindow(1280, 720, "Vulkan Voxels", nullptr, nullptr);
    if (!m_window) throw std::runtime_error("failed to create window");

    glfwSetWindowUserPointer(m_window, this);
    glfwSetCursorPosCallback(m_window, mouseCallback);
    glfwSetFramebufferSizeCallback(m_window, resizeCallback);
    glfwSetInputMode(m_window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);

    m_renderer = std::make_unique<VulkanRenderer>(m_window);

    m_world.generate();
    std::vector<CpuMesh> meshes;
    meshes.reserve(m_world.chunks().size());
    for (const Chunk& chunk : m_world.chunks()) {
        meshes.push_back(GreedyMesher::meshChunk(m_world, chunk));
    }
    m_renderer->uploadMeshes(meshes, m_world.chunks());
}

App::~App() {
    m_renderer.reset();
    if (m_window) glfwDestroyWindow(m_window);
    glfwTerminate();
}

void App::run() {
    using clock = std::chrono::high_resolution_clock;
    auto prev = clock::now();

    while (!glfwWindowShouldClose(m_window)) {
        glfwPollEvents();

        auto now = clock::now();
        const float dt = std::chrono::duration<float>(now - prev).count();
        prev = now;

        if (glfwGetKey(m_window, GLFW_KEY_ESCAPE) == GLFW_PRESS) {
            if (m_cursorCaptured) {
                m_cursorCaptured = false;
                glfwSetInputMode(m_window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
            } else {
                glfwSetWindowShouldClose(m_window, GLFW_TRUE);
            }
        }
        if (glfwGetMouseButton(m_window, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS && !m_cursorCaptured) {
            m_cursorCaptured = true;
            m_firstMouse = true;
            glfwSetInputMode(m_window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
        }

        if (m_cursorCaptured) m_camera.update(m_window, dt);

        int w = 1, h = 1;
        glfwGetFramebufferSize(m_window, &w, &h);
        glm::mat4 proj = glm::perspective(glm::radians(70.0f), static_cast<float>(w) / static_cast<float>(h), 0.1f, 500.0f);
        proj[1][1] *= -1.0f;

        int visible = 0, triangles = 0;
        m_renderer->drawFrame(m_camera.view(), proj, visible, triangles);
        updateTitle(dt, visible, triangles);
    }
    m_renderer->waitIdle();
}

void App::mouseCallback(GLFWwindow* window, double x, double y) {
    static_cast<App*>(glfwGetWindowUserPointer(window))->onMouse(x, y);
}

void App::resizeCallback(GLFWwindow*, int, int) {
}

void App::onMouse(double x, double y) {
    if (!m_cursorCaptured) return;
    if (m_firstMouse) {
        m_lastX = x;
        m_lastY = y;
        m_firstMouse = false;
    }
    m_camera.addMouseDelta(static_cast<float>(x - m_lastX), static_cast<float>(y - m_lastY));
    m_lastX = x;
    m_lastY = y;
}

void App::updateTitle(float dt, int visibleChunks, int triangles) {
    static float acc = 0.0f;
    static int frames = 0;
    static float fps = 0.0f;
    acc += dt;
    ++frames;
    if (acc >= 0.25f) {
        fps = frames / acc;
        frames = 0;
        acc = 0.0f;
        glfwSetWindowTitle(m_window, std::format("Vulkan Voxels | FPS {:.0f} | chunks {}/{} | triangles {}",
            fps, visibleChunks, m_renderer->totalChunks(), triangles).c_str());
    }
}