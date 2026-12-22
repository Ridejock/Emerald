# Deadweight Phase 0: a single-arena weight-driven combat prototype.
# Simulation lives in DeadweightCore so headless tests can run without a window or GPU.

add_library(DeadweightCore STATIC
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
target_include_directories(DeadweightCore PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(DeadweightCore PUBLIC Emerald::Emerald)
emerald_set_warnings(DeadweightCore)

add_executable(Deadweight src/main.cpp src/DeadweightApp.cpp src/InputMap.cpp src/RunUi.cpp src/ServiceUi.cpp)
target_link_libraries(Deadweight PRIVATE DeadweightCore Emerald::Emerald)
target_compile_definitions(Deadweight PRIVATE
    $<$<CONFIG:Debug>:DEADWEIGHT_SOURCE_ASSETS="${CMAKE_CURRENT_SOURCE_DIR}/assets">)
emerald_add_shaders(Deadweight)
emerald_set_warnings(Deadweight)

# Copy assets beside the executable on every build so the game finds assets/phase0
# even when the working directory is not the source tree.
add_custom_target(DeadweightAssets ALL
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_CURRENT_SOURCE_DIR}/assets $<TARGET_FILE_DIR:Deadweight>/assets
    VERBATIM)
add_dependencies(Deadweight DeadweightAssets)

if(EMERALD_BUILD_TESTS)
    add_executable(DeadweightTests
        ${PROJECT_SOURCE_DIR}/tests/TestMain.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/InputMap.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/RunUi.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/ServiceUi.cpp
        tests/ArenaRegressionTests.cpp
        tests/AssetManifestTests.cpp
        tests/CombatTests.cpp
        tests/InputTests.cpp
        tests/InventoryTests.cpp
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
    target_include_directories(DeadweightTests PRIVATE ${PROJECT_SOURCE_DIR}/tests)
    target_compile_definitions(DeadweightTests PRIVATE
        DEADWEIGHT_ASSET_DIR="${CMAKE_CURRENT_SOURCE_DIR}/assets")
    target_link_libraries(DeadweightTests PRIVATE DeadweightCore)
    emerald_set_warnings(DeadweightTests)
    add_test(NAME DeadweightTests COMMAND DeadweightTests)
endif()
