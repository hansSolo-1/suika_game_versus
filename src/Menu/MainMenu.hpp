#pragma once
#include <SFML/Audio.hpp>
#include <SFML/Graphics.hpp>
#include <array>
#include <optional>
#include <string>
#include <vector>

// Menu principal. run() devuelve que eligio el jugador:
// 0 = jugador vs jugador, 3 = salir, 4/5/6 = contra la CPU en facil/medio/dificil.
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

    // Sonido "pop" al pulsar un boton (el buffer debe vivir tanto como el sonido)
    sf::SoundBuffer bufferPop_;
    std::optional<sf::Sound> pop_;

    std::optional<sf::Cursor> cursorMano_;
    std::optional<sf::Cursor> cursorFlecha_;
    bool manoActiva_ = false;

    int screen_ = 0;               // 0 = principal, 1 = como jugar, 2 = dificultad
    int selected_ = 0;             // boton marcado en la pantalla principal
    int difficultySelected_ = 0;   // boton marcado en la pantalla de dificultad
    int guiaHover_ = -1;           // en "como jugar": boton bajo el raton (0 = atras, 1 = siguiente, 2 = volver)
    int resultado_ = 3;

    void drawBackground();
    void drawButton(const std::string& texto, sf::FloatRect caja, bool activo);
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
    MainMenu();
    int run();
};
