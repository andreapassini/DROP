#pragma once

#ifdef DROP_VULKAN

// To use volk, you need to define VK_NO_PROTOTYPES before including vulkan.h
#ifndef VK_NO_PROTOTYPES
#define VK_NO_PROTOTYPES
#endif

#include <vulkan/vulkan.h>
#include <Volk/volk.h>
#include <vma/vk_mem_alloc.h>
#include <shaderc/shaderc.h>

//// another check related to OpenGL loader
//// confirm that GLAD didn't include windows.h
//#ifdef _WINDOWS_
//#error windows.h was included!
//#endif

// Libs includes
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/matrix_inverse.hpp>
#include <glm/gtc/type_ptr.hpp>

// Project specific
#include "rendererSpec.h"

namespace Drop {
    constexpr static uint32_t MaxFramesInFlight{ 2 };

struct FrameResources{
    VkCommandPool commandPool = nullptr;
    VkCommandBuffer commandBuffer = nullptr;
    VkSemaphore imageAcquiredSemaphore = nullptr;
};

struct VulkanContext {
    VkInstance vulkanInstance = nullptr;
    VkPhysicalDevice physicalDevice = nullptr;
    VkDevice device = nullptr;
    VkSurfaceKHR surface = nullptr;
    VkFormat swapchainFormat = VK_FORMAT_B8G8R8A8_SRGB;
    VkFormat depthFormat{ VK_FORMAT_D32_SFLOAT };

    // Vulkan Memory Allocator
    VmaAllocator vmaAllocator = nullptr;

    // vulkan queue
    uint32_t gfxQueueFamIdx = UINT32_MAX;
    VkQueue gfxQueue = nullptr;

    // vulkan swap chain
    // We have vulkan app side dimentions different from WindowDim
    // since the invalidation of the swap chain can happens at any time
    // and we dont want to use the changed window dimension during any 
    // swap chain operations
    bool bRequireSwapChainRecreate = false;
    uint32_t swapchainWidth = 0;
    uint32_t swapchainHeight = 0;
    VkSwapchainKHR swapchain = nullptr;
    std::vector<VkImage> swapchainImages;
    // view -> how to access the image
    std::vector<VkImageView> swapchainImageViews;
    // sync presentation engine with engine
    std::vector<VkSemaphore> renderCompleteSemaphores;
    bool requireSwapchainRecreate = false;

    VkImage depthImage = nullptr;
    VkImageView depthImageView = nullptr;
    VmaAllocation depthImageAllocation = nullptr;

    // graphics pipeline related
    VkPipelineLayout pipelineLayout = nullptr;
    VkPipeline pipeline = nullptr;

    // @TODO_ANDREA Use shaders vector and remove this temps
    // shader resources
    VkShaderModule vertShader = nullptr;
    VkShaderModule fragShader = nullptr;

    // frame and synchronization resources
    VkSemaphore timelineSemaphore = nullptr;
    uint64_t nextSignalValue = MaxFramesInFlight + 1; // value that the semaphore will wait on
    std::array<FrameResources, MaxFramesInFlight> frameResources;
    
    // Swap chain images and frames in flight are indipendent values
    // - swap chain images: images/canvas that the os give us
    //      before lending them to the presentation, we rotate thought them
    // - frames in flight are copies of our data so CPU and GPU dont need a mutex 
    //      each time they edit something 
    // We need to match ne minimum number of swap chain images 
    // matches the number of frames in flight
    // if we have 4 frames in flight but only 2 swap chain images, we need to wait
    // the presentation engine to be done showing the frame on screen before proceeding 
    // to the GPU frame calculation

};

// @TODO_ANDREA
// Chose what to do: 
// - add a ptr to a API specific extension for API state
// - Move the definition into an api specific .h file
struct RendererContext {
    GLFWwindow* window = nullptr;
    int32_t windowWidth;
    int32_t windowHeight;

    GLuint depthMapFBO = 0;
    GLuint depthMap = 0;

    // Can we extend shadow to a Cascade Shadow Maps?
    // or even to Virtual texture Shadow Map
    const GLuint SHADOW_WIDTH = 1024;
    const GLuint SHADOW_HEIGHT = 1024;

    glm::vec3 clearColor = glm::vec3(0.26f, 0.46f, 0.98f);

    bool backFaceCulling = true;
    EClockWise clockWiseOrder = EClockWise::COUNTER_CLOCKWISE;

    bool drawDebug = true;

    // All the shader paths
    std::vector<Shader> shaders{};

    // API SPECIFIC
#ifdef DROP_VULKAN

    VulkanContext vk;

#endif // DROP_VULKAN
};

namespace VulkanRenderer {

bool InitializeVulkanInstance(
    GLFWwindow* window
    , RendererContext& rendererContext
);

bool CreateVulkanSurface(
    GLFWwindow* window
    , RendererContext& rendererContext
);

bool FindPhysicalDevice(
    GLFWwindow* window
    , RendererContext& rendererContext
);

bool FindGraphicsQueue(
    GLFWwindow* window
    , RendererContext& rendererContext
);

bool CreateLogicalDevice(
    GLFWwindow* window
    , RendererContext& rendererContext
);

// Vulkan Memory Allocator Init
bool InitializeVMA(
    GLFWwindow* window
    , RendererContext& rendererContext
);

bool CreateSwapchain(
    GLFWwindow* window
    , RendererContext& rendererContext
);

void DestroySwapchain(
    GLFWwindow* window
    , RendererContext& rendererContext
);

bool CreateShaders(
    GLFWwindow* window
    , RendererContext& rendererContext
);

VkShaderModule CreateShaderModule(
    VkDevice device
    , const std::string& fileName
    , shaderc_shader_kind kind
);

bool CreateGraphicsPipeline(
    GLFWwindow* window
    , RendererContext& rendererContext
);
bool CreateSyncResources(
    GLFWwindow* window
    , RendererContext& rendererContext
);
bool CreateCommandBuffer(
    GLFWwindow* window
    , RendererContext& rendererContext
);

}

}

#endif // DROP_VULKAN