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

#ifdef DROP_GLTF
#include "DROP/ext/tiny_gltf_v3.h"
#endif // DROP_GLTF


// Libs includes
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/matrix_inverse.hpp>
#include <glm/gtc/type_ptr.hpp>
#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtx/matrix_decompose.hpp>
#include <glm/gtc/quaternion.hpp>

// Project specific
#include "rendererSpec.h"

namespace Drop {
    constexpr static uint32_t MaxFramesInFlight{ 2 };
    constexpr static size_t MaxTextures = 1024;
    
struct FrameConstants {
    uint64_t vertexBufferAddress = 0;
    uint64_t materialBufferAddress = 0;
    uint64_t renderItemsAddress = 0;
};

struct Texture
{
    uint32_t imageId = 0;
    uint32_t samplerId = 0;
};


struct Material
{
    glm::vec4 baseColor = glm::vec4(1, 1, 1, 1);
    uint32_t textureIndex = 0;
};

enum VertexAttributeKind {
    POSITION
    , NORMAL
    , COLOR_0
    , TEXCOORD_0
};

struct Vertex 
{
    glm::vec3 position = glm::vec3(0.0f);
    glm::vec3 color = glm::vec3(0.0f);
    glm::vec3 normal = glm::vec3(0.0f);
    glm::vec2 uv = glm::vec3(0.0f);

    // we also need tangent and bi-tangent
};

struct SubMesh 
{
    size_t vertexStart = 0;
    size_t vertexCount = 0;
    size_t indexStart = 0;
    size_t indexCount = 0;
    uint32_t materialId = 0;
};

struct Mesh // basically the model in OpenGL implementation
{
    std::string name;
    std::vector<SubMesh> subMeshes;
};

struct GPUImage
{
    VkImage image = nullptr;
    VkImageView imageView = nullptr;
    VmaAllocation allocation = nullptr;
};

struct GPUBuffer
{
    VkBuffer vkBuffer = nullptr;
    uint64_t deviceAddress = 0;
    VmaAllocation allocation = nullptr;
};

struct RenderItem
{
    glm::mat4 wvp;
    glm::mat4 worldMatrix;
    uint32_t materialIndex = 0;
};

struct FrameResources {
    VkCommandPool commandPool = nullptr;
    VkCommandBuffer commandBuffer = nullptr;
    VkSemaphore imageAcquiredSemaphore = nullptr;

    VkDescriptorSet descSet = nullptr;
    GPUBuffer indirectDrawBuffer;
    GPUBuffer renderItemBuffer;
    VkDrawIndexedIndirectCommand* indirectDrawPtr = nullptr;
    RenderItem* renderItemPtr = nullptr;
};

// @TODO_Andrea Remove this and use the ECS pls
class Node
{
    glm::vec3 m_translation = glm::vec3(0, 0, 0);
    glm::vec3 m_scale = glm::vec3(1, 1, 1);
    glm::quat m_rotation = glm::quat(1, 0, 0, 0);
    glm::mat4 m_transform = glm::mat4(1);
    bool m_dirty = true;

public:
    uint32_t meshId = 0;
    // instrusive tree structure
    // no need for extra memory
    uint32_t parentId = 0;
    uint32_t nextSiblingId = 0;
    uint32_t firstChildId = 0;

    glm::vec3 getTranslation() const { return m_translation; }
    void setTranslation(const glm::vec3& translation)
    {
        this->m_translation = translation;
        m_dirty = true;
    }

    glm::quat getRotation() const { return m_rotation; }
    void setRotation(const glm::quat& rotation)
    {
        this->m_rotation = rotation;
        m_dirty = true;
    }

    glm::vec3 getScale() const { return m_scale; }
    void setScale(const glm::vec3& scale)
    {
        this->m_scale = scale;
        m_dirty = true;
    }

    glm::mat4 getTransform()
    {
        if (m_dirty)
        {
            // recalculate the local transform matrix
            glm::mat4 matTranslate = glm::translate(glm::mat4(1), m_translation);
            glm::mat4 matRotate = glm::mat4_cast(m_rotation);
            glm::mat4 matScale = glm::scale(glm::mat4(1), m_scale);
            m_transform = matTranslate * matRotate * matScale;
            m_dirty = false;
        }
        return m_transform;
    }
    void setTransform(glm::mat4& transform)
    {
        glm::vec3 skew;
        glm::vec4 perspective;
        glm::decompose(transform, m_scale, m_rotation, m_translation, skew, perspective);
        m_transform = transform;
        m_dirty = false;
    }
};

class NodeWorld
{
    std::vector<Node> m_nodes;
    size_t m_maxNodes = 0;

public:
    void initialize(const size_t maxNodes)
    {
        m_maxNodes = maxNodes;
        m_nodes.reserve(m_maxNodes); // TODO: Use a paged pool perhaps
    }

    size_t maxNodes() const { return m_maxNodes; }

    std::pair<Node&, uint32_t> createNode()
    {
        assert(m_nodes.size() < m_maxNodes && "Node world is at capacity");
        m_nodes.push_back(Node{});
        uint32_t nodeId = m_nodes.size();
        return { m_nodes[nodeId - 1], nodeId };
    }

    Node& getNode(uint32_t nodeId)
    {
        assert(nodeId > 0 && "Tried retrieving a node with nil ID");
        return m_nodes[nodeId - 1];
    }
};

struct SceneContext {
    Camera* camera;
    //glm::mat4 view;
    //glm::mat4 projection;

    glm::mat4 lightSpaceMatrix;
    glm::vec3 lightDir;

#ifndef DROP_GLTF
    std::vector<Model>* models;
    std::vector<Material>* materials;
    std::vector<TextureID>* textuers;
#else

    // cpu resources
    std::vector<Mesh> meshes;
    std::vector<Vertex> vertices;
    std::vector<uint32_t> indices;
    size_t vertOffset = 0;
    size_t idxOffset = 0;

    // gpu resources
    uint32_t whiteImageId = 0;
    uint32_t vertexBufferId = 0;
    uint32_t indexBufferId = 0;
    uint32_t matBufferId = 0;
    std::vector<GPUImage> images;
    std::vector<VkSampler> samplers;
    std::vector<Texture> textures;
    std::vector<GPUBuffer> buffers;
    std::vector<Material> materials;

    // game nodes and scene data
    NodeWorld nodeWorld;
    uint32_t rootNodeId = 0;
    uint32_t lastRootNodeId = 0;
    std::vector<std::pair<Node*, glm::mat4>> nodeRenderStack;

    // @TODO_Andrea
    // TO BE MOVED OUT ON SPECIFIC COMPONENT
    // camera related
    float camDistance = 3;
    float camYaw = glm::half_pi<float>();
    float camPitch = 0;


#endif


    bool wireframe;
    bool vSync = false;

    float time = 0.0f;
    uint64_t frameIndex = 0;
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
    VkCommandPool commandPool = nullptr;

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

    // descriptors
    VkDescriptorSetLayout globalDSLayout = nullptr;
    VkDescriptorSet globalDescSet = nullptr;
    VkDescriptorPool descPool = nullptr;

    // Push constants
    uint32_t maxPushConstantBytes = 0;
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

void QueryPushConstantMaxSize(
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
bool CreateDescriptorSet(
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
bool CreateCommandBuffers(
    GLFWwindow* window
    , RendererContext& rendererContext
);

bool CreateIndirectDrawBuffers(
    GLFWwindow* window
    , RendererContext& rendererContext
    , SceneContext& sceneContext
);

VkCommandBuffer StartTransientCommandBuffer(
    RendererContext& rendererContext
);

void SubmitTransientCommandBuffer(
    RendererContext& rendererContext
    , VkCommandBuffer inCmdBuffToSubmit
);

bool CreateBuffer(
    RendererContext& rendererContext
    , VkBufferUsageFlags usage
    , size_t byteSize
    , bool mappable
    , VmaMemoryUsage memoryUsage
    , GPUBuffer* outGpuBuff
);

bool MapCopyBufferData(
    RendererContext& rendererContext
    , const GPUBuffer& buffer
    , size_t bufferOffset
    , void* data
    , size_t byteSize
);

bool CreateImage(
    RendererContext& rendererContext
    , SceneContext& sceneContext
    , VkCommandBuffer commandBuffer
    , unsigned char* imageData
    , uint32_t inWidth
    , uint32_t inHeight
    , int32_t inChannels
    , uint32_t& outImageId
    , GPUBuffer* outGPUBuffer
);

uint32_t AddBuffer(
    RendererContext& rendererContext
    , SceneContext& sceneContext
    , const GPUBuffer& inGPUBuffer
);

void UpdateTextureDescriptors(
    RendererContext& rendererContext
    , SceneContext& sceneContext
);

bool CreateDescriptorSets(
    RendererContext& rendererContext
    , SceneContext& sceneContext
);

void LoadGltf(
    RendererContext& rendererContext
    , SceneContext& sceneContext
    , const std::string& inFilePath
);

std::vector<Image> LoadImages(
    const tg3_model& model
    , const std::filesystem::path& imageDir
);

std::vector<uint32_t> UploadImages(
    RendererContext& rendererContext
    , SceneContext& sceneContext
    , const std::vector<Image>& images
);

std::vector<uint32_t> LoadSamplers(
    RendererContext& rendererContext
    , SceneContext& sceneContext
    , const tg3_model& model
);

std::vector<uint32_t> LoadTextures(
    RendererContext& rendererContext
    , SceneContext& sceneContext
    , const tg3_model& model
    , const std::vector<uint32_t>& imageIds
    , const std::vector<uint32_t>& samplerIds
);

std::vector<uint32_t> LoadMaterials(
    RendererContext& rendererContext
    , SceneContext& sceneContext
    , const tg3_model& model
    , const std::vector<uint32_t>& textureIds
);

std::vector<uint32_t> LoadMeshes(
    RendererContext& rendererContext
    , SceneContext& sceneContext
    , const tg3_model& model
    , const std::vector<uint32_t>& materialIds
);

uint32_t ImportNode(
    NodeWorld& nodeWorld
    , const tg3_model& model
    , int32_t nodeIndex
    , uint32_t parentId
    , uint32_t prevSiblingId
    , std::vector<uint32_t>& meshIds
);

template <typename T>
void WriteAttribute(
    RendererContext& rendererContext
    , SceneContext& sceneContext
    , T Vertex::* member
    , const tg3_model& model
    , const tg3_str_int_pair* attr
) {
    const tg3_accessor* accessor = &model.accessors[attr->value];
    const tg3_buffer_view* bufferView = &model.buffer_views[accessor->buffer_view];
    const tg3_buffer* buffer = &model.buffers[bufferView->buffer];
    const size_t bufferOffset = bufferView->byte_offset + accessor->byte_offset;
    const size_t stride = bufferView->byte_stride != 0 ? bufferView->byte_stride : sizeof(T);

    for (uint64_t idx = 0; idx < accessor->count; ++idx)
    {
        const size_t elementOffset = bufferOffset + idx * stride;
        const float* data = reinterpret_cast<const float*>(buffer->data.data + elementOffset);
        if constexpr (std::is_same<T, glm::vec3>())
        {
            sceneContext.vertices[sceneContext.vertOffset + idx].*member = glm::vec3(data[0], data[1], data[2]);
        }
        else if constexpr (std::is_same<T, glm::vec2>())
        {
            sceneContext.vertices[sceneContext.vertOffset + idx].uv = glm::vec2(data[0], data[1]);
        }
    }
}

bool InitAssetsData(
    GLFWwindow* window
    , RendererContext& rendererContext
    , SceneContext& sceneContext
);

}

}

#endif // DROP_VULKAN