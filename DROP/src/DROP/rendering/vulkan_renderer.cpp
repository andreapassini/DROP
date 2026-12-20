#ifdef VULKAN

#include "vulkan_renderer.h"
#include "renderer.h"

#define GLFW_INCLUDE_VULKAN

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/matrix_inverse.hpp>
#include <glm/gtc/type_ptr.hpp>

// To use volk, you need to define VK_NO_PROTOTYPES before including vulkan.h
#define VK_NO_PROTOTYPES
#include <vulkan/vulkan.h>
#include <Volk/volk.h>

#include "assert.h"
#include "DROP/rendering/shader.h"
#include "DROP/utils/camera.h"

#include "colors.h"
#include "DROP/sceneGraph/sceneGraph.h"
#include "DROP/utils/Log.h"
#include "DROP/terrain/terrainComponent.h"

#define UNLOCK_FRAMERTE

#define VULKAN_VERSION VK_API_VERSION_1_4

// https://www.youtube.com/watch?v=DC9FBRQKNck&t=363s


namespace Drop {

void Renderer::Init(GLFWwindow* window, RendererContext& rendererContext)
{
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
    VulkanRenderer::InitializeVulkanInstance(window, rendererContext);
}

bool VulkanRenderer::InitializeVulkanInstance(
    GLFWwindow* window
    , RendererContext& rendererContext
) {
    bool bOut = false;
    if (volkInitialize() != VK_SUCCESS)
    {
        return bOut;
    }

    VkApplicationInfo appInfo;
    appInfo.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
    appInfo.pApplicationName = "My first triangle";
    appInfo.apiVersion = VULKAN_VERSION;

    // Extensions
    uint32_t count;
    const char** extensions = glfwGetRequiredInstanceExtensions(&count);
    
    if (count == 0)
    {
        return bOut;
    }
    std::vector<const char*> requestedExtensions;
#if DROP_DEBUG
     // Add debug 
    requestedExtensions.push_back("VK_EXT_debug_utils");
#endif

    for (int32_t i = 0; i < count; i++)
    {
        requestedExtensions.push_back(extensions[i]);
    }
    
    // Enable validation layer
    std::vector<const char*> requestedLayers
    {
        "VK_LAYER_KHRONOS_validation"
    };

    VkDebugUtilsMessengerCreateInfoEXT debugInfo;
    debugInfo.sType = VK_STRUCTURE_TYPE_DEBUG_MESSENGER_CREATE_INFO_EXT;

}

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


void Renderer::Shutdown() {}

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
#endif // VULKAN