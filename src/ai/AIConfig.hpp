#pragma once
#include <array>
#include <cstddef>

#include "core/Config.hpp"

enum class Difficulty : std::size_t {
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
    int thinkingTicks;
    float opponentDelayFactor;
    int workers = 0;    // hilos del planner; 0 = automatico (hardware_concurrency - 1, tope cfg::maxPlannerThreads)
};

constexpr std::array<AIConfig, static_cast<std::size_t>(Difficulty::Count)> difficultyPresets{{
    {12, 1, 30, cfg::tickRate * 2, 20, 20, 1.f},
    {24, 1, 10, cfg::tickRate * 3 / 2, 5, 20, 0.9f},
    {40, 2, 0, cfg::tickRate * 1, 0, 45, 0.8f},
}};

constexpr const AIConfig& difficultyFor(Difficulty level){
    return difficultyPresets[static_cast<std::size_t>(level)];
}