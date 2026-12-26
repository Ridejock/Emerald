cmake_minimum_required(VERSION 3.24)

project(Emerald
    VERSION 0.1.0
    DESCRIPTION "A small C++20 game engine built on SDL3"
    LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Not as a subproject: the game decides its build type.
if(PROJECT_IS_TOP_LEVEL AND NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()

# Put all executables/DLLs in one place (build/<preset>/bin). A game that includes Emerald as a
# subproject (FetchContent) keeps its own choice if it set one.
if(NOT DEFINED CMAKE_RUNTIME_OUTPUT_DIRECTORY)
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
endif()
if(NOT DEFINED CMAKE_LIBRARY_OUTPUT_DIRECTORY)
    set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
endif()
if(NOT DEFINED CMAKE_ARCHIVE_OUTPUT_DIRECTORY)
    set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
endif()

# Sandbox, examples and tests are only built by default when Emerald is the top-level project,
# not when a game pulls it in.
option(EMERALD_BUILD_SANDBOX "Build the sandbox example application" ${PROJECT_IS_TOP_LEVEL})
option(EMERALD_BUILD_EXAMPLES "Build the small examples (hello world)" ${PROJECT_IS_TOP_LEVEL})
option(EMERALD_BUILD_GAMES   "Build in-tree games (Graveweight, NationUnborn)" ${PROJECT_IS_TOP_LEVEL})
option(EMERALD_BUILD_NATION_UNBORN "Build A Nation Unborn (games/NationUnborn)" ON)
option(EMERALD_USE_IMGUI     "Enable Dear ImGui (SDL3 + SDL GPU backends)" OFF)
option(EMERALD_MATH_SIMD     "Use the SSE code paths of the math library on x86/x64" ON)
option(EMERALD_BUILD_TESTS   "Build the unit tests (run with ctest)" ${PROJECT_IS_TOP_LEVEL})
option(EMERALD_BUILD_BENCH   "Build the math micro-benchmark" OFF)
option(EMERALD_PROFILE       "Profile with Tracy (Core/Profile.h; the profile preset)" OFF)
option(EMERALD_PROFILER      "In-game profiler overlay and EM_PROFILE_SCOPE (Core/Profiler.h)" ON)
option(EMERALD_ASAN          "Build with AddressSanitizer (the debug-asan preset)" OFF)
option(EMERALD_UBSAN         "Build with UndefinedBehaviorSanitizer, GCC/Clang (debug-ubsan)" OFF)
option(EMERALD_TSAN          "Build with ThreadSanitizer, GCC/Clang (the debug-tsan preset)" OFF)
option(EMERALD_WARNINGS_AS_ERRORS "Treat warnings as errors on every target passed to emerald_set_warnings (CI)" OFF)

# AddressSanitizer: before the dependencies, so they are built with it too (MSVC refuses to link
# instrumented and plain STL code together).
include(cmake/Sanitizers.cmake)
include(cmake/Dependencies.cmake)
find_package(Threads REQUIRED) # ThreadPool (pthreads on Linux/macOS)
include(cmake/Shaders.cmake)

# Vorbis decode TU without ASan (see src/Vendor/vorbis/CMakeLists.txt).
add_subdirectory(src/Vendor/vorbis)

# Warning flags for one target the caller names: an engine target, or a game target.
# Dependencies stay quiet because they do not call this, and the flags are PRIVATE.
# A game should call emerald_set_warnings on each of its targets. option() is a cache
# variable, so -DEMERALD_WARNINGS_AS_ERRORS=ON on the game's cmake line is visible
# when Emerald is brought in with FetchContent. /utf-8: sources are UTF-8
# (otherwise a non-ASCII comment warns, C4819, on e.g. CJK code pages). /Zc:__cplusplus: the real
# value (202002L) instead of 199711L. With warnings as errors, linker (LNK) and librarian
# warnings fail too.
function(emerald_set_warnings target)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /permissive- /utf-8 /Zc:__cplusplus
                               $<$<BOOL:${EMERALD_WARNINGS_AS_ERRORS}>:/WX>)
        if(EMERALD_WARNINGS_AS_ERRORS)
            get_target_property(type ${target} TYPE)
            if(type STREQUAL "STATIC_LIBRARY")
                set_property(TARGET ${target} APPEND PROPERTY STATIC_LIBRARY_OPTIONS /WX)
            else()
                target_link_options(${target} PRIVATE /WX)
            endif()
        endif()
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic
                               $<$<BOOL:${EMERALD_WARNINGS_AS_ERRORS}>:-Werror>)
        # GCC 13 reports -Wstringop-overflow inside std::vector::push_back of small structs at -O2
        # (a known false positive, gone in GCC 14), e.g. Input::BindAxis.
        if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND CMAKE_CXX_COMPILER_VERSION VERSION_LESS 14)
            target_compile_options(${target} PRIVATE -Wno-stringop-overflow)
        endif()
    endif()
endfunction()

# ---------------------------------------------------------------------------
# Math library (header-only, include/Emerald/Math/)
# ---------------------------------------------------------------------------
add_library(EmeraldMath INTERFACE)
add_library(Emerald::Math ALIAS EmeraldMath)
target_include_directories(EmeraldMath INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
)
target_compile_features(EmeraldMath INTERFACE cxx_std_20)
# Public, so every target including the math headers agrees on the implementation.
target_compile_definitions(EmeraldMath INTERFACE EMERALD_MATH_SIMD=$<BOOL:${EMERALD_MATH_SIMD}>)

# ---------------------------------------------------------------------------
# Engine library
# ---------------------------------------------------------------------------
add_library(Emerald STATIC
    src/Core/Log.cpp
    src/Core/Events.cpp
    src/Core/Paths.cpp
    src/Core/Platform.cpp
    src/Core/Window.cpp
    src/Core/Application.cpp
    src/Core/DevOptions.cpp
    src/Core/Profiler.cpp
    src/Core/DebugFont.cpp
    src/Core/ThreadPool.cpp
    src/Input/Gamepads.cpp
    src/Input/Input.cpp
    src/Input/InputBindings.cpp
    src/Input/InputRecording.cpp
    src/Memory/FrameArena.cpp
    src/Memory/TrackingResource.cpp
    src/Renderer/Gpu.cpp
    src/Renderer/Renderer.cpp
    src/Renderer/Shader.cpp
    src/Renderer/Pipeline.cpp
    src/Renderer/Renderer2D.cpp
    src/Renderer/Camera2D.cpp
    src/Renderer/Animation.cpp
    src/Physics/Collision.cpp
    src/Physics/Platformer.cpp
    src/Physics/SpatialHash.cpp
    src/Tilemap/Tilemap.cpp
    src/Scene/SceneStack.cpp
    src/Entity/World.cpp
    src/Entity/Systems.cpp
    src/Entity/ComponentRegistry.cpp
    src/Renderer/Texture.cpp
    src/Renderer/TextureAtlas.cpp
    src/Renderer/Font.cpp
    src/Renderer/DebugText.cpp
    src/Renderer/CrtEffect.cpp
    src/Renderer/PostChain.cpp
    src/Particles/ParticleSystem.cpp
    src/Particles/ParticleEffect.cpp
    src/Tween/Easing.cpp
    src/Tween/Timers.cpp
    src/Tween/Tween.cpp
    src/UI/UI.cpp
    src/Assets/AssetLoader.cpp
    src/Assets/Assets.cpp
    src/Assets/Image.cpp
    src/IO/Pak.cpp
    src/Audio/Audio.cpp
    src/Audio/Mixer.cpp
    src/Audio/Synth.cpp
    src/Audio/Sound.cpp
    src/Audio/Music.cpp
    src/Save/Save.cpp
    src/Dialogue/Dialogue.cpp
    src/Dialogue/DialogueBox.cpp
    src/Dialogue/DialogueLoad.cpp
    src/Vendor/stb_image.cpp
    src/Vendor/stb_image_write.cpp
    src/Vendor/stb_truetype.cpp
    src/Vendor/dr_mp3.cpp
)
add_library(Emerald::Emerald ALIAS Emerald)

target_include_directories(Emerald PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
)
# Engine translation headers (Platform/SdlCast.h). Not part of the public include path.
target_include_directories(Emerald PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_link_libraries(Emerald
    PUBLIC  Emerald::Math spdlog::spdlog EnTT::EnTT Threads::Threads
    PRIVATE SDL3::SDL3 Emerald::Vorbis Emerald::stb Emerald::dr_libs nlohmann_json::nlohmann_json
)

target_compile_definitions(Emerald PUBLIC
    EMERALD_WITH_IMGUI=$<BOOL:${EMERALD_USE_IMGUI}>
    EMERALD_WITH_ENTT=1 # always on now (entities); kept for code that tests it
    # Asset hot reload (Assets.h) in debug builds only.
    EMERALD_HOT_RELOAD=$<IF:$<CONFIG:Debug>,1,0>
    # The engine version, e.g. in input recordings' headers.
    EMERALD_VERSION="${Emerald_VERSION}"
    # The EM_PROFILE_* macros (Core/Profile.h): in-game scopes, Tracy, or nothing.
    EMERALD_PROFILE=$<BOOL:${EMERALD_PROFILE}>
    EMERALD_PROFILER=$<BOOL:${EMERALD_PROFILER}>
)

if(EMERALD_USE_IMGUI)
    target_link_libraries(Emerald PUBLIC Emerald::imgui)
    # The editor tools (Editor/): without ImGui their headers are inline stubs and these
    # files are not built at all.
    target_sources(Emerald PRIVATE
        src/Editor/EntityInspector.cpp
        src/Editor/ParticleEditor.cpp
        src/Editor/Tweak.cpp
    )
endif()
if(EMERALD_PROFILE)
    target_link_libraries(Emerald PUBLIC Tracy::TracyClient)
endif()
emerald_asan_target(Emerald) # games linking Emerald get the sanitizer flags too

emerald_set_warnings(Emerald)

# ---------------------------------------------------------------------------
# Sandbox
# ---------------------------------------------------------------------------
if(EMERALD_BUILD_SANDBOX)
    add_subdirectory(sandbox)
endif()

if(EMERALD_BUILD_EXAMPLES)
    add_subdirectory(examples)
endif()

# ---------------------------------------------------------------------------
# Tests and benchmark
# ---------------------------------------------------------------------------
if(EMERALD_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

if(EMERALD_BUILD_GAMES)
    add_subdirectory(games)
endif()

if(EMERALD_BUILD_BENCH)
    add_subdirectory(bench)
endif()

# After the Sandbox target exists. No-op unless EMERALD_LINUX_PACKAGE is on.
include(cmake/LinuxPackage.cmake)

# SDL 3.4.16's GPU API has no WebGPU backend (Vulkan, D3D12, Metal only), so the renderer
# cannot draw in a browser. docs/emscripten.md records the spike.
if(EMSCRIPTEN OR CMAKE_SYSTEM_NAME STREQUAL "Emscripten")
    message(FATAL_ERROR
        "Emerald cannot target Emscripten. The pinned SDL 3.4.16 GPU API has no WebGPU "
        "backend (only Vulkan, Direct3D 12 and Metal), and Emerald renders only through "
        "SDL GPU. See docs/emscripten.md.")
endif()
