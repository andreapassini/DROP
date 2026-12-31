#ifdef DROP_VULKAN

#include "renderer.h"

#include <filesystem>
#include <print>
#include <ostream>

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

#include "../../../dependencies/stb_img/include/stb_image/stb_image.h"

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

// https://www.youtube.com/watch?v=DC9FBRQKNck&t=363s (1.37)

void showError(const char* msg) {assert(0 && msg);}

namespace Drop {

    using namespace VulkanRenderer;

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
    , SceneContext& sceneContext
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

    // setup specific scene limit
    sceneContext.nodeWorld.initialize(1024);
    sceneContext.nodeRenderStack.reserve(128);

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

    VulkanRenderer::QueryPushConstantMaxSize(window, rendererContext);

    if (!VulkanRenderer::CreateShaders(window, rendererContext))
    {
        assert(0 && "!VulkanRenderer::CreateShaders");
        return;
    }

    if (!VulkanRenderer::CreateDescriptorSet(window, rendererContext))
    {
        assert(0 && "!VulkanRenderer::CreateDescriptorSet");
        return;
    }

    if (!VulkanRenderer::CreateGraphicsPipeline(window, rendererContext))
    {
        assert(0 && "!VulkanRenderer::CreateGraphicsPipeline");
        return;
    }

    if (!VulkanRenderer::CreateSyncResources(window, rendererContext))
    {
        assert(0 && "!VulkanRenderer::CreateSyncResources");
        return;
    }

    if (!VulkanRenderer::CreateCommandBuffers(window, rendererContext))
    {
        assert(0 && "!VulkanRenderer::CreateCommandBuffer");
        return;
    }

    if (!VulkanRenderer::CreateIndirectDrawBuffers(window, rendererContext, sceneContext))
    {
        assert(0 && "!VulkanRenderer::CreateIndrectDrawBuffer");
        return;
    }
    
    InitAssetsData(
        window
        , rendererContext
        , sceneContext
    );
}

void Renderer::Render(
    GLFWwindow* window
    , SceneContext& sceneContext
    , RendererContext& rendererContext
) {
    // first check if our swapchain is still valid
    if (rendererContext.vk.requireSwapchainRecreate)
    {
        // Hard GPU flush (wait to end work) before swapchain operations
        vkDeviceWaitIdle(rendererContext.vk.device);
        DestroySwapchain(
            window
            , rendererContext
        );
        CreateSwapchain(
            window
            , rendererContext
        );
        rendererContext.vk.requireSwapchainRecreate = false;
    }

    // Assuming not already increased 
    const uint32_t frameResIndex = sceneContext.frameIndex++ % MaxFramesInFlight;
    //const uint32_t frameResIndex = sceneContext.frameIndex % MaxFramesInFlight;
    const uint64_t signalValue = rendererContext.vk.nextSignalValue++;
    const uint64_t waitValue = signalValue - MaxFramesInFlight;

    VkSemaphoreWaitInfo waitInfo{};
    waitInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_WAIT_INFO;
    waitInfo.semaphoreCount = 1;
    waitInfo.pSemaphores = &rendererContext.vk.timelineSemaphore;
    waitInfo.pValues = &waitValue; // since we start signalValue with MaxFramesInFlight+1, the first MaxFramesInFlight will not wait

    // make the CPU wait for the GPU semaphore
    vkWaitSemaphores(
        rendererContext.vk.device
        , &waitInfo
        , UINT64_MAX
    );

    // now its safe to start recording commands
    // get the current frame resources
    FrameResources& res = rendererContext.vk.frameResources[frameResIndex];
    vkResetCommandPool(
        rendererContext.vk.device, 
        res.commandPool
        , 0
    ); // reuse the cmd pool by resetting the pool

    // get the resources for this frame
    VkSemaphore imageAcquireSemaphore = rendererContext.vk.frameResources[frameResIndex].imageAcquiredSemaphore;

    uint32_t imageIndex = 0;
    VkResult acquireResult = vkAcquireNextImageKHR(
        rendererContext.vk.device
        , rendererContext.vk.swapchain
        , UINT64_MAX
        , imageAcquireSemaphore
        , VK_NULL_HANDLE
        , &imageIndex
    );

    // handle resize and out-of-date images, may need swapchain recreate
    if (acquireResult == VK_ERROR_OUT_OF_DATE_KHR)
    {
        rendererContext.vk.requireSwapchainRecreate = true;
        return;
    }
    else if (acquireResult == VK_SUBOPTIMAL_KHR)
    {
        // can render this frame, recreate next time around
        rendererContext.vk.requireSwapchainRecreate = true;
    }

    // traverse entire scene and record MDI draw commands
    // using spherical coordinates for an orbit camera
    glm::vec3 camPosition = glm::vec3(
        cosf(sceneContext.camYaw) * cosf(sceneContext.camPitch)
        , sinf(sceneContext.camPitch)
        , sinf(sceneContext.camYaw) * cosf(sceneContext.camPitch)
    ) * sceneContext.camDistance;

    const float aspectRatio = rendererContext.windowWidth / static_cast<float>(rendererContext.windowHeight);
    glm::mat4 matView = glm::lookAtRH(
        camPosition
        , glm::vec3(0, 0, 0)
        , glm::vec3(0, 1, 0)
    );
    glm::mat4 matProj = glm::perspectiveRH(
        glm::radians(75.0f)
        , aspectRatio
        , 0.01f // near plane
        , 1000.0f // far plane
    );
    glm::mat4 matViewProj = matProj * matView;

    // push root nodes to render-stack
    // to avoid doing a lot of draw call
    // bunch every object in a command buffer and submit once
    // MULTI-DRAW INDIRECT
    sceneContext.nodeRenderStack.clear();
    uint32_t nodeId = sceneContext.rootNodeId;
    while (nodeId)
    {
        Node& node = sceneContext.nodeWorld.getNode(nodeId);
        sceneContext.nodeRenderStack.push_back({ &node, glm::mat4(1.0f) });
        nodeId = node.nextSiblingId;
    };

    uint32_t drawIndex = 0;
    while (!sceneContext.nodeRenderStack.empty())
    {
        auto [node, parentTransform] = sceneContext.nodeRenderStack.back();
        sceneContext.nodeRenderStack.pop_back();
        glm::mat4 matWorld = parentTransform * node->getTransform();

        // draw the associated mesh
        if (node->meshId)
        {
            Mesh& mesh = sceneContext.meshes[node->meshId - 1];
            for (SubMesh& subMesh : mesh.subMeshes)
            {
                // indirect draw command
                VkDrawIndexedIndirectCommand drawIndexedIndirectCommand{};
                drawIndexedIndirectCommand.indexCount = static_cast<uint32_t>(subMesh.indexCount);
                drawIndexedIndirectCommand.instanceCount = 1;
                drawIndexedIndirectCommand.firstIndex = static_cast<uint32_t>(subMesh.indexStart);
                // offset from the start of the buffer will be accessible in shader at gl_vertexIndex
                drawIndexedIndirectCommand.vertexOffset = static_cast<int32_t>(subMesh.vertexStart);
                drawIndexedIndirectCommand.firstInstance = drawIndex;
                res.indirectDrawPtr[drawIndex] = drawIndexedIndirectCommand;

                // per render-item data
                RenderItem renderItem{};
                renderItem.wvp = matViewProj * matWorld; // model view projection
                renderItem.worldMatrix = matWorld;
                renderItem.materialIndex = subMesh.materialId - 1;
                res.renderItemPtr[drawIndex] = renderItem;
                drawIndex++;
            }
        }

        // child nodes for processing
        uint32_t childNodeId = node->firstChildId;
        while (childNodeId)
        {
            Node& child = sceneContext.nodeWorld.getNode(childNodeId);
            sceneContext.nodeRenderStack.push_back({ &child, matWorld });
            childNodeId = child.nextSiblingId;
        }
    }


    // begin recording commands
    VkCommandBufferBeginInfo cmdBeginInfo{};
    cmdBeginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    cmdBeginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT; // submit one time and then reset

    vkBeginCommandBuffer(res.commandBuffer, &cmdBeginInfo);

    // transition the color and depth images
    // Barrier for commands, can be fine grained tuned for read or write access barrier
    // During a barrier, swap chain image memory layout transition can be performed to better set the data for the right operation
    std::vector<VkImageMemoryBarrier2> layoutBarriers{};

    { // swap chain color image memory layout transition
        VkImageMemoryBarrier2 imgaeMemBarrier2L{};
        imgaeMemBarrier2L.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2;
        imgaeMemBarrier2L.srcStageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
        imgaeMemBarrier2L.srcAccessMask = 0; // blocking reads and writes
        imgaeMemBarrier2L.dstStageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
        imgaeMemBarrier2L.dstAccessMask = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT;
        imgaeMemBarrier2L.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED; // we dont care about the previous layout
        imgaeMemBarrier2L.newLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL; // the state to be reached for barrier to pass
        imgaeMemBarrier2L.image = rendererContext.vk.swapchainImages[imageIndex];

        VkImageSubresourceRange subresourceRange{};
        subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT; // we are transitioning the color image
        subresourceRange.baseMipLevel = 0;
        subresourceRange.levelCount = 1;
        subresourceRange.baseArrayLayer = 0;
        subresourceRange.layerCount = 1;

        imgaeMemBarrier2L.subresourceRange = subresourceRange;
        layoutBarriers.emplace_back(imgaeMemBarrier2L);
    }

    { // swap chain depth image memory layout transition
        VkImageMemoryBarrier2 imgaeMemBarrier2L{};
        imgaeMemBarrier2L.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2;
        imgaeMemBarrier2L.srcStageMask = VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT; // after the early depth fragment test
        imgaeMemBarrier2L.srcAccessMask = 0;
        // both specified to control memory access at both stages (write);
        imgaeMemBarrier2L.dstStageMask = VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT;
        imgaeMemBarrier2L.dstAccessMask = VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
        imgaeMemBarrier2L.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        imgaeMemBarrier2L.newLayout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL; // we set the image for the depth layout for optimal performance
        imgaeMemBarrier2L.image = rendererContext.vk.depthImage;

        VkImageSubresourceRange subresourceRange{};
        subresourceRange.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT;
        subresourceRange.baseMipLevel = 0;
        subresourceRange.levelCount = 1;
        subresourceRange.baseArrayLayer = 0;
        subresourceRange.layerCount = 1;

        imgaeMemBarrier2L.subresourceRange = subresourceRange;
        layoutBarriers.emplace_back(imgaeMemBarrier2L);
    }
    
    VkDependencyInfo depInfo{};
    depInfo.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
    depInfo.imageMemoryBarrierCount = static_cast<uint32_t>(layoutBarriers.size());
    depInfo.pImageMemoryBarriers = layoutBarriers.data();

    vkCmdPipelineBarrier2(res.commandBuffer, &depInfo);

    // We are usign dynamic rendering and not render passes
    // render passes are much havier and require a bunch of data like frame data, attachment, layout transitions and implicit barriers
    // they are a black box to configure. DynamicRendering is more explicit 

    // Render targets
    // setup the attachments (color and depth) and begin rendering (dynamic)
    VkRenderingAttachmentInfo colorAttachInfo{};
    colorAttachInfo.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
    colorAttachInfo.imageView = rendererContext.vk.swapchainImageViews[imageIndex];
    colorAttachInfo.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    colorAttachInfo.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR; // clear the image
    colorAttachInfo.storeOp = VK_ATTACHMENT_STORE_OP_STORE; // keep data for presentation
    VkClearValue clearValue{};
    VkClearColorValue clearColorValue{ 0.01f, 0.01f, 0.01f, 1 }; // CLEAR COLOR
    clearValue.color = clearColorValue;
    colorAttachInfo.clearValue = clearValue; // keep data for presentation

    VkRenderingAttachmentInfo depthAttachInfo{};
    depthAttachInfo.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
    depthAttachInfo.imageView = rendererContext.vk.depthImageView;
    depthAttachInfo.imageLayout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL;
    depthAttachInfo.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR; // clear the depth data
    depthAttachInfo.storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE; // don't care after rendering
    VkClearValue depthClearValue{};
    VkClearDepthStencilValue depthClearDepthStencilValue{ 1.0f, 0 };
    depthClearValue.depthStencil = depthClearDepthStencilValue;
    depthAttachInfo.clearValue = depthClearValue; // keep data for presentation

    VkRenderingInfo renderingInfo{};
    renderingInfo.sType = VK_STRUCTURE_TYPE_RENDERING_INFO;
    VkRect2D renderAreacRect2D{}; // absolute canvas size for the renderer
    renderAreacRect2D.offset.x = 0;
    renderAreacRect2D.offset.y = 0;
    renderAreacRect2D.extent.width = rendererContext.vk.swapchainWidth;
    renderAreacRect2D.extent.height = rendererContext.vk.swapchainHeight;
    renderingInfo.renderArea = renderAreacRect2D;
    renderingInfo.layerCount = 1;
    renderingInfo.colorAttachmentCount = 1;
    renderingInfo.pColorAttachments = &colorAttachInfo;
    renderingInfo.pDepthAttachment = &depthAttachInfo;

    // setup frame data
    vkCmdBindDescriptorSets(
        res.commandBuffer
        , VK_PIPELINE_BIND_POINT_GRAPHICS
        , rendererContext.vk.pipelineLayout
        , 0
        , 1
        , &rendererContext.vk.globalDescSet
        , 0
        , nullptr
    );

    // Push constant data
    FrameConstants frameConsts;
    // since we have multiple frames in flight, we need to take the right buffer
    GPUBuffer& vertBuffer = sceneContext.buffers[sceneContext.vertexBufferId - 1];
    GPUBuffer& materialBuffer = sceneContext.buffers[sceneContext.matBufferId - 1];
    frameConsts.vertexBufferAddress = vertBuffer.deviceAddress;
    frameConsts.materialBufferAddress = materialBuffer.deviceAddress;
    frameConsts.renderItemsAddress = res.renderItemBuffer.deviceAddress;
    // it push directly content in memory, no need to wait
    vkCmdPushConstants(
        res.commandBuffer
        , rendererContext.vk.pipelineLayout
        , VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT
        , 0
        , sizeof(FrameConstants)
        , &frameConsts
    );

    // global index buffer
    GPUBuffer& idxBuffer = sceneContext.buffers[sceneContext.indexBufferId - 1];
    vkCmdBindIndexBuffer(res.commandBuffer, idxBuffer.vkBuffer, 0, VK_INDEX_TYPE_UINT32);

    // begin dynamic rendering
    vkCmdBeginRendering(res.commandBuffer, &renderingInfo);
    {
        // set the viewpot and scissor state
        VkViewport viewport{};
        viewport.x = 0;
        // Vulkan NDC is upside down so flip Y
        viewport.y = static_cast<float>(rendererContext.vk.swapchainHeight);
        viewport.width = static_cast<float>(rendererContext.vk.swapchainWidth);
        // Bottom = viewport.Y + viewport.height
        // if viewport.Y == viewport.height -> in 0
        viewport.height = -static_cast<float>(rendererContext.vk.swapchainHeight);
        viewport.minDepth = 0;
        viewport.maxDepth = 1;

        vkCmdSetViewport(
            res.commandBuffer
            , 0 // index first viewport object
            , 1 // num viewport objects
            , &viewport
        );

        VkRect2D scissor{}; // useful for text os scroll widgets
        scissor.offset.x = 0;
        scissor.offset.y = 0;
        scissor.extent.width = rendererContext.vk.swapchainWidth;
        scissor.extent.height = rendererContext.vk.swapchainHeight;

        vkCmdSetScissor(
            res.commandBuffer
            , 0
            , 1
            , &scissor
        );

        // draw our triangle
        vkCmdBindPipeline(
            res.commandBuffer
            , VK_PIPELINE_BIND_POINT_GRAPHICS
            , rendererContext.vk.pipeline
        );

        //vkCmdDraw(
        //    res.commandBuffer
        //    , 3 // vertexCount
        //    , 1 // instanceCount
        //    , 0 // firstVertex
        //    , 0 // firstInstance
        //);
        vkCmdDrawIndexedIndirect(
            res.commandBuffer
            , res.indirectDrawBuffer.vkBuffer
            , 0 // start index
            , drawIndex // number of draw operations (total num of sub meshes)
            , sizeof(VkDrawIndexedIndirectCommand) // bytes stride
        );
    }
    // end dynamic rendering
    vkCmdEndRendering(res.commandBuffer);


    // To display the image, it needs to be in another image memory layout
    // So another barrier to have the transition

    // transition the image from color attachment to presentation so we can show it
    VkImageMemoryBarrier2 presentLayoutBarrier{};

    presentLayoutBarrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2;
    presentLayoutBarrier.srcStageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
    presentLayoutBarrier.srcAccessMask = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT;
    presentLayoutBarrier.dstStageMask = VK_PIPELINE_STAGE_2_NONE; // nothing is waiting, but the cache is flushed and layout is transition
    presentLayoutBarrier.dstAccessMask = 0;
    presentLayoutBarrier.oldLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    presentLayoutBarrier.newLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
    presentLayoutBarrier.image = rendererContext.vk.swapchainImages[imageIndex];
    VkImageSubresourceRange subresourceRange{};
    subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    subresourceRange.baseMipLevel = 0;
    subresourceRange.levelCount = 1;
    subresourceRange.baseArrayLayer = 0;
    subresourceRange.layerCount = 1;
    presentLayoutBarrier.subresourceRange = subresourceRange;

    VkDependencyInfo presentDepInfo{};
    presentDepInfo.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
    presentDepInfo.imageMemoryBarrierCount = 1;
    presentDepInfo.pImageMemoryBarriers = &presentLayoutBarrier;

    vkCmdPipelineBarrier2(res.commandBuffer, &presentDepInfo);

    vkEndCommandBuffer(res.commandBuffer);

    // Once the command buffer is filled
    // Submit it to the queue

    // ensure swapchain image is actually vailable to start color output
    VkSemaphoreSubmitInfo imageAcquireWaitInfo{};
    imageAcquireWaitInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO;
    imageAcquireWaitInfo.semaphore = imageAcquireSemaphore; // handed over the presentation layer at vkAcquireNextImageKHR
    imageAcquireWaitInfo.stageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT; // wait before drawing to image

    // signal that the image can be presented
    std::vector<VkSemaphoreSubmitInfo> semaphoreSignals{};

    {
        VkSemaphoreSubmitInfo semaphoreSubmitInfo{}; // render work completion signal
        semaphoreSubmitInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO;
        semaphoreSubmitInfo.semaphore = rendererContext.vk.renderCompleteSemaphores[imageIndex]; // presentation layer will wait on all the renderign stuff
        semaphoreSubmitInfo.stageMask = VK_PIPELINE_STAGE_2_ALL_GRAPHICS_BIT;
        semaphoreSignals.emplace_back(semaphoreSubmitInfo);
    }
    {
        VkSemaphoreSubmitInfo semaphoreSubmitInfo{}; // entire frame is completed (timeline)
        semaphoreSubmitInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO;
        semaphoreSubmitInfo.semaphore = rendererContext.vk.timelineSemaphore;
        semaphoreSubmitInfo.value = signalValue; // signal to the CPU that it can operate to the next frame in flight
        semaphoreSubmitInfo.stageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;
        semaphoreSignals.emplace_back(semaphoreSubmitInfo);
    }

    VkCommandBufferSubmitInfo cmdSubmitInfo{};
    cmdSubmitInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO;
    cmdSubmitInfo.commandBuffer = res.commandBuffer;

    VkSubmitInfo2 submitInfo{};
    submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2;
    submitInfo.waitSemaphoreInfoCount = 1;
    submitInfo.pWaitSemaphoreInfos = &imageAcquireWaitInfo; // ensure the image is ready
    submitInfo.commandBufferInfoCount = 1;
    submitInfo.pCommandBufferInfos = &cmdSubmitInfo;
    submitInfo.signalSemaphoreInfoCount = static_cast<uint32_t>(semaphoreSignals.size());
    submitInfo.pSignalSemaphoreInfos = semaphoreSignals.data();

    vkQueueSubmit2(
        rendererContext.vk.gfxQueue
        , 1
        , &submitInfo
        , VK_NULL_HANDLE // we could add another fence here, since we are using timeline semaphore we dont need it
    );

    // present the image
    VkPresentInfoKHR presentInfo{};
    presentInfo.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
    presentInfo.waitSemaphoreCount = 1;
    // render work completed semaphore
    presentInfo.pWaitSemaphores = &rendererContext.vk.renderCompleteSemaphores[imageIndex];
    presentInfo.swapchainCount = 1;
    presentInfo.pSwapchains = &rendererContext.vk.swapchain;
    presentInfo.pImageIndices = &imageIndex;
    presentInfo.pResults = nullptr;

    vkQueuePresentKHR(rendererContext.vk.gfxQueue, &presentInfo);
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

    return err == VK_SUCCESS;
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
        //assert(0 && "Requested swapchain format is not supported by the surface");
        assert(0 && "Requested swapchain format is not supported by the surface");
        return false;
    }

    rendererContext.vk.physicalDevice = physicalDevice;
    assert(rendererContext.vk.physicalDevice);
    return true;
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
        || !supportedFeatures12.bufferDeviceAddress
        || !supportedFeatures12.scalarBlockLayout
        || !supportedFeatures12.descriptorIndexing
        || !supportedFeatures12.descriptorBindingSampledImageUpdateAfterBind
        || !supportedFeatures12.descriptorBindingPartiallyBound
        || !supportedFeatures12.runtimeDescriptorArray
        || !supportedFeatures.features.shaderInt64
        || !supportedFeatures.features.multiDrawIndirect
    ) {
        //assert(0 && "Physical device doesn't meet the feature requirements");
        assert(0 && "Physical device doesn't meet the feature requirements");
        return false;
    }
    
    // Once it supports all the features -> Activate the features that we need

    // produce a separate features struct chain for device creation
    VkPhysicalDeviceVulkan14Features features14{};
    features14.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_4_FEATURES;
    features14.pNext = nullptr;
    features14.hostImageCopy = VK_FALSE; // enable if you have support

    VkPhysicalDeviceVulkan13Features features13{};
    features13.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES;
    features13.pNext = &features14;
    features13.synchronization2 = VK_TRUE; // Modernized Synchronization
    features13.dynamicRendering = VK_TRUE; // No Renderpass/subpass

    VkPhysicalDeviceVulkan12Features features12{};
    features12.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES;
    features12.pNext = &features13;
    features12.descriptorIndexing = VK_TRUE;
    features12.shaderSampledImageArrayNonUniformIndexing = VK_TRUE;
    features12.descriptorBindingSampledImageUpdateAfterBind = VK_TRUE;
    features12.descriptorBindingPartiallyBound = VK_TRUE;
    features12.runtimeDescriptorArray = VK_TRUE;
    features12.scalarBlockLayout = VK_TRUE;
    features12.timelineSemaphore = VK_TRUE; // Streamlined multi-frame-in-flight handling
    features12.bufferDeviceAddress = VK_TRUE;

    VkPhysicalDeviceFeatures2 features{};
    features.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
    features.pNext = &features12;
    VkPhysicalDeviceFeatures physicalDeviceFeatures{};
    physicalDeviceFeatures.multiDrawIndirect = VK_TRUE;
    physicalDeviceFeatures.shaderInt64 = VK_TRUE;
    features.features = physicalDeviceFeatures;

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
        //assert(0 && "Couldn't get the graphics queue");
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
        //assert(0 && "Couldn't get the surface capabilities");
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
        //assert(0 && "Error creating swapchain");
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
            //assert(0 && "Error creating swapchain image view");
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
            //assert(0 && "Error creating the render-complete semaphore");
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
        //assert(0 && "Error allocating depth image");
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
        //assert(0 && "Error creating depth image view");
        assert(0 && "Error creating depth image view");
        return false;
    }

    return true;
}

void VulkanRenderer::QueryPushConstantMaxSize(
    GLFWwindow* window
    , RendererContext& rendererContext
) {
    VkPhysicalDeviceProperties deviceProperties{};
    vkGetPhysicalDeviceProperties(
        rendererContext.vk.physicalDevice
        , &deviceProperties
    );

    rendererContext.vk.maxPushConstantBytes = deviceProperties.limits.maxPushConstantsSize;
    std::cout << "maxPushConstantBytes: " << rendererContext.vk.maxPushConstantBytes << std::endl;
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
    const std::string shaderPath = "../DROP/src/DROP/shaders/" + fileName;
    std::cout << "Current path is " << std::filesystem::current_path() << std::endl;
    const std::string src = readTextFile(shaderPath);
    if (src.empty())
    {
        //assert(0 && "Specified shader file doesn't exist: " + shaderPath);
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
        //assert(0 && "Error creating shader module");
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
        //, "vulkanTriangle.vert"
        , "vulkan.vert"
        , shaderc_shader_kind::shaderc_vertex_shader
    );
    if (!rendererContext.vk.vertShader)
    {
        return false;
    }

    rendererContext.vk.fragShader = CreateShaderModule(
        rendererContext.vk.device
        //, "vulkanTriangle.frag"
        , "vulkan.frag"
        , shaderc_shader_kind::shaderc_fragment_shader
    );
    if (!rendererContext.vk.fragShader)
    {
        return false;
    }

    return true;
}

// Create the descriptor out of a memory pool allocated before
// this is needed for vulkan cause of mobile GPU
bool VulkanRenderer::CreateDescriptorSet(
    GLFWwindow* window
    , RendererContext& rendererContext
) {
    std::array<VkDescriptorPoolSize, 1> poolSizes;

    {
        VkDescriptorPoolSize descriptorPoolSize{};
        descriptorPoolSize.type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        descriptorPoolSize.descriptorCount = MaxTextures;

        poolSizes[0] = descriptorPoolSize;
    }

    VkDescriptorPoolCreateInfo poolInfo{};
    poolInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    poolInfo.flags = VK_DESCRIPTOR_POOL_CREATE_UPDATE_AFTER_BIND_BIT;
    poolInfo.maxSets = 1;
    poolInfo.poolSizeCount = poolSizes.size();
    poolInfo.pPoolSizes = poolSizes.data();

    VkResult bDescriptorPoolCreated = vkCreateDescriptorPool(
        rendererContext.vk.device
        , &poolInfo
        , nullptr
        , &rendererContext.vk.descPool
    );
    if (bDescriptorPoolCreated != VK_SUCCESS)
    {
        showError("Unable to create descriptor pool");
        return false;
    }

    // global descriptor set layout
    std::array<VkDescriptorSetLayoutBinding, 1> bindings;

    {
        VkDescriptorSetLayoutBinding descriptorSetLayoutBinding{};
        descriptorSetLayoutBinding.binding = 0;
        descriptorSetLayoutBinding.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        descriptorSetLayoutBinding.descriptorCount = MaxTextures;
        descriptorSetLayoutBinding.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT; // expose them only to frament shader
        bindings[0] = descriptorSetLayoutBinding;
    }

    std::array<VkDescriptorBindingFlags, 1> flags;
    // Partialy bound bit for bindless
    flags[0] = VK_DESCRIPTOR_BINDING_PARTIALLY_BOUND_BIT | VK_DESCRIPTOR_BINDING_UPDATE_AFTER_BIND_BIT;

    VkDescriptorSetLayoutBindingFlagsCreateInfo flagsInfo{};
    flagsInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_BINDING_FLAGS_CREATE_INFO;
    flagsInfo.bindingCount = flags.size();
    flagsInfo.pBindingFlags = flags.data();

    VkDescriptorSetLayoutCreateInfo layoutInfo{};
    layoutInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    layoutInfo.pNext = &flagsInfo;
    // to ensure that the description set and pool and compatible
    layoutInfo.flags = VK_DESCRIPTOR_SET_LAYOUT_CREATE_UPDATE_AFTER_BIND_POOL_BIT;
    layoutInfo.bindingCount = bindings.size();
    layoutInfo.pBindings = bindings.data();

    VkResult bCreateDescriptorSetLayout = vkCreateDescriptorSetLayout(
        rendererContext.vk.device
        , &layoutInfo
        , nullptr
        , &rendererContext.vk.globalDSLayout
    );
    if (bCreateDescriptorSetLayout != VK_SUCCESS)
    {
        showError("Unable to create descriptor set layout");
        return false;
    }

    // create the actual descriptor sets
    VkDescriptorSetAllocateInfo descSetAllocInfo{};
    descSetAllocInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    descSetAllocInfo.descriptorPool = rendererContext.vk.descPool;
    descSetAllocInfo.descriptorSetCount = 1;
    // if more descriptor sets here ptr to first element
    descSetAllocInfo.pSetLayouts = &rendererContext.vk.globalDSLayout;

    VkResult bAllocateDescriptorSets = vkAllocateDescriptorSets(
        rendererContext.vk.device
        , &descSetAllocInfo
        , &rendererContext.vk.globalDescSet 
    );
    if (bAllocateDescriptorSets != VK_SUCCESS)
    {
        showError("Unable to allocate descriptor set");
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
    VkPushConstantRange pushConstRange{};
    pushConstRange.stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
    pushConstRange.offset = 0;
    pushConstRange.size = sizeof(FrameConstants);

    std::array<VkDescriptorSetLayout, 1> dsLayouts{ rendererContext.vk.globalDSLayout };

    // need to define a pipeline layout
    VkPipelineLayoutCreateInfo pipelineLayoutInfo{};
    pipelineLayoutInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    pipelineLayoutInfo.setLayoutCount = dsLayouts.size();
    pipelineLayoutInfo.pSetLayouts = dsLayouts.data();
    pipelineLayoutInfo.pushConstantRangeCount = 1;
    pipelineLayoutInfo.pPushConstantRanges = &pushConstRange;

    VkResult bPipelineLayoutCreated = vkCreatePipelineLayout(
        rendererContext.vk.device
        , &pipelineLayoutInfo
        , nullptr
        , &rendererContext.vk.pipelineLayout
    );
    if (bPipelineLayoutCreated != VK_SUCCESS)
    {
        //assert(0 && "Unable to create the pipeline layout");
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
    renderInfo.depthAttachmentFormat = rendererContext.vk.depthFormat;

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
        //assert(0 && "Error creating the pipeline");
        assert(0 && "Error creating the pipeline");
        return nullptr;
    }

    return rendererContext.vk.pipeline;
}

bool VulkanRenderer::CreateSyncResources(
    GLFWwindow* window
    , RendererContext& rendererContext
) {
    // Timeline semaphores can substitute fences (CPU-GPU sync) and binary semaphores (GPU-GPU sync)
    // A timeline semaphores is monotonically increasing 64 bit counter
    VkSemaphoreTypeCreateInfo semaphoreTypeInfo{};
    semaphoreTypeInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_TYPE_CREATE_INFO;
    semaphoreTypeInfo.semaphoreType = VK_SEMAPHORE_TYPE_TIMELINE;
    semaphoreTypeInfo.initialValue = Drop::MaxFramesInFlight;

    VkSemaphoreCreateInfo semaphoreInfo{};
    semaphoreInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
    semaphoreInfo.pNext = &semaphoreTypeInfo;
    
    VkResult bSemaphore = vkCreateSemaphore(
        rendererContext.vk.device
        , &semaphoreInfo
        , nullptr
        , &rendererContext.vk.timelineSemaphore
    );

    if (bSemaphore != VK_SUCCESS)
    {
        //assert(0 && "Unable to create the timeline semaphore");
        assert(0 && "Unable to create the timeline semaphore");
        return false;
    }

    // Presentation engine synchorinization
    // per-frame image-acquire semaphores
    for (FrameResources& res : rendererContext.vk.frameResources)
    {
        // create the binary semaphores
        VkSemaphoreCreateInfo semaphoreInfo{};
        semaphoreInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
        VkResult bCurrentSemaphore = vkCreateSemaphore(
            rendererContext.vk.device
            , &semaphoreInfo
            , nullptr
            , &res.imageAcquiredSemaphore
        );
        if (bCurrentSemaphore != VK_SUCCESS)
        {
            //assert(0 && "Error creating the per-frame image-acquire semaphore");
            assert(0 && "Error creating the per - frame image - acquire semaphore");
            return false;
        }
    }

    return true;
}

// having a command buffer allows to have different threads pushing commands in their command buffers
// indipendently and sync only at the submissions
// if we have multiple frames in flight we need multiple commands buffers
// for each command buffer we need a command pool (do not alloc each commands)
bool VulkanRenderer::CreateCommandBuffers(
    GLFWwindow* window
    , RendererContext& rendererContext
) {
    // create a command pool for single use command buffers
    VkCommandPoolCreateInfo poolInfo{};
    poolInfo.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
    poolInfo.flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT;
    poolInfo.queueFamilyIndex = rendererContext.vk.gfxQueueFamIdx;
    if (vkCreateCommandPool(
        rendererContext.vk.device
        , &poolInfo
        , nullptr
        , &rendererContext.vk.commandPool
    ) != VK_SUCCESS) {
        showError("Unable to create command buffer pool");
        return false;
    }

    for (FrameResources& res : rendererContext.vk.frameResources)
    {
        // we'll give each frame its own pool, faster cmd buffer resets this way
        VkCommandPoolCreateInfo poolInfo{};
        poolInfo.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
        poolInfo.queueFamilyIndex = rendererContext.vk.gfxQueueFamIdx;

        VkResult bCreatedCommandPool = vkCreateCommandPool(
            rendererContext.vk.device
            , &poolInfo
            , nullptr
            , &res.commandPool
        );

        if (bCreatedCommandPool != VK_SUCCESS)
        {
            //assert(0 && "Unable to create command buffer pool");
            assert(0 && "Unable to create command buffer pool");
            return false;
        }

        // create the command buffer for this frame
        VkCommandBufferAllocateInfo cmdAllocInfo{};
        cmdAllocInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
        cmdAllocInfo.commandPool = res.commandPool;
        cmdAllocInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
        cmdAllocInfo.commandBufferCount = 1;

        VkResult bAllocatedCommandBuffers = vkAllocateCommandBuffers(
            rendererContext.vk.device
            , &cmdAllocInfo
            , &res.commandBuffer
        );

        if (bAllocatedCommandBuffers != VK_SUCCESS)
        {
            //assert(0 && "Unable to allocate command buffer");
            assert(0 && "Unable to allocate command buffer");
            return false;
        }
    }
    return true;

}

bool VulkanRenderer::CreateIndirectDrawBuffers(
    GLFWwindow* window
    , RendererContext& rendererContext
    , SceneContext& sceneContext
) {
    // For each frame in flight
    for (FrameResources& res : rendererContext.vk.frameResources)
    {
        // indirect drawing buffer
        const size_t indirectBuffByteSize = sceneContext.nodeWorld.maxNodes() * sizeof(VkDrawIndexedIndirectCommand);
        bool bCreateBuffer = CreateBuffer(
            rendererContext
            , VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT
            , indirectBuffByteSize
            , true // write to it in CPU
            , VMA_MEMORY_USAGE_AUTO
            , &res.indirectDrawBuffer
        );
        if (!bCreateBuffer) {
            showError("!bCreateBuffer");
            return false;
        }

        // map indirect draw buffer
        void* indBuffPtr = nullptr;
        if (vmaMapMemory(
            rendererContext.vk.vmaAllocator
            , res.indirectDrawBuffer.allocation
            , &indBuffPtr
        ) != VK_SUCCESS) {
            showError("Unable to map indirect draw buffer");
            return false;
        }
        res.indirectDrawPtr = reinterpret_cast<VkDrawIndexedIndirectCommand*>(indBuffPtr);

        // render item buffer (per-draw data)
        const size_t renderItemByteSize = sceneContext.nodeWorld.maxNodes() * sizeof(RenderItem);
        CreateBuffer(
            rendererContext
            , VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT
            , renderItemByteSize
            , true
            , VMA_MEMORY_USAGE_AUTO
            , &res.renderItemBuffer
        );

        // map indirect draw buffer
        void* riBuffPtr = nullptr;
        if (vmaMapMemory(rendererContext.vk.vmaAllocator, res.renderItemBuffer.allocation, &riBuffPtr) != VK_SUCCESS)
        {
            showError("Unable to map render item buffer");
            return false;
        }
        res.renderItemPtr = reinterpret_cast<RenderItem*>(riBuffPtr);
    }
    return true;

}

VkCommandBuffer VulkanRenderer::StartTransientCommandBuffer(
    RendererContext& rendererContext
) {
    // allocate the transient command buffer
    VkCommandBufferAllocateInfo cmdAllocInfo{};
    cmdAllocInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    cmdAllocInfo.commandPool = rendererContext.vk.commandPool;
    cmdAllocInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    cmdAllocInfo.commandBufferCount = 1;

    VkCommandBuffer commandBuffer = nullptr;
    VkResult bAllocatedCommanBuffer = vkAllocateCommandBuffers(
        rendererContext.vk.device
        , &cmdAllocInfo
        , &commandBuffer
    );

    if (bAllocatedCommanBuffer != VK_SUCCESS)
    {
        //assert(0 && "Unable to allocate command buffer");
        assert(0 && "Unable to allocate command buffer");
        return nullptr;
    }

    // begin the command buffer
    VkCommandBufferBeginInfo beginInfo{};
    beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;

    VkResult bBeginCommandBuffer = vkBeginCommandBuffer(commandBuffer, &beginInfo);
    if (bBeginCommandBuffer != VK_SUCCESS)
    {
        //assert(0 && "Unable to begin command buffer");
        assert(0 && "Unable to begin command buffer");
        vkFreeCommandBuffers(
            rendererContext.vk.device
            , rendererContext.vk.commandPool
            , 1
            , &commandBuffer
        );
        return nullptr;
    }

    return commandBuffer;
}

void VulkanRenderer::SubmitTransientCommandBuffer(
    RendererContext& rendererContext
    , VkCommandBuffer inCmdBuffToSubmit
) {
    // finilize recording for command buffer
    vkEndCommandBuffer(inCmdBuffToSubmit);

    // TODO: Submit on a transfer queue
    VkSubmitInfo submitInfo{};
    submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    submitInfo.commandBufferCount = 1;
    submitInfo.pCommandBuffers = &inCmdBuffToSubmit;

    vkQueueSubmit(rendererContext.vk.gfxQueue, 1, &submitInfo, nullptr);

    // This is heavy sync, in game use something more seamless
    vkQueueWaitIdle(rendererContext.vk.gfxQueue);
    
    vkFreeCommandBuffers(
        rendererContext.vk.device
        , rendererContext.vk.commandPool
        , 1
        , &inCmdBuffToSubmit
    );
}

bool VulkanRenderer::CreateBuffer(
    RendererContext& rendererContext
    , VkBufferUsageFlags usage
    , size_t byteSize
    , bool mappable // map buffer an write sequentialy to it, set to 0 if NO CPU ACCESS
    , VmaMemoryUsage memoryUsage // RAM: VMA_MEMORY_USAGE_AUTO_PREFER_HOST, Device local VRAM: VMA_MEMORY_USAGE_AUTO
    // if mappable and Device local VRAM -> BAR memory (small cpu accessible VRAM)
    // if not-mappable -> VRAM only buffer
    , GPUBuffer* outGpuBuff
) {
    // create buffer and vma allocation
    VkBufferCreateInfo buffInfo{};
    buffInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    buffInfo.size = byteSize;
    buffInfo.usage = usage;
    buffInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE; // Only access by 1 queue

    VmaAllocationCreateInfo allocInfo{};
    allocInfo.flags = mappable ? VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT : 0u;
    allocInfo.usage = memoryUsage;

    VkResult bVmaBufferCreated = vmaCreateBuffer(
        rendererContext.vk.vmaAllocator
        , &buffInfo
        , &allocInfo
        , &outGpuBuff->vkBuffer
        , &outGpuBuff->allocation
        , nullptr
    );

    if (bVmaBufferCreated != VK_SUCCESS)
    {
        return false;
    }

    // BDA Send Device Pointer
    if (usage & VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT)
    {
        VkBufferDeviceAddressInfo vertBdaInfo{};
        vertBdaInfo.sType = VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO;
        vertBdaInfo.buffer = outGpuBuff->vkBuffer;
  
        outGpuBuff->deviceAddress = vkGetBufferDeviceAddress(
            rendererContext.vk.device
            , &vertBdaInfo
        );
    }

    return true;
}

// Copy from Stagin into VRAM
bool VulkanRenderer::MapCopyBufferData(
    RendererContext& rendererContext
    , const GPUBuffer& buffer
    , size_t bufferOffset
    , void* data
    , size_t byteSize
) {
    // map and write buffer data
    void* buffPtr = nullptr;
    VkResult MappedMemory = vmaMapMemory( // get the address of the memory
        rendererContext.vk.vmaAllocator
        , buffer.allocation
        , &buffPtr
    );
    if (MappedMemory != VK_SUCCESS)
    {
        //assert(0 && "Unable to map buffer memory");
        assert(0 && "Unable to map buffer memory");
        return false;
    }
    std::memcpy(static_cast<char*>(buffPtr) + bufferOffset, data, byteSize);
    vmaUnmapMemory(
        rendererContext.vk.vmaAllocator
        , buffer.allocation
    );

    return true;
}


bool VulkanRenderer::CreateImage(
    RendererContext& rendererContext
    , SceneContext& sceneContext
    , VkCommandBuffer commandBuffer
    , unsigned char* imageData
    , uint32_t inWidth
    , uint32_t inHeight
    , int32_t inChannels
    , uint32_t& outImageId
    , GPUBuffer* outGPUBuffer
) {
    // create vk image and allocation
    VkFormat imageFormat = VK_FORMAT_R8G8B8A8_SRGB;
    VkImageCreateInfo imageInfo{};
    imageInfo.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    imageInfo.imageType = VK_IMAGE_TYPE_2D;
    imageInfo.format = imageFormat;
    VkExtent3D extent{};
    extent.width = inWidth;
    extent.height = inHeight;
    extent.depth = 1;
    imageInfo.extent = extent;
    imageInfo.mipLevels = 1;
    imageInfo.arrayLayers = 1;
    imageInfo.samples = VK_SAMPLE_COUNT_1_BIT;
    imageInfo.tiling = VK_IMAGE_TILING_OPTIMAL;
    imageInfo.usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
    // We had to create in undefined because vulkan requires undefined or pre-initialized
    imageInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;

    VmaAllocationCreateInfo allocInfo{};
    allocInfo.usage = VMA_MEMORY_USAGE_AUTO;

    GPUImage gpuImage;
    VkResult bImageCreated = vmaCreateImage(
        rendererContext.vk.vmaAllocator
        , &imageInfo
        , &allocInfo
        , &gpuImage.image
        , &gpuImage.allocation
        , nullptr
    );
    if (bImageCreated != VK_SUCCESS)
    {
        //assert(0 && "Error creating image");
        assert(0 && "Error creating image");
        return false;
    }

    // Shaders do not access directly into image, 
    // we need to craete a view
    VkImageViewCreateInfo imgViewInfo{};
    imgViewInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    imgViewInfo.image = gpuImage.image;
    imgViewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
    imgViewInfo.format = imageFormat;
    VkImageSubresourceRange imageSubresourceRange{};
    imageSubresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    imageSubresourceRange.levelCount = 1; // edit these 2 if more mip maps
    imageSubresourceRange.layerCount = 1;
    imgViewInfo.subresourceRange = imageSubresourceRange;
    
    VkResult bImageViewCreated = vkCreateImageView(
        rendererContext.vk.device
        , &imgViewInfo
        , nullptr
        , &gpuImage.imageView
    );

    if (bImageViewCreated != VK_SUCCESS)
    {
        //assert(0 && "Error creating image view");
        assert(0 && "Error creating image view");
        return false;
    }

    // transition the image to transfer-DST
    VkImageMemoryBarrier2 transferBarrier{};
    transferBarrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2;
    transferBarrier.srcStageMask = VK_PIPELINE_STAGE_2_NONE;
    transferBarrier.srcAccessMask = VK_ACCESS_2_NONE;
    transferBarrier.dstStageMask = VK_PIPELINE_STAGE_2_COPY_BIT;
    transferBarrier.dstAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT;
    // We had to create in undefined because vulkan requires undefined or pre-initialized
    // if set to pre-initialized the cpu will need to use the Resizable BAR (small region of VRAM) via PCIe
    // it should be used for small amount of data
    // And CPU will need linear tiling for writing but GPU prefer optimal for shader perf
    transferBarrier.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED; 
    transferBarrier.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL; // to write into vram an cleanup area of memory
    transferBarrier.image = gpuImage.image;
    VkImageSubresourceRange transferBarrierImageSubresourceRange{};
    transferBarrierImageSubresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    transferBarrierImageSubresourceRange.baseMipLevel = 0;
    transferBarrierImageSubresourceRange.levelCount = 1;
    transferBarrierImageSubresourceRange.baseArrayLayer = 0;
    transferBarrierImageSubresourceRange.layerCount = 1;
    transferBarrier.subresourceRange = transferBarrierImageSubresourceRange;

    VkDependencyInfo transferDepInfo{};
    transferDepInfo.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
    transferDepInfo.imageMemoryBarrierCount = 1;
    transferDepInfo.pImageMemoryBarriers = &transferBarrier;

    vkCmdPipelineBarrier2(
        commandBuffer
        , &transferDepInfo
    );

    // create staging buffer in RAM and issue record copy operation
    const size_t byteSize = inWidth * inHeight * inChannels;
    //GPUBuffer stageBuff{};
    CreateBuffer(
        rendererContext
        , VK_BUFFER_USAGE_TRANSFER_SRC_BIT
        , byteSize
        , true
        , VMA_MEMORY_USAGE_AUTO_PREFER_HOST // System RAM
        , outGPUBuffer
    );

    MapCopyBufferData(
        rendererContext
        , *outGPUBuffer
        , 0
        , imageData
        , byteSize
    );

    // Copy from Stagin into VRAM
    VkBufferImageCopy buffImgCopy{};
    VkImageSubresourceLayers buffImgCopyVkImageSubresourceLayers{};
    buffImgCopyVkImageSubresourceLayers.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    buffImgCopyVkImageSubresourceLayers.mipLevel = 0;
    buffImgCopyVkImageSubresourceLayers.baseArrayLayer = 0;
    buffImgCopyVkImageSubresourceLayers.layerCount = 1;
    buffImgCopy.imageSubresource = buffImgCopyVkImageSubresourceLayers;
    VkExtent3D buffImgCopyVkExtent3D{};
    buffImgCopyVkExtent3D.width = inWidth;
    buffImgCopyVkExtent3D.height = inHeight;
    buffImgCopyVkExtent3D.depth = 1;
    buffImgCopy.imageExtent = buffImgCopyVkExtent3D;

    // copy correctly the linear buffer data and match the bit layout
    // gpu has special hardware for byte reordering technique (swizzling)
    vkCmdCopyBufferToImage(
        commandBuffer
        , outGPUBuffer->vkBuffer // source of copy operations
        , gpuImage.image // destination
        , VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL 
        , 1
        , &buffImgCopy
    );

    // transition image for shader read/sampling
    VkImageMemoryBarrier2 shaderReadBarrier{};
    shaderReadBarrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2;
    shaderReadBarrier.srcStageMask = VK_PIPELINE_STAGE_2_COPY_BIT;
    shaderReadBarrier.srcAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT; // ensure any writes complete before layout transition
    shaderReadBarrier.dstStageMask = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT;
    shaderReadBarrier.dstAccessMask = VK_ACCESS_2_SHADER_READ_BIT;
    shaderReadBarrier.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
    shaderReadBarrier.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    shaderReadBarrier.image = gpuImage.image;
    VkImageSubresourceRange shaderReadBarrierImageSubresourceRange{};
    shaderReadBarrierImageSubresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    shaderReadBarrierImageSubresourceRange.baseMipLevel = 0;
    shaderReadBarrierImageSubresourceRange.levelCount = 1;
    shaderReadBarrierImageSubresourceRange.baseArrayLayer = 0;
    shaderReadBarrierImageSubresourceRange.layerCount = 1;
    shaderReadBarrier.subresourceRange = shaderReadBarrierImageSubresourceRange;

    VkDependencyInfo shaderReadDepInfo{};
    shaderReadDepInfo.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
    shaderReadDepInfo.imageMemoryBarrierCount = 1;
    shaderReadDepInfo.pImageMemoryBarriers = &shaderReadBarrier;

    vkCmdPipelineBarrier2(commandBuffer, &shaderReadDepInfo);

    sceneContext.images.push_back(gpuImage);
    outImageId = sceneContext.images.size(); // to create a unique id (util we remove elements)

    //outGPUBuffer; // already filled with data

    return true;
    
    //return { imageId, stageBuff };
    /*
    // need different image usage for host to gpu copy
    VmaAllocationCreateInfo allocInfo{ .usage = VMA_MEMORY_USAGE_CPU_TO_GPU };
    GPUImage gpuImage;
    if (vmaCreateImage(rendererContext.vk.vmaAllocator, &imageInfo, &allocInfo, &gpuImage.image, &gpuImage.allocation, nullptr) != VK_SUCCESS)
    {
        assert(0 && "Error creating image");
        return { 0, GPUBuffer{} };
    }

    // ensure the image is in shader-read-optimal layout
    VkHostImageLayoutTransitionInfo transition
    {
        .sType = VK_STRUCTURE_TYPE_HOST_IMAGE_LAYOUT_TRANSITION_INFO,
        .image = texture.image,
        .oldLayout = VK_IMAGE_LAYOUT_UNDEFINED,
        .newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
        .subresourceRange = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .baseMipLevel = 0, .levelCount = 1, .baseArrayLayer = 0, .layerCount = 1 }
    };
    if (!vkTransitionImageLayout(rendererContext.vk.device, 1, &transition))
    {
        assert(0 && "Error transitioning GPU image");
        return 0;
    }
    // copy the image data
    VkMemoryToImageCopy memCopy
    {
        .sType = VK_STRUCTURE_TYPE_MEMORY_TO_IMAGE_COPY,
        .pHostPointer = imageData,
        .imageSubresource = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .mipLevel = 0, .baseArrayLayer = 0, .layerCount = 1 },
        .imageExtent = { .width = width, .height = height, .depth = 1 },
    };
    VkCopyMemoryToImageInfo copyInfo
    {
        .sType = VK_STRUCTURE_TYPE_MEMORY_TO_IMAGE_COPY,
        .dstImage = texture.image,
        .dstImageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
        .regionCount = 1,
        .pRegions = &memCopy
    };
    if (vkCopyMemoryToImage(rendererContext.vk.device, &copyInfo) != VK_SUCCESS)
    {
        assert(0 && "Error copying image data");
        return 0;
    }
    */

    return true;
}

uint32_t VulkanRenderer::AddBuffer(
    RendererContext& rendererContext
    , SceneContext& sceneContext
    , const GPUBuffer& inGPUBuffer
) {
    sceneContext.buffers.push_back(inGPUBuffer);
    uint32_t bufferId = sceneContext.buffers.size(); // same trick as image ids
    return bufferId;
};

// We need at least one descriptor set because we are using bindless textures
void VulkanRenderer::UpdateTextureDescriptors(
    RendererContext& rendererContext
    , SceneContext& sceneContext
) {
    // create combined image & sampler descriptor writes for all textures
    std::vector<VkDescriptorImageInfo> imageDescriptors;
    imageDescriptors.reserve(sceneContext.textures.size());
    for (const Texture& texture : sceneContext.textures)
    {
        VkDescriptorImageInfo descriptorImageInfo{};
        descriptorImageInfo.sampler = sceneContext.samplers[texture.samplerId - 1];
        descriptorImageInfo.imageView = sceneContext.images[texture.imageId - 1].imageView;
        descriptorImageInfo.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        imageDescriptors.push_back(descriptorImageInfo);
    }

    VkWriteDescriptorSet descSetWrite{};
    descSetWrite.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    descSetWrite.dstSet = rendererContext.vk.globalDescSet;
    descSetWrite.dstBinding = 0;
    descSetWrite.dstArrayElement = 0; // starting index, can be used for partial updates
    descSetWrite.descriptorCount = static_cast<uint32_t>(imageDescriptors.size());
    descSetWrite.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    descSetWrite.pImageInfo = imageDescriptors.data();

    vkUpdateDescriptorSets(
        rendererContext.vk.device
        , 1
        , &descSetWrite
        , 0
        , nullptr
    );
};

bool VulkanRenderer::CreateDescriptorSets(
    RendererContext& rendererContext
    , SceneContext& sceneContext
) {
    std::array<VkDescriptorPoolSize, 1> poolSizes;
    
    {
        VkDescriptorPoolSize descriptorPoolSize{};
        descriptorPoolSize.type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        descriptorPoolSize.descriptorCount = MaxTextures;
        poolSizes[0] = descriptorPoolSize;
    }

    VkDescriptorPoolCreateInfo poolInfo{};
    poolInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    poolInfo.flags = VK_DESCRIPTOR_POOL_CREATE_UPDATE_AFTER_BIND_BIT;
    poolInfo.maxSets = 1;
    poolInfo.poolSizeCount = poolSizes.size();
    poolInfo.pPoolSizes = poolSizes.data();

    VkResult bDescPoolCreated = vkCreateDescriptorPool(
        rendererContext.vk.device
        , &poolInfo
        , nullptr
        , &rendererContext.vk.descPool
    );
    if (bDescPoolCreated != VK_SUCCESS)
    {
        showError("Unable to create descriptor pool");
        return false;
    }

    // global descriptor set
    std::array<VkDescriptorSetLayoutBinding, 1> bindings;

    {
        VkDescriptorSetLayoutBinding descriptorSetLayoutBinding{};
        descriptorSetLayoutBinding.binding = 0;
        descriptorSetLayoutBinding.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        descriptorSetLayoutBinding.descriptorCount = MaxTextures;
        descriptorSetLayoutBinding.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
        bindings[0] = descriptorSetLayoutBinding;
    }

    std::array<VkDescriptorBindingFlags, 1> flags;
    flags[0] = VK_DESCRIPTOR_BINDING_PARTIALLY_BOUND_BIT | VK_DESCRIPTOR_BINDING_UPDATE_AFTER_BIND_BIT;

    VkDescriptorSetLayoutBindingFlagsCreateInfo flagsInfo{};
    flagsInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_BINDING_FLAGS_CREATE_INFO;
    flagsInfo.bindingCount = flags.size();
    flagsInfo.pBindingFlags = flags.data();

    VkDescriptorSetLayoutCreateInfo layoutInfo{};
    layoutInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    layoutInfo.pNext = &flagsInfo;
    layoutInfo.flags = VK_DESCRIPTOR_SET_LAYOUT_CREATE_UPDATE_AFTER_BIND_POOL_BIT;
    layoutInfo.bindingCount = bindings.size();
    layoutInfo.pBindings = bindings.data();

    VkResult createDescriptorSetLayout = vkCreateDescriptorSetLayout(
        rendererContext.vk.device
        , &layoutInfo
        , nullptr
        , &rendererContext.vk.globalDSLayout
    );
    if (createDescriptorSetLayout != VK_SUCCESS)
    {
        showError("Unable to create descriptor set layout");
        return false;
    }

    // create the actual descriptor sets
    VkDescriptorSetAllocateInfo descSetAllocInfo{};
    descSetAllocInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    descSetAllocInfo.descriptorPool = rendererContext.vk.descPool;
    descSetAllocInfo.descriptorSetCount = 1;
    descSetAllocInfo.pSetLayouts = &rendererContext.vk.globalDSLayout;

    VkResult bAllocateDescriptorSets = vkAllocateDescriptorSets(
        rendererContext.vk.device
        , &descSetAllocInfo
        , &rendererContext.vk.globalDescSet
    );
    if (bAllocateDescriptorSets != VK_SUCCESS)
    {
        showError("Unable to allocate descriptor set");
        return false;
    }

    return true;
};

// @TODO_Andrea this only works with 4 channels
// first we should query the number of channels
std::vector<Image> VulkanRenderer::LoadImages(
    const tg3_model& model
    , const std::filesystem::path& imageDir
) {
    std::vector<Image> images(model.images_count);
    for (int i = 0; i < model.images_count; ++i)
    {
        Image& img = images[i];
        std::filesystem::path imagePath = imageDir / model.images[i].uri.data;
        std::cout << "Loading image" << i + 1 << "/" << model.images_count << ":" << model.images[i].uri.data << std::endl;
        img.data = stbi_load(
            imagePath.string().c_str()
            , &img.width
            , &img.height
            , &img.channels
            , 4
        );

        if (!img.data)
        {
            showError("Failed to load image");
            printf("Failed to load image: %s", imagePath.string());
        }
    }

    return images;
}

std::vector<uint32_t> VulkanRenderer::UploadImages(
    RendererContext& rendererContext
    , SceneContext& sceneContext
    , const std::vector<Image>& images
) {
    VkCommandBuffer commandBuffer = StartTransientCommandBuffer(rendererContext);
    std::vector<GPUBuffer> stagingBuffers;
    stagingBuffers.reserve(images.size());

    // upload images to GPU textures
    std::vector<uint32_t> imageIds(images.size());
    for (int i = 0; i < images.size(); ++i)
    {
        const Image& image = images[i];
        if (image.data)
        {
            uint32_t imageId = 0;
            GPUBuffer stagingTexBuffer;
            CreateImage(
                rendererContext
                , sceneContext
                , commandBuffer
                , image.data
                , image.width
                , image.height
                , 4
                , imageId
                , &stagingTexBuffer
            );

            imageIds[i] = imageId;
            stagingBuffers.push_back(stagingTexBuffer);
        }
        else
        {
            imageIds[i] = sceneContext.whiteImageId; // fallback to white pixel texture
        }
    }

    // submit and wait
    SubmitTransientCommandBuffer(
        rendererContext
        , commandBuffer
    ); 

    // clean up the staging buffers
    for (GPUBuffer& stageBuff : stagingBuffers)
    {
        vmaDestroyBuffer(
            rendererContext.vk.vmaAllocator
            , stageBuff.vkBuffer
            , stageBuff.allocation
        );
    }

    return imageIds;
}

std::vector<uint32_t> VulkanRenderer::LoadSamplers(
    RendererContext& rendererContext
    , SceneContext& sceneContext
    , const tg3_model& model
) {
    std::vector<uint32_t> samplerIds(model.samplers_count);
    for (int i = 0; i < model.samplers_count; ++i)
    {
        const tg3_sampler& tg3Sampler = model.samplers[i];
        static const std::unordered_map<int32_t, std::tuple<VkFilter, VkSamplerMipmapMode, float>> filterMap
        {
            { TG3_TEXTURE_FILTER_NEAREST, { VK_FILTER_NEAREST, VK_SAMPLER_MIPMAP_MODE_NEAREST, 0.25f } }, // Non mip map modes
            // , need the 0.25 otherwise it will only use the mag filter. With 0.25 it uses mag and minification filter with only mip man level 0 
            // since 0.25 -> (nearest) 0
            { TG3_TEXTURE_FILTER_LINEAR, { VK_FILTER_LINEAR, VK_SAMPLER_MIPMAP_MODE_NEAREST, 0.25f } }, // Non mip map modes
            { TG3_TEXTURE_FILTER_LINEAR_MIPMAP_LINEAR, { VK_FILTER_LINEAR, VK_SAMPLER_MIPMAP_MODE_LINEAR, VK_LOD_CLAMP_NONE } },
            { TG3_TEXTURE_FILTER_NEAREST_MIPMAP_NEAREST, { VK_FILTER_NEAREST, VK_SAMPLER_MIPMAP_MODE_NEAREST, VK_LOD_CLAMP_NONE } },
            { TG3_TEXTURE_FILTER_NEAREST_MIPMAP_LINEAR, { VK_FILTER_NEAREST, VK_SAMPLER_MIPMAP_MODE_LINEAR, VK_LOD_CLAMP_NONE } },
            { TG3_TEXTURE_FILTER_LINEAR_MIPMAP_NEAREST, { VK_FILTER_LINEAR, VK_SAMPLER_MIPMAP_MODE_NEAREST, VK_LOD_CLAMP_NONE } }
        };
        static const std::unordered_map<int32_t, VkSamplerAddressMode> wrapMap
        {
            { TG3_TEXTURE_WRAP_REPEAT, VK_SAMPLER_ADDRESS_MODE_REPEAT },
            { TG3_TEXTURE_WRAP_CLAMP_TO_EDGE, VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE },
            { TG3_TEXTURE_WRAP_MIRRORED_REPEAT, VK_SAMPLER_ADDRESS_MODE_MIRRORED_REPEAT }
        };

        VkSamplerCreateInfo samplerInfo{};
        samplerInfo.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
        samplerInfo.magFilter = (tg3Sampler.mag_filter == -1) ? VK_FILTER_LINEAR : std::get<0>(filterMap.at(tg3Sampler.mag_filter)); // no filter
        samplerInfo.minFilter = (tg3Sampler.min_filter == -1) ? VK_FILTER_LINEAR : std::get<0>(filterMap.at(tg3Sampler.min_filter));
        samplerInfo.mipmapMode = (tg3Sampler.min_filter == -1) ? VK_SAMPLER_MIPMAP_MODE_LINEAR : std::get<1>(filterMap.at(tg3Sampler.min_filter));
        samplerInfo.addressModeU = (tg3Sampler.wrap_s == -1) ? VK_SAMPLER_ADDRESS_MODE_REPEAT : wrapMap.at(tg3Sampler.wrap_s);
        samplerInfo.addressModeV = (tg3Sampler.wrap_t == -1) ? VK_SAMPLER_ADDRESS_MODE_REPEAT : wrapMap.at(tg3Sampler.wrap_t);
        samplerInfo.addressModeW = VK_SAMPLER_ADDRESS_MODE_REPEAT; // we dont care about 3D textures yet
        samplerInfo.compareEnable = VK_FALSE;
        samplerInfo.minLod = 0.0f;
        samplerInfo.maxLod = (tg3Sampler.min_filter == -1) ? VK_LOD_CLAMP_NONE : std::get<2>(filterMap.at(tg3Sampler.min_filter));

        VkSampler sampler = nullptr;
        VkResult bSamplerCreated = vkCreateSampler(
            rendererContext.vk.device
            , &samplerInfo
            , nullptr
            , &sampler
        );

        if (bSamplerCreated != VK_SUCCESS)
        {
            showError("Unable to create texture sampler");
            samplerIds[i] = sceneContext.textures[0].samplerId; // fallback texture's sampler
        }
        else
        {
            sceneContext.samplers.push_back(sampler);
            samplerIds[i] = sceneContext.samplers.size();
        }
    }

    return samplerIds;
}

std::vector<uint32_t> VulkanRenderer::LoadTextures(
    RendererContext& rendererContext
    , SceneContext& sceneContext
    , const tg3_model& model
    , const std::vector<uint32_t>& imageIds
    , const std::vector<uint32_t>& samplerIds
) {
    assert(sceneContext.textures.size() + model.textures_count <= MaxTextures && "Exceeding max texture count");

    // We are using the current gltf scene, so we can access the current lists with indecies
    // not the global array
    std::vector<uint32_t> textureIds(model.textures_count);
    for (int i = 0; i < model.textures_count; ++i)
    {
        const tg3_texture& tex = model.textures[i];
        Texture texture{};
        texture.imageId = imageIds[tex.source];
        texture.samplerId = samplerIds[tex.sampler];

        sceneContext.textures.push_back(texture);
        textureIds[i] = sceneContext.textures.size();
    }

    return textureIds;
}

std::vector<uint32_t> VulkanRenderer::LoadMaterials(
    RendererContext& rendererContext
    , SceneContext& sceneContext
    , const tg3_model& model
    , const std::vector<uint32_t>& textureIds
) {
    // We are using the current gltf scene, so we can access the current lists with indecies
    // not the global array
    std::vector<uint32_t> materialIds(model.materials_count);
    for (int i = 0; i < model.materials_count; ++i)
    {
        const tg3_material* tg3mat = &model.materials[i];
        Material material{};
        material.baseColor = glm::vec4(
            tg3mat->pbr_metallic_roughness.base_color_factor[0], // R
            tg3mat->pbr_metallic_roughness.base_color_factor[1], // G
            tg3mat->pbr_metallic_roughness.base_color_factor[2], // B
            tg3mat->pbr_metallic_roughness.base_color_factor[3]  // A
        );
        /// calculate index to directly access the texture in shader
        material.textureIndex = tg3mat->pbr_metallic_roughness.base_color_texture.index != -1
            ? textureIds[tg3mat->pbr_metallic_roughness.base_color_texture.index] - 1
            : 0;
        sceneContext.materials.push_back(material);
        materialIds[i] = sceneContext.materials.size();
    }

    return materialIds;
}

std::vector<uint32_t> VulkanRenderer::LoadMeshes(
    RendererContext& rendererContext
    , SceneContext& sceneContext
    , const tg3_model& model
    , const std::vector<uint32_t>& materialIds
) {
    std::vector<uint32_t> meshIds(model.meshes_count);
    // load all gltf mesh and primitive data
    for (int i = 0; i < model.meshes_count; ++i)
    {
        Mesh mesh;
        const tg3_mesh* tg3mesh = &model.meshes[i];
        mesh.name = tg3mesh->name.data != nullptr ? tg3mesh->name.data : "No Name";

        //// lambda to perform attribute data copy
        //auto writeAttribute = [&rendererContext, &sceneContext, &model]<typename T>(T Vertex:: * member, const tg3_str_int_pair * attr)
        //{
        //    const tg3_accessor* accessor = &model.accessors[attr->value];
        //    const tg3_buffer_view* bufferView = &model.buffer_views[accessor->buffer_view];
        //    const tg3_buffer* buffer = &model.buffers[bufferView->buffer];
        //    const size_t bufferOffset = bufferView->byte_offset + accessor->byte_offset;
        //    const size_t stride = bufferView->byte_stride != 0 ? bufferView->byte_stride : sizeof(T);

        //    for (uint64_t idx = 0; idx < accessor->count; ++idx)
        //    {
        //        const size_t elementOffset = bufferOffset + idx * stride;
        //        const float* data = reinterpret_cast<const float*>(buffer->data.data + elementOffset);
        //        if constexpr (std::is_same<T, glm::vec3>())
        //        {
        //            m_vertices[m_vertOffset + idx].*member = glm::vec3(data[0], data[1], data[2]);
        //        }
        //        else if constexpr (std::is_same<T, glm::vec2>())
        //        {
        //            m_vertices[m_vertOffset + idx].*member = glm::vec2(data[0], data[1]);
        //        }
        //    }
        //};

        // copy the vertex data
        mesh.subMeshes.resize(tg3mesh->primitives_count);
        for (int s = 0; s < tg3mesh->primitives_count; ++s)
        {
            const tg3_primitive* primitive = &tg3mesh->primitives[s];
            mesh.subMeshes[s].materialId = materialIds[primitive->material];
            mesh.subMeshes[s].vertexStart = sceneContext.vertOffset;

            for (int a = 0; a < primitive->attributes_count; ++a)
            {
                const tg3_str_int_pair* attr = &primitive->attributes[a];
                if (strcmp(attr->key.data, "POSITION") == 0)
                {
                    const tg3_accessor* accessor = &model.accessors[attr->value];
                    assert(accessor->type == TG3_TYPE_VEC3 && accessor->component_type == TG3_COMPONENT_TYPE_FLOAT);
                    assert(sceneContext.vertOffset + accessor->count <= sceneContext.vertices.size() && "Not enough space to load vertices");
                   
                    mesh.subMeshes[s].vertexCount = accessor->count;
                    WriteAttribute(
                        rendererContext
                        , sceneContext
                        , &Vertex::position
                        , model
                        , attr
                    );
                }
                else if (strcmp(attr->key.data, "NORMAL") == 0)
                {
                    const tg3_accessor* accessor = &model.accessors[attr->value];
                    assert(accessor->type == TG3_TYPE_VEC3 && accessor->component_type == TG3_COMPONENT_TYPE_FLOAT);
                    WriteAttribute(
                        rendererContext
                        , sceneContext
                        , &Vertex::normal
                        , model
                        , attr
                    );
                }
                else if (strcmp(attr->key.data, "COLOR_0") == 0)
                {
                    const tg3_accessor* accessor = &model.accessors[attr->value];
                    assert(accessor->type == TG3_TYPE_VEC3 || accessor->type == TG3_TYPE_VEC4);
                    assert(accessor->component_type == TG3_COMPONENT_TYPE_FLOAT);
                    WriteAttribute(
                        rendererContext
                        , sceneContext
                        , &Vertex::color
                        , model
                        , attr
                    );
                }
                else if (strcmp(attr->key.data, "TEXCOORD_0") == 0)
                {
                    const tg3_accessor* accessor = &model.accessors[attr->value];
                    assert(accessor->type == TG3_TYPE_VEC2 && accessor->component_type == TG3_COMPONENT_TYPE_FLOAT);
                    WriteAttribute(
                        rendererContext
                        , sceneContext
                        , &Vertex::uv
                        , model
                        , attr
                    );
                }
            }
            sceneContext.vertOffset += mesh.subMeshes[s].vertexCount;

            // copy index data
            if (primitive->indices != -1)
            {
                const tg3_accessor* accessor = &model.accessors[primitive->indices];
                const tg3_buffer_view* bufferView = &model.buffer_views[accessor->buffer_view];
                const tg3_buffer* buffer = &model.buffers[bufferView->buffer];
                assert(sceneContext.idxOffset + accessor->count <= sceneContext.indices.size() && "Not enough space for indices");

                mesh.subMeshes[s].indexStart = sceneContext.idxOffset;
                mesh.subMeshes[s].indexCount = accessor->count;

                // GLTF can use u32 an u16
                if (accessor->component_type == TG3_COMPONENT_TYPE_UNSIGNED_INT)
                {
                    const uint32_t* buffData = reinterpret_cast<const uint32_t*>(
                        buffer->data.data + bufferView->byte_offset + accessor->byte_offset
                    );
                    memcpy(
                        &sceneContext.indices[sceneContext.idxOffset]
                        , buffData
                        , accessor->count * sizeof(uint32_t)
                    );
                }
                else if (accessor->component_type == TG3_COMPONENT_TYPE_UNSIGNED_SHORT)
                {
                    const uint16_t* buffData = reinterpret_cast<const uint16_t*>(
                        buffer->data.data + bufferView->byte_offset + accessor->byte_offset
                    );
                    for (uint64_t idx = 0; idx < accessor->count; ++idx)
                    {
                        sceneContext.indices[sceneContext.idxOffset + idx] = static_cast<uint32_t>(buffData[idx]);
                    }
                }

                sceneContext.idxOffset += mesh.subMeshes[s].indexCount;
            }
        }
        sceneContext.meshes.push_back(std::move(mesh));
        meshIds[i] = sceneContext.meshes.size(); // size after push id
    }

    return meshIds;
}

// Recursive call beware
uint32_t VulkanRenderer::ImportNode(
    NodeWorld& nodeWorld
    , const tg3_model& model
    , int32_t nodeIndex
    , uint32_t parentId
    , uint32_t prevSiblingId
    , std::vector<uint32_t>& meshIds
) {
    const tg3_node& tg3Node = model.nodes[nodeIndex];

    auto [node, nodeId] = nodeWorld.createNode();
    node.parentId = parentId;

    if (tg3Node.has_matrix)
    {
        glm::mat4 transform(1);
        float* transformPtr = glm::value_ptr(transform);
        for (int i = 0; i < 16; ++i)
        {
            transformPtr[i] = static_cast<float>(tg3Node.matrix[i]);
        }
        node.setTransform(transform);
    }
    else
    {
        glm::vec3 translation(tg3Node.translation[0], tg3Node.translation[1], tg3Node.translation[2]);
        // GLTF quaternion x, y, z, w -> glm w, x, y, z
        glm::quat rotation(tg3Node.rotation[3], tg3Node.rotation[0], tg3Node.rotation[1], tg3Node.rotation[2]);
        glm::vec3 scale(tg3Node.scale[0], tg3Node.scale[1], tg3Node.scale[2]);

        node.setTranslation(translation);
        node.setRotation(rotation);
        node.setScale(scale);
    }

    if (tg3Node.mesh != -1)
    {
        node.meshId = meshIds[tg3Node.mesh];
    }

    if (prevSiblingId)
    {
        nodeWorld.getNode(prevSiblingId).nextSiblingId = nodeId;
    }

    // iterate through child nodes
    uint32_t lastChildId = 0;
    for (int i = 0; i < tg3Node.children_count; ++i)
    {
        int32_t childIndex = tg3Node.children[i];
        lastChildId = ImportNode(
            nodeWorld
            , model
            , childIndex
            , nodeId
            , lastChildId
            , meshIds
        );

        // set parent's first child id field
        if (!node.firstChildId)
        {
            node.firstChildId = lastChildId;
        }
    }

    return nodeId;
}




void VulkanRenderer::LoadGltf(
    RendererContext& rendererContext
    , SceneContext& sceneContext
    , const std::string& inFilePath
) {
    if (!std::filesystem::exists(inFilePath))
    {
        assert(0 && "File doesn't exist");
        std::cout << "File doesn't exist:" << inFilePath << std::endl;
        return;
    }

    std::cout << " ** Loading GLTF: " << inFilePath << std::endl;
    // load and parse GLTF
    tg3_model model;
    tg3_parse_options opts;
    tg3_error_stack errors;

    tg3_parse_options_init(&opts);
    tg3_error_stack_init(&errors);
    tg3_error_code parseResult = tg3_parse_file(
        &model
        , &errors
        , inFilePath.c_str()
        , inFilePath.size()
        , &opts
    );

    if (parseResult != TG3_OK)
    {
        std::cout <<"Error parsing glTF file, errors found:" << std::endl;
        for (int i = 0; i < errors.count; ++i)
        {
            std::cout << "\t" << errors.entries[i].message << std::endl;
        }
        tg3_error_stack_free(&errors);

        assert(0 && "Error parsing glTF file");
        return;
    }
    tg3_error_stack_free(&errors);

    std::filesystem::path imageDir = std::filesystem::path(inFilePath).parent_path();
    std::vector<Image> images = LoadImages(model, imageDir); // load images into RAM
    std::vector<uint32_t> imageIds = UploadImages( // upload images to VRAM
        rendererContext
        , sceneContext
        , images
    ); 
    // free image memory after uploading to VRAM
    for (const Image& image : images)
    {
        stbi_image_free(image.data);
    }

    // samplers required for shaders
    std::vector<uint32_t> samplerIds = LoadSamplers(
        rendererContext
        , sceneContext
        , model
    ); 
    // image/sampler combinations
    std::vector<uint32_t> textureIds = LoadTextures(
        rendererContext
        , sceneContext
        , model
        , imageIds
        , samplerIds
    ); 
    // materials reference textureIds
    std::vector<uint32_t> materialIds = LoadMaterials(
        rendererContext
        , sceneContext
        , model
        , textureIds
    ); 
    // meshes/submeshes reference materials
    std::vector<uint32_t> meshIds = LoadMeshes(
        rendererContext
        , sceneContext
        , model
        , materialIds
    ); 

    // import scene nodes
    const tg3_scene* scene = &model.scenes[model.default_scene != -1
        ? model.default_scene 
        : 0];

    // iterate over the scene's roots nodes, attach to existing root node (if present)
    for (int i = 0; i < scene->nodes_count; ++i)
    {
        uint32_t nodeId = ImportNode(
            sceneContext.nodeWorld
            , model
            , scene->nodes[i]
            , 0
            , sceneContext.lastRootNodeId
            , meshIds
        );

        if (!sceneContext.rootNodeId) // first root node
        {
            sceneContext.rootNodeId = nodeId;
            sceneContext.lastRootNodeId = nodeId;
        }
        else // subsequent root nodes, link to previous root node
        {
            sceneContext.lastRootNodeId = nodeId;
        }
    }
    tg3_model_free(&model);
    std::cout << "GLTF Loading Successful\n\n" << std::endl;
};

// Asset and API-GPU Data stuff
bool VulkanRenderer::InitAssetsData(
    GLFWwindow* window
    , RendererContext& rendererContext
    , SceneContext& sceneContext
) {
    constexpr size_t vertexBufferBytes = 64 * 1024 * 1024; // 64MB vertex budget
    constexpr size_t indexBufferBytes = 32 * 1024 * 1024; // 32MB index budget
    constexpr size_t totalVerts = vertexBufferBytes / sizeof(Vertex);
    constexpr size_t totalIndices = indexBufferBytes / sizeof(uint32_t);

    sceneContext.vertices.resize(totalVerts);
    sceneContext.indices.resize(totalIndices);

    // fallback 1x1 white texture base color texture (0-index in tex array)
    uint32_t whitePixelData = 0xFFFFFFFF; // RGBA
    Image whitePixel{};
    whitePixel.width = 1;
    whitePixel.height = 1;
    whitePixel.channels = 4;
    whitePixel.data = reinterpret_cast<unsigned char*>(&whitePixelData);

    VkCommandBuffer whiteImgCmdBuff = StartTransientCommandBuffer(
        rendererContext
    );

    sceneContext.whiteImageId = 0;
    GPUBuffer whiteStagingBuffer;

    bool bImageCreated = CreateImage(
        rendererContext
        , sceneContext
        , whiteImgCmdBuff
        , whitePixel.data
        , whitePixel.width
        , whitePixel.height
        , 4
        , sceneContext.whiteImageId
        , &whiteStagingBuffer
    );

    if (!bImageCreated) {
        assert(0 && "!bImageCreated");
        return false;
    }

    // submit and wait
    SubmitTransientCommandBuffer(
        rendererContext
        , whiteImgCmdBuff
    ); 

    vmaDestroyBuffer(
        rendererContext.vk.vmaAllocator
        , whiteStagingBuffer.vkBuffer
        , whiteStagingBuffer.allocation
    );

    // fallback texture sampler
    VkSamplerCreateInfo samplerInfo{};
    samplerInfo.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
    samplerInfo.magFilter = VK_FILTER_NEAREST; // Mag if camera is near and we need to scale up the texture
    samplerInfo.minFilter = VK_FILTER_NEAREST; // Min if camera is far and we need to scale down the texture
    samplerInfo.addressModeU = VK_SAMPLER_ADDRESS_MODE_REPEAT;
    samplerInfo.addressModeV = VK_SAMPLER_ADDRESS_MODE_REPEAT;
    samplerInfo.addressModeW = VK_SAMPLER_ADDRESS_MODE_REPEAT;
    samplerInfo.compareEnable = VK_FALSE;

    VkSampler sampler = nullptr;
    VkResult bSameplerCreated = vkCreateSampler(
        rendererContext.vk.device
        , &samplerInfo
        , nullptr
        , &sampler
    );

    if (bSameplerCreated != VK_SUCCESS)
    {
        //assert(0 && "Unable to create texture sampler");
        assert(0 && "Unable to create texture sampler");
        return false;
    }

    // store sampler and get ID
    sceneContext.samplers.push_back(sampler);
    uint32_t whiteSamplerId = sceneContext.samplers.size();

    Texture texture{};
    texture.imageId = sceneContext.whiteImageId;
    texture.samplerId = whiteSamplerId;

    sceneContext.textures.push_back(texture);    
    
    //std::string gltfPath = "D:/glTF-Sample-Models/2.0/VC/glTF/VC.gltf";
    //gltfPath = "";
    //loadGltf("D:\\glTF-Sample-Models\\2.0\\DamagedHelmet\\glTF\\DamagedHelmet.gltf");
    LoadGltf(
        rendererContext
        , sceneContext
        , "E:\\ANDREA\\FREE_TIME\\CODE\\DROPGame\\DROP\\models\\mario_kart_8_deluxe_-_los_angeles_laps_tour\\scene.gltf"
    );
    //loadGltf("D:/gltf Models/barn/scene.gltf");
    //loadGltf("S:/projects/boiler-3d/data/littlest_tokyo/glTF/littlest_tokyo.gltf");
    //loadGltf("D:/gltf Models/mario_kart_8_deluxe_-_los_angeles_laps_tour/scene.gltf");

    // scale root node
    Node &root = sceneContext.nodeWorld.getNode(sceneContext.rootNodeId);
    root.setScale(glm::vec3(0.01, 0.01, 0.01));
    root.setTranslation(glm::vec3(0, 1, 0));

    // staging buffers for geometry data
    GPUBuffer vertexBufferStage{};
    CreateBuffer(
        rendererContext
        , VK_BUFFER_USAGE_TRANSFER_SRC_BIT
        , vertexBufferBytes
        , true
        , VMA_MEMORY_USAGE_AUTO
        , &vertexBufferStage
    );
    if (!vertexBufferStage.vkBuffer)
    {
        //assert(0 && "Error creating vertex staging buffer");
        assert(0 && "Error creating vertex staging buffer");
        return false;
    }

    GPUBuffer indexBufferStage{};
    CreateBuffer(
        rendererContext
        , VK_BUFFER_USAGE_TRANSFER_SRC_BIT
        , indexBufferBytes
        , true
        , VMA_MEMORY_USAGE_AUTO
        , &indexBufferStage
    );
    if (!indexBufferStage.vkBuffer)
    {
        assert(0 && "Error creating index staging buffer");
        return false;
    }

    // device-local buffers
    GPUBuffer vertexBuffer{};
    CreateBuffer(
        rendererContext
        // to be used in vertex shader, vertext pulling
        // skipping the vertex input assembly stage
        // if no Vertext Pulling use VK_BUFFER_USAGE_VERTEX_BUFFER_BIT
        , VK_BUFFER_USAGE_TRANSFER_DST_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT
        , vertexBufferBytes
        , false
        , VMA_MEMORY_USAGE_AUTO
        , &vertexBuffer
    );
    if (!vertexBuffer.vkBuffer)
    {
        assert(0 && "Error creating vertex buffer");
        return false;
    }
    sceneContext.vertexBufferId = AddBuffer(
        rendererContext
        , sceneContext
        , vertexBuffer
    );

    const bool bMappedVertexCopyBuffer = MapCopyBufferData(
        rendererContext
        , vertexBufferStage
        , 0
        , sceneContext.vertices.data()
        , vertexBufferBytes
    );
    if (!bMappedVertexCopyBuffer) {
        assert(0 && "!bMappedVertexCopyBuffer");
        return false;
    }

    GPUBuffer indexBuffer{};
    CreateBuffer(
        rendererContext
        , VK_BUFFER_USAGE_INDEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT
        , indexBufferBytes
        , false
        , VMA_MEMORY_USAGE_AUTO
        , &indexBuffer
    );
    if (!indexBuffer.vkBuffer)
    {
        assert(0 && "Error creating index buffer");
        return false;
    }
    sceneContext.indexBufferId = AddBuffer(
        rendererContext
        , sceneContext
        , indexBuffer
    );

    const bool bMappedCopyBuffer = MapCopyBufferData(
        rendererContext
        , indexBufferStage
        , 0
        , sceneContext.indices.data()
        , indexBufferBytes
    );
    if (!bMappedCopyBuffer) {
        assert(0 && "!bMappedCopyBuffer");
        return false;
    }

    // copy staged geo data to VRAM
    VkCommandBuffer geoCmdBuffer = StartTransientCommandBuffer(
        rendererContext
    );

    VkBufferCopy buffCopyVerts{};
    buffCopyVerts.srcOffset = 0;
    buffCopyVerts.dstOffset = 0;
    buffCopyVerts.size = vertexBufferBytes;

    vkCmdCopyBuffer(
        geoCmdBuffer
        , vertexBufferStage.vkBuffer
        , vertexBuffer.vkBuffer
        , 1
        , &buffCopyVerts
    );

    VkBufferCopy buffCopyIndices{};
    buffCopyIndices.srcOffset = 0;
    buffCopyIndices.dstOffset = 0;
    buffCopyIndices.size = indexBufferBytes;

    vkCmdCopyBuffer(
        geoCmdBuffer
        , indexBufferStage.vkBuffer
        , indexBuffer.vkBuffer
        , 1
        , &buffCopyIndices
    );

    SubmitTransientCommandBuffer(
        rendererContext
        , geoCmdBuffer
    ); // submit and wait

    // delete staging geo buffers
    vmaDestroyBuffer(
        rendererContext.vk.vmaAllocator
        , vertexBufferStage.vkBuffer
        , vertexBufferStage.allocation
    );
    vmaDestroyBuffer(
        rendererContext.vk.vmaAllocator
        , indexBufferStage.vkBuffer
        , indexBufferStage.allocation
    );

    UpdateTextureDescriptors(
        rendererContext
        , sceneContext
    );

    // material buffer
    const size_t matDataBytes = sceneContext.materials.size() * sizeof(Material);
    GPUBuffer matBuffer{};
    CreateBuffer(
        rendererContext
        // General storage and read from shader
        , VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT
        , matDataBytes
        , true // host access sequential for CPU
        , VMA_MEMORY_USAGE_AUTO // buffer in BAR since mappable
        , &matBuffer
    );

    if (!matBuffer.vkBuffer)
    {
        assert(0 && "Error creating material buffer");
        return false;
    }

    sceneContext.matBufferId = AddBuffer(
        rendererContext
        , sceneContext
        , matBuffer
    );

    MapCopyBufferData(
        rendererContext
        , matBuffer
        , 0
        , sceneContext.materials.data()
        , matDataBytes
    );

    return true;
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
    , SceneContext& sceneContext
) {
    // Flush GPU
    vkDeviceWaitIdle(rendererContext.vk.device);

    // clean up descriptor layouts and pool
    vkDestroyDescriptorSetLayout(rendererContext.vk.device, rendererContext.vk.globalDSLayout, nullptr);
    vkDestroyDescriptorPool(rendererContext.vk.device, rendererContext.vk.descPool, nullptr);

    // delete textures and samplers
    for (auto& img : sceneContext.images)
    {
        vkDestroyImageView(rendererContext.vk.device, img.imageView, nullptr);
        vkDestroyImage(rendererContext.vk.device, img.image, nullptr);
        vmaFreeMemory(rendererContext.vk.vmaAllocator, img.allocation);
    }
    for (VkSampler sampler : sceneContext.samplers)
    {
        vkDestroySampler(rendererContext.vk.device, sampler, nullptr);
    }

    // delete buffers
    for (auto& buff : sceneContext.buffers)
    {
        vkDestroyBuffer(rendererContext.vk.device, buff.vkBuffer, nullptr);
        vmaFreeMemory(rendererContext.vk.vmaAllocator, buff.allocation);
    }

    // frame / sync object cleanup
    if (rendererContext.vk.timelineSemaphore)
    {
        vkDestroySemaphore(
            rendererContext.vk.device
            , rendererContext.vk.timelineSemaphore
            , nullptr
        );
    }

    for (auto& res : rendererContext.vk.frameResources)
    {
        vkDestroySemaphore(
            rendererContext.vk.device
            , res.imageAcquiredSemaphore
            , nullptr
        );
        vkDestroyCommandPool(
            rendererContext.vk.device
            , res.commandPool
            , nullptr
        ); // destroys buffers implicitly

        // indirect draw
        vmaUnmapMemory(rendererContext.vk.vmaAllocator, res.indirectDrawBuffer.allocation);
        vkDestroyBuffer(rendererContext.vk.device, res.indirectDrawBuffer.vkBuffer, nullptr);
        vmaFreeMemory(rendererContext.vk.vmaAllocator, res.indirectDrawBuffer.allocation);

        // render items
        vmaUnmapMemory(rendererContext.vk.vmaAllocator, res.renderItemBuffer.allocation);
        vkDestroyBuffer(rendererContext.vk.device, res.renderItemBuffer.vkBuffer, nullptr);
        vmaFreeMemory(rendererContext.vk.vmaAllocator, res.renderItemBuffer.allocation);
    }

    // one-time use command buffer pool
    vkDestroyCommandPool(rendererContext.vk.device, rendererContext.vk.commandPool, nullptr);

    // pipeline cleanup
    if (rendererContext.vk.pipelineLayout)
    {
        vkDestroyPipelineLayout(
            rendererContext.vk.device
            , rendererContext.vk.pipelineLayout
            , nullptr
        );
    }
    if (rendererContext.vk.pipeline)
    {
        vkDestroyPipeline(
            rendererContext.vk.device
            , rendererContext.vk.pipeline
            , nullptr
        );
    }

    // cleanup shaders
    if (rendererContext.vk.vertShader)
    {
        vkDestroyShaderModule(
            rendererContext.vk.device
            , rendererContext.vk.vertShader
            , nullptr
        );
    }
    if (rendererContext.vk.fragShader)
    {
        vkDestroyShaderModule(
            rendererContext.vk.device
            , rendererContext.vk.fragShader
            , nullptr
        );
    }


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

#ifndef DROP_GLTF
    for (size_t i = 0; i < sceneContext.materials->size(); i++)
    {
        Material& CurrentMaterial = sceneContext.materials->at(i);
        Shader& CurrentShader = rendererContext.shaders[CurrentMaterial.shaderID];
        CurrentShader.ReCompileShader();
    }
#endif // !DROP_GLTF

}


}
#endif // DROP_VULKAN