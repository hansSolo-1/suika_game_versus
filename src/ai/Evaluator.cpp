#include "ai/Evaluator.hpp"
#include <algorithm>
#include <cmath>
#include "core/Config.hpp"

namespace
{
    // Una fruta "cuenta" si esta viva (no fusionada) y ya toco algo (no esta cayendo).
    bool inPile(const Fruit& f) { return f.alive && f.touched; }

    // Dos frutas "se tocan" si la distancia entre centros es casi la suma de radios.
    constexpr float kTouchMargin = 6.f;
    bool touching(const Fruit& a, const Fruit& b)
    {
        const float dx = a.pos.x - b.pos.x;
        const float dy = a.pos.y - b.pos.y;
        const float reach = a.currentRadius + b.currentRadius + kTouchMargin;
        return dx * dx + dy * dy <= reach * reach;
    }

    constexpr int   kBigTier = 5;          // desde la manzana se considera "grande"
    constexpr float kCornerReach = 60.f;   // a mas de esto de pared/suelo ya no cuenta como esquina
    constexpr int   kColumns = 10;         // columnas para medir la rugosidad

    // Escalas para que cada rasgo quede alrededor de 0..1 y los pesos sean comparables.
    // Son los numeros que hay que ajustar el jueves "mirando partidas".
    constexpr double kPointsScale = 10.0;
    constexpr double kCountScale  = 30.0;
    constexpr double kPairScale   = 5.0;
    constexpr double kCornerScale = 3.0;
    constexpr double kRoughScale  = 2.0 * cfg::boxHeight;
}

// ---------------------------------------------------------------- rasgos

float Evaluator::heightPenalty_(const std::vector<Fruit>& fruits) const
{
    float maxHeight = cfg::floorY;
    for (const Fruit& f : fruits)
    {
        if (inPile(f) && f.pos.y - f.currentRadius < maxHeight)
            maxHeight = f.pos.y - f.currentRadius;
    }
    return cfg::floorY - maxHeight;
}

int Evaluator::fruitCount_(const std::vector<Fruit>& fruits) const
{
    int n = 0;
    for (const Fruit& f : fruits)
        if (inPile(f)) ++n;
    return n;
}

int Evaluator::sameTierNear_(const std::vector<Fruit>& fruits) const
{
    int pairs = 0;
    for (std::size_t i = 0; i < fruits.size(); ++i)
    {
        if (!inPile(fruits[i])) continue;
        for (std::size_t j = i + 1; j < fruits.size(); ++j)
        {
            if (!inPile(fruits[j])) continue;
            if (fruits[i].tier == fruits[j].tier && touching(fruits[i], fruits[j]))
                ++pairs;
        }
    }
    return pairs;
}

int Evaluator::tierInversions_(const std::vector<Fruit>& fruits) const
{
    int inversions = 0;
    for (std::size_t i = 0; i < fruits.size(); ++i)
    {
        if (!inPile(fruits[i])) continue;
        for (std::size_t j = 0; j < fruits.size(); ++j)
        {
            if (i == j || !inPile(fruits[j])) continue;
            const Fruit& up = fruits[i];     // candidata a estar encima
            const Fruit& down = fruits[j];   // candidata a estar debajo
            const float dy = down.pos.y - up.pos.y;            // y crece hacia abajo
            const float dx = std::fabs(down.pos.x - up.pos.x);
            const bool onTop = dy > dx;                        // mas "arriba" que "al lado"
            if (onTop && up.tier > down.tier && touching(up, down))
                ++inversions;
        }
    }
    return inversions;
}

double Evaluator::bigNearCorner_(const std::vector<Fruit>& fruits) const
{
    double total = 0.0;
    for (const Fruit& f : fruits)
    {
        if (!inPile(f) || f.tier < kBigTier) continue;
        const float wallGap  = std::min(f.pos.x - f.currentRadius - cfg::leftWall,
                                        cfg::rightWall - (f.pos.x + f.currentRadius));
        const float floorGap = cfg::floorY - (f.pos.y + f.currentRadius);
        const double cx = std::max(0.0, 1.0 - std::max(0.f, wallGap)  / kCornerReach);
        const double cy = std::max(0.0, 1.0 - std::max(0.f, floorGap) / kCornerReach);
        total += cx * cy;                    // 1 = pegada a la esquina, 0 = lejos
    }
    return total;
}

double Evaluator::roughness_(const std::vector<Fruit>& fruits) const
{
    const double width = (cfg::rightWall - cfg::leftWall) / kColumns;   // 40 unidades
    double heights[kColumns] = {};                                       // todas empiezan vacias

    for (const Fruit& f : fruits)
    {
        if (!inPile(f)) continue;
        const double height = cfg::floorY - (f.pos.y - f.currentRadius);  // altura del borde superior
        const double left   = f.pos.x - f.currentRadius;
        const double right  = f.pos.x + f.currentRadius;
        for (int c = 0; c < kColumns; ++c)
        {
            const double start = cfg::leftWall + c * width;
            const double end   = cfg::leftWall + (c + 1) * width;
            if (right > start && left < end && height > heights[c])
                heights[c] = height;
        }
    }

    double sum = 0.0;
    for (int c = 0; c + 1 < kColumns; ++c)
        sum += std::fabs(heights[c] - heights[c + 1]);
    return sum;
}

// ---------------------------------------------------------------- nota

double Evaluator::evaluateFruits(const std::vector<Fruit>& fruits, int pointsGained, const EvaluatorWeights& w) const
{
    // wJunk: la basura que llega del rival entra como fruta normal y Fruit no tiene
    // ningun campo que la distinga, asi que por ahora no se puede medir. Queda sin usar.
    const double points    = pointsGained / kPointsScale;
    const double height    = heightPenalty_(fruits) / cfg::boxHeight;
    const double count     = fruitCount_(fruits) / kCountScale;
    const double sameTier  = sameTierNear_(fruits) / kPairScale;
    const double inversion = tierInversions_(fruits) / kPairScale;
    const double corner    = bigNearCorner_(fruits) / kCornerScale;
    const double rough     = roughness_(fruits) / kRoughScale;

    return  w.wPoints        * points
          + w.wSameTierNear  * sameTier
          + w.wBigNearCorner * corner
          - w.wHeightPenalty * height
          - w.wFruitCount    * count
          - w.wTierInversions * inversion
          - w.wRoughness     * rough;
}

double Evaluator::evaluate(const Board& before, const Board& after, const EvaluatorWeights& w) const
{
    return evaluateFruits(after.fruits(), after.score() - before.score(), w);
}