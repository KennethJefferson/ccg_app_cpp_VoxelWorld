#include "VulkanRenderer.hpp"
#include <fstream>
#include <glm/gtc/type_ptr.hpp>
#include <iostream>
#include <set>
#include <stdexcept>

struct CameraUBO {
    glm::mat4 view;
    glm::mat4 proj;
};

#ifndef NDEBUG
static constexpr bool EnableValidation = true;
#else
static constexpr bool EnableValidation = false;
#endif

static const std::vector<const char*> ValidationLayers{"VK_LAYER_KHRONOS_validation"};

static VKAPI_ATTR VkBool32 VKAPI_CALL debugCallback(VkDebugUtilsMessageSeverityFlagBitsEXT,
    VkDebugUtilsMessageTypeFlagsEXT, const VkDebugUtilsMessengerCallbackDataEXT* data, void*) {
    std::cerr << "validation: " << data->pMessage << "\n";
    return VK_FALSE;
}

VulkanRenderer::VulkanRenderer(GLFWwindow* window) : m_window(window) {
    createInstance();
    createSurface();
    pickDevice();
    createDevice();
    createSwapchain();
    createRenderPass();
    createPipeline();
    createCommandPool();
    createFrameResources();
    createFramebuffers();
}

VulkanRenderer::~VulkanRenderer() {
    if (!m_device) return;
    m_device.waitIdle();
    destroyBuffer(m_vertexBuffer);
    destroyBuffer(m_indexBuffer);
    for (Frame& f : m_frames) {
        if (f.cameraMapped) m_device.unmapMemory(f.camera.memory);
        destroyBuffer(f.camera);
        if (f.imageAvailable) m_device.destroySemaphore(f.imageAvailable);
        if (f.renderFinished) m_device.destroySemaphore(f.renderFinished);
        if (f.inFlight) m_device.destroyFence(f.inFlight);
    }
    cleanupSwapchain();
    if (m_descriptorPool) m_device.destroyDescriptorPool(m_descriptorPool);
    if (m_commandPool) m_device.destroyCommandPool(m_commandPool);
    if (m_pipeline) m_device.destroyPipeline(m_pipeline);
    if (m_pipelineLayout) m_device.destroyPipelineLayout(m_pipelineLayout);
    if (m_setLayout) m_device.destroyDescriptorSetLayout(m_setLayout);
    if (m_renderPass) m_device.destroyRenderPass(m_renderPass);
    m_device.destroy();
    if (EnableValidation && m_debugMessenger) {
        auto fp = reinterpret_cast<PFN_vkDestroyDebugUtilsMessengerEXT>(m_instance.getProcAddr("vkDestroyDebugUtilsMessengerEXT"));
        fp(m_instance, m_debugMessenger, nullptr);
    }
    if (m_surface) m_instance.destroySurfaceKHR(m_surface);
    if (m_instance) m_instance.destroy();
}

void VulkanRenderer::createInstance() {
    vk::ApplicationInfo app("VoxelWorld", 1, "compact", 1, VK_API_VERSION_1_2);
    uint32_t extCount = 0;
    const char** glfwExt = glfwGetRequiredInstanceExtensions(&extCount);
    std::vector<const char*> exts(glfwExt, glfwExt + extCount);
    if (EnableValidation) exts.push_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);

    vk::InstanceCreateInfo ci({}, &app, 0, nullptr, static_cast<uint32_t>(exts.size()), exts.data());
    if (EnableValidation) {
        ci.enabledLayerCount = static_cast<uint32_t>(ValidationLayers.size());
        ci.ppEnabledLayerNames = ValidationLayers.data();
    }
    m_instance = vk::createInstance(ci);

    if (EnableValidation) {
        vk::DebugUtilsMessengerCreateInfoEXT di({}, vk::DebugUtilsMessageSeverityFlagBitsEXT::eWarning |
            vk::DebugUtilsMessageSeverityFlagBitsEXT::eError, vk::DebugUtilsMessageTypeFlagBitsEXT::eGeneral |
            vk::DebugUtilsMessageTypeFlagBitsEXT::eValidation | vk::DebugUtilsMessageTypeFlagBitsEXT::ePerformance,
            debugCallback);
        auto fp = reinterpret_cast<PFN_vkCreateDebugUtilsMessengerEXT>(m_instance.getProcAddr("vkCreateDebugUtilsMessengerEXT"));
        if (fp(m_instance, reinterpret_cast<const VkDebugUtilsMessengerCreateInfoEXT*>(&di), nullptr,
               reinterpret_cast<VkDebugUtilsMessengerEXT*>(&m_debugMessenger)) != VK_SUCCESS) {
            throw std::runtime_error("failed to create debug messenger");
        }
    }
}

void VulkanRenderer::createSurface() {
    VkSurfaceKHR s{};
    if (glfwCreateWindowSurface(m_instance, m_window, nullptr, &s) != VK_SUCCESS) {
        throw std::runtime_error("failed to create window surface");
    }
    m_surface = s;
}

void VulkanRenderer::pickDevice() {
    for (vk::PhysicalDevice dev : m_instance.enumeratePhysicalDevices()) {
        auto props = dev.getProperties();
        auto q = dev.getQueueFamilyProperties();
        uint32_t g = UINT32_MAX, p = UINT32_MAX;
        for (uint32_t i = 0; i < q.size(); ++i) {
            if (q[i].queueFlags & vk::QueueFlagBits::eGraphics) g = i;
            if (dev.getSurfaceSupportKHR(i, m_surface)) p = i;
        }
        bool swapOk = !dev.getSurfaceFormatsKHR(m_surface).empty() && !dev.getSurfacePresentModesKHR(m_surface).empty();
        if (g != UINT32_MAX && p != UINT32_MAX && swapOk) {
            m_physical = dev;
            m_graphicsFamily = g;
            m_presentFamily = p;
            (void)props;
            return;
        }
    }
    throw std::runtime_error("no suitable Vulkan physical device");
}

void VulkanRenderer::createDevice() {
    const float priority = 1.0f;
    std::set<uint32_t> families{m_graphicsFamily, m_presentFamily};
    std::vector<vk::DeviceQueueCreateInfo> queues;
    for (uint32_t f : families) queues.push_back({{}, f, 1, &priority});

    std::vector<const char*> exts{VK_KHR_SWAPCHAIN_EXTENSION_NAME};
    vk::PhysicalDeviceFeatures features{};
    vk::DeviceCreateInfo ci({}, queues, {}, exts, &features);
    if (EnableValidation) {
        ci.enabledLayerCount = static_cast<uint32_t>(ValidationLayers.size());
        ci.ppEnabledLayerNames = ValidationLayers.data();
    }
    m_device = m_physical.createDevice(ci);
    m_graphicsQueue = m_device.getQueue(m_graphicsFamily, 0);
    m_presentQueue = m_device.getQueue(m_presentFamily, 0);
}

void VulkanRenderer::createSwapchain() {
    const auto caps = m_physical.getSurfaceCapabilitiesKHR(m_surface);
    const auto formats = m_physical.getSurfaceFormatsKHR(m_surface);
    const auto modes = m_physical.getSurfacePresentModesKHR(m_surface);
    vk::SurfaceFormatKHR chosen = formats[0];
    for (auto f : formats) {
        if (f.format == vk::Format::eB8G8R8A8Srgb && f.colorSpace == vk::ColorSpaceKHR::eSrgbNonlinear) chosen = f;
    }

    vk::PresentModeKHR present = vk::PresentModeKHR::eFifo;
    for (auto m : modes) if (m == vk::PresentModeKHR::eMailbox) present = m;

    int w = 0, h = 0;
    glfwGetFramebufferSize(m_window, &w, &h);
    m_extent = caps.currentExtent.width != UINT32_MAX ? caps.currentExtent :
        vk::Extent2D{std::clamp<uint32_t>(w, caps.minImageExtent.width, caps.maxImageExtent.width),
                     std::clamp<uint32_t>(h, caps.minImageExtent.height, caps.maxImageExtent.height)};

    uint32_t imageCount = std::min(caps.minImageCount + 1, caps.maxImageCount ? caps.maxImageCount : caps.minImageCount + 1);
    uint32_t indices[] = {m_graphicsFamily, m_presentFamily};
    vk::SwapchainCreateInfoKHR ci({}, m_surface, imageCount, chosen.format, chosen.colorSpace, m_extent, 1,
        vk::ImageUsageFlagBits::eColorAttachment);
    if (m_graphicsFamily != m_presentFamily) {
        ci.imageSharingMode = vk::SharingMode::eConcurrent;
        ci.queueFamilyIndexCount = 2;
        ci.pQueueFamilyIndices = indices;
    } else {
        ci.imageSharingMode = vk::SharingMode::eExclusive;
    }
    ci.preTransform = caps.currentTransform;
    ci.compositeAlpha = vk::CompositeAlphaFlagBitsKHR::eOpaque;
    ci.presentMode = present;
    ci.clipped = VK_TRUE;

    m_swapchain = m_device.createSwapchainKHR(ci);
    m_swapImages = m_device.getSwapchainImagesKHR(m_swapchain);
    m_swapFormat = chosen.format;

    for (vk::Image image : m_swapImages) {
        m_swapViews.push_back(m_device.createImageView({{}, image, vk::ImageViewType::e2D, m_swapFormat, {},
            {vk::ImageAspectFlagBits::eColor, 0, 1, 0, 1}}));
        m_depths.push_back(createDepth());
    }
}

void VulkanRenderer::createRenderPass() {
    vk::AttachmentDescription color({}, m_swapFormat, vk::SampleCountFlagBits::e1, vk::AttachmentLoadOp::eClear,
        vk::AttachmentStoreOp::eStore, vk::AttachmentLoadOp::eDontCare, vk::AttachmentStoreOp::eDontCare,
        vk::ImageLayout::eUndefined, vk::ImageLayout::ePresentSrcKHR);
    vk::AttachmentDescription depth({}, vk::Format::eD32Sfloat, vk::SampleCountFlagBits::e1, vk::AttachmentLoadOp::eClear,
        vk::AttachmentStoreOp::eDontCare, vk::AttachmentLoadOp::eDontCare, vk::AttachmentStoreOp::eDontCare,
        vk::ImageLayout::eUndefined, vk::ImageLayout::eDepthStencilAttachmentOptimal);

    std::array attachments{color, depth};
    vk::AttachmentReference colorRef(0, vk::ImageLayout::eColorAttachmentOptimal);
    vk::AttachmentReference depthRef(1, vk::ImageLayout::eDepthStencilAttachmentOptimal);
    vk::SubpassDescription sub({}, vk::PipelineBindPoint::eGraphics, {}, colorRef, {}, &depthRef);

    std::array deps{
        vk::SubpassDependency(VK_SUBPASS_EXTERNAL, 0,
            vk::PipelineStageFlagBits::eColorAttachmentOutput | vk::PipelineStageFlagBits::eEarlyFragmentTests,
            vk::PipelineStageFlagBits::eColorAttachmentOutput | vk::PipelineStageFlagBits::eEarlyFragmentTests,
            {}, vk::AccessFlagBits::eColorAttachmentWrite | vk::AccessFlagBits::eDepthStencilAttachmentWrite),
        vk::SubpassDependency(0, VK_SUBPASS_EXTERNAL,
            vk::PipelineStageFlagBits::eColorAttachmentOutput | vk::PipelineStageFlagBits::eLateFragmentTests,
            vk::PipelineStageFlagBits::eBottomOfPipe,
            vk::AccessFlagBits::eColorAttachmentWrite | vk::AccessFlagBits::eDepthStencilAttachmentWrite, {})
    };

    m_renderPass = m_device.createRenderPass({{}, attachments, sub, deps});
}

vk::ShaderModule VulkanRenderer::shaderModule(const char* path) const {
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file) throw std::runtime_error(std::string("missing shader: ") + path);
    std::vector<char> bytes(static_cast<size_t>(file.tellg()));
    file.seekg(0);
    file.read(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    if (bytes.empty()) throw std::runtime_error(std::string("empty shader: ") + path);
    return m_device.createShaderModule({{}, bytes.size(), reinterpret_cast<const uint32_t*>(bytes.data())});
}

void VulkanRenderer::createPipeline() {
    vk::DescriptorSetLayoutBinding descBinding{0, vk::DescriptorType::eUniformBuffer, 1, vk::ShaderStageFlagBits::eVertex};
    vk::DescriptorSetLayoutCreateInfo layoutInfo{};
    layoutInfo.setBindings(descBinding);
    m_setLayout = m_device.createDescriptorSetLayout(layoutInfo);

    vk::PipelineLayoutCreateInfo lci({}, m_setLayout);
    m_pipelineLayout = m_device.createPipelineLayout(lci);

    auto vert = shaderModule("shaders/voxel.vert.spv");
    auto frag = shaderModule("shaders/voxel.frag.spv");
    std::array stages{
        vk::PipelineShaderStageCreateInfo({}, vk::ShaderStageFlagBits::eVertex, vert, "main"),
        vk::PipelineShaderStageCreateInfo({}, vk::ShaderStageFlagBits::eFragment, frag, "main")
    };

    vk::VertexInputBindingDescription binding(0, sizeof(VoxelVertex), vk::VertexInputRate::eVertex);
    std::array attrs{
        vk::VertexInputAttributeDescription(0, 0, vk::Format::eR32G32B32Sfloat, offsetof(VoxelVertex, position)),
        vk::VertexInputAttributeDescription(1, 0, vk::Format::eR32G32B32Sfloat, offsetof(VoxelVertex, normal)),
        vk::VertexInputAttributeDescription(2, 0, vk::Format::eR32G32B32Sfloat, offsetof(VoxelVertex, color))
    };
    vk::PipelineVertexInputStateCreateInfo vi({}, binding, attrs);
    vk::PipelineInputAssemblyStateCreateInfo ia({}, vk::PrimitiveTopology::eTriangleList);
    vk::Viewport vp(0, 0, static_cast<float>(m_extent.width), static_cast<float>(m_extent.height), 0, 1);
    vk::Rect2D sc({}, m_extent);
    vk::PipelineViewportStateCreateInfo vs({}, vp, sc);
    vk::PipelineRasterizationStateCreateInfo rs({}, VK_FALSE, VK_FALSE, vk::PolygonMode::eFill,
        vk::CullModeFlagBits::eBack, vk::FrontFace::eCounterClockwise, VK_FALSE, 0, 0, 0, 1);
    vk::PipelineMultisampleStateCreateInfo ms({}, vk::SampleCountFlagBits::e1);
    vk::PipelineDepthStencilStateCreateInfo ds({}, VK_TRUE, VK_TRUE, vk::CompareOp::eLess);
    vk::PipelineColorBlendAttachmentState blend(VK_FALSE);
    blend.colorWriteMask = vk::ColorComponentFlagBits::eR | vk::ColorComponentFlagBits::eG |
        vk::ColorComponentFlagBits::eB | vk::ColorComponentFlagBits::eA;
    vk::PipelineColorBlendStateCreateInfo cb({}, VK_FALSE, vk::LogicOp::eCopy, blend);

    m_pipeline = m_device.createGraphicsPipeline({}, {{}, stages, &vi, &ia, nullptr, &vs, &rs, &ms, &ds, &cb, nullptr,
        m_pipelineLayout, m_renderPass}).value;

    m_device.destroyShaderModule(vert);
    m_device.destroyShaderModule(frag);
}

void VulkanRenderer::createCommandPool() {
    m_commandPool = m_device.createCommandPool({vk::CommandPoolCreateFlagBits::eResetCommandBuffer, m_graphicsFamily});
}

void VulkanRenderer::createFrameResources() {
    std::vector<vk::CommandBuffer> cmds = m_device.allocateCommandBuffers({m_commandPool, vk::CommandBufferLevel::ePrimary, MaxFrames});
    for (int i = 0; i < MaxFrames; ++i) {
        m_frames[i].cmd = cmds[i];
        m_frames[i].imageAvailable = m_device.createSemaphore({});
        m_frames[i].renderFinished = m_device.createSemaphore({});
        m_frames[i].inFlight = m_device.createFence({vk::FenceCreateFlagBits::eSignaled});
        m_frames[i].camera = createBuffer(sizeof(CameraUBO), vk::BufferUsageFlagBits::eUniformBuffer,
            vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent);
        m_frames[i].cameraMapped = m_device.mapMemory(m_frames[i].camera.memory, 0, sizeof(CameraUBO));
    }

    std::array poolSizes{vk::DescriptorPoolSize(vk::DescriptorType::eUniformBuffer, MaxFrames)};
    m_descriptorPool = m_device.createDescriptorPool({{}, MaxFrames, poolSizes});
    std::array layouts{m_setLayout, m_setLayout};
    auto sets = m_device.allocateDescriptorSets({m_descriptorPool, layouts});
    for (int i = 0; i < MaxFrames; ++i) {
        m_descriptorSets[i] = sets[i];
        vk::DescriptorBufferInfo bi(m_frames[i].camera.buffer, 0, sizeof(CameraUBO));
        m_device.updateDescriptorSets(vk::WriteDescriptorSet(m_descriptorSets[i], 0, 0, vk::DescriptorType::eUniformBuffer, {}, bi), {});
    }
}

void VulkanRenderer::createFramebuffers() {
    for (size_t i = 0; i < m_swapViews.size(); ++i) {
        std::array views{m_swapViews[i], m_depths[i].view};
        m_framebuffers.push_back(m_device.createFramebuffer({{}, m_renderPass, views, m_extent.width, m_extent.height, 1}));
    }
}

void VulkanRenderer::uploadMeshes(const std::vector<CpuMesh>& meshes, const std::vector<Chunk>& chunks) {
    std::vector<VoxelVertex> vertices;
    std::vector<uint32_t> indices;
    for (size_t i = 0; i < meshes.size(); ++i) {
        const CpuMesh& mesh = meshes[i];
        if (mesh.indices.empty()) continue;
        ChunkDraw draw;
        draw.vertexOffset = static_cast<int32_t>(vertices.size());
        draw.firstIndex = static_cast<uint32_t>(indices.size());
        draw.indexCount = static_cast<uint32_t>(mesh.indices.size());
        draw.aabbMin = chunks[i].worldMin;
        draw.aabbMax = chunks[i].worldMax;
        vertices.insert(vertices.end(), mesh.vertices.begin(), mesh.vertices.end());
        indices.insert(indices.end(), mesh.indices.begin(), mesh.indices.end());
        m_draws.push_back(draw);
    }
    if (vertices.empty() || indices.empty()) throw std::runtime_error("voxel mesh is empty");

    vk::DeviceSize vbSize = sizeof(VoxelVertex) * vertices.size();
    vk::DeviceSize ibSize = sizeof(uint32_t) * indices.size();
    Buffer vbStage = createBuffer(vbSize, vk::BufferUsageFlagBits::eTransferSrc,
        vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent);
    Buffer ibStage = createBuffer(ibSize, vk::BufferUsageFlagBits::eTransferSrc,
        vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent);

    void* data = m_device.mapMemory(vbStage.memory, 0, vbSize);
    std::memcpy(data, vertices.data(), static_cast<size_t>(vbSize));
    m_device.unmapMemory(vbStage.memory);
    data = m_device.mapMemory(ibStage.memory, 0, ibSize);
    std::memcpy(data, indices.data(), static_cast<size_t>(ibSize));
    m_device.unmapMemory(ibStage.memory);

    m_vertexBuffer = createBuffer(vbSize, vk::BufferUsageFlagBits::eVertexBuffer | vk::BufferUsageFlagBits::eTransferDst,
        vk::MemoryPropertyFlagBits::eDeviceLocal);
    m_indexBuffer = createBuffer(ibSize, vk::BufferUsageFlagBits::eIndexBuffer | vk::BufferUsageFlagBits::eTransferDst,
        vk::MemoryPropertyFlagBits::eDeviceLocal);
    copyBuffer(vbStage.buffer, m_vertexBuffer.buffer, vbSize);
    copyBuffer(ibStage.buffer, m_indexBuffer.buffer, ibSize);
    destroyBuffer(vbStage);
    destroyBuffer(ibStage);
}

void VulkanRenderer::drawFrame(const glm::mat4& view, const glm::mat4& proj, int& visibleChunks, int& trianglesDrawn) {
    Frame& frame = m_frames[m_frameIndex];
    m_device.waitForFences(frame.inFlight, VK_TRUE, UINT64_MAX);
    auto acquired = m_device.acquireNextImageKHR(m_swapchain, UINT64_MAX, frame.imageAvailable);
    if (acquired.result == vk::Result::eErrorOutOfDateKHR) {
        recreateSwapchain();
        return;
    }
    if (acquired.result != vk::Result::eSuccess && acquired.result != vk::Result::eSuboptimalKHR) {
        throw std::runtime_error("failed to acquire swapchain image");
    }

    m_device.resetFences(frame.inFlight);
    const uint32_t imageIndex = acquired.value;
    CameraUBO ubo{view, proj};
    std::memcpy(frame.cameraMapped, &ubo, sizeof(ubo));

    const Frustum frustum = Frustum::fromMatrix(proj * view);
    visibleChunks = 0;
    trianglesDrawn = 0;

    frame.cmd.reset();
    frame.cmd.begin({vk::CommandBufferUsageFlagBits::eOneTimeSubmit});
    std::array clears{vk::ClearValue(vk::ClearColorValue(std::array<float, 4>{0.50f, 0.72f, 0.95f, 1.0f})),
                      vk::ClearValue(vk::ClearDepthStencilValue(1.0f, 0))};
    frame.cmd.beginRenderPass({m_renderPass, m_framebuffers[imageIndex], {{}, m_extent}, clears}, vk::SubpassContents::eInline);
    frame.cmd.bindPipeline(vk::PipelineBindPoint::eGraphics, m_pipeline);
    frame.cmd.bindDescriptorSets(vk::PipelineBindPoint::eGraphics, m_pipelineLayout, 0, m_descriptorSets[m_frameIndex], {});
    vk::DeviceSize offset = 0;
    frame.cmd.bindVertexBuffers(0, m_vertexBuffer.buffer, offset);
    frame.cmd.bindIndexBuffer(m_indexBuffer.buffer, 0, vk::IndexType::eUint32);

    for (const ChunkDraw& draw : m_draws) {
        if (!frustum.intersectsAabb(draw.aabbMin, draw.aabbMax)) continue;
        frame.cmd.drawIndexed(draw.indexCount, 1, draw.firstIndex, draw.vertexOffset, 0);
        ++visibleChunks;
        trianglesDrawn += static_cast<int>(draw.indexCount / 3);
    }

    frame.cmd.endRenderPass();
    frame.cmd.end();

    vk::PipelineStageFlags waitStage = vk::PipelineStageFlagBits::eColorAttachmentOutput;
    vk::SubmitInfo submit(frame.imageAvailable, waitStage, frame.cmd, frame.renderFinished);
    m_graphicsQueue.submit(submit, frame.inFlight);

    vk::PresentInfoKHR present(frame.renderFinished, m_swapchain, imageIndex);
    vk::Result result = m_presentQueue.presentKHR(present);
    if (result == vk::Result::eErrorOutOfDateKHR || result == vk::Result::eSuboptimalKHR || m_resized) {
        m_resized = false;
        recreateSwapchain();
    }
    m_frameIndex = (m_frameIndex + 1) % MaxFrames;
}

void VulkanRenderer::recreateSwapchain() {
    int w = 0, h = 0;
    glfwGetFramebufferSize(m_window, &w, &h);
    while (w == 0 || h == 0) {
        glfwWaitEvents();
        glfwGetFramebufferSize(m_window, &w, &h);
    }
    m_device.waitIdle();
    cleanupSwapchain();
    createSwapchain();
    createFramebuffers();
}

void VulkanRenderer::cleanupSwapchain() {
    for (auto fb : m_framebuffers) m_device.destroyFramebuffer(fb);
    m_framebuffers.clear();
    for (auto view : m_swapViews) m_device.destroyImageView(view);
    m_swapViews.clear();
    for (Depth& d : m_depths) destroyDepth(d);
    m_depths.clear();
    if (m_swapchain) {
        m_device.destroySwapchainKHR(m_swapchain);
        m_swapchain = vk::SwapchainKHR{};
    }
}

VulkanRenderer::Buffer VulkanRenderer::createBuffer(vk::DeviceSize size, vk::BufferUsageFlags usage, vk::MemoryPropertyFlags props) {
    Buffer b;
    b.size = size;
    b.buffer = m_device.createBuffer({{}, size, usage, vk::SharingMode::eExclusive});
    const auto req = m_device.getBufferMemoryRequirements(b.buffer);
    b.memory = m_device.allocateMemory({req.size, memoryType(req.memoryTypeBits, props)});
    m_device.bindBufferMemory(b.buffer, b.memory, 0);
    return b;
}

uint32_t VulkanRenderer::memoryType(uint32_t bits, vk::MemoryPropertyFlags props) const {
    const auto mem = m_physical.getMemoryProperties();
    for (uint32_t i = 0; i < mem.memoryTypeCount; ++i) {
        if ((bits & (1u << i)) && (mem.memoryTypes[i].propertyFlags & props) == props) return i;
    }
    throw std::runtime_error("no matching Vulkan memory type");
}

void VulkanRenderer::copyBuffer(vk::Buffer src, vk::Buffer dst, vk::DeviceSize size) {
    vk::CommandBuffer cmd = beginOneTime();
    cmd.copyBuffer(src, dst, vk::BufferCopy(0, 0, size));
    endOneTime(cmd);
}

VulkanRenderer::Depth VulkanRenderer::createDepth() {
    Depth d;
    vk::ImageCreateInfo ii({}, vk::ImageType::e2D, vk::Format::eD32Sfloat, {m_extent.width, m_extent.height, 1}, 1, 1,
        vk::SampleCountFlagBits::e1, vk::ImageTiling::eOptimal, vk::ImageUsageFlagBits::eDepthStencilAttachment);
    d.image = m_device.createImage(ii);
    auto req = m_device.getImageMemoryRequirements(d.image);
    d.memory = m_device.allocateMemory({req.size, memoryType(req.memoryTypeBits, vk::MemoryPropertyFlagBits::eDeviceLocal)});
    m_device.bindImageMemory(d.image, d.memory, 0);
    d.view = m_device.createImageView({{}, d.image, vk::ImageViewType::e2D, vk::Format::eD32Sfloat, {},
        {vk::ImageAspectFlagBits::eDepth, 0, 1, 0, 1}});
    return d;
}

vk::CommandBuffer VulkanRenderer::beginOneTime() {
    vk::CommandBuffer cmd = m_device.allocateCommandBuffers({m_commandPool, vk::CommandBufferLevel::ePrimary, 1})[0];
    cmd.begin({vk::CommandBufferUsageFlagBits::eOneTimeSubmit});
    return cmd;
}

void VulkanRenderer::endOneTime(vk::CommandBuffer cmd) {
    cmd.end();
    m_graphicsQueue.submit(vk::SubmitInfo({}, {}, cmd), {});
    m_graphicsQueue.waitIdle();
    m_device.freeCommandBuffers(m_commandPool, cmd);
}

void VulkanRenderer::destroyBuffer(Buffer& b) {
    if (b.buffer) m_device.destroyBuffer(b.buffer);
    if (b.memory) m_device.freeMemory(b.memory);
    b = {};
}

void VulkanRenderer::destroyDepth(Depth& d) {
    if (d.view) m_device.destroyImageView(d.view);
    if (d.image) m_device.destroyImage(d.image);
    if (d.memory) m_device.freeMemory(d.memory);
    d = {};
}

void VulkanRenderer::waitIdle() {
    m_device.waitIdle();
}