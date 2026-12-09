#pragma once
// Automatic pass/fail checks for each physics build step (see the physics build guide).
//   physics_sandbox --check step1   free fall
//   physics_sandbox --check step2   floor and walls, no bounce
//   physics_sandbox --check step4   fruit-fruit friction
//   physics_sandbox --check broadphase   sweep-and-prune + neighbour list: no missed pairs
//   physics_sandbox --check merges   same-tier merges, chain, growth, watermelon pair, ids after removal
//   physics_sandbox --check all     every step that has checks
// Each check prints PASS or FAIL with the measured numbers. Exit code 0 = all passed, 1 = a check failed.
// The scenes are built in code, so the checks never depend on files that someone may edit.

#include <string>

namespace checks
{
    int run(const std::string& which);
}
