#pragma once
#include "game/Board.hpp"

struct EvaluatorWeights
{
    double wPoints = 1;
    double wJunk = 0.5;
    double wHeightPenalty = 0.6;
    double wFruitCount = 0.5;
    double wSameTierNear = 2;
    double wTierInversions = 3;
    double wBigNearCorner = 0.5;
    double wRoughness = 0.5;
};

class Evaluator
{
    public:
        // Rasgos puros (sin Board): se prueban con vectores de frutas armados a mano.
        float heightPenalty_(const std::vector<Fruit>& fruits) const;
        double evaluate(const Board& before, const Board& after, const EvaluatorWeights& w) const;
};