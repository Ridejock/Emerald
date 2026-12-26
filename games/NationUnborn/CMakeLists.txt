# A Nation Unborn: M0.5 scaffolding. NationUnbornSim is a zero-SDL static library so
# headless tests can run without a window, GPU, SDL3, or Emerald::Emerald.

add_library(NationUnbornSim STATIC
    sim/src/Sim.cpp
)
target_include_directories(NationUnbornSim PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/sim/include)
target_compile_features(NationUnbornSim PUBLIC cxx_std_20)
emerald_set_warnings(NationUnbornSim)

if(EMERALD_BUILD_TESTS)
    add_executable(NationUnbornTests
        ${PROJECT_SOURCE_DIR}/tests/TestMain.cpp
        tests/SmokeTests.cpp
    )
    # Test.h / TestMain.cpp reuse Emerald's harness. They include header-only
    # Emerald/Math; this target still does not link Emerald::Emerald or SDL3.
    target_include_directories(NationUnbornTests PRIVATE
        ${PROJECT_SOURCE_DIR}/tests
        ${PROJECT_SOURCE_DIR}/include)
    target_link_libraries(NationUnbornTests PRIVATE NationUnbornSim)
    emerald_set_warnings(NationUnbornTests)
    add_test(NAME NationUnbornTests COMMAND NationUnbornTests)
endif()
