#include "input/Controller.hpp"
#include "ai/AIController.hpp"
#include "ai/Planner.hpp"
#include "core/Config.hpp"
#include "physics/FruitTypes.hpp"


PlayerInput AIController::launch_(const Board& board){
    reactionCount_--;
    if(reactionCount_ == 0) {
        future_ = std::async(std::launch::async, [board, planner = p_, level = level_, w = w_] {return planner.plan(board, level, w); });
        thinkingCount_ = level_.thinkingTicks;
        state_ = State::Thinking;
    }
    if(board.heldFruitId() == fruitPlanId_) return {0, false};
    fruitPlanId_ = board.heldFruitId();
    
    int size = static_cast<int>(opponentReactionTime_.size()), opponentTicks = 0;
    if(size >= cfg::lastOpponentTimeDrops){
        for(int i = size - 1; i >= 0 && i >= size - cfg::lastOpponentTimeDrops; i--){
            opponentTicks += opponentReactionTime_[i];
        }
        opponentTicks /= cfg::lastOpponentTimeDrops;
        reactionCount_ = std::max(level_.delayReactionTicks, int(opponentTicks * level_.opponentDelayFactor - level_.thinkingTicks));
    }else{
        reactionCount_ = level_.delayReactionTicks;
    }
    
    return {0, false};
}

PlayerInput AIController::thinking_(const Board& board){
    thinkingCount_--;
    if(thinkingCount_ > 0) return {0, false};
    x_ = future_.get();
    int random = int(rng_() % 100);
    if(random < level_.randomMove) x_ = (cfg::minCursor + rng_() % int(cfg::maxCursor - cfg::minCursor));
    x_ += static_cast<float>(int(rng_() % (2 * level_.noiseX + 1)) - level_.noiseX);
    if(x_ > cfg::rightWall - fruitTypes[board.heldTier()].radius) x_ = cfg::rightWall - fruitTypes[board.heldTier()].radius - 1;
    if(x_ < cfg::leftWall + fruitTypes[board.heldTier()].radius) x_ = cfg::leftWall + fruitTypes[board.heldTier()].radius + 1;
    state_ = State::Moving;
    return {0, false};
}

PlayerInput AIController::move_(const float cursorX){
    float diff = x_ - cursorX;
    if(diff > cfg::cursorSpeed) return {1, false};
    if(diff < -cfg::cursorSpeed) return {-1, false};
    state_ = State::Dropping;
    return {0, true};
}

PlayerInput AIController::dropping_(const Board& board){
    if(board.heldFruitId() == fruitPlanId_)  return {0, true};
    state_ = State::Launch;
    return update(board);
}

void AIController::reset(){
    future_ = {};
    fruitPlanId_ = -1;
    opponentReactionTime_.clear();
    opponentLastId_ = -1;
    opponentTick_ = 0;
    reactionCount_ = 0;
    state_ = State::Launch;
}

PlayerInput AIController::update(const Board& board){
    if(board.isLost()) return {0, false};
    if(opponent_){
        if(opponent_->heldFruitId() != opponentLastId_){
            if (opponentLastId_ != -1) opponentReactionTime_.push_back(opponentTick_);
            opponentLastId_ = opponent_->heldFruitId();
            opponentTick_ = 0;
        }else{
            opponentTick_++;
        }
    }
    
    switch (state_)
    {
    case State::Launch:
        return launch_(board);
    case State::Thinking:
        return thinking_(board);
    case State::Moving:
        return move_(board.cursorX());
    case State::Dropping:
        return dropping_(board);
    }
    return {0, false};
}