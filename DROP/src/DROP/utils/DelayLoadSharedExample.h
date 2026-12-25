// // EXAMPLE ONLY: loading a shared library (shaderc) from a custom folder at runtime.
// // Expected layout: <exe folder>/bin/shaderc_shared.dll (or libshaderc_shared.so.1)

// #pragma once

// #include <cstdio>
// #include <filesystem>

// #ifdef _WIN32

// // ---------------------------------- WINDOWS ----------------------------------
// // The DLL is loaded on the first shaderc call instead of before main().
// // Needs this in the premake project of the EXE (not the static lib),
// // with shaderc_shared.lib still linked:
// //
// 1. premake, in the exe project (not Drop)
// filter "system:windows"
//    links { "delayimp.lib" }
//    linkoptions { "/DELAYLOAD:shaderc_shared.dll" }
// Keep shaderc_shared.lib linked as it is now.

// #define WIN32_LEAN_AND_MEAN
// #define NOMINMAX
// #include <windows.h>

// // Call at startup, before any shaderc use (beware of global shaderc objects).
// inline bool LoadShaderc()
// {
//     wchar_t exePath[MAX_PATH];
//     const DWORD length = GetModuleFileNameW(nullptr, exePath, MAX_PATH);
//     if (length == 0 || length == MAX_PATH) // Failed or truncated
//         return false;

//     const std::filesystem::path dllPath =
//         std::filesystem::path(exePath).parent_path() / "bin" / "shaderc_shared.dll";

//     // Once loaded, the delay-load helper finds the DLL by name,
//     // so shaderc.hpp can be used as usual.
//     if (!LoadLibraryExW(dllPath.c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH))
//     {
//         std::fprintf(stderr, "Failed to load %ls (error %lu)\n", dllPath.c_str(), GetLastError());
//         return false;
//     }

//     return true; // Never freed: stays loaded until exit
// }

// // Usage before any other calls to shaderc:
// //    if (!LoadShaderc()) return 1;
// //    shaderc::Compiler compiler;

// #else

// // ----------------------------------- LINUX -----------------------------------
// // There is no /DELAYLOAD: do NOT link shaderc_shared, open it with dlopen and
// // fetch each function with dlsym. Use shaderc.h (C API), not shaderc.hpp.
// // Older glibc (< 2.34) also needs: links { "dl" }
// //
// // Simpler alternative, if only the folder matters: link it normally and set
// //    linkoptions { "-Wl,-rpath,'$$ORIGIN/bin'" }

// #include <dlfcn.h>
// #include <shaderc/shaderc.h>

// struct ShadercApi
// {
//     // decltype takes the signatures from the header, without linking the library.
//     decltype(&shaderc_compiler_initialize) compilerInitialize = nullptr;
//     decltype(&shaderc_compiler_release)    compilerRelease = nullptr;
//     // ... one pointer for each function used
// };

// inline bool LoadShaderc(ShadercApi& api)
// {
//     std::error_code error;
//     const std::filesystem::path exePath = std::filesystem::read_symlink("/proc/self/exe", error);
//     if (error)
//         return false;

//     const std::filesystem::path libPath = exePath.parent_path() / "bin" / "libshaderc_shared.so.1";

//     void* lib = dlopen(libPath.c_str(), RTLD_NOW | RTLD_LOCAL);
//     if (!lib)
//     {
//         std::fprintf(stderr, "Failed to load shaderc: %s\n", dlerror());
//         return false;
//     }

//     api.compilerInitialize = reinterpret_cast<decltype(api.compilerInitialize)>(
//         dlsym(lib, "shaderc_compiler_initialize"));
//     api.compilerRelease = reinterpret_cast<decltype(api.compilerRelease)>(
//         dlsym(lib, "shaderc_compiler_release"));

//     return api.compilerInitialize && api.compilerRelease;
// }

// // Usage:
// //    ShadercApi api;
// //    if (!LoadShaderc(api)) return 1;
// //    shaderc_compiler_t compiler = api.compilerInitialize();
// //    api.compilerRelease(compiler);

// #endif