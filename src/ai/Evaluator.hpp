#pragma once
#include <vector>
#include "physics/Fruit.hpp"

struct EvalWeights
{
    double height = 1.0;
    double count = 1.0;
    double roughness = 1.0;
    double inversions = 1.0;
    double sameTierNear = 1.0;
};

// Características: cada una mide una cosa del tablero.
double heightPenalty(const std::vector<Fruit>& fruits);
int fruitCount(const std::vector<Fruit>& fruits);
double roughness(const std::vector<Fruit>& fruits);
int tierInversions(const std::vector<Fruit>& fruits);
int sameTierNear(const std::vector<Fruit>& fruits);

// La nota final: suma ponderada de todo lo anterior.
double evaluate(const std::vector<Fruit>& fruits, int scoreGained, const EvalWeights& w);