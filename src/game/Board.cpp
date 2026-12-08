#include "game/Board.hpp"
#include "core/Config.hpp"
#include "physics/FruitTypes.hpp"

namespace
{
    float radiusOf(int tier)
    {
        if (tier < 0 || tier >= numTiers)
        {
            return fruitTypes[0].radius;
        }

        return fruitTypes[tier].radius;
    }

    float clampCursor(float x, int tier)
    {
        float radio = radiusOf(tier);

        float minimo = cfg::leftWall + radio;
        float maximo = cfg::rightWall - radio;

        if (x < minimo)
        {
            x = minimo;
        }

        if (x > maximo)
        {
            x = maximo;
        }

        return x;
    }
}

Board::Board(std::uint32_t seed)
    : rng_(seed)
{
    cursorX_ = cfg::boxWidth / 2.f;

    heldTier_ = static_cast<int>(rng_() % cfg::spawnableTiers);
    nextTier_ = static_cast<int>(rng_() % cfg::spawnableTiers);

    heldId_ = 0;
    score_ = 0;
    dropCooldown_ = 0;
    gameOverTimer_ = 0;
    settledTicks_ = 0;
    lost_ = false;
}

void Board::update(const PlayerInput& input)
{
    if (lost_)
    {
        return;
    }

    cursorX_ += input.move * cfg::cursorSpeed;

    cursorX_ = clampCursor(cursorX_, heldTier_);

    if (dropCooldown_ > 0)
    {
        dropCooldown_--;
    }

    if (input.drop && dropCooldown_ == 0)
    {
        float radio = radiusOf(heldTier_);

        heldId_ = world_.addFruit(
            heldTier_,
            { cursorX_, cfg::dropY + radio }
        );

        heldTier_ = nextTier_;

        nextTier_ = static_cast<int>(
            rng_() % cfg::spawnableTiers
            );

        dropCooldown_ = cfg::dropCooldown;

        cursorX_ = clampCursor(cursorX_, heldTier_);

        settledTicks_ = 0;
    }

    world_.step();

    for (const MergeEvent& evento : world_.mergeEvents())
    {
        if (evento.createdTier >= 0 &&
            evento.createdTier < numTiers)
        {
            score_ += fruitTypes[evento.createdTier].points;
        }
    }

    world_.clearEvents();

    bool peligro = false;
    bool quieto = true;

    for (const Fruit& fruta : world_.fruits())
    {
        if (!fruta.alive)
        {
            continue;
        }

        if (fruta.age > cfg::minFruitAgeForGameOver)
        {
            float parteSuperior =
                fruta.pos.y - radiusOf(fruta.tier);

            if (parteSuperior < cfg::dangerLineY)
            {
                peligro = true;
            }
        }

        float diferenciaX =
            fruta.pos.x - fruta.prevPos.x;

        float diferenciaY =
            fruta.pos.y - fruta.prevPos.y;

        float movimiento =
            diferenciaX * diferenciaX +
            diferenciaY * diferenciaY;

        float limite =
            cfg::settleEpsilon * cfg::settleEpsilon;

        if (movimiento > limite)
        {
            quieto = false;
        }
    }

    if (peligro)
    {
        gameOverTimer_++;
    }
    else
    {
        gameOverTimer_ = 0;
    }

    if (gameOverTimer_ >= cfg::gameOverDelay)
    {
        lost_ = true;
    }

    if (quieto)
    {
        settledTicks_++;
    }
    else
    {
        settledTicks_ = 0;
    }

    if (settledTicks_ > cfg::settleTicks)
    {
        settledTicks_ = cfg::settleTicks;
    }
}

void Board::forceDrop(float x)
{
    if (lost_)
    {
        return;
    }

    cursorX_ = clampCursor(x, heldTier_);

    float radio = radiusOf(heldTier_);

    heldId_ = world_.addFruit(
        heldTier_,
        { cursorX_, cfg::dropY + radio }
    );

    heldTier_ = nextTier_;

    nextTier_ = static_cast<int>(
        rng_() % cfg::spawnableTiers
        );

    cursorX_ = clampCursor(cursorX_, heldTier_);

    dropCooldown_ = cfg::dropCooldown;

    settledTicks_ = 0;
}

void Board::stepHeadless()
{
    PlayerInput input = { 0, false };

    update(input);
}

const bool Board::isSettled()
{
    return settledTicks_ >= cfg::settleTicks;
}

int Board::heldFruitId()
{
    return heldId_;
}
