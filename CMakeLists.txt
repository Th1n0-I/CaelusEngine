cmake_minimum_required(VERSION 3.24)
project(CaelusEngine LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
find_package(Vulkan REQUIRED)

include(FetchContent)
FetchContent_Declare(glfw
        GIT_REPOSITORY https://github.com/glfw/glfw.git
        GIT_TAG 3.4)
FetchContent_MakeAvailable(glfw)

FetchContent_Declare(imgui
        GIT_REPOSITORY https://github.com/ocornut/imgui.git
        GIT_TAG v1.92.9b-docking)
FetchContent_MakeAvailable(imgui)

FetchContent_Declare(tracy
        GIT_REPOSITORY https://github.com/wolfpld/tracy.git
        GIT_TAG v0.15.0)
        set(TRACY_ENABLE OFF CACHE BOOL "Enable Tracy profiling" FORCE)
FetchContent_MakeAvailable(tracy)

FetchContent_Declare(stb
        GIT_REPOSITORY https://github.com/nothings/stb.git
        GIT_TAG master)
FetchContent_MakeAvailable(stb)

add_library(imgui STATIC
        ${imgui_SOURCE_DIR}/imgui.cpp
        ${imgui_SOURCE_DIR}/imgui_draw.cpp
        ${imgui_SOURCE_DIR}/imgui_tables.cpp
        ${imgui_SOURCE_DIR}/imgui_widgets.cpp
        ${imgui_SOURCE_DIR}/imgui_demo.cpp
        ${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp
        ${imgui_SOURCE_DIR}/backends/imgui_impl_vulkan.cpp)

target_include_directories(imgui PUBLIC ${imgui_SOURCE_DIR} ${imgui_SOURCE_DIR}/backends)
target_link_libraries(imgui PUBLIC glfw Vulkan::Vulkan)

add_executable(CaelusEngine main.cpp
        Renderer/Renderer.cpp
        Renderer/Renderer.h
        Math/Math.h
        Core/Camera.cpp
        Core/Camera.h
        Renderer/Vulkan/VulkanContext.cpp
        Renderer/Vulkan/VulkanContext.h
        Renderer/Vulkan/SwapChain.cpp
        Renderer/Vulkan/SwapChain.h
        Renderer/Vulkan/Buffer.cpp
        Renderer/Vulkan/Buffer.h
        Renderer/Vulkan/Pipeline.cpp
        Renderer/Vulkan/Pipeline.h
        Renderer/Vulkan/Vertex.h
        Renderer/Vulkan/Mesh.h
        Renderer/Primitives.cpp
        Renderer/Primitives.h
        Simulation/Body.h
        Simulation/KeplerOrbit.cpp
        Simulation/KeplerOrbit.h
        Simulation/SolarSystem.cpp
        Simulation/SolarSystem.h
        Renderer/Vulkan/Textures.cpp
        Renderer/Vulkan/Textures.h
        Renderer/FullScreenShader.cpp
        Renderer/FullScreenShader.h
        Renderer/Passes/Atmosphere/Atmosphere.cpp
        Renderer/Passes/Atmosphere/Atmosphere.h
        Renderer/Vulkan/UniformBuffer.h
        Renderer/FrameData.h
        Renderer/Passes/Orbits/OrbitPass.cpp
        Renderer/Passes/Orbits/OrbitPass.h
        Renderer/Passes/Bodies/BodyPass.cpp
        Renderer/Passes/Bodies/BodyPass.h
        Renderer/Passes/Atmosphere/AtmospherePass.cpp
        Renderer/Passes/Atmosphere/AtmospherePass.h
        Core/FileIO.cpp
        Core/FileIO.h
        Renderer/Lighting.cpp
        Renderer/Lighting.h
        Renderer/Passes/ToneMap/TonemapPass.cpp
        Renderer/Passes/ToneMap/TonemapPass.h
        Renderer/Passes/Terrain/TerrainPass.cpp
        Renderer/Passes/Terrain/TerrainPass.h
        Terrain/QuadTree.cpp
        Terrain/QuadTree.h
        Renderer/Passes/Ocean/OceanPass.cpp
        Renderer/Passes/Ocean/OceanPass.h)
target_link_libraries(CaelusEngine PRIVATE glfw Vulkan::Vulkan imgui TracyClient)
target_include_directories(CaelusEngine PRIVATE ${stb_SOURCE_DIR} ${CMAKE_SOURCE_DIR})

find_program(GLSLC glslc HINTS "$ENV{VULKAN_SDK}/Bin")

function(add_shader TARGET NAME)
    set(SRC ${CMAKE_CURRENT_SOURCE_DIR}/Shaders/${NAME})
    set(OUT ${CMAKE_CURRENT_BINARY_DIR}/Shaders/${NAME}.spv)
    add_custom_command(
            OUTPUT ${OUT}
            COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_CURRENT_BINARY_DIR}/Shaders
            COMMAND ${GLSLC} ${SRC} -o ${OUT} -MD -MF ${OUT}.d
            DEPENDS ${SRC}
            DEPFILE ${OUT}.d
            COMMENT "Compiling ${NAME}")
    target_sources(${TARGET} PRIVATE ${OUT})
endfunction()

add_shader(CaelusEngine triangle.vert)
add_shader(CaelusEngine triangle.frag)
add_shader(CaelusEngine Line.vert)
add_shader(CaelusEngine Line.frag)
add_shader(CaelusEngine Fullscreen.vert)
add_shader(CaelusEngine Atmosphere.frag)
add_shader(CaelusEngine Tonemap.frag)
add_shader(CaelusEngine Terrain.vert)
add_shader(CaelusEngine Terrain.frag)

target_compile_definitions(CaelusEngine PRIVATE ASSETS_DIR="Assets" GLFW_INCLUDE_VULKAN)

add_custom_command(TARGET CaelusEngine POST_BUILD
COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different ${CMAKE_SOURCE_DIR}/Assets $<TARGET_FILE_DIR:CaelusEngine>/Assets)