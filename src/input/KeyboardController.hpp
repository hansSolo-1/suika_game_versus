#pragma once

#include "input/Controller.hpp"
#include <SFML/Window/Keyboard.hpp>
#include <SFML/Window/WindowBase.hpp>

class KeyboardController : public Controller
{
private:
    const sf::WindowBase& window_;
    bool jugador1_;
    bool teclaAnterior_ = false;

public:
    KeyboardController(const sf::WindowBase& window, bool jugador1);

    PlayerInput update(const Board& board) override;

    void reset() override;
};