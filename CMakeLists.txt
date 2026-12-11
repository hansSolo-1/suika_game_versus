cmake_minimum_required(VERSION 3.28)
project(SuikaVersus LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# FIX 5: single-config generators (Ninja/Makefiles) need a build type, or $<CONFIG> is empty
if(NOT CMAKE_CONFIGURATION_TYPES AND NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()

# Same output path for every generator: build/bin/Debug or build/bin/Release
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin/$<CONFIG>)

# --- Step 0.4: fully static build ---
# Static MSVC runtime (/MT, /MTd). Must be set BEFORE FetchContent.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

include(FetchContent)

set(SFML_BUILD_AUDIO         ON  CACHE BOOL "" FORCE)
set(SFML_BUILD_NETWORK       OFF CACHE BOOL "" FORCE)
set(BUILD_SHARED_LIBS        OFF CACHE BOOL "" FORCE)
set(SFML_USE_STATIC_STD_LIBS ON  CACHE BOOL "" FORCE)

FetchContent_Declare(SFML
    GIT_REPOSITORY https://github.com/SFML/SFML.git
    GIT_TAG        3.0.1
    GIT_SHALLOW    ON
    EXCLUDE_FROM_ALL
    SYSTEM
)
FetchContent_MakeAvailable(SFML)

set(PHYSICS_REAL
    src/physics/PhysicsWorld.cpp
)

set(GAME_SRC
    src/game/Board.cpp
    src/game/Game.cpp
    src/render/GameRenderer.cpp
    src/audio/Sonidos.cpp
    src/Menu/MainMenu.cpp
    src/input/KeyboardController.cpp
    src/ai/RandomAIController.cpp
    src/ai/AIController.cpp
    src/ai/Evaluator.cpp
    src/ai/Planner.cpp
)

function(common_setup target)
    target_include_directories(${target} PRIVATE ${CMAKE_SOURCE_DIR}/src)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /permissive-)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endfunction()

set(DEBUG_SRC
    src/debug/Scene.cpp
    src/debug/StateHash.cpp
    src/debug/DebugDraw.cpp
)

add_executable(suika src/main.cpp ${DEBUG_SRC} ${GAME_SRC} ${PHYSICS_REAL})
common_setup(suika)
target_link_libraries(suika PRIVATE SFML::Graphics SFML::Audio)

add_executable(physics_sandbox tests/physics_sandbox.cpp tests/PhysicsChecks.cpp ${PHYSICS_REAL} ${DEBUG_SRC})
common_setup(physics_sandbox)
target_link_libraries(physics_sandbox PRIVATE SFML::Graphics)

add_executable(evaluator_tests tests/evaluator_tests.cpp src/ai/Evaluator.cpp src/game/Board.cpp ${PHYSICS_REAL})
common_setup(evaluator_tests)

# AI weight trainer (headless, no SFML; not part of ctest). See claude/ai-training-plan.md
add_executable(trainer tools/trainer.cpp src/game/Board.cpp src/ai/AIController.cpp src/ai/Evaluator.cpp src/ai/Planner.cpp ${PHYSICS_REAL})
common_setup(trainer)

add_custom_target(copy_assets
    COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different
            ${CMAKE_SOURCE_DIR}/assets
            $<TARGET_FILE_DIR:suika>/assets
    COMMENT "Copying assets"
)
add_dependencies(suika copy_assets)
add_dependencies(physics_sandbox copy_assets)

set(BENCH_SRC tests/physics_bench.cpp ${PHYSICS_REAL} src/debug/Scene.cpp src/debug/StateHash.cpp)

add_executable(physics_bench ${BENCH_SRC})
common_setup(physics_bench)

add_executable(physics_bench_brute ${BENCH_SRC})
common_setup(physics_bench_brute)
target_compile_definitions(physics_bench_brute PRIVATE PHYSICS_BRUTE_FORCE)

add_dependencies(physics_bench copy_assets)
add_dependencies(physics_bench_brute copy_assets)

enable_testing()

add_test(NAME physics_determinism COMMAND physics_sandbox --headless
         WORKING_DIRECTORY $<TARGET_FILE_DIR:physics_sandbox>)

add_test(NAME physics_step1 COMMAND physics_sandbox --check step1
         WORKING_DIRECTORY $<TARGET_FILE_DIR:physics_sandbox>)

add_test(NAME physics_step2 COMMAND physics_sandbox --check step2
         WORKING_DIRECTORY $<TARGET_FILE_DIR:physics_sandbox>)

add_test(NAME physics_step4 COMMAND physics_sandbox --check step4
         WORKING_DIRECTORY $<TARGET_FILE_DIR:physics_sandbox>)

add_test(NAME physics_broadphase COMMAND physics_sandbox --check broadphase
         WORKING_DIRECTORY $<TARGET_FILE_DIR:physics_sandbox>)

add_test(NAME physics_merges COMMAND physics_sandbox --check merges
         WORKING_DIRECTORY $<TARGET_FILE_DIR:physics_sandbox>)

add_test(NAME physics_hash_determinism COMMAND physics_sandbox --headless --scene determinism --expect 0x37744fe974cf8c84
         WORKING_DIRECTORY $<TARGET_FILE_DIR:physics_sandbox>)

add_test(NAME physics_hash_bench COMMAND physics_sandbox --headless --scene bench --expect 0x3b2bffe22954f39f
         WORKING_DIRECTORY $<TARGET_FILE_DIR:physics_sandbox>)

add_test(NAME physics_hash_test3 COMMAND physics_sandbox --headless --scene test3 --expect 0x79388516d27d4171
         WORKING_DIRECTORY $<TARGET_FILE_DIR:physics_sandbox>)

add_test(NAME evaluator COMMAND evaluator_tests)