project "DropGame"
   kind "ConsoleApp"
   language "C++"
   cppdialect "C++17"
   staticruntime "off"

   targetdir ("%{wks.location}/bin/" .. outputdir .. "/%{prj.name}")
	objdir ("%{wks.location}/bin-int/" .. outputdir .. "/%{prj.name}")
  
   files 
   { 
      "src/**.h"
      , "src/**.cpp"
      , "src/**.hpp"
   }

   defines
	{
      "_CRT_SECURE_NO_WARNINGS"
      , "_ALLOW_ITERATOR_DEBUG_LEVEL_MISMATCH"
      , "GLFW_INCLUDE_NONE"
      -- , "GLFW_INCLUDE_VULKAN"
      , "VK_NO_PROTOTYPES"
      , "VK_KHR_surface"
      -- , "VOLK_IMPLEMENTATION" -- https://vulkan.lunarg.com/doc/sdk/1.4.370.0/windows/volk.html -- ONLY ONE FILE NOT HERE
      , "DROP_GLTF"
	}

   includedirs
   {
      "%{wks.location}/Drop/dependencies/spdlog/include"
      , "%{wks.location}/Drop/src"
      , "%{wks.location}/Drop/dependencies"

      -- , "%{IncludeDir.Glad}"
      -- , "%{IncludeDir.GLFW}"
      -- , "%{IncludeDir.ImGui}"
      , "%{IncludeDir.glm}"
      -- , "%{IncludeDir.stb_image}"
      , "%{IncludeDir.assimp}"
      -- , "%{IncludeDir.yaml_cpp}"
      , "%{IncludeDir.vulkan}"
   }

   links
   {
      "Drop"
   }

   filter "system:windows"
      systemversion "latest"
      defines { "DROP_PLATFORM_WINDOWS", "DROP_VULKAN", "DROP_GLTF" }
      postbuildmessage "Copying shaderc_shared.dll..." -- Required for /MD missmatch with static lib
      postbuildcommands
      {
         '{COPYFILE} "%{LibDir.vulkan_libs}/shaderc_shared.dll" "%{cfg.targetdir}"'
      }

   filter "configurations:Debug"
      defines { "DROP_DEBUG" }
      runtime "Debug"
      optimize "Off"
      symbols "On"
      -- buildoptions "/MDd" -- d for Debug
      -- buildoptions "/MD"
      buildoptions "/MT"

   filter "configurations:Release"
      defines { "DROP_RELEASE" }
      runtime "Release"
      optimize "On"
      symbols "On"
      -- buildoptions "/MD"
      buildoptions "/MT"

   filter "configurations:Dist"
      defines { "DROP_DIST" }
      runtime "Release"
      optimize "On"
      symbols "Off"
      -- buildoptions "/MD"
      buildoptions "/MT"