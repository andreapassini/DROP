#pragma once

#ifdef DROP_VULKAN

#include "renderer.h"

#define GLFW_INCLUDE_VULKAN

// To use volk, you need to define VK_NO_PROTOTYPES before including vulkan.h
#define VK_NO_PROTOTYPES
#include <vulkan/vulkan.h>
#include <Volk/volk.h>
#include <shaderc/shaderc.h>


namespace Drop {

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

}

}

#endif // DROP_VULKAN