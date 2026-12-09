#include "ai/RandomAIController.hpp"
#include <cmath>
#include "core/Config.hpp"
#include "game/Board.hpp"
RandomAIController::RandomAIController(std::uint32_t seed)
    : rng_(seed), seed_(seed) {
}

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
    if (dropCooldown_ > 0) {
        dropCooldown_--;
    }

    float minX = cfg::minCursor;
    float maxX = cfg::maxCursor;

    if (!hasTarget_) {
        pickTarget_(minX, maxX);
    }

    if (targetX_ < minX) {
        targetX_ = minX;
    }

    if (targetX_ > maxX) {
        targetX_ = maxX;
    }

    float diff = targetX_ - board.cursorX();

    if (std::fabs(diff) > cfg::cursorSpeed) {
        return PlayerInput{ diff > 0.f ? 1 : -1, false };
    }

    if (dropCooldown_ > 0) {
        return PlayerInput{ 0, false };
    }

    hasTarget_ = false;
    dropCooldown_ = cfg::dropCooldown;

    return PlayerInput{ 0, true };
}