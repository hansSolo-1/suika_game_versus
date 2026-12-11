#pragma once
#include <SFML/Graphics.hpp>
#include <memory>
#include <cstdint>
#include <random>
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

    // Semilla de la partida: se elige al azar al crear el juego y en cada revancha. El tablero 1 usa
    // seed_ y el tablero 2 una semilla distinta (semillaJugador2), asi cada jugador tiene su propia
    // secuencia de frutas. A partir de la semilla todo es determinista.
    static constexpr std::uint32_t mezclaSemillaJugador2_ = 0x6C8E9CF5;   // distinta de la que usa Board (0x9E3779B9)
    std::uint32_t seed_ = std::random_device{}();
    static std::uint32_t semillaJugador2(std::uint32_t seed) { return seed ^ mezclaSemillaJugador2_; }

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

    // Caida forzada: si un jugador no suelta su fruta en "limiteSoltar_" ticks, se suelta sola
    // (en la posicion del cursor). El limite depende del rival y es el mismo para los dos jugadores.
    static constexpr int ticksSoltarFacil_ = 12 * 60;      // 720 ticks = 12 s
    static constexpr int ticksSoltarMedio_ = 9 * 60;       // 540 ticks = 9 s (tambien 1 vs 1 y Random)
    static constexpr int ticksSoltarDificil_ = 5 * 60;     // 300 ticks = 5 s
    static constexpr int ticksAvisoSoltar_ = 3 * 60;       // 180 ticks: los ultimos 3 s se muestra 3, 2, 1
    int limiteSoltar_ = ticksSoltarMedio_;
    int sinSoltar1_ = 0;                                   // ticks desde que cambio heldFruitId
    int sinSoltar2_ = 0;
    int ultimaFruta1_ = 0;                                 // ultimo heldFruitId visto
    int ultimaFruta2_ = 0;

    // Muerte subita: reloj de la partida en ticks (empieza despues del 3-2-1 y se para con la pausa).
    // A los N min (se elige en el menu, 5 por defecto) empieza la muerte subita: cada pocos segundos
    // (segun el rival, ver intervaloBasura_) cae UNA fruta basura en cada tablero.
    static constexpr int minutosMuerteSubitaPorDefecto = 5;
    static constexpr int ticksPorMinuto_ = 60 * 60;                 // 3600 ticks = 1 min
    int ticksMuerteSubita_ = 5 * ticksPorMinuto_;                   // 18000 ticks con 5 min
    int ticksFinPrimerMinuto_ = 6 * ticksPorMinuto_;                // primer minuto de muerte subita: tier 2-5

    // Cada cuanto cae una fruta basura en muerte subita, segun el rival (mismo para los dos jugadores)
    static constexpr int intervaloBasuraFacil_ = 7 * 60;            // 420 ticks = 7 s
    static constexpr int intervaloBasuraMedio_ = 5 * 60;            // 300 ticks = 5 s (tambien 1 vs 1 y Random)
    static constexpr int intervaloBasuraDificil_ = 3 * 60;          // 180 ticks = 3 s
    int intervaloBasura_ = intervaloBasuraMedio_;

    // Cada jugador tiene su propio generador para el tier de la basura (tiers distintos en cada tablero),
    // sembrado a partir de seed_ (distinta en cada partida).
    static constexpr std::uint32_t mezclaSemillaBasura1_ = 0x5D5D;
    static constexpr std::uint32_t mezclaSemillaBasura2_ = 0xA2A2B3B3;
    std::uint32_t semillaBasura_ = 0;
    int relojPartida_ = 0;
    int ticksDesdeBasura_ = 0;
    std::mt19937 rngBasura1_;
    std::mt19937 rngBasura2_;

    static int limiteSoltarPara(Opponent op);
    static int intervaloBasuraPara(Opponent op);
    void nuevaSemillaBasura();
    int tierBasura(std::mt19937& rng) const;
    int segundosParaSoltar(int sinSoltar) const;

    void tick();
    void draw();
    VistaPartida vista() const;
    void elegirPausa();
    void setPausa(bool activa);
    void teclaPulsada(sf::Keyboard::Key codigo);
    void restart();
    std::unique_ptr<Controller> makeController_(Opponent op);

public:
    Game(Opponent op = Opponent::Human, int minutosMuerteSubita = minutosMuerteSubitaPorDefecto);
    void run();
};
