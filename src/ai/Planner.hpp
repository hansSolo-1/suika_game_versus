#pragma once
#include "game/Board.hpp"
#include "ai/Evaluator.hpp"
#include "ai/AIConfig.hpp"

#include <vector>
#include <utility>

struct Depth1
{
    std::vector<float> xs;
    std::vector<std::pair<double, int>> scores;
    std::vector<Board> afterBoards;
};


class Planner
{
private:
    Evaluator evaluator_;
    std::vector<float> candidates_(const Board& board, const int nCandidates) const;
    bool reachable_(const std::vector<Fruit>& fruits, const size_t i, const float x, const float radius, const float overlapJ, const float overlapI) const;
    double simulate_(const Board& before, Board& start, const EvaluatorWeights& w, const int tickFrom = 0) const;
    bool touch_(const std::vector<Fruit>& fruits, Vec2 fruit, float radius) const;
    Depth1 depth1_(const Board& root, const Board& reference, const AIConfig& level, const EvaluatorWeights& w, const int workers) const;
    std::pair<float, double> best_(const float cursorX, const std::vector<float>& xs, const std::vector<std::pair<double, int>>& scores) const;

public:
    float plan(const Board& board, const AIConfig& level, const EvaluatorWeights& w) const;
};
