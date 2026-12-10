#pragma once
#include <array>
#include <cstddef>

#include "core/Config.hpp"

enum class Difficulty : std::size_t
{
    Easy,
    Medium,
    Hard,
    Count,
};

struct AIConfig
{
    int candidates;
    int depth;
    int noiseX;
    int delayReactionTicks;
    int randomMove;
};

constexpr std::array<AIConfig, static_cast<std::size_t>(Difficulty::Count)> difficultyPresets{{
    {12, 1, 30, cfg::tickRate * 8 / 10, 20},
    {24, 1, 10, cfg::tickRate * 4 / 10, 5},
    {40, 2, 0, cfg::tickRate * 15 / 100, 0},
}};

constexpr const AIConfig& difficultyFor(Difficulty level)
{
    return difficultyPresets[static_cast<std::size_t>(level)];
}