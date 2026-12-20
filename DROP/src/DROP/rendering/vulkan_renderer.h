#pragma once

#ifdef VULKAN

#include "renderer.h"

namespace Drop {

namespace VulkanRenderer {

bool InitializeVulkanInstance(
    GLFWwindow* window
    , RendererContext& rendererContext
);

}

}

#endif // VULKAN