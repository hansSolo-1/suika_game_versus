#pragma once
// Determinism hash: one 64-bit number that summarizes the exact state of a PhysicsWorld.
// Two runs of the same scene must give the same number. If they don't, something
// non-deterministic got into the simulation (clock, unordered container, random fallback,
// uninitialized field, fast-math...).
//
// It feeds the exact bits of every float (no rounding) into FNV-1a 64-bit, fruit by fruit,
// in container order. No SFML here: it runs headless.

#include <cstdint>
#include "physics/PhysicsWorld.hpp"

namespace debug
{
    std::uint64_t hashWorld(const PhysicsWorld& world);
}
