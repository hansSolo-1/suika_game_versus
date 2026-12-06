#include "game/Board.hpp"
#include "core/Config.hpp"
#include "physics/FruitTypes.hpp"

namespace
{
    float radiusOf(int tier)
    {
        if (tier < 0 || tier >= numTiers)
            return fruitTypes[0].radius;

        return fruitTypes[tier].radius;
    }

    float clampCursor(float x, int tier)
    {
        float radius = radiusOf(tier);

        float minX = cfg::leftWall + radius;
        float maxX = cfg::rightWall - radius;

        if (x < minX)
            x = minX;

        if (x > maxX)
            x = maxX;

        return x;
    }
}

Board::Board(std::uint32_t seed)
    : rng_(seed)
{
    cursorX_ = cfg::boxWidth / 2.0f;

    heldTier_ = static_cast<int>(rng_() % 5);
    nextTier_ = static_cast<int>(rng_() % 5);

    score_ = 0;
    dropCooldown_ = 0;
    gameOverTimer_ = 0;
    settledTicks_ = 0;
    lost_ = false;
}

void Board::update(const PlayerInput& input)
{
    if (lost_)
        return;

    cursorX_ += input.move * cfg::cursorSpeed;

    cursorX_ = clampCursor(cursorX_, heldTier_);

    if (dropCooldown_ > 0)
        dropCooldown_--;

    if (input.drop && dropCooldown_ == 0)
    {
        float radius = radiusOf(heldTier_);

        heldId_ = world_.addFruit(
            heldTier_,
            { cursorX_, cfg::dropY + radius }
        );

        heldTier_ = nextTier_;

        nextTier_ = static_cast<int>(rng_() % 5);

        dropCooldown_ = cfg::dropCooldown;

        cursorX_ = clampCursor(cursorX_, heldTier_);
    }

    world_.step();

    for (const MergeEvent& event : world_.mergeEvents())
    {
        if (event.createdTier >= 0 &&
            event.createdTier < numTiers)
        {
            score_ += fruitTypes[event.createdTier].points;
        }
    }

    world_.clearEvents();

    bool danger = false;

    for (const Fruit& fruit : world_.fruits())
    {
        if (!fruit.alive)
            continue;

        if (fruit.age <= cfg::minFruitAgeForGameOver)
            continue;

        float top = fruit.pos.y - radiusOf(fruit.tier);

        if (top < cfg::dangerLineY)
        {
            danger = true;
            break;
        }
    }

    if (danger)
        gameOverTimer_++;
    else
        gameOverTimer_ = 0;

    if (gameOverTimer_ >= cfg::gameOverDelay)
        lost_ = true;
}

void Board::forceDrop(float x)
{
    static_cast<void>(x);
}

void Board::stepHeadless()
{
}

const bool Board::isSettled()
{
    return false;
}

int Board::heldFruitId()
{
    return heldId_;
}