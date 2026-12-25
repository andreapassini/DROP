#ifdef DROP_VULKAN

#include <vulkan/vulkan.h>
#include <Volk/volk.h>

#define IMGUI_IMPL_VULKAN_LOADER_GLAD
#include "examples/imgui_impl_vulkan.cpp"

#elif DROP_OPENGL

#define IMGUI_IMPL_OPENGL_LOADER_GLAD
#include "examples/imgui_impl_opengl3.cpp"

#endif

#include "examples/imgui_impl_glfw.cpp"