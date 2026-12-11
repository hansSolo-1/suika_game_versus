#pragma once
#include <SFML/Graphics.hpp>
#include <memory>
#include <string>
#include <cstdint>
#include "game/Board.hpp"
#include "input/Controller.hpp"
#include <SFML/Audio.hpp>
#include "game/Opponent.hpp"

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

    bool paused_ = false;
    int opcionPausa_ = 0;              // 0 = Continuar, 1 = Reiniciar, 2 = Menu principal (cierra la partida y vuelve al menu)
    bool escapeAnterior_ = false;
    bool rAnterior_ = false;
    bool fontLoaded_ = false;

    // Puntos ganados que se muestran como "+N" un momento (uno por jugador)
    static constexpr int ticksGanancia_ = 72;      // 72 ticks = 1,2 s a 60 ticks por segundo
    int ganancia1_ = 0;
    int ganancia2_ = 0;
    int edadGanancia1_ = ticksGanancia_;           // ticks desde que se gano; >= ticksGanancia_ = ya no se muestra
    int edadGanancia2_ = ticksGanancia_;

    // Aviso de combo: cuantos ticks pasaron desde el ultimo combo de cada jugador
    static constexpr int ticksCombo_ = 90;         // 90 ticks = 1,5 s
    int comboEdad1_ = ticksCombo_;
    int comboEdad2_ = ticksCombo_;

    void tick();
    void draw();
    void drawBoard(const Board& board, int jugador);
    void drawPausa();
    void drawSiguiente(const Board& board, int jugador, float y);
    void drawCombo(int jugador, int edad);
    void drawFinal();
    void escribirCentrado(const std::string& mensaje, float y, unsigned int tamano, sf::Color color, float centroX = -1.f);
    void setPausa(bool activa);
    void teclaPulsada(sf::Keyboard::Key codigo);
    void restart();
    sf::View createView(int jugador);
    std::unique_ptr<Controller> makeController_(Opponent op);
    sf::Music musica;
    bool musicaCargada_ = false;

    // Efectos de sonido (el buffer debe vivir tanto como el sonido, por eso son miembros)
    sf::SoundBuffer bufferSoltar_;
    sf::SoundBuffer bufferFusion_;
    sf::SoundBuffer bufferFin_;
    std::unique_ptr<sf::Sound> sonidoSoltar_;
    std::unique_ptr<sf::Sound> sonidoFusion_;
    std::unique_ptr<sf::Sound> sonidoFin_;
    sf::SoundBuffer bufferCombo_;
    std::unique_ptr<sf::Sound> sonidoCombo_;
    sf::SoundBuffer bufferVictoria_;
    std::unique_ptr<sf::Sound> sonidoVictoria_;
    bool contraIA_ = false;            // true si el jugador 2 es una IA

    void cargarSonidos();
    void sonar(const std::unique_ptr<sf::Sound>& sonido);

public:
    Game(Opponent op = Opponent::Human);
    void run();
};