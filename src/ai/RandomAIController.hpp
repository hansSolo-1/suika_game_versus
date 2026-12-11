#pragma once
#include <cstdint>
#include <random>
#include "input/Controller.hpp"

// CPU "tonta": elige una x al azar, se mueve hacia ella y suelta.
// Sirve para probar la interfaz Controller sin planificador ni evaluador.
// PlayerInput.move: -1 = izquierda, 0 = quieto, +1 = derecha (cfg::cursorSpeed por tick).
class RandomAIController : public Controller
{
private:
    std::mt19937 rng_;
    std::uint32_t seed_;
    float targetX_ = 0.f;
    bool hasTarget_ = false;
    int dropCooldown_ = 0;   // copia propia de la espera de Board (Board no la expone)

    void pickTarget_(float minX, float maxX, int tier);
public:
    explicit RandomAIController(std::uint32_t seed = 1);
    PlayerInput update(const Board& board) override;
    void reset() override;                  // mismo azar que al inicio
    void reseed(std::uint32_t seed);        // para partidas nuevas con otra semilla
};