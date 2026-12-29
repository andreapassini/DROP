#pragma once

// To use volk, you need to define VK_NO_PROTOTYPES before including vulkan.h
#ifndef VK_NO_PROTOTYPES
#define VK_NO_PROTOTYPES
#endif
#include <Volk/volk.h>
#include <vulkan/vulkan.h>
#include <shaderc/shaderc.hpp>

// GLFW library to create window and to manage I/O
#include "../dependencies/GLFW/include/GLFW/glfw3.h"

#include "DROP/rendering/shader.h"
#include "DROP/utils/camera.h"
#include "DROP/rendering/model.h"
#include "DROP/rendering/material.h"
#include "DROP/particles/particle.h"
#include "DROP/particles/physicsBasedParticle.h"
#include "renderableObject.h"
#include "Drop/particles/particle.h"
#include "Drop/rendering/staticMeshComponent.h"   
#include "drawableBox.h"
#include "line.h"
#include "DROP/rendering/billboard.h"

namespace Drop
{

enum EClockWise {
    COUNTER_CLOCKWISE
    , CLOCKWISE
};

}