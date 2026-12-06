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

set(SFML_BUILD_AUDIO         OFF CACHE BOOL "" FORCE)  # turn ON when sound is added (1-8 Dec)
set(SFML_BUILD_NETWORK       OFF CACHE BOOL "" FORCE)
set(BUILD_SHARED_LIBS        OFF CACHE BOOL "" FORCE)  # SFML as static libs
set(SFML_USE_STATIC_STD_LIBS ON  CACHE BOOL "" FORCE)  # SFML uses /MT too

FetchContent_Declare(SFML
    GIT_REPOSITORY https://github.com/SFML/SFML.git
    GIT_TAG        3.0.1
    GIT_SHALLOW    ON
    EXCLUDE_FROM_ALL
    SYSTEM
)
FetchContent_MakeAvailable(SFML)

option(USE_FAKE_PHYSICS "Compile PhysicsWorldFake.cpp instead of PhysicsWorld.cpp" ON)

# FIX 1: only files that exist. Add SpatialGrid.cpp when it is created.
set(PHYSICS_REAL
    src/physics/PhysicsWorld.cpp
    # src/physics/SpatialGrid.cpp
)
set(PHYSICS_FAKE
    src/physics/PhysicsWorldFake.cpp
)
# FIX 6: uncomment each line when its .cpp exists (a missing file breaks configure)
set(GAME_SRC
    # src/game/Board.cpp
    # src/game/Game.cpp
    # src/input/KeyboardController.cpp
    # src/render/BoardRenderer.cpp
    # src/ai/RandomAIController.cpp
    # src/ai/Evaluator.cpp
)

function(common_setup target)
    target_include_directories(${target} PRIVATE ${CMAKE_SOURCE_DIR}/src)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /permissive-)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endfunction()

# ---- 1. the game ----  (FIX 2: name)
# Debug tools (scene loader, determinism hash, debug drawing). Scene + hash have no SFML.
set(DEBUG_SRC
    src/debug/Scene.cpp
    src/debug/StateHash.cpp
    src/debug/DebugDraw.cpp
)

add_executable(suika src/main.cpp ${DEBUG_SRC} ${GAME_SRC})
if(USE_FAKE_PHYSICS)
    target_sources(suika PRIVATE ${PHYSICS_FAKE})
    message(STATUS "Physics: FAKE")
else()
    target_sources(suika PRIVATE ${PHYSICS_REAL})
    message(STATUS "Physics: REAL")
endif()
common_setup(suika)
target_link_libraries(suika PRIVATE SFML::Graphics)

# ---- 2. physics sandbox: always real physics ----
add_executable(physics_sandbox tests/physics_sandbox.cpp tests/PhysicsChecks.cpp ${PHYSICS_REAL} ${DEBUG_SRC})
common_setup(physics_sandbox)
target_link_libraries(physics_sandbox PRIVATE SFML::Graphics)

# ---- 3. evaluator tests: no window, no physics ----  (FIX 2: names/paths)
add_executable(evaluator_tests tests/evaluator_tests.cpp src/ai/Evaluator.cpp)
common_setup(evaluator_tests)

# ---- Step 0.5: copy assets/ next to the game ----  (FIX 3: one copy only)
add_custom_target(copy_assets
    COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different
            ${CMAKE_SOURCE_DIR}/assets
            $<TARGET_FILE_DIR:suika>/assets
    COMMENT "Copying assets"
)
add_dependencies(suika copy_assets)   # FIX 4: runs even when CLion builds only suika
add_dependencies(physics_sandbox copy_assets)   # sandbox runs from the same folder and reads assets/scenes

# ---- physics bench: brute force vs sweep-and-prune + neighbour list (no SFML) ----
# Same source twice; the _brute one compiles PhysicsWorld.cpp with PHYSICS_BRUTE_FORCE defined.
# Run both from build/bin/Release and compare the tables (the final hashes must be identical).
set(BENCH_SRC tests/physics_bench.cpp ${PHYSICS_REAL} src/debug/Scene.cpp src/debug/StateHash.cpp)
add_executable(physics_bench ${BENCH_SRC})
common_setup(physics_bench)
add_executable(physics_bench_brute ${BENCH_SRC})
common_setup(physics_bench_brute)
target_compile_definitions(physics_bench_brute PRIVATE PHYSICS_BRUTE_FORCE)
add_dependencies(physics_bench copy_assets)
add_dependencies(physics_bench_brute copy_assets)

# ---- ctest ----
enable_testing()
# Runs from the exe folder so assets/scenes/ is found. Add --expect <hash> once you have a baseline.
add_test(NAME physics_determinism COMMAND physics_sandbox --headless
         WORKING_DIRECTORY $<TARGET_FILE_DIR:physics_sandbox>)
# One test per physics build step (tests/PhysicsChecks.cpp). Add a line when a step gets checks.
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
# Broad-phase regression: these hashes come from the BRUTE-FORCE contact loop (6 Dec 2026, with merges).
# Sweep-and-prune + neighbour list must give exactly the same bits. If you change the physics on
# purpose (collisionCorrection, friction, merges...), re-record them from the brute-force build:
#   physics_bench_brute determinism bench test3      (Release, from build/bin/Release)
# and paste the "final hash" column here. Then check that these tests pass again.
add_test(NAME physics_hash_determinism COMMAND physics_sandbox --headless --scene determinism --expect 0x374a1bc104ef12fc
         WORKING_DIRECTORY $<TARGET_FILE_DIR:physics_sandbox>)
add_test(NAME physics_hash_bench COMMAND physics_sandbox --headless --scene bench --expect 0x646e83ff73b67481
         WORKING_DIRECTORY $<TARGET_FILE_DIR:physics_sandbox>)
add_test(NAME physics_hash_test3 COMMAND physics_sandbox --headless --scene test3 --expect 0x5a4403d291d40a19
         WORKING_DIRECTORY $<TARGET_FILE_DIR:physics_sandbox>)
add_test(NAME evaluator           COMMAND evaluator_tests)