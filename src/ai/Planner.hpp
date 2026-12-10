#pragma once
#include "game/Board.hpp"
#include "ai/Evaluator.hpp"
#include "ai/AIConfig.hpp"

#include <vector>

class Planner
{
private:
    Evaluator e_;
    std::vector<float> candidates_(const Board& board, const int nCandidates) const;
    bool reachable_(const std::vector<Fruit>& fruits, const size_t i, const float x, const float radius, const float overlapJ, const float overlapI) const;
    double simulate_(const Board& before, Board& start, const EvaluatorWeights& w, const int tickFrom = 0) const;
    bool touch_(const std::vector<Fruit>& fruits, Vec2 fruit, float radius) const;
public:
    float plan(const Board& board, const AIConfig& level, const EvaluatorWeights& w) const;
};
