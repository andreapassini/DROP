#pragma once

#include "KeyCodes.h"

// To use volk, you need to define VK_NO_PROTOTYPES before including vulkan.h
#ifndef VK_NO_PROTOTYPES
#define VK_NO_PROTOTYPES
#endif
#include <vulkan/vulkan.h>
#include <Volk/volk.h>
#include <shaderc/shaderc.hpp>

#include <glm/glm.hpp>
#include "../dependencies/GLFW/include/GLFW/glfw3.h"

namespace Drop
{
	class Input
	{
	public: 
		static GLFWwindow* m_ActiveWindowHandle;
	public:
		static bool IsKeyPressed(KeyCode keycode);
		static bool IsKeyRepeated(KeyCode keycode);
		static bool IsKeyDown(KeyCode keycode);
		static bool IsKeyReleased(KeyCode keycode);
		static bool IsMouseButtonDown(MouseButton button);

		static glm::vec2 GetMousePosition();

		static void SetCursorMode(CursorMode mode);
	};
}
