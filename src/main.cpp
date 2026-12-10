#include "game/Game.hpp"
#include "game/Board.hpp"
#include "ai/RandomAIController.hpp"
#include "core/Config.hpp"
#include <SFML/Graphics.hpp>
#include <SFML/Audio.hpp>
#include <iostream>
#include <string>
#include <vector>

void selfplay(int partidas) {
    for (int i = 0; i < partidas; i++) {
        unsigned int seed = 12345 + i;

        Board board1(seed);
        Board board2(seed);

        RandomAIController ai1(seed + 1);
        RandomAIController ai2(seed + 2);

        while (!board1.isLost() && !board2.isLost()) {
            PlayerInput input1 = ai1.update(board1);
            PlayerInput input2 = ai2.update(board2);

            board1.update(input1);
            board2.update(input2);

            std::vector<int> basura1 = board1.takeOutgoingGarbage();
            std::vector<int> basura2 = board2.takeOutgoingGarbage();

            for (int tier : basura1) {
                board2.receiveGarbage(tier);
            }

            for (int tier : basura2) {
                board1.receiveGarbage(tier);
            }
        }

        std::cout << "Partida " << i + 1 << " terminada\n";
    }
}

// ---------------------------------------------------------------- MENU DE INICIO

enum class OpcionMenu { IAvsJugador, UnoVsUno, Salir };

// Escribe un texto centrado horizontalmente en la ventana.
void escribir(sf::RenderWindow& ventana, const sf::Font& fuente, const std::string& mensaje,
              float y, unsigned int tamano, sf::Color color) {
    sf::Text texto(fuente, mensaje, tamano);
    texto.setFillColor(color);

    sf::FloatRect caja = texto.getLocalBounds();
    texto.setOrigin({ caja.size.x / 2.f, 0.f });
    texto.setPosition({ cfg::screenWidth / 2.f, y });

    ventana.draw(texto);
}

// Dibuja un boton (rectangulo) centrado; resaltado si es el elegido.
void dibujarBoton(sf::RenderWindow& ventana, float y, bool elegido) {
    sf::RectangleShape boton({ 500.f, 70.f });
    boton.setOrigin({ 250.f, 0.f });
    boton.setPosition({ cfg::screenWidth / 2.f, y });

    if (elegido) {
        boton.setFillColor(sf::Color(70, 110, 190));
        boton.setOutlineColor(sf::Color::White);
        boton.setOutlineThickness(3.f);
    }
    else {
        boton.setFillColor(sf::Color(55, 55, 70));
    }

    ventana.draw(boton);
}

// Muestra el menu y devuelve lo que eligio el jugador.
OpcionMenu mostrarMenu() {

    sf::RenderWindow ventana(
        sf::VideoMode({
            static_cast<unsigned int>(cfg::screenWidth),
            static_cast<unsigned int>(cfg::screenHeight)
            }),
        "Suika Versus"
    );
    ventana.setFramerateLimit(cfg::frameLimit);

    sf::Font fuente;
    bool hayFuente = fuente.openFromFile("assets/fonts/font.ttf");
    if (!hayFuente) {
        hayFuente = fuente.openFromFile("C:/Windows/Fonts/arial.ttf");
    }
    if (!hayFuente) {
        std::cout << "No se pudo cargar la fuente: el menu no tendra texto (usa 1 o 2)\n";
    }

    int seleccion = 0;   // 0 = IA vs jugador, 1 = 1 vs 1

    while (ventana.isOpen()) {
        while (auto evento = ventana.pollEvent()) {
            if (evento->is<sf::Event::Closed>()) {
                return OpcionMenu::Salir;
            }

            const auto* tecla = evento->getIf<sf::Event::KeyPressed>();
            if (tecla == nullptr) {
                continue;
            }

            if (tecla->code == sf::Keyboard::Key::Up) {
                seleccion = 0;
            }
            else if (tecla->code == sf::Keyboard::Key::Down) {
                seleccion = 1;
            }
            else if (tecla->code == sf::Keyboard::Key::Num1) {
                return OpcionMenu::IAvsJugador;
            }
            else if (tecla->code == sf::Keyboard::Key::Num2) {
                return OpcionMenu::UnoVsUno;
            }
            else if (tecla->code == sf::Keyboard::Key::Enter) {
                return seleccion == 0 ? OpcionMenu::IAvsJugador : OpcionMenu::UnoVsUno;
            }
            else if (tecla->code == sf::Keyboard::Key::Escape) {
                return OpcionMenu::Salir;
            }
        }

        ventana.clear(sf::Color(35, 35, 45));

        dibujarBoton(ventana, 280.f, seleccion == 0);
        dibujarBoton(ventana, 380.f, seleccion == 1);

        if (hayFuente) {
            escribir(ventana, fuente, "SUIKA VERSUS", 120.f, 64, sf::Color::White);
            escribir(ventana, fuente, "1 - Jugador vs IA", 295.f, 32, sf::Color::White);
            escribir(ventana, fuente, "2 - 1 vs 1", 395.f, 32, sf::Color::White);
            escribir(ventana, fuente, "Flechas arriba/abajo + Enter, o pulsa 1 / 2", 520.f, 22, sf::Color(180, 180, 190));
            escribir(ventana, fuente, "Jugador 1: A D S      Jugador 2: Flechas izq/der/abajo", 560.f, 22, sf::Color(180, 180, 190));
            escribir(ventana, fuente, "Esc: salir", 640.f, 20, sf::Color(130, 130, 140));
        }

        ventana.display();
    }

    return OpcionMenu::Salir;
}

int main(int argc, char* argv[])
{
    bool randomAI = false;

    
    if (argc == 3) {
        std::string opcion = argv[1];
        std::string modo = argv[2];

        if (opcion == "--ai" && modo == "random") {
            randomAI = true;
        }
        else if (opcion == "--selfplay") {
            int partidas = 0;

            try {
                size_t caracteres = 0;
                partidas = std::stoi(modo, &caracteres);

                if (caracteres != modo.size() || partidas <= 0) {
                    std::cout << "Cantidad de partidas no valida\n";
                    return 1;
                }
            }
            catch (...) {
                std::cout << "Cantidad de partidas no valida\n";
                return 1;
            }

            selfplay(partidas);
            return 0;
        }
        else {
            std::cout << "Opcion no reconocida\n";
            return 1;
        }
    }
    else if (argc != 1) {
        std::cout << "Argumentos incorrectos\n";
        return 1;
    }
    else {
        // Sin argumentos: se muestra el menu de inicio.
        OpcionMenu opcion = mostrarMenu();

        if (opcion == OpcionMenu::Salir) {
            return 0;
        }

        randomAI = (opcion == OpcionMenu::IAvsJugador);
    }

    Game juego(randomAI);
    juego.run();

    return 0;
}