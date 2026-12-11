#pragma once
#include <SFML/Graphics.hpp>
#include <array>
#include <optional>
#include <string>
#include <vector>
#include "audio/Sonidos.hpp"

// Menu principal. run() devuelve que eligio el jugador:
// 0 = jugador vs jugador, 3 = salir, 4/5/6 = contra la CPU en facil/medio/dificil.
// En la pantalla principal tambien se eligen los minutos hasta la muerte subita (minutosMuerteSubita()).
class MainMenu {
private:
    static constexpr int numPaginas = 4;     // paginas de "Como jugar"

    sf::RenderWindow window_;
    sf::Font font_;
    sf::Texture fondo_;
    bool fontLoaded_ = false;
    bool fondoLoaded_ = false;

    // "Como jugar": una imagen por pagina
    std::array<sf::Texture, numPaginas> paginas_;
    std::array<bool, numPaginas> paginaCargada_{};
    int pagina_ = 0;

    // Sonido "pop" al pulsar un boton (si falta el archivo, el menu funciona igual pero sin sonido)
    Sonidos sonidos_;

    std::optional<sf::Cursor> cursorMano_;
    std::optional<sf::Cursor> cursorFlecha_;
    bool manoActiva_ = false;

    int screen_ = 0;               // 0 = principal, 1 = como jugar, 2 = dificultad
    int selected_ = 0;             // boton marcado en la pantalla principal
    int difficultySelected_ = 0;   // boton marcado en la pantalla de dificultad
    int guiaHover_ = -1;           // en "como jugar": boton bajo el raton (0 = atras, 1 = siguiente, 2 = volver)
    int resultado_ = 3;

    // Minutos de partida antes de la muerte subita (boton "< Muerte subita: N min >")
    static constexpr int minutosMinimo = 1;
    static constexpr int minutosMaximo = 15;
    static constexpr int botonMinutos = 3;      // indice del boton en la pantalla principal
    int minutosMuerteSubita_ = 5;

    void cambiarMinutos(int paso);

    void drawBackground();
    void drawButton(const std::string& texto, sf::FloatRect caja, bool activo, unsigned int tamano = 30);
    void drawButtons(const std::vector<std::string>& opciones, int seleccion);
    void drawTecla(const std::string& letra, const std::string& etiqueta, sf::FloatRect caja, bool activo);
    void draw();
    void drawGuia();
    void drawDifficulty();

    int numButtons() const;
    bool botonVisible(int i) const;
    int& seleccion();
    sf::FloatRect buttonRect(int i) const;
    int buttonAt(sf::Vector2f punto) const;
    void mover(int paso);
    void activar(int opcion);
    void cambiarPagina(int paso);
    void volver();
    void cerrarCon(int resultado);
    void sonarPop();
    void actualizarCursor(bool sobreBoton);

public:
    explicit MainMenu(int minutosMuerteSubita = 5);
    int run();
    int minutosMuerteSubita() const { return minutosMuerteSubita_; }
};
