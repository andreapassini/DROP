#pragma once

#include <vector>

#include "renderableObject.h"
#include "Drop/particles/particle.h"
#include "Drop/rendering/staticMeshComponent.h"   
#include "drawableBox.h"
#include "line.h"

// Loader for OpenGL extensions
// http://glad.dav1d.de/
// THIS IS OPTIONAL AND NOT REQUIRED, ONLY USE THIS IF YOU DON'T WANT GLAD TO INCLUDE windows.h
// GLAD will include windows.h for APIENTRY if it was not previously defined.
// Make sure you have the correct definition for APIENTRY for platforms which define _WIN32 but don't use __stdcall
//#ifdef _WIN32
//#define APIENTRY __stdcall
//#endif

#include "../dependencies/GLAD/include/GLAD/glad.h"

#ifdef DROP_VULKAN
#define GLFW_INCLUDE_VULKAN

// To use volk, you need to define VK_NO_PROTOTYPES before including vulkan.h
#define VK_NO_PROTOTYPES
#include <vulkan/vulkan.h>
#include <Volk/volk.h>
#include <vma/vk_mem_alloc.h>

#endif // DROP_VULKAN


// GLFW library to create window and to manage I/O
#include "../dependencies/GLFW/include/GLFW/glfw3.h"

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


// Drop includes
#include "DROP/rendering/shader.h"
#include "DROP/utils/camera.h"
#include "DROP/rendering/billboard.h"
#include "DROP/rendering/model.h"
#include "DROP/rendering/material.h"
#include "DROP/particles/particle.h"
#include "DROP/particles/physicsBasedParticle.h"

#define FULL_COLOR_SHADER 0
#define ILLUMINATION_GGX_SHADER 1
#define SHADOW_SHADER 2
#define EMPTY_QUAD_SHADER 3
#define EMPTY_BOX_SHADER 4
#define BILLBOARD_SHADER 5
#define TERRAIN_SHADER 6

struct TerrainComponent;
struct TerrainsContext;

namespace Drop
{
    enum EClockWise {
        COUNTER_CLOCKWISE
        , CLOCKWISE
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

        bool wireframe;
        bool vSync = false;

        float time = 0.0f;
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


#endif // DROP_VULKAN
    };

    namespace Renderer
    {
        void Init(GLFWwindow* window, RendererContext& rendererContext);

        //void RenderScene(
        //    SceneContext& sceneContext
        //    , const RendererContext& rendererContext
        //    , const std::vector<RenderableObject>& renderableObjects
        //    , const std::unordered_map<uint32_t, VgMath::Transform>& cumulatedTransforms
        //    , Shader* const shadow_shader
        //    , Shader* const illumination_shader
        //);

        //void RenderScene(
        //    SceneContext& sceneContext
        //    , const std::vector<RenderableObject>& renderableObjects
        //    , const std::unordered_map<uint32_t, VgMath::Transform>& cumulatedTransforms
        //    , Shader* const illumination_shader
        //);

        void RenderParticles(
            SceneContext& sceneContext
            , std::vector<ParticleEmitter>& particleEmitters
            , Shader* const billboardShader
        );
        void RenderParticles(
            SceneContext& sceneContext
            , std::vector<PBParticleEmitter>& particleEmitters
            , Shader* const billboardShader
        );

        void RenderBillboard(
            SceneContext& sceneContext
            , const std::vector<Billboard>& billboards
            , Shader* const billboardShader
        );

        void DrawDebug(
            SceneContext& sceneContext
            , Shader* const debugShader
            , std::vector<Line>& drawableLines
        );

        void DrawParticleEmitterSurface(
            SceneContext& sceneContext
            , Shader* const debugShader
            , std::vector<ParticleEmitter>& drawableParticleEmitter
        );        
        
        void DrawParticleEmitterSurface(
            SceneContext& sceneContext
            , Shader* const debugShader
            , std::vector<PBParticleEmitter>& drawableParticleEmitter
        );

        void Shutdown(
            GLFWwindow* window
            , RendererContext& rendererContext
        );

        void CalculateLightMatrix(
            SceneContext& sceneContext
        );
        
        void SetupShadowPass(
            SceneContext& sceneContext
            , RendererContext& rendererContext
        );        
        void DrawMeshForShadow(
            const StaticMeshComponent& model
            , VgMath::Transform& worldTransform
            , SceneContext& sceneContext
            , RendererContext& rendererContext
        );

        void SetupColorPass(
            SceneContext& sceneContext
            , RendererContext& rendererContext
        );
        void DrawMesh(
            const StaticMeshComponent& model
            , VgMath::Transform& worldTransform
            , SceneContext& sceneContext
            , RendererContext& rendererContext
        );

        void DrawTerrain(
            const TerrainComponent& meshComponent
            , size_t terrainIndex
            , VgMath::Transform& worldTransform
            , SceneContext& sceneContext
            , RendererContext& rendererContext
            , TerrainsContext& terrainsContext
        );

        void DrawTerrainCell(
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
        );

        void RecompileAllShaders(
            SceneContext& sceneContext
            , RendererContext& rendererContext
        );
        void RecompileAllShadersInMaterials(
            SceneContext& sceneContext
            , RendererContext& rendererContext
        );
    };
}