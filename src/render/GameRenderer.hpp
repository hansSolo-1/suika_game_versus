#pragma once
#include <SFML/Graphics.hpp>
#include <array>
#include <string>
#include "game/Board.hpp"
#include "physics/FruitTypes.hpp"

// Lo que hay que mostrar de la partida en un momento dado. Game lo arma en cada cuadro y el
// renderer solo lo lee: el renderer no cambia nada del juego.
struct VistaPartida {
    enum class Fase {
        Countdown,     // cuenta regresiva 3, 2, 1
        Jugando,
        Final          // pantalla de fin de partida
    };

    const Board& tablero1;
    const Board& tablero2;
    bool contraIA = false;           // el jugador 2 se llama "CPU"

    Fase fase = Fase::Jugando;
    int numeroCuenta = 3;            // numero de la cuenta regresiva (solo en Fase::Countdown)
    bool pausa = false;
    int opcionPausa = 0;             // boton marcado en el menu de pausa

    // "+N" de los ultimos puntos ganados: cuanto, y ticks desde que se gano (indice 0 = jugador 1)
    std::array<int, 2> ganancia{};
    std::array<int, 2> edadGanancia{};
    int duracionGanancia = 1;        // ticks que se muestra el "+N"

    // Aviso de combo: ticks desde el ultimo combo de cada jugador
    std::array<int, 2> edadCombo{};
    int duracionCombo = 1;           // ticks que dura el aviso

    // Caida forzada: segundos que faltan (3, 2, 1) para que la fruta caiga sola; 0 = no se muestra
    std::array<int, 2> segundosSoltar{};

    // Reloj de la partida (ticks desde el final del 3-2-1) y si ya empezo la muerte subita
    int ticksPartida = 0;
    bool muerteSubita = false;
};

// Dibuja la partida: fondo, cajas con frutas, puntos, siguiente fruta, combos, pausa y pantalla final.
// Todo se dibuja en una pantalla "logica" de 1280x720 (cfg::screenWidth x cfg::screenHeight).
class GameRenderer {
private:
    sf::RenderWindow& window_;

    sf::Font font_;
    bool fontLoaded_ = false;

    sf::Texture fondo_;
    bool fondoCargado_ = false;

    std::array<sf::Texture, numTiers> texturasFrutas_;
    std::array<bool, numTiers> frutaCargada_{};

    void drawBoard(const VistaPartida& vista, int jugador);
    void drawFruta(int tier, sf::Vector2f centro, float radio, float angulo, const sf::RenderStates& estado);
    void drawCentro(const VistaPartida& vista);
    void drawCombo(int jugador, int edad, int duracion);
    void drawAvisoSoltar(int jugador, int segundos);
    void drawReloj(const VistaPartida& vista);
    void drawPausa(int opcionMarcada);
    void drawBotonPausa(const sf::String& texto, sf::FloatRect caja, bool activo);
    void drawFinal(const VistaPartida& vista);
    void escribirCentrado(const std::string& mensaje, float y, unsigned int tamano, sf::Color color, float centroX = -1.f);

public:
    explicit GameRenderer(sf::RenderWindow& window);

    // Dibuja un cuadro completo (no llama a display: eso lo hace Game)
    void dibujar(const VistaPartida& vista);

    // Que boton del menu de pausa hay debajo de un punto (en la pantalla logica); -1 si ninguno.
    // Esta aqui porque el renderer es quien decide donde van los botones.
    static int botonPausaEn(sf::Vector2f punto);

    static constexpr int numOpcionesPausa = 3;   // Continuar, Reiniciar, Menu principal
};
