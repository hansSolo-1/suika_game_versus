#pragma once
#include <SFML/Audio.hpp>
#include <array>
#include <optional>

// Efectos de sonido del juego y de los menus
enum class Efecto {
    Soltar,      // se suelta una fruta
    Fusion,      // dos frutas se juntan
    Combo,       // un combo manda fruta al rival
    Victoria,    // fin de partida: gana el jugador 1 (o 1 vs 1)
    Perder,      // fin de partida: la CPU le gana al jugador 1
    Pop,         // boton pulsado en un menu
    Cantidad     // no es un efecto: cuantos hay
};

// Carga y reproduce los efectos de sonido y la musica de fondo.
// Si falta un archivo, ese sonido simplemente no suena (el juego sigue igual).
class Sonidos {
private:
    static constexpr int numEfectos = static_cast<int>(Efecto::Cantidad);

    // El buffer debe vivir tanto como el sonido que lo usa: por eso los dos son miembros
    std::array<sf::SoundBuffer, numEfectos> buffers_;
    std::array<std::optional<sf::Sound>, numEfectos> efectos_;

    sf::Music musica_;
    bool musicaCargada_ = false;

public:
    Sonidos();

    // Los sonidos apuntan a los buffers de este objeto: no se puede copiar ni mover
    Sonidos(const Sonidos&) = delete;
    Sonidos& operator=(const Sonidos&) = delete;

    void reproducir(Efecto efecto);

    // Musica de fondo (en bucle)
    void iniciarMusica();             // la abre la primera vez y empieza desde el principio
    void pausarMusica(bool pausada);  // pausa o reanuda donde estaba
    void pararMusica();
};
