project "Glad"
    kind "StaticLib"
    language "C"
    staticruntime "off"
    
    targetdir ("bin/" .. outputdir .. "/%{prj.name}")
    objdir ("bin-int/" .. outputdir .. "/%{prj.name}")

    files
    {
        "include/GLAD/glad.h",
        "include/KHR/khrplatform.h",
        "src/glad.c"
    }

    includedirs
    {
        "include"
    }
    
    filter "system:windows"
        systemversion "latest"
        buildoptions "/MT"

    filter "configurations:Debug"
        runtime "Debug"
        symbols "on"
        buildoptions "/MT"

    filter "configurations:Release"
        runtime "Release"
        optimize "on"
        buildoptions "/MT"