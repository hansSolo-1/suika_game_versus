#pragma once
#include <vector>
#include "game/Board.hpp"

struct EvaluatorWeights
{
    double wPoints = 1;
    double wJunk = 0.5;           // todavia sin usar: la basura no tiene como medirse (ver Evaluator.cpp)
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
    // ---- Rasgos: funciones puras sobre las frutas, sin Board. Se prueban con vectores armados a mano. ----
    float  heightPenalty_(const std::vector<Fruit>& fruits) const;   // altura de la pila (unidades)
    int    fruitCount_(const std::vector<Fruit>& fruits) const;      // frutas en la pila
    int    sameTierNear_(const std::vector<Fruit>& fruits) const;    // parejas del mismo tier que se tocan
    int    tierInversions_(const std::vector<Fruit>& fruits) const;  // fruta grande encima de una mas chica
    double bigNearCorner_(const std::vector<Fruit>& fruits) const;   // frutas grandes pegadas a una esquina de abajo
    double roughness_(const std::vector<Fruit>& fruits) const;       // irregularidad de la superficie (unidades)

    // Nota final a partir de las frutas y los puntos ganados. Sin Board, por eso se puede probar sola.
    double evaluateFruits(const std::vector<Fruit>& fruits, int pointsGained, const EvaluatorWeights& w) const;

    // Nota de una jugada: compara el tablero de antes con el de despues. Mas alto = mejor.
    double evaluate(const Board& before, const Board& after, const EvaluatorWeights& w) const;
};