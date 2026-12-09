#include "input/KeyboardController.hpp"
KeyboardController::KeyboardController(
    const sf::WindowBase& window,
    bool jugador1
)
    : window_(window),
    jugador1_(jugador1)
{
}

PlayerInput KeyboardController::update(
    const Board& board
)
{
    static_cast<void>(board);

    PlayerInput input = { 0, false };

    if (!window_.hasFocus())
    {
        teclaAnterior_ = false;

        return input;
    }

    bool izquierda = false;
    bool derecha = false;
    bool soltar = false;

    if (jugador1_)
    {
        izquierda = sf::Keyboard::isKeyPressed(
            sf::Keyboard::Scan::A
        );

        derecha = sf::Keyboard::isKeyPressed(
            sf::Keyboard::Scan::D
        );

        soltar = sf::Keyboard::isKeyPressed(
            sf::Keyboard::Scan::S
        );
    }
    else
    {
        izquierda = sf::Keyboard::isKeyPressed(
            sf::Keyboard::Scan::Left
        );

        derecha = sf::Keyboard::isKeyPressed(
            sf::Keyboard::Scan::Right
        );

        soltar = sf::Keyboard::isKeyPressed(
            sf::Keyboard::Scan::Down
        );
    }

    if (izquierda && !derecha)
    {
        input.move = -1;
    }
    else if (derecha && !izquierda)
    {
        input.move = 1;
    }

    if (soltar && !teclaAnterior_)
    {
        input.drop = true;
    }

    teclaAnterior_ = soltar;

    return input;
}

void KeyboardController::reset()
{
    teclaAnterior_ = false;
}