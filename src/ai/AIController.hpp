#pragma once
#include "input/Controller.hpp"
#include "game/Board.hpp"
#include "ai/Planner.hpp"
#include "ai/Evaluator.hpp"
#include "core/PlayerInput.hpp"
#include <future>
#include <vector>
#include <chrono>

class AIController : public Controller
{
private:
    enum class State { Launch, Thinking, Moving, Dropping};
    State state_ = State::Launch;
    AIConfig level_;
    EvaluatorWeights w_;
    std::mt19937 rng_;
    Planner p_ = Planner();
    std::future<float> future_;
    int fruitPlanId_ = -1;
    float x_ = 0.f;
    int reactionCount_ = 0;
    int thinkingCount_ = 0;
    std::vector<int> opponentReactionTime_;
    const Board* opponent_;
    int opponentTick_ = 0;
    int opponentLastId_ = -1;

    PlayerInput thinking_(const Board& board);
    PlayerInput move_(const float cursorX);
    PlayerInput launch_(const Board& board);
    PlayerInput dropping_(const Board& board);
public:
    AIController(const Board* opponent, const AIConfig& level, const EvaluatorWeights& w, unsigned seed) : opponent_(opponent), level_(level), w_(w), rng_(seed){}

    PlayerInput update(const Board& board) override;
    void reset();
};

