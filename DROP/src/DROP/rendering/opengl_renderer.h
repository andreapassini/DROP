#pragma once

#ifdef DROP_OPENGL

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

// @TODO_Andrea Move it to a more significant file
struct AssetContext {
    // preallocate mem for vertex and index data
    const size_t vertexBufferBytes = 64 * 1024 * 1024; // 64MB vertex budget
    const size_t indexBufferBytes = 32 * 1024 * 1024; // 32MB index budget
    const size_t totalVerts = vertexBufferBytes / sizeof(Vertex);
    const size_t totalIndices = indexBufferBytes / sizeof(uint32_t);


};

struct SceneContext {
    Camera* camera;
    //glm::mat4 view;
    //glm::mat4 projection;

    glm::mat4 lightSpaceMatrix;
    glm::vec3 lightDir;

    std::vector<Model>* models;
    std::vector<Material>* materials;
    std::vector<TextureID>* textuers;

    AssetContext assContext;

    bool wireframe;
    bool vSync = false;

    float time = 0.0f;
    uint64_t frameIndex = 0;
};

struct OpenGLContext {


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
#ifdef DROP_OPENGL

    OpenGLContext openGLContext;

#endif // DROP_VULKAN
};

}

#endif // DROP_VULKAN