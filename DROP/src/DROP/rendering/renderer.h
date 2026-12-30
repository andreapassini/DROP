#pragma once

#include <vector>

// Loader for OpenGL extensions
// http://glad.dav1d.de/
// THIS IS OPTIONAL AND NOT REQUIRED, ONLY USE THIS IF YOU DON'T WANT GLAD TO INCLUDE windows.h
// GLAD will include windows.h for APIENTRY if it was not previously defined.
// Make sure you have the correct definition for APIENTRY for platforms which define _WIN32 but don't use __stdcall
//#ifdef _WIN32
//#define APIENTRY __stdcall
//#endif

#include "../dependencies/GLAD/include/GLAD/glad.h"

// Project specific
#include "rendererSpec.h"

#ifdef DROP_VULKAN

#include "vulkan_renderer.h"

#elif DROP_OPENGL

#include "opengl_renderer.h"

#endif // DROP_VULKAN

#define FULL_COLOR_SHADER 0
#define ILLUMINATION_GGX_SHADER 1
#define SHADOW_SHADER 2
#define EMPTY_QUAD_SHADER 3
#define EMPTY_BOX_SHADER 4
#define BILLBOARD_SHADER 5
#define TERRAIN_SHADER 6

struct TerrainComponent;
struct TerrainsContext;
struct GLFWwindow;
struct SceneContext;
struct ParticleEmitter;
class Shader;

namespace Drop
{
    struct RendererContext;

    namespace Renderer
    {
        void Init(
            GLFWwindow* window
            , SceneContext& sceneContext
            , RendererContext& rendererContext
        );
        
        void Render(
            GLFWwindow* window
            , SceneContext& sceneContext
            , RendererContext& rendererContext
        );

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
            , SceneContext& sceneContext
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