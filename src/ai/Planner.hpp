#pragma once
#include "game/Board.hpp"
#include "ai/Evaluator.hpp"
#include "ai/AIConfig.hpp"
class Planner
{
private:
    /* data */
public:
    float plan(const Board& board, const AIConfig& level, const EvaluatorWeights& w);
};
