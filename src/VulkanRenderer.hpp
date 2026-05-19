#pragma once
#include "Frustum.hpp"
#include "VoxelTypes.hpp"
#define GLFW_INCLUDE_VULKAN
#include <GLFW/glfw3.h>
#include <vulkan/vulkan.hpp>

class VulkanRenderer {
public:
    explicit VulkanRenderer(GLFWwindow* window);
    ~VulkanRenderer();

    VulkanRenderer(const VulkanRenderer&) = delete;
    VulkanRenderer& operator=(const VulkanRenderer&) = delete;

    void uploadMeshes(const std::vector<CpuMesh>& meshes, const std::vector<Chunk>& chunks);
    void drawFrame(const glm::mat4& view, const glm::mat4& proj, int& visibleChunks, int& trianglesDrawn);
    void waitIdle();
    size_t totalChunks() const { return m_draws.size(); }

private:
    static constexpr int MaxFrames = 2;

    struct Buffer {
        vk::Buffer buffer{};
        vk::DeviceMemory memory{};
        vk::DeviceSize size = 0;
    };

    struct Depth {
        vk::Image image{};
        vk::DeviceMemory memory{};
        vk::ImageView view{};
    };

    struct Frame {
        vk::CommandBuffer cmd{};
        vk::Semaphore imageAvailable{};
        vk::Semaphore renderFinished{};
        vk::Fence inFlight{};
        Buffer camera{};
        void* cameraMapped = nullptr;
    };

    GLFWwindow* m_window = nullptr;
    vk::Instance m_instance{};
    vk::DebugUtilsMessengerEXT m_debugMessenger{};
    vk::SurfaceKHR m_surface{};
    vk::PhysicalDevice m_physical{};
    vk::Device m_device{};
    vk::Queue m_graphicsQueue{};
    vk::Queue m_presentQueue{};
    uint32_t m_graphicsFamily = 0;
    uint32_t m_presentFamily = 0;
    vk::SwapchainKHR m_swapchain{};
    vk::Format m_swapFormat{};
    vk::Extent2D m_extent{};
    std::vector<vk::Image> m_swapImages;
    std::vector<vk::ImageView> m_swapViews;
    std::vector<Depth> m_depths;
    std::vector<vk::Framebuffer> m_framebuffers;
    vk::RenderPass m_renderPass{};
    vk::DescriptorSetLayout m_setLayout{};
    vk::PipelineLayout m_pipelineLayout{};
    vk::Pipeline m_pipeline{};
    vk::CommandPool m_commandPool{};
    vk::DescriptorPool m_descriptorPool{};
    std::array<Frame, MaxFrames> m_frames{};
    std::array<vk::DescriptorSet, MaxFrames> m_descriptorSets{};
    Buffer m_vertexBuffer{};
    Buffer m_indexBuffer{};
    std::vector<ChunkDraw> m_draws;
    size_t m_frameIndex = 0;
    bool m_resized = false;

    void createInstance();
    void createSurface();
    void pickDevice();
    void createDevice();
    void createSwapchain();
    void createRenderPass();
    void createPipeline();
    void createCommandPool();
    void createFrameResources();
    void createFramebuffers();
    void recreateSwapchain();
    void cleanupSwapchain();

    Buffer createBuffer(vk::DeviceSize size, vk::BufferUsageFlags usage, vk::MemoryPropertyFlags props);
    void copyBuffer(vk::Buffer src, vk::Buffer dst, vk::DeviceSize size);
    uint32_t memoryType(uint32_t bits, vk::MemoryPropertyFlags props) const;
    Depth createDepth();
    vk::ShaderModule shaderModule(const char* path) const;
    vk::CommandBuffer beginOneTime();
    void endOneTime(vk::CommandBuffer cmd);
    void destroyBuffer(Buffer& b);
    void destroyDepth(Depth& d);
};