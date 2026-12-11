#pragma once
#include <SFML/Graphics.hpp>
#include <memory>
#include <cstdint>
#include "game/Board.hpp"
#include "game/Opponent.hpp"
#include "input/Controller.hpp"
#include "audio/Sonidos.hpp"
#include "render/GameRenderer.hpp"

// Una partida: los dos tableros, los controles, el estado (cuenta regresiva, jugando, fin), la pausa
// y el bucle principal. Lo que se ve lo dibuja GameRenderer y lo que se oye lo reproduce Sonidos.
class Game {
private:
    sf::RenderWindow window_;
    GameRenderer renderer_;       // despues de window_: el renderer dibuja en esa ventana
    Sonidos sonidos_;

    std::uint32_t seed_ = 12345;

    Board board1_;
    Board board2_;

    std::unique_ptr<Controller> ctrl1_;
    std::unique_ptr<Controller> ctrl2_;
    bool contraIA_ = false;            // true si el jugador 2 es una IA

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
    VistaPartida vista() const;
    void elegirPausa();
    void setPausa(bool activa);
    void teclaPulsada(sf::Keyboard::Key codigo);
    void restart();
    std::unique_ptr<Controller> makeController_(Opponent op);

public:
    Game(Opponent op = Opponent::Human);
    void run();
};
