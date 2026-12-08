#pragma once
#include <cstdint>
#include <random>
#include "input/Controller.hpp"

// CPU "tonto": elige una x al azar, se mueve hacia ella y suelta.
// Sirve para probar la interfaz Controller sin planificador ni evaluador.
// PlayerInput.move: -1 = izquierda, 0 = quieto, +1 = derecha (se mueve cfg::cursorSpeed por tick).
class RandomAIController : public Controller
{
private:
    std::mt19937 rng_;
    std::uint32_t seed_;
    float targetX_ = 0.f;
    bool hasTarget_ = false;

    void pickTarget_();
public:
    explicit RandomAIController(std::uint32_t seed = 1);
    PlayerInput update(const Board& board) override;
    void reset() override;
};