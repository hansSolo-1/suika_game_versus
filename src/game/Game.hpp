#pragma once
#include <SFML/Graphics.hpp>
#include <memory>
#include <cstdint>
#include "game/Board.hpp"
#include "game/Opponent.hpp"
#include "input/Controller.hpp"

class Game {
private:
    sf::RenderWindow window_;
    sf::Font font_;

    std::uint32_t seed_ = 12345;

    Board board1_;
    Board board2_;

    std::unique_ptr<Controller> ctrl1_;
    std::unique_ptr<Controller> ctrl2_;

    enum class Estado {
        Countdown,
        Playing,
        Finishing,
        Finished
    };

    Estado estado_ = Estado::Countdown;

    int countdown_ = 0;
    int finishTimer_ = 0;
    int pauseSelected_ = 0;

    bool paused_ = false;
    bool escapeAnterior_ = false;
    bool rAnterior_ = false;
    bool fontLoaded_ = false;

    void tick();
    void draw();
    void drawBoard(const Board& board, int jugador);
    void drawPause();
    void restart();

    sf::View createView(int jugador);
    std::unique_ptr<Controller> makeController_(Opponent op);

public:
    Game(Opponent op = Opponent::Human);
    void run();
};