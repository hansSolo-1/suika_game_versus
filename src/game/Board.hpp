#pragma once
#include <cstdint>
#include <random>
#include <vector>
#include <utility>
#include "core/PlayerInput.hpp"
#include "physics/PhysicsWorld.hpp"

class Board {
private:
    PhysicsWorld world_;
    std::mt19937 rng_;
    std::mt19937 garbageRng_;

    float cursorX_ = 0.f;
    int heldTier_ = 0;
    int nextTier_ = 0;
    int heldCount_ = 0;
    int score_ = 0;
    int dropCooldown_ = 0;
    int gameOverTimer_ = 0;
    int settledTicks_ = 0;
    bool lost_ = false;

    std::vector<std::pair<int, Vec2>> previousPositions_;
    std::vector<int> outgoingGarbage_;
    std::vector<int> incomingGarbage_;

public:
    explicit Board(std::uint32_t seed);
    void update(const PlayerInput& input);

    bool isLost() const { return lost_; }
    const std::vector<Fruit>& fruits() const { return world_.fruits(); }
    int nextWorldId() const { return world_.nextId(); }
    float cursorX() const { return cursorX_; }
    int heldTier() const { return heldTier_; }
    int nextTier() const { return nextTier_; }
    int heldFruitId() const { return heldCount_; }
    int score() const { return score_; }
    int gameOverTimer() const { return gameOverTimer_; }
    int junkFruit() const;

    void forceDrop(float x);
    void stepHeadless();
    bool isSettled(int ticks) const;
    int insertFallingFruit(int tier, Vec2 pos, Vec2 prevPos, int age);
    std::vector<int> takeOutgoingGarbage();
    void receiveGarbage(int tier);
};