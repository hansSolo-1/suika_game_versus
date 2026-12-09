#include "game/Board.hpp"
#include "core/Config.hpp"
#include "physics/FruitTypes.hpp"

namespace
{
    float clampCursor(float x)
    {
        if (x < cfg::minCursor)
        {
            x = cfg::minCursor;
        }

        if (x > cfg::maxCursor)
        {
            x = cfg::maxCursor;
        }

        return x;
    }
}

Board::Board(std::uint32_t seed)
    : rng_(seed)
{
    cursorX_ = cfg::boxWidth / 2.f;

    heldTier_ = static_cast<int>(
        rng_() % cfg::spawnableTiers
        );

    nextTier_ = static_cast<int>(
        rng_() % cfg::spawnableTiers
        );

    heldCount_ = 1;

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

    cursorX_ = clampCursor(cursorX_);

    if (dropCooldown_ > 0)
    {
        dropCooldown_--;
    }

    previousPositions_.clear();

    for (Fruit fruta : world_.fruits())
    {
        if (fruta.alive)
        {
            previousPositions_.push_back({
                fruta.id,
                fruta.pos
                });
        }
    }

    if (input.drop && dropCooldown_ == 0)
    {
        forceDrop(cursorX_);
    }

    world_.step();

    for (MergeEvent evento : world_.mergeEvents())
    {
        int tier = evento.createdTier - 1;

        if (tier >= 0 && tier < numTiers)
        {
            score_ += fruitTypes[tier].points;
        }
    }

    world_.clearEvents();

    bool peligro = false;
    bool quieto = true;

    int cantidadActual = 0;

    for (Fruit fruta : world_.fruits())
    {
        if (!fruta.alive)
        {
            continue;
        }

        cantidadActual++;

        if (fruta.touched)
        {
            float parteSuperior =
                fruta.pos.y - fruta.currentRadius;

            if (parteSuperior < cfg::dangerLineY)
            {
                peligro = true;
            }
        }

        bool encontrada = false;

        for (auto anterior : previousPositions_)
        {
            if (anterior.first == fruta.id)
            {
                encontrada = true;

                float diferenciaX =
                    fruta.pos.x - anterior.second.x;

                float diferenciaY =
                    fruta.pos.y - anterior.second.y;

                float movimiento =
                    diferenciaX * diferenciaX +
                    diferenciaY * diferenciaY;

                float limite =
                    cfg::settleEpsilon *
                    cfg::settleEpsilon;

                if (movimiento > limite)
                {
                    quieto = false;
                }

                break;
            }
        }

        if (!encontrada)
        {
            quieto = false;
        }
    }

    if (previousPositions_.size() !=
        static_cast<std::size_t>(cantidadActual))
    {
        quieto = false;
    }

    if (peligro)
    {
        gameOverTimer_++;
    }
    else
    {
        gameOverTimer_ = 0;
    }

    if (peligro &&
        gameOverTimer_ >= cfg::gameOverDelay)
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
}

void Board::forceDrop(float x)
{
    if (lost_)
    {
        return;
    }

    cursorX_ = clampCursor(x);

    world_.addFruit(
        heldTier_,
        { cursorX_, cfg::dropY },
        { cursorX_, cfg::dropY }
    );

    heldTier_ = nextTier_;

    nextTier_ = static_cast<int>(
        rng_() % cfg::spawnableTiers
        );

    heldCount_++;

    dropCooldown_ = cfg::dropCooldown;

    settledTicks_ = 0;
}

void Board::stepHeadless()
{
    PlayerInput input = { 0, false };

    update(input);
}

bool Board::isSettled(int ticks) const
{
    return settledTicks_ >= ticks;
}

int Board::insertFallingFruit(
    int tier,
    Vec2 pos,
    Vec2 prevPos,
    int age
)
{
    if (tier < 0 || tier >= numTiers)
    {
        return -1;
    }

    int id = world_.addFruit(
        tier,
        pos,
        prevPos,
        false,
        age
    );

    settledTicks_ = 0;

    return id;
}