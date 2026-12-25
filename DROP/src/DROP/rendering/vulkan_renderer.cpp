#ifdef DROP_VULKAN

#include "renderer.h"

// To use volk, you need to define VK_NO_PROTOTYPES before including vulkan.h
#ifndef VK_NO_PROTOTYPES
#define VK_NO_PROTOTYPES
#endif
#include <vulkan/vulkan.h>
#include <Volk/volk.h>
#include <shaderc/shaderc.hpp>

#include "vulkan_renderer.h"
//#include <examples/imgui_impl_glfw.cpp>
#include "../dependencies/GLFW/include/GLFW/glfw3.h"

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/matrix_inverse.hpp>
#include <glm/gtc/type_ptr.hpp>


#include "assert.h"
#include "DROP/utils/camera.h"
#include "rendererSpec.h"
#include "DROP/rendering/shader.h"

#include "colors.h"
#include "DROP/sceneGraph/sceneGraph.h"
#include "DROP/utils/Log.h"
#include "DROP/terrain/terrainComponent.h"

#define UNLOCK_FRAMERTE

#define VULKAN_VERSION VK_API_VERSION_1_4

// https://www.youtube.com/watch?v=DC9FBRQKNck&t=363s


namespace Drop {

#if DROP_DEBUG
VKAPI_ATTR VkBool32 VKAPI_CALL debugCallback(
    VkDebugUtilsMessageSeverityFlagBitsEXT messageSeverity,
    VkDebugUtilsMessageTypeFlagsEXT messageType,
    const VkDebugUtilsMessengerCallbackDataEXT* pCallbackData,
    void* pUserData)
{
    if (messageSeverity >= VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT)
    {
        std::cerr << "Validation Layer: " << pCallbackData->pMessage << std::endl;
    }

    return VK_FALSE;
}
#else // stub
VKAPI_ATTR VkBool32 VKAPI_CALL debugCallback(
    VkDebugUtilsMessageSeverityFlagBitsEXT messageSeverity,
    VkDebugUtilsMessageTypeFlagsEXT messageType,
    const VkDebugUtilsMessengerCallbackDataEXT* pCallbackData,
    void* pUserData){ }
#endif

// @TODO_ANDREA Remove this and use the in-engine call
std::string readTextFile(const std::string& filePath)
{
    std::ifstream infile(filePath);
    if (infile.is_open())
    {
        std::stringstream buffer;
        buffer << infile.rdbuf();
        const std::string output = buffer.str();
        infile.close();
        return output;
    }
    return std::string();
}

void Renderer::Init(
    GLFWwindow* window
    , RendererContext& rendererContext
) {
    // We are in Drop/Drop!!!
    // 
    rendererContext.window = window;

    // https://www.glfw.org/docs/latest/vulkan_guide.html
    //By default, GLFW will load the Vulkan loader dynamically at runtime via 
    // its standard name : vulkan - 1.dll on Windows, libvulkan.so.1 
    // on Linux and other Unix - like systems and libvulkan.1.dylib on macOS.

    //If your code is using a Vulkan loader with a different name or in a 
    // non - standard location you will need to direct GLFW to it.
    // Pass your version of vkGetInstanceProcAddr to glfwInitVulkanLoader 
    // before initializing GLFW and it will use that function for all Vulkan 
    // entry point retrieval.This prevents GLFW from dynamically loading the Vulkan loader.

    // Create Vulkan instance
    if (!VulkanRenderer::InitializeVulkanInstance(window, rendererContext))
    {
        assert(0 && "!VulkanRenderer::InitializeVulkanInstance");
        return;
    }

    // Create Vulkan surface
    if (!VulkanRenderer::CreateVulkanSurface(window, rendererContext))
    {
        assert(0 && "!VulkanRenderer::CreateVulkanSurface");
        return;
    }

    // Get physical device
    if (!VulkanRenderer::FindPhysicalDevice(window, rendererContext))
    {
        assert(0 && "!VulkanRenderer::FindPhysicalDevice");
        return;
    }

    // Get GraphicsQueue
    // pipe into gpu without causing stalling
    // there are different families
    // - graphics
    // - compute
    // - transfer (seamless access to vram, used for loading asset)
    // - ...
    // Once you have a family, get QueueObject that is the actual pipe into GPU
    if (!VulkanRenderer::FindGraphicsQueue(window, rendererContext))
    {
        assert(0 && "!VulkanRenderer::FindGraphicsQueue");
        return;
    }

    // Create logical device
    if (!VulkanRenderer::CreateLogicalDevice(window, rendererContext))
    {
        assert(0 && "!VulkanRenderer::CreateLogicalDevice");
        return;
    }

    // GPU resources
    // - Images with texture data
    // - Buffer with vertex, material or scene data
    // to speedup the buffer setup -> Vulkan Memory Allocator
    if (!VulkanRenderer::InitializeVMA(window, rendererContext))
    {
        assert(0 && "!VulkanRenderer::InitializeVMA");
        return;
    }
    
    if (!VulkanRenderer::CreateSwapchain(window, rendererContext))
    {
        assert(0 && "!VulkanRenderer::CreateSwapchain");
        return;
    }

    if (!VulkanRenderer::CreateShaders(window, rendererContext))
    {
        assert(0 && "!VulkanRenderer::CreateShaders");
        return;
    }

    if (!VulkanRenderer::CreateGraphicsPipeline(window, rendererContext))
    {
        assert(0 && "!VulkanRenderer::CreateGraphicsPipeline");
        return;
    }


}

// Vulkan Setup

bool VulkanRenderer::InitializeVulkanInstance(
    GLFWwindow* window
    , RendererContext& rendererContext
) {
    bool bOut = false;
    if (volkInitialize() != VK_SUCCESS)
    {
        return bOut;
    }

    VkApplicationInfo appInfo{};
    appInfo.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
    appInfo.pApplicationName = "My first triangle";
    appInfo.apiVersion = VULKAN_VERSION;

    // Extensions
    uint32_t instanceExtensionsCount;
    const char** instanceExtensions = glfwGetRequiredInstanceExtensions(&instanceExtensionsCount);
    
    if (instanceExtensionsCount == 0)
    {
        return bOut;
    }
    std::vector<const char*> requestedExtensions;
#if DROP_DEBUG
     // Add debug 
    requestedExtensions.push_back("VK_EXT_debug_utils");
#endif

    for (uint32_t i = 0; i < instanceExtensionsCount; i++)
    {
        requestedExtensions.push_back(instanceExtensions[i]);
    }
    
    // Enable validation layer
    std::vector<const char*> requestedLayers
    {
        "VK_LAYER_KHRONOS_validation"
    };

#if DROP_DEBUG
    VkDebugUtilsMessengerCreateInfoEXT debugInfo{};
    debugInfo.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT;
    debugInfo.messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_VERBOSE_BIT_EXT 
        | VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT 
        | VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;
    debugInfo.messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT 
        | VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT;
    debugInfo.pfnUserCallback = debugCallback;
#endif

    VkInstanceCreateInfo instCreateInfo{};
    instCreateInfo.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
    instCreateInfo.pNext = &debugInfo;
    instCreateInfo.pApplicationInfo = &appInfo;
    instCreateInfo.enabledLayerCount = static_cast<uint32_t>(requestedLayers.size());
    instCreateInfo.ppEnabledLayerNames = requestedLayers.data();
    instCreateInfo.enabledExtensionCount = static_cast<uint32_t>(requestedExtensions.size());
    instCreateInfo.ppEnabledExtensionNames = requestedExtensions.data();

    if (vkCreateInstance(&instCreateInfo, nullptr, &rendererContext.vk.vulkanInstance) != VK_SUCCESS)
    {
        return false;
    }

    volkLoadInstance(rendererContext.vk.vulkanInstance);
    return true;
}

bool VulkanRenderer::CreateVulkanSurface(
    GLFWwindow* window
    , RendererContext& rendererContext
) {
    VkResult err = glfwCreateWindowSurface(
        rendererContext.vk.vulkanInstance
        , window
        , NULL
        , &rendererContext.vk.surface
    );

    return err;
}

bool VulkanRenderer::FindPhysicalDevice(
    GLFWwindow* window
    , RendererContext& rendererContext
) {
    // enumerate all physical devices
    uint32_t physDeviceCount = 0;
    // First call it for get the device count
    vkEnumeratePhysicalDevices(rendererContext.vk.vulkanInstance, &physDeviceCount, nullptr);
    std::vector<VkPhysicalDevice> physicalDevices(physDeviceCount);
    // Call it again with the buffer
    vkEnumeratePhysicalDevices(rendererContext.vk.vulkanInstance, &physDeviceCount, physicalDevices.data());

    VkPhysicalDevice physicalDevice = nullptr;
    if (physDeviceCount)
    {
        // if you have issues, you can always just hardcode a GPU index while learning
        physicalDevice = physicalDevices[0]; // default to first GPU
        // look through list and see if a dGPU exists
        for (auto& pDev : physicalDevices)
        {
            VkPhysicalDeviceProperties props{};
            vkGetPhysicalDeviceProperties(pDev, &props);
            // Look for a dedicated gpu, not an integrated one
            if (props.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU)
            {
                physicalDevice = pDev;
                break;
            }
        }
    }

    // ensure the desired swapchain format is supported
    uint32_t formatCount = 0;
    vkGetPhysicalDeviceSurfaceFormatsKHR(
        physicalDevice
        , rendererContext.vk.surface
        , &formatCount
        , nullptr
    );
    std::vector<VkSurfaceFormatKHR> surfaceFormats(formatCount);
    vkGetPhysicalDeviceSurfaceFormatsKHR(
        physicalDevice
        , rendererContext.vk.surface
        , &formatCount
        , surfaceFormats.data()
    );

    bool formatSupported = false;
    for (const VkSurfaceFormatKHR& surfFormat : surfaceFormats)
    {
        if (surfFormat.format == rendererContext.vk.swapchainFormat)
        {
            formatSupported = true;
            break;
        }
    }
    if (!formatSupported)
    {
        //showError("Requested swapchain format is not supported by the surface");
        assert(0 && "Requested swapchain format is not supported by the surface");
        return nullptr;
    }

    return physicalDevice;
}

// With a graphics queue Vulkan guarantees implicit support for:
// - graphical
// - memory operations
bool VulkanRenderer::FindGraphicsQueue(
    GLFWwindow* window
    , RendererContext& rendererContext
) {
    // eventually we'll have more complex queue lookup for presentation, etc
    
    // grab all of the queue families
    uint32_t queueFamCount = 0;
    vkGetPhysicalDeviceQueueFamilyProperties2(
        rendererContext.vk.physicalDevice
        , &queueFamCount
        , nullptr
    );
    std::vector<VkQueueFamilyProperties2> queueFamProps(queueFamCount, { VK_STRUCTURE_TYPE_QUEUE_FAMILY_PROPERTIES_2 });
    vkGetPhysicalDeviceQueueFamilyProperties2(
        rendererContext.vk.physicalDevice
        , &queueFamCount
        , queueFamProps.data()
    );

    for (int currentFamIdx = 0; currentFamIdx < queueFamProps.size(); currentFamIdx++)
    {
        // ensure it has presentation support
        VkBool32 hasPresentSupport = false;
        vkGetPhysicalDeviceSurfaceSupportKHR(
            rendererContext.vk.physicalDevice
            , currentFamIdx
            , rendererContext.vk.surface
            , &hasPresentSupport
        );

        const auto& props = queueFamProps[currentFamIdx];
        // ensure this is a GRAPHICS queue with presentation support
        if (props.queueFamilyProperties.queueFlags & VK_QUEUE_GRAPHICS_BIT 
            && hasPresentSupport
        ) {
            rendererContext.vk.gfxQueueFamIdx = currentFamIdx;
            return true;
        }
    }

    return false;
}

// GPU designed to run multiple things at the same time
// Like play a game and decode a video
bool VulkanRenderer::CreateLogicalDevice(
    GLFWwindow* window
    , RendererContext& rendererContext
) {
    float queuePriority = 1.0f;
    std::vector<uint32_t> queueFamiles{ rendererContext.vk.gfxQueueFamIdx };

    VkDeviceQueueCreateInfo gfxQueueInfo{};
    gfxQueueInfo.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
    gfxQueueInfo.queueFamilyIndex = rendererContext.vk.gfxQueueFamIdx;
    gfxQueueInfo.queueCount = 1;
    gfxQueueInfo.pQueuePriorities = &queuePriority;

    // query supported features
    VkPhysicalDeviceVulkan14Features supportedFeatures14{};
    supportedFeatures14.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_4_FEATURES;
    supportedFeatures14.pNext = nullptr;

    VkPhysicalDeviceVulkan13Features supportedFeatures13{};
    supportedFeatures13.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES;
    supportedFeatures13.pNext = &supportedFeatures14;

    VkPhysicalDeviceVulkan12Features supportedFeatures12{};
    supportedFeatures12.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES;
    supportedFeatures12.pNext = &supportedFeatures13;

    VkPhysicalDeviceFeatures2 supportedFeatures{};
    supportedFeatures.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
    supportedFeatures.pNext = &supportedFeatures12;

    vkGetPhysicalDeviceFeatures2(rendererContext.vk.physicalDevice, &supportedFeatures);

    // check if what we need is supported
    if (!supportedFeatures13.dynamicRendering 
        || !supportedFeatures13.synchronization2 
        || !supportedFeatures12.timelineSemaphore
    ) {
        //showError("Physical device doesn't meet the feature requirements");
        assert(0 && "Physical device doesn't meet the feature requirements");
        return false;
    }
    
    // Once it supports all the features -> Activate the features that we need

    // produce a separate features struct chain for device creation
    VkPhysicalDeviceVulkan14Features features14{};
    features14.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_4_FEATURES;
    features14.pNext = nullptr;

    VkPhysicalDeviceVulkan13Features features13{};
    features13.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES;
    features13.pNext = &features14;
    features13.synchronization2 = VK_TRUE; // Modernized Synchronization
    features13.dynamicRendering = VK_TRUE; // No Renderpass/subpass

    VkPhysicalDeviceVulkan12Features features12{};
    features12.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES;
    features12.pNext = &features13;
    features12.timelineSemaphore = VK_TRUE; // Streamlined multi-frame-in-flight handling

    VkPhysicalDeviceFeatures2 features{};
    features.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
    features.pNext = &features12;

    const std::vector<const char*> deviceExtensions{ VK_KHR_SWAPCHAIN_EXTENSION_NAME };

    VkDeviceCreateInfo devCreateInfo{};
    devCreateInfo.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
    devCreateInfo.pNext = &features;
    devCreateInfo.queueCreateInfoCount = 1;
    devCreateInfo.pQueueCreateInfos = &gfxQueueInfo;
    devCreateInfo.enabledExtensionCount = static_cast<uint32_t>(deviceExtensions.size());
    devCreateInfo.ppEnabledExtensionNames = deviceExtensions.data();
    devCreateInfo.pEnabledFeatures = nullptr;

    const VkResult bDeviceCreated = vkCreateDevice(
        rendererContext.vk.physicalDevice
        , &devCreateInfo
        , nullptr
        , &rendererContext.vk.device
    );

    if (bDeviceCreated != VK_SUCCESS)
    {
        assert(0 && "!bDeviceCreated");
        return false;
    }

    // grab the VkQueue object finally
    vkGetDeviceQueue(
        rendererContext.vk.device
        , rendererContext.vk.gfxQueueFamIdx
        , 0
        , &rendererContext.vk.gfxQueue
    );

    if (!rendererContext.vk.gfxQueue)
    {
        //showError("Couldn't get the graphics queue");
        assert(0 && "!rendererContext.vk.gfxQueue");
        return false;
    }

    return true;
}

// GPU designed to run multiple things at the same time
// Like play a game and decode a video
bool VulkanRenderer::InitializeVMA(
    GLFWwindow* window
    , RendererContext& rendererContext
) {
    VmaVulkanFunctions vmaFuncInfo{};
    VmaAllocatorCreateInfo vmaAllocInfo{};
    vmaAllocInfo.flags = VMA_ALLOCATOR_CREATE_BUFFER_DEVICE_ADDRESS_BIT; // access VRAM from shader with a ptr
    vmaAllocInfo.physicalDevice = rendererContext.vk.physicalDevice;
    vmaAllocInfo.device = rendererContext.vk.device;
    vmaAllocInfo.pVulkanFunctions = &vmaFuncInfo;
    vmaAllocInfo.instance = rendererContext.vk.vulkanInstance;
    vmaAllocInfo.vulkanApiVersion = VULKAN_VERSION;

    // vma can import directly from volk
    vmaImportVulkanFunctionsFromVolk(&vmaAllocInfo, &vmaFuncInfo);

    if (vmaCreateAllocator(&vmaAllocInfo, &rendererContext.vk.vmaAllocator) != VK_SUCCESS)
    {
        return false;
    }
    return true;
}

// Swapchain
// Window -> vulkan support enabled for vulkan surface object
// setup to acquired OS owned images -> RT of fragment shader
bool VulkanRenderer::CreateSwapchain(
    GLFWwindow* window
    , RendererContext& rendererContext
) {
    rendererContext.vk.swapchainWidth = rendererContext.windowWidth;
    rendererContext.vk.swapchainHeight = rendererContext.windowHeight;

    VkSurfaceCapabilitiesKHR surfaceCaps{};
    VkResult bPhysicalDeviceSurfaceCapabilitiesKHR = vkGetPhysicalDeviceSurfaceCapabilitiesKHR(
        rendererContext.vk.physicalDevice
        , rendererContext.vk.surface
        , &surfaceCaps
    );
    if (bPhysicalDeviceSurfaceCapabilitiesKHR != VK_SUCCESS)
    {
        //showError("Couldn't get the surface capabilities");
        assert(0 && "Couldn't get the surface capabilities");
        return false;
    }

    // @TODO_ANDREA Check minImageCount and maxImageCount
    VkSwapchainCreateInfoKHR swapchainCreateInfo{};
    swapchainCreateInfo.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
    swapchainCreateInfo.surface = rendererContext.vk.surface;
    swapchainCreateInfo.minImageCount = surfaceCaps.minImageCount;
    swapchainCreateInfo.imageFormat = rendererContext.vk.swapchainFormat;
    swapchainCreateInfo.imageColorSpace = VK_COLORSPACE_SRGB_NONLINEAR_KHR;
    swapchainCreateInfo.imageExtent.width = rendererContext.vk.swapchainWidth;
    swapchainCreateInfo.imageExtent.height = rendererContext.vk.swapchainHeight;
    swapchainCreateInfo.imageArrayLayers = 1;
    swapchainCreateInfo.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    swapchainCreateInfo.preTransform = VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR;
    swapchainCreateInfo.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
    //swapchainCreateInfo.presentMode = VK_PRESENT_MODE_FIFO_KHR;
    // FIFO might cause a stall if the image queue is full, try
    // -> VK_PRESENT_MODE_MAILBOX_KHR that will fill up one of the image in the queue
    // without causing a stall
    // -> VK_PRESENT_MODE_IMMEDIATE_KHR render immediately, can cause screen tear
    // -> VK_PRESENT_MODE_FIFO_RELAXED_KHR like FIFO, becomes IMMEDIATE when the renderer lags
    swapchainCreateInfo.presentMode = VK_PRESENT_MODE_FIFO_KHR;

    VkResult bSwapchainKHR = vkCreateSwapchainKHR(
        rendererContext.vk.device
        , &swapchainCreateInfo
        , nullptr
        , &rendererContext.vk.swapchain
    );

    if (bSwapchainKHR != VK_SUCCESS)
    {
        //showError("Error creating swapchain");
        assert(0 && "Error creating swapchain");
        return false;
    }

    // grab the swapchain images
    uint32_t imageCount = 0;
    vkGetSwapchainImagesKHR(
        rendererContext.vk.device
        , rendererContext.vk.swapchain
        , &imageCount
        , nullptr
    );
    rendererContext.vk.swapchainImages.resize(imageCount);
    vkGetSwapchainImagesKHR(
        rendererContext.vk.device
        , rendererContext.vk.swapchain
        , &imageCount
        , rendererContext.vk.swapchainImages.data()
    );

    rendererContext.vk.swapchainImageViews.resize(imageCount);

    // create the swapchain image views
    for (size_t i = 0; i < rendererContext.vk.swapchainImages.size(); ++i)
    {
        VkImageViewCreateInfo imgViewInfo{};
        imgViewInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
        imgViewInfo.image = rendererContext.vk.swapchainImages[i];
        imgViewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
        imgViewInfo.format = rendererContext.vk.swapchainFormat;
        imgViewInfo.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        imgViewInfo.subresourceRange.baseMipLevel = 0;
        imgViewInfo.subresourceRange.levelCount = 1;
        imgViewInfo.subresourceRange.baseArrayLayer = 0;
        imgViewInfo.subresourceRange.layerCount = 1;

        VkResult bImageView = vkCreateImageView(
            rendererContext.vk.device
            , &imgViewInfo
            , nullptr
            , &rendererContext.vk.swapchainImageViews[i]
        );
        if (bImageView != VK_SUCCESS)
        {
            //showError("Error creating swapchain image view");
            assert(0 && "Error creating swapchain image view");
            return false;
        }
    }

    // semaphores used to signal render completion
    rendererContext.vk.renderCompleteSemaphores.resize(
        rendererContext.vk.swapchainImages.size()
    );
    for (VkSemaphore& semaphore : rendererContext.vk.renderCompleteSemaphores)
    {
        VkSemaphoreCreateInfo semaphoreInfo{};
        semaphoreInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
        VkResult bSemaphoreCreated = vkCreateSemaphore(
            rendererContext.vk.device
            , &semaphoreInfo
            , nullptr
            , &semaphore
        );

        if (bSemaphoreCreated != VK_SUCCESS)
        {
            //showError("Error creating the render-complete semaphore");
            assert(0 && "Error creating swapchain image view");
            return false;
        }
    }

    // create depth buffer image
    VkImageCreateInfo depthCreateInfo{};
    depthCreateInfo.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    depthCreateInfo.imageType = VK_IMAGE_TYPE_2D;
    depthCreateInfo.format = rendererContext.vk.depthFormat;
    depthCreateInfo.extent.width = rendererContext.vk.swapchainWidth;
    depthCreateInfo.extent.height = rendererContext.vk.swapchainHeight;
    depthCreateInfo.extent.depth = 1;
    depthCreateInfo.mipLevels = 1;
    depthCreateInfo.arrayLayers = 1;
    depthCreateInfo.samples = VK_SAMPLE_COUNT_1_BIT;
    depthCreateInfo.tiling = VK_IMAGE_TILING_OPTIMAL;
    depthCreateInfo.usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT; // to be used for depth and stencil
    depthCreateInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;

    VmaAllocationCreateInfo allocInfo{};
    allocInfo.flags = VMA_ALLOCATION_CREATE_DEDICATED_MEMORY_BIT;
    allocInfo.usage = VMA_MEMORY_USAGE_AUTO;

    VkResult bImageCreated = vmaCreateImage(
        rendererContext.vk.vmaAllocator
        , &depthCreateInfo
        , &allocInfo
        , &rendererContext.vk.depthImage
        , &rendererContext.vk.depthImageAllocation
        , nullptr
    );

    if (bImageCreated != VK_SUCCESS)
    {
        //showError("Error allocating depth image");
        assert(0 && "Error allocating depth image");
        return false;
    }

    VkImageViewCreateInfo depthImgViewInfo{};
    depthImgViewInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    depthImgViewInfo.image = rendererContext.vk.depthImage;
    depthImgViewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
    depthImgViewInfo.format = rendererContext.vk.depthFormat;
    depthImgViewInfo.subresourceRange.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT;
    depthImgViewInfo.subresourceRange.levelCount = 1;
    depthImgViewInfo.subresourceRange.layerCount = 1;
    //depthImgViewInfo.subresourceRange{ .aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT, .levelCount = 1, .layerCount = 1 };

    VkResult bDepthBufferImageCreated = vkCreateImageView(
        rendererContext.vk.device
        , &depthImgViewInfo
        , nullptr
        , &rendererContext.vk.depthImageView
    );
    if (bDepthBufferImageCreated != VK_SUCCESS)
    {
        //showError("Error creating depth image view");
        assert(0 && "Error creating depth image view");
        return false;
    }

    return true;
}

// Called on Shutdown and when we need to re-create the swap chain
void VulkanRenderer::DestroySwapchain(
    GLFWwindow* window
    , RendererContext& rendererContext
) {
    for (VkImageView swapchainImgView : rendererContext.vk.swapchainImageViews)
    {
        vkDestroyImageView(
            rendererContext.vk.device
            , swapchainImgView
            , nullptr
        );
    }
    rendererContext.vk.swapchainImageViews.clear();

    // destroy render-complete ssemaphores
    for (VkSemaphore& semaphore : rendererContext.vk.renderCompleteSemaphores)
    {
        vkDestroySemaphore(
            rendererContext.vk.device
            , semaphore
            , nullptr
        );
    }
    rendererContext.vk.renderCompleteSemaphores.clear();

    if (rendererContext.vk.swapchain)
    {
        vkDestroySwapchainKHR(
            rendererContext.vk.device
            , rendererContext.vk.swapchain
            , nullptr
        );
        rendererContext.vk.swapchain = nullptr;
    }

    // destroy the depth buffer along with the swapchain
    if (rendererContext.vk.depthImageView)
    {
        vkDestroyImageView(
            rendererContext.vk.device
            , rendererContext.vk.depthImageView
            , nullptr
        );
        vmaDestroyImage(
            rendererContext.vk.vmaAllocator
            , rendererContext.vk.depthImage
            , rendererContext.vk.depthImageAllocation);
        rendererContext.vk.depthImageView = nullptr;
    }

}

VkShaderModule VulkanRenderer::CreateShaderModule(
    VkDevice inDevice
    , const std::string& fileName
    , shaderc_shader_kind kind
) {
    // create absolute file path
    // Based on Working Directory
    const std::string shaderPath = "src/shaders/" + fileName;
    const std::string src = readTextFile(shaderPath);
    if (src.empty())
    {
        //showError("Specified shader file doesn't exist: " + shaderPath);
        assert(0);
        return nullptr;
    }

    // compile the shader to SPIR-V
    std::cout << "Compiling shader: " << shaderPath << std::endl;
    shaderc::Compiler compiler;
    shaderc::CompileOptions opts;
    opts.SetTargetEnvironment(shaderc_target_env_vulkan, shaderc_env_version_vulkan_1_4);
    opts.SetTargetSpirv(shaderc_spirv_version_1_6);
    opts.SetOptimizationLevel(shaderc_optimization_level_performance);
    shaderc::CompilationResult result = compiler.CompileGlslToSpv(
        src
        , kind
        , fileName.c_str()
        , opts
    );

    if (result.GetCompilationStatus() != shaderc_compilation_status_success)
    {
        std::cerr << "Shader Compilation Error: " << result.GetErrorMessage() << std::endl;
        return nullptr;
    }

    std::vector<uint32_t> spv = { result.cbegin(), result.cend() };

    // pass spir-v to vulkan and create shader-module
    // handle to the compiled vulkan shader
    VkShaderModuleCreateInfo moduleCreateInfo{};
    moduleCreateInfo.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
    moduleCreateInfo.codeSize = spv.size() * sizeof(uint32_t);
    moduleCreateInfo.pCode = spv.data();

    VkShaderModule shaderModule = nullptr;
    VkResult bShaderModuleCreated = vkCreateShaderModule(
        inDevice
        , &moduleCreateInfo
        , nullptr
        , &shaderModule
    );
    if (bShaderModuleCreated != VK_SUCCESS)
    {
        //showError("Error creating shader module");
        assert(0 && "Error creating shader module");
        return nullptr;
    }
    return shaderModule;
}

// Vulkan use SPIR-V Shader format, an intermediate binary format
// We can compile it at runtime -> hot reloading
bool VulkanRenderer::CreateShaders(
    GLFWwindow* window
    , RendererContext& rendererContext
) {
    // Create shader modules
    // create the shader modules that we'll need for the graphics pipeline
    rendererContext.vk.vertShader = CreateShaderModule(
        rendererContext.vk.device
        , "vulkanTriangle.vert"
        , shaderc_shader_kind::shaderc_vertex_shader
    );
    if (!rendererContext.vk.vertShader)
    {
        return false;
    }

    rendererContext.vk.fragShader = CreateShaderModule(
        rendererContext.vk.device
        , "vulkanTriangle.frag"
        , shaderc_shader_kind::shaderc_fragment_shader
    );
    if (!rendererContext.vk.fragShader)
    {
        return false;
    }

    return true;
}

// not like OpenGL that is a state machine and it's easy to use dynamically
// in Vulkan everything is prefixed in graphics pipelines, 
// we can change which graphics pipeline is in use but we need to specify them before
bool VulkanRenderer::CreateGraphicsPipeline(
    GLFWwindow* window
    , RendererContext& rendererContext
) {
    // need to define a pipeline layout
    VkPipelineLayoutCreateInfo pipelineLayoutInfo{};
    pipelineLayoutInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    pipelineLayoutInfo.setLayoutCount = 0;
    pipelineLayoutInfo.pushConstantRangeCount = 0;
    VkResult bPipelineLayoutCreated = vkCreatePipelineLayout(
        rendererContext.vk.device
        , &pipelineLayoutInfo
        , nullptr
        , &rendererContext.vk.pipelineLayout);
    if (bPipelineLayoutCreated != VK_SUCCESS)
    {
        //showError("Unable to create the pipeline layout");
        assert(0 && "Unable to create the pipeline layout");
        return nullptr;
    }

    // configure the shader stages struct
    const char* entryPoint = "main";
    std::vector<VkPipelineShaderStageCreateInfo> shaderStages;
    shaderStages.reserve(2);
    {
        VkPipelineShaderStageCreateInfo vkPipelineShaderStageCreateInfo{};
        vkPipelineShaderStageCreateInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        vkPipelineShaderStageCreateInfo.stage = VK_SHADER_STAGE_VERTEX_BIT;
        vkPipelineShaderStageCreateInfo.module = rendererContext.vk.vertShader;
        vkPipelineShaderStageCreateInfo.pName = entryPoint;

        shaderStages.push_back(vkPipelineShaderStageCreateInfo);
    }
    {
        VkPipelineShaderStageCreateInfo vkPipelineShaderStageCreateInfo{};
        vkPipelineShaderStageCreateInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        vkPipelineShaderStageCreateInfo.stage = VK_SHADER_STAGE_FRAGMENT_BIT;
        vkPipelineShaderStageCreateInfo.module = rendererContext.vk.fragShader;
        vkPipelineShaderStageCreateInfo.pName = entryPoint;

        shaderStages.push_back(vkPipelineShaderStageCreateInfo);
    }

    // vertex pulling, don't define vertex input details
    VkPipelineVertexInputStateCreateInfo vertInputInfo{};
    vertInputInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;

    // input assembly, we'll be drawing triangle lists
    VkPipelineInputAssemblyStateCreateInfo inputAssemblyInfo{};
    inputAssemblyInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
    inputAssemblyInfo.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;

    // depth/stencil configuration
    VkPipelineDepthStencilStateCreateInfo depthStencilInfo{};
    depthStencilInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
    depthStencilInfo.depthTestEnable = VK_TRUE;
    depthStencilInfo.depthWriteEnable = VK_TRUE;
    depthStencilInfo.depthCompareOp = VK_COMPARE_OP_LESS;
    depthStencilInfo.stencilTestEnable = VK_FALSE;

    // dynamic rendering allows to set this up...dynamically
    // we still need this struct though
    VkPipelineViewportStateCreateInfo viewportInfo{};
    viewportInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
    viewportInfo.viewportCount = 1;
    viewportInfo.pViewports = nullptr; // we will change the viewport dynamically
    viewportInfo.scissorCount = 1;
    viewportInfo.pScissors = nullptr;

    // rasterizer settings
    VkPipelineRasterizationStateCreateInfo rasterInfo{};
    rasterInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
    rasterInfo.polygonMode = VK_POLYGON_MODE_FILL; // Set to line for wireframe or point
    rasterInfo.cullMode = VK_CULL_MODE_BACK_BIT;
    rasterInfo.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE; // counterclockwise face for front face
    rasterInfo.lineWidth = 1.0f;

    // No multisampling for AA
    VkPipelineMultisampleStateCreateInfo multiSampleInfo{};
    multiSampleInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
    multiSampleInfo.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

    // Alpha-blending (disabled for now), still need
    // attachment info and write mask
    VkPipelineColorBlendAttachmentState attachState{};
    attachState.blendEnable = VK_FALSE;
    attachState.colorWriteMask = 
        VK_COLOR_COMPONENT_R_BIT 
        | VK_COLOR_COMPONENT_G_BIT 
        | VK_COLOR_COMPONENT_B_BIT 
        | VK_COLOR_COMPONENT_A_BIT;

    VkPipelineColorBlendStateCreateInfo blendInfo{};
    blendInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
    blendInfo.attachmentCount = 1;
    blendInfo.pAttachments = &attachState;

    // enable dynamic state for viewport and scissoring
    std::vector<VkDynamicState> dynamicState
    {
        VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR
    };

    VkPipelineDynamicStateCreateInfo dynamicStateInfo{};
    dynamicStateInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
    dynamicStateInfo.dynamicStateCount = static_cast<uint32_t>(dynamicState.size());
    dynamicStateInfo.pDynamicStates = dynamicState.data();

    // structure required for dynamic rendering (not the same as dynamic state)
    VkPipelineRenderingCreateInfo renderInfo{};
    renderInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO;
    renderInfo.colorAttachmentCount = 1;
    renderInfo.pColorAttachmentFormats = &rendererContext.vk.swapchainFormat;
    renderInfo.depthAttachmentFormat = rendererContext.vk.swapchainFormat;

    // Create the graphics pipeline
    VkGraphicsPipelineCreateInfo pipelineInfo{};
    pipelineInfo.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    pipelineInfo.pNext = &renderInfo; // for dynamic rendering
    pipelineInfo.stageCount = static_cast<uint32_t>(shaderStages.size());
    pipelineInfo.pStages = shaderStages.data();
    pipelineInfo.pVertexInputState = &vertInputInfo;
    pipelineInfo.pInputAssemblyState = &inputAssemblyInfo;
    pipelineInfo.pViewportState = &viewportInfo;
    pipelineInfo.pRasterizationState = &rasterInfo;
    pipelineInfo.pMultisampleState = &multiSampleInfo;
    pipelineInfo.pDepthStencilState = &depthStencilInfo;
    pipelineInfo.pColorBlendState = &blendInfo;
    pipelineInfo.pDynamicState = &dynamicStateInfo;
    pipelineInfo.layout = rendererContext.vk.pipelineLayout;
    pipelineInfo.renderPass = VK_NULL_HANDLE; // not using render passes

    VkResult bGraphicsPipelinesCreated = vkCreateGraphicsPipelines(
        rendererContext.vk.device
        , nullptr
        , 1
        , &pipelineInfo
        , nullptr
        , &rendererContext.vk.pipeline
    );

    if (bGraphicsPipelinesCreated != VK_SUCCESS)
    {
        //showError("Error creating the pipeline");
        assert(0 && "Error creating the pipeline");
        return nullptr;
    }

    return rendererContext.vk.pipeline;
}

// ------------------------------------

void Renderer::RenderParticles(
    SceneContext& sceneContext
    , std::vector<ParticleEmitter>& particleEmitters
    , Shader* const billboardShader
)
{

}

void Renderer::RenderParticles(
    SceneContext& sceneContext
    , std::vector<PBParticleEmitter>& particleEmitters
    , Shader* const billboardShader
)
{

}

void Renderer::RenderBillboard(
    SceneContext& sceneContext
    , const std::vector<Billboard>& billboards
    , Shader* const billboardShader
)
{

}

void Renderer::DrawDebug(
    SceneContext& sceneContext
    , Shader* const debugShader
    , std::vector<Line>& drawableLines
)
{

}

void Renderer::DrawParticleEmitterSurface(
    SceneContext& sceneContext
    , Shader* const emptyQuadGeomShader
    , std::vector<ParticleEmitter>& drawableParticleEmitter
)
{

}

void Renderer::DrawParticleEmitterSurface(
    SceneContext& sceneContext
    , Shader* const emptyQuadGeomShader
    , std::vector<PBParticleEmitter>& drawableParticleEmitter
)
{

}


void Renderer::Shutdown(
    GLFWwindow* window
    , RendererContext& rendererContext
) {
    // MUST BE CALLED
    assert(0);

    VulkanRenderer::DestroySwapchain(
        window
        , rendererContext
    );

    // Destroy VMA
    if (rendererContext.vk.vmaAllocator)
    {
        vmaDestroyAllocator(rendererContext.vk.vmaAllocator);
    }

    // Destroy Vulkan Surface
    if (rendererContext.vk.surface)
    {
        vkDestroySurfaceKHR(
            rendererContext.vk.vulkanInstance
            , rendererContext.vk.surface
            , nullptr
        );  
    }

    // Destroy Vulkan Instance
    if (rendererContext.vk.vulkanInstance)
    {
        vkDestroyInstance(rendererContext.vk.vulkanInstance, nullptr);
    }


    // @TODO_ANDREA
    // Destroy Window
}

void Renderer::CalculateLightMatrix(
    SceneContext& sceneContext
)
{
    glm::mat4 lightProjection, lightView;
    //glm::mat4 lightSpaceMatrix;
    GLfloat near_plane = -10.0f, far_plane = 10.0f;
    GLfloat frustumSize = 5.0f;
    // for a directional light, the projection is orthographic. For point lights, we should use a perspective projection
    lightProjection = glm::ortho(-frustumSize, frustumSize, -frustumSize, frustumSize, near_plane, far_plane);
    // the light is directional, so technically it has no position. We need a view matrix, so we consider a position on the the direction vector of the light
    lightView = glm::lookAt(sceneContext.lightDir, glm::vec3(0.0f), glm::vec3(0.0f, 1.0f, 0.0f));
    // transformation matrix for the light
    sceneContext.lightSpaceMatrix = lightProjection * lightView;
}
void Renderer::SetupShadowPass(
    SceneContext& sceneContext
    , RendererContext& rendererContext
)
{

}

void Renderer::DrawMeshForShadow(
    const StaticMeshComponent& meshComponent
    , VgMath::Transform& worldTransform
    , SceneContext& sceneContext
    , RendererContext& rendererContext
)
{

}

void Renderer::SetupColorPass(
    SceneContext& sceneContext
    , RendererContext& rendererContext
)
{
}

void Renderer::DrawMesh(
    const StaticMeshComponent& meshComponent
    , VgMath::Transform& worldTransform
    , SceneContext& sceneContext
    , RendererContext& rendererContext
)
{

}

void Renderer::DrawTerrain(
    const TerrainComponent& terrainComponent
    , size_t terrainIndex
    , VgMath::Transform& worldTransform
    , SceneContext& sceneContext
    , RendererContext& rendererContext
    , TerrainsContext& terrainsContext
)
{

}

void Renderer::DrawTerrainCell(
    const TerrainComponent& terrainComponent
    , size_t terrainIndex
    , float row
    , float col
    , float edgeSize
    , bool bInsideTargetRange
    , float additionalSize
    , VgMath::Transform& worldTransform
    , SceneContext& sceneContext
    , RendererContext& rendererContext
    , TerrainsContext& terrainsContext
    , Shader* const emptyQuadGeomShader
)
{

}

void Renderer::RecompileAllShaders(
    SceneContext& sceneContext
    , RendererContext& rendererContext
)
{
    for (size_t i = 0; i < rendererContext.shaders.size(); i++)
    {
        Shader& CurrentShader = rendererContext.shaders[i];
        CurrentShader.ReCompileShader();
    }
}

void Renderer::RecompileAllShadersInMaterials(
    SceneContext& sceneContext
    , RendererContext& rendererContext
)
{
    for (size_t i = 0; i < sceneContext.materials->size(); i++)
    {
        Material& CurrentMaterial = sceneContext.materials->at(i);
        Shader& CurrentShader = rendererContext.shaders[CurrentMaterial.shaderID];
        CurrentShader.ReCompileShader();
    }
}

}
#endif // DROP_VULKAN