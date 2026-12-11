#pragma once
#include "game/Board.hpp"
#include <utility>

struct EvaluatorWeights
{
    double wPoints = 1;
    double wJunk = 0.5;
    double wHeightPenalty = 0.6;
    double wDanger = 0.015;
    double wFruitCount = 5;
    double wMergeTierNear = 2;
    double wTierInversions = 3;
    double wBigNearCorner = 0.05;
};

class Evaluator
{   
    friend struct EvaluatorTestAccess;
private:
    int fruitCount_ (const std::vector<Fruit>& fruits) const;
    double danger_ (const std::vector<Fruit>& fruits) const;
    std::pair<double, int> anchorX_(const std::vector<Fruit>& fruits) const;
    double vShape_(const std::vector<Fruit>& fruits, const double cornerX, const int bigTier, const EvaluatorWeights& w) const;
    double distanceCorner(const double x, const double cornerX, const double y) const;
    double evaluateFruits_(const std::vector<Fruit>& before, const std::vector<Fruit>& after, int scoreDelta, int junkFruit, const EvaluatorWeights& w) const;

public:
    double evaluate(const Board& before, const Board& after, const EvaluatorWeights& w) const;
    double heightPenalty(const std::vector<Fruit>& fruits) const;
};
