# Graveweight: weight-driven action roguelike. Phase 1.8 is the current floor-run loop.
# Simulation lives in GraveweightCore so headless tests can run without a window or GPU.

add_library(GraveweightCore STATIC
    src/Anim/KnightAnim.cpp
    src/Anim/LocalAnim.cpp
    src/Sim/Ai/Ai.cpp
    src/Sim/Ai/AiCombat.cpp
    src/Sim/Ai/AiPerception.cpp
    src/Sim/Ai/AiTactics.cpp
    src/Sim/Arena.cpp
    src/Sim/Attacks.cpp
    src/Sim/Dungeon.cpp
    src/Sim/Economy.cpp
    src/Sim/Encounters.cpp
    src/Sim/Combat.cpp
    src/Sim/Merchant.cpp
    src/Sim/Entity.cpp
    src/Sim/Inventory.cpp
    src/Sim/Items.cpp
    src/Sim/Loot.cpp
    src/Sim/LootTables.cpp
    src/Sim/Movement.cpp
    src/Sim/Run.cpp
    src/Sim/Warden.cpp
    src/Sim/Weight.cpp
)
target_include_directories(GraveweightCore PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(GraveweightCore PUBLIC Emerald::Emerald)
emerald_set_warnings(GraveweightCore)

add_executable(Graveweight src/main.cpp src/GraveweightApp.cpp src/InputMap.cpp src/RunUi.cpp src/ServiceUi.cpp)
target_link_libraries(Graveweight PRIVATE GraveweightCore Emerald::Emerald)
target_compile_definitions(Graveweight PRIVATE
    $<$<CONFIG:Debug>:GRAVEWEIGHT_SOURCE_ASSETS="${CMAKE_CURRENT_SOURCE_DIR}/assets">)
emerald_add_shaders(Graveweight)
emerald_set_warnings(Graveweight)

# Copy assets beside the executable on every build so the game finds assets/phase0
# even when the working directory is not the source tree.
add_custom_target(GraveweightAssets ALL
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_CURRENT_SOURCE_DIR}/assets $<TARGET_FILE_DIR:Graveweight>/assets
    VERBATIM)
add_dependencies(Graveweight GraveweightAssets)

if(EMERALD_BUILD_TESTS)
    add_executable(GraveweightTests
        ${PROJECT_SOURCE_DIR}/tests/TestMain.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/InputMap.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/RunUi.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/ServiceUi.cpp
        tests/AiTests.cpp
        tests/CombatAiTests.cpp
        tests/PerceptionTests.cpp
        tests/PersonalityTests.cpp
        tests/ArenaRegressionTests.cpp
        tests/AssetManifestTests.cpp
        tests/CombatTests.cpp
        tests/InputTests.cpp
        tests/InventoryTests.cpp
        tests/KnightAnimTests.cpp
        tests/Phase12Tests.cpp
        tests/Phase12bTests.cpp
        tests/Phase13Tests.cpp
        tests/Phase14Tests.cpp
        tests/Phase15Tests.cpp
        tests/Phase16Tests.cpp
        tests/Phase18Tests.cpp
        tests/WardenTests.cpp
        tests/WeightTests.cpp
    )
    target_include_directories(GraveweightTests PRIVATE ${PROJECT_SOURCE_DIR}/tests)
    target_compile_definitions(GraveweightTests PRIVATE
        GRAVEWEIGHT_ASSET_DIR="${CMAKE_CURRENT_SOURCE_DIR}/assets")
    target_link_libraries(GraveweightTests PRIVATE GraveweightCore)
    emerald_set_warnings(GraveweightTests)
    add_test(NAME GraveweightTests COMMAND GraveweightTests)
endif()
