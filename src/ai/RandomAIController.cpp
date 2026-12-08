#include "ai/RandomAIController.hpp"
#include <cmath>
#include "core/Config.hpp"
#include "game/Board.hpp"
#include "physics/FruitTypes.hpp"

namespace
{
    // Mismos limites que Board::clampCursor: pared +/- radio de la fruta en mano.
    float radiusOf(int tier)
    {
        if (tier < 0 || tier >= numTiers) return fruitTypes[0].radius;
        return fruitTypes[tier].radius;
    }
}

RandomAIController::RandomAIController(std::uint32_t seed) : rng_(seed), seed_(seed) {}

void RandomAIController::reset() {
    rng_.seed(seed_);
    hasTarget_ = false;
    dropCooldown_ = 0;
}

void RandomAIController::reseed(std::uint32_t seed) {
    seed_ = seed;
    reset();
}

void RandomAIController::pickTarget_(float minX, float maxX) {
    std::uniform_real_distribution<float> dist(minX, maxX);
    targetX_ = dist(rng_);
    hasTarget_ = true;
}

PlayerInput RandomAIController::update(const Board& board) {
    // Espejo de Board::update: la espera baja ANTES de decidir si se puede soltar.
    if (dropCooldown_ > 0) --dropCooldown_;

    const float r = radiusOf(board.heldTier());
    const float minX = cfg::leftWall + r;
    const float maxX = cfg::rightWall - r;

    if (!hasTarget_) pickTarget_(minX, maxX);
    if (targetX_ < minX) targetX_ = minX;   // por si cambio la fruta en mano
    if (targetX_ > maxX) targetX_ = maxX;

    const float diff = targetX_ - board.cursorX();
    if (std::fabs(diff) > cfg::cursorSpeed) {
        return PlayerInput{diff > 0.f ? 1 : -1, false};
    }

    // Llegue al destino: espero aqui hasta que el tablero permita soltar.
    if (dropCooldown_ > 0) return PlayerInput{0, false};

    hasTarget_ = false;                     // el proximo tick sortea otro
    dropCooldown_ = cfg::dropCooldown;
    return PlayerInput{0, true};
}