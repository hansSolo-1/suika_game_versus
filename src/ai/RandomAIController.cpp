#include "ai/RandomAIController.hpp"
#include <cmath>
#include "core/Config.hpp"
#include "game/Board.hpp"

RandomAIController::RandomAIController(std::uint32_t seed) : rng_(seed), seed_(seed) {}

void RandomAIController::reset() {
    rng_.seed(seed_);
    hasTarget_ = false;
}

void RandomAIController::pickTarget_() {
    std::uniform_real_distribution<float> dist(cfg::minCursor, cfg::maxCursor);
    targetX_ = dist(rng_);
    hasTarget_ = true;
}

PlayerInput RandomAIController::update(const Board& board) {
    if (!hasTarget_) pickTarget_();

    const float diff = targetX_ - board.cursorX();
    // Llegó (a menos de un paso): suelta y elige otro destino.
    if (std::fabs(diff) <= cfg::cursorSpeed) {
        hasTarget_ = false;
        return PlayerInput{0, true};
    }
    return PlayerInput{diff > 0.f ? 1 : -1, false};
}