# A Nation Unborn: zero-SDL simulation. NationUnbornSim and NationUnbornTests link
# no SDL3 and no Emerald::Emerald so headless tests can run without a window or GPU.
#
# In-tree: added from the Emerald root when EMERALD_BUILD_NATION_UNBORN is ON.
# Standalone: cmake -S games/NationUnborn -B build/nation-unborn-standalone
# Standalone configure uses the parent Emerald checkout for the test harness and
# header-only Emerald/Math. It does not fetch SDL3, Vulkan, shadercross, or JSON.

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    cmake_minimum_required(VERSION 3.24)
    project(NationUnborn
        VERSION 0.1.0
        DESCRIPTION "A Nation Unborn zero-SDL simulation"
        LANGUAGES CXX)

    set(CMAKE_CXX_STANDARD 20)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    set(CMAKE_CXX_EXTENSIONS OFF)

    if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
        set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
    endif()

    if(NOT DEFINED CMAKE_RUNTIME_OUTPUT_DIRECTORY)
        set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    endif()
    if(NOT DEFINED CMAKE_ARCHIVE_OUTPUT_DIRECTORY)
        set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
    endif()

    enable_testing()
    option(EMERALD_BUILD_TESTS "Build NationUnbornTests" ON)
    option(EMERALD_WARNINGS_AS_ERRORS "Treat warnings as errors" OFF)

    get_filename_component(NATION_UNBORN_EMERALD_ROOT
        "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
    if(NOT EXISTS "${NATION_UNBORN_EMERALD_ROOT}/tests/Test.h" OR
       NOT EXISTS "${NATION_UNBORN_EMERALD_ROOT}/include/Emerald/Math/Math.h")
        message(FATAL_ERROR
            "Standalone NationUnborn needs the parent Emerald checkout "
            "(tests/Test.h and include/Emerald/Math). Configure from the Emerald tree.")
    endif()
else()
    set(NATION_UNBORN_EMERALD_ROOT "${PROJECT_SOURCE_DIR}")
endif()

# In-tree builds use Emerald's warning helper. Standalone builds apply the same flags.
function(nation_unborn_set_warnings target)
    if(COMMAND emerald_set_warnings)
        emerald_set_warnings(${target})
        return()
    endif()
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
        if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND CMAKE_CXX_COMPILER_VERSION VERSION_LESS 14)
            target_compile_options(${target} PRIVATE -Wno-stringop-overflow)
        endif()
    endif()
endfunction()

add_library(NationUnbornSim STATIC
    sim/src/Battle.cpp
    sim/src/BattleState.cpp
    sim/src/Combat.cpp
    sim/src/Fog.cpp
    sim/src/Hash.cpp
    sim/src/Hex.cpp
    sim/src/Json.cpp
    sim/src/LoadUtil.cpp
    sim/src/Movement.cpp
    sim/src/Orders.cpp
    sim/src/JsonWrite.cpp
    sim/src/Pathfinding.cpp
    sim/src/Replay.cpp
    sim/src/Report.cpp
    sim/src/Rng.cpp
    sim/src/RulesProfile.cpp
    sim/src/Scenario.cpp
    sim/src/Sim.cpp
    sim/src/Types.cpp
    sim/src/Validation.cpp
)
target_include_directories(NationUnbornSim
    PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/sim/include
    PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/sim/src)
target_compile_features(NationUnbornSim PUBLIC cxx_std_20)
target_compile_definitions(NationUnbornSim PUBLIC
    NATION_UNBORN_CONTENT_DIR="${CMAKE_CURRENT_SOURCE_DIR}/content")
nation_unborn_set_warnings(NationUnbornSim)

add_library(NationUnbornAi STATIC
    ai/src/AiProfile.cpp
    ai/src/BattleRunner.cpp
    ai/src/Controller.cpp
    ai/src/PlanningContext.cpp
    ai/src/TacticalAi.cpp
)
target_include_directories(NationUnbornAi
    PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/ai/include
    PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/sim/src)
target_compile_features(NationUnbornAi PUBLIC cxx_std_20)
target_link_libraries(NationUnbornAi PUBLIC NationUnbornSim)
nation_unborn_set_warnings(NationUnbornAi)

add_executable(NationUnbornHeadless
    headless/main.cpp
)
target_link_libraries(NationUnbornHeadless PRIVATE NationUnbornAi NationUnbornSim)
nation_unborn_set_warnings(NationUnbornHeadless)

if(EMERALD_BUILD_TESTS)
    add_executable(NationUnbornTests
        ${NATION_UNBORN_EMERALD_ROOT}/tests/TestMain.cpp
        tests/AiAndCommandTests.cpp
        tests/CombatAndMoraleTests.cpp
        tests/DeterminismAndReplayTests.cpp
        tests/HexAndPathTests.cpp
        tests/IndependenceTests.cpp
        tests/MovementAndFogTests.cpp
        tests/OrderAndClockTests.cpp
        tests/ScenarioTests.cpp
        tests/SmokeTests.cpp
    )
    # Test.h / TestMain.cpp reuse Emerald's harness. They include header-only
    # Emerald/Math; this target still does not link Emerald::Emerald or SDL3.
    target_include_directories(NationUnbornTests PRIVATE
        ${NATION_UNBORN_EMERALD_ROOT}/tests
        ${NATION_UNBORN_EMERALD_ROOT}/include)
    target_compile_definitions(NationUnbornTests PRIVATE
        NATION_UNBORN_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}"
        NATION_UNBORN_HEADLESS_PATH="$<TARGET_FILE:NationUnbornHeadless>")
    target_link_libraries(NationUnbornTests PRIVATE NationUnbornAi NationUnbornSim)
    add_dependencies(NationUnbornTests NationUnbornHeadless)
    nation_unborn_set_warnings(NationUnbornTests)
    target_include_directories(NationUnbornTests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/app)
    target_sources(NationUnbornTests PRIVATE
        app/BattleSession.cpp
        tests/AdapterAndPlaytestTests.cpp)
    add_test(NAME NationUnbornTests COMMAND NationUnbornTests)
endif()

# The Emerald adapter is built only as an in-tree game. Standalone configure
# stays zero-SDL and does not fetch Emerald, SDL3, or the shader compiler.
if(NOT CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    add_executable(NationUnborn
        app/main.cpp
        app/NationUnbornApp.cpp
        app/BattleSession.cpp
        app/BattlefieldDraw.cpp
    )
    target_include_directories(NationUnborn PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/app)
    target_link_libraries(NationUnborn PRIVATE NationUnbornAi NationUnbornSim Emerald::Emerald)
    target_compile_definitions(NationUnborn PRIVATE
        NATION_UNBORN_FONT_PATH="${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts/LiberationSans-Regular.ttf")
    emerald_add_shaders(NationUnborn)
    nation_unborn_set_warnings(NationUnborn)
    add_custom_target(NationUnbornAssets ALL
        COMMAND ${CMAKE_COMMAND} -E copy_directory
                ${CMAKE_CURRENT_SOURCE_DIR}/content $<TARGET_FILE_DIR:NationUnborn>/content
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
                ${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts/LiberationSans-Regular.ttf
                $<TARGET_FILE_DIR:NationUnborn>/LiberationSans-Regular.ttf
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
                ${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts/LiberationSans-OFL.txt
                $<TARGET_FILE_DIR:NationUnborn>/LiberationSans-OFL.txt
        VERBATIM)
    add_dependencies(NationUnborn NationUnbornAssets)
endif()
