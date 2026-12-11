#include "Menu/MainMenu.hpp"
#include <string>

using namespace std;
using namespace sf;

MainMenu::MainMenu()
    :window_(VideoMode({ 800, 600 }), "Suika Versus") {

    fontLoaded_ = font_.openFromFile("C:/Windows/Fonts/arial.ttf");
    window_.setFramerateLimit(60);
}

void MainMenu::drawBackground() {
    window_.clear(Color(247, 229, 159));

    RectangleShape fondoSuperior({ 800.f, 260.f });
    fondoSuperior.setFillColor(Color(198, 143, 83));
    window_.draw(fondoSuperior);

    RectangleShape franja({ 800.f, 70.f });
    franja.setPosition({ 0.f, 220.f });
    franja.setFillColor(Color(175, 112, 44));
    window_.draw(franja);

    RectangleShape linea({ 800.f, 8.f });
    linea.setPosition({ 0.f, 290.f });
    linea.setFillColor(Color(235, 189, 113));
    window_.draw(linea);

    RectangleShape suelo({ 800.f, 302.f });
    suelo.setPosition({ 0.f, 298.f });
    suelo.setFillColor(Color(250, 236, 173));
    window_.draw(suelo);

    for (int fila = 0; fila < 4; fila++) {
        for (int columna = 0; columna < 10; columna++) {
            RectangleShape cuadro({ 80.f, 76.f });

            cuadro.setPosition({
                columna * 80.f,
                298.f + fila * 76.f
                });

            if ((fila + columna) % 2 == 0) {
                cuadro.setFillColor(Color(243, 222, 152));
            }
            else {
                cuadro.setFillColor(Color(255, 242, 181));
            }

            window_.draw(cuadro);
        }
    }

    for (int i = 0; i < 5; i++) {
        RectangleShape lineaVertical({ 12.f, 302.f });

        lineaVertical.setPosition({
            i * 200.f + 70.f,
            298.f
            });

        lineaVertical.setFillColor(Color(234, 194, 120, 65));

        window_.draw(lineaVertical);
    }
}

void MainMenu::draw() {
    drawBackground();

    if (fontLoaded_) {
        Text titulo(font_, "SUIKA VERSUS", 55);

        titulo.setFillColor(Color(255, 193, 45));
        titulo.setOutlineColor(Color(100, 49, 18));
        titulo.setOutlineThickness(3.f);

        auto medida = titulo.getLocalBounds();

        titulo.setPosition({
            (800.f - medida.size.x) / 2.f - medida.position.x,
            65.f
            });

        window_.draw(titulo);

        string opciones[] = {
            "JUGADOR VS JUGADOR",
            "JUGADOR VS CPU",
            "CONTROLES",
            "SALIR"
        };

        for (int i = 0; i < 4; i++) {
            Text texto(font_, opciones[i], 28);

            texto.setFillColor(Color::White);
            texto.setOutlineColor(Color(90, 50, 27));
            texto.setOutlineThickness(2.f);

            if (i == selected_) {
                texto.setFillColor(Color(255, 220, 45));
            }

            auto tamaño = texto.getLocalBounds();

            texto.setPosition({
                (800.f - tamaño.size.x) / 2.f - tamaño.position.x,
                250.f + i * 75.f
                });

            window_.draw(texto);
        }
    }

    window_.display();
}

void MainMenu::drawControls() {
    drawBackground();

    if (fontLoaded_) {
        Text titulo(font_, "CONTROLES", 45);

        titulo.setFillColor(Color(255, 193, 45));
        titulo.setOutlineColor(Color(100, 49, 18));
        titulo.setOutlineThickness(3.f);

        auto medida = titulo.getLocalBounds();

        titulo.setPosition({
            (800.f - medida.size.x) / 2.f - medida.position.x,
            45.f
            });

        window_.draw(titulo);

        string instrucciones[] = {
            "JUGADOR 1",
            "A / D : Mover fruta",
            "S : Soltar fruta",
            "",
            "JUGADOR 2",
            "Flechas izquierda / derecha : Mover",
            "Flecha abajo : Soltar fruta",
            "",
            "ESC : Pausar partida",
            "",
            "ENTER o ESC : Volver al menu"
        };

        for (int i = 0; i < 11; i++) {
            Text texto(font_, instrucciones[i], 23);

            texto.setPosition({
                105.f,
                145.f + i * 35.f
                });

            texto.setFillColor(Color::White);
            texto.setOutlineColor(Color(90, 50, 27));
            texto.setOutlineThickness(1.5f);

            if (i == 0 || i == 4) {
                texto.setFillColor(Color(255, 220, 45));
            }

            window_.draw(texto);
        }
    }

    window_.display();
}

void MainMenu::drawDifficulty() {
    drawBackground();

    if (fontLoaded_) {
        Text titulo(font_, "JUGADOR VS CPU", 45);

        titulo.setFillColor(Color(255, 193, 45));
        titulo.setOutlineColor(Color(100, 49, 18));
        titulo.setOutlineThickness(3.f);

        auto medida = titulo.getLocalBounds();

        titulo.setPosition({
            (800.f - medida.size.x) / 2.f - medida.position.x,
            65.f
            });

        window_.draw(titulo);

        string dificultades[] = {
            "FACIL",
            "MEDIO",
            "DIFICIL",
            "VOLVER"
        };

        for (int i = 0; i < 4; i++) {
            Text texto(font_, dificultades[i], 30);

            texto.setFillColor(Color::White);
            texto.setOutlineColor(Color(90, 50, 27));
            texto.setOutlineThickness(2.f);

            if (i == difficultySelected_) {
                texto.setFillColor(Color(255, 220, 45));
            }

            auto tamaño = texto.getLocalBounds();

            texto.setPosition({
                (800.f - tamaño.size.x) / 2.f - tamaño.position.x,
                245.f + i * 75.f
                });

            window_.draw(texto);
        }
    }

    window_.display();
}

int MainMenu::run() {
    while (window_.isOpen()) {
        while (auto event = window_.pollEvent()) {
            if (event->is<Event::Closed>()) {
                window_.close();
                return 3;
            }

            if (auto* tecla = event->getIf<Event::KeyPressed>()) {
                if (screen_ == 1) {
                    if (tecla->code == Keyboard::Key::Escape ||
                        tecla->code == Keyboard::Key::Enter) {
                        screen_ = 0;
                    }

                    continue;
                }

                if (screen_ == 2) {
                    if (tecla->code == Keyboard::Key::Up) {
                        difficultySelected_--;

                        if (difficultySelected_ < 0) {
                            difficultySelected_ = 3;
                        }
                    }

                    if (tecla->code == Keyboard::Key::Down) {
                        difficultySelected_++;

                        if (difficultySelected_ > 3) {
                            difficultySelected_ = 0;
                        }
                    }

                    if (tecla->code == Keyboard::Key::Escape) {
                        screen_ = 0;
                    }

                    if (tecla->code == Keyboard::Key::Enter) {
                        if (difficultySelected_ == 3) {
                            screen_ = 0;
                        }
                        else {
                            window_.close();
                            return difficultySelected_ + 4;
                        }
                    }

                    continue;
                }

                if (tecla->code == Keyboard::Key::Up) {
                    selected_--;

                    if (selected_ < 0) {
                        selected_ = 3;
                    }
                }

                if (tecla->code == Keyboard::Key::Down) {
                    selected_++;

                    if (selected_ > 3) {
                        selected_ = 0;
                    }
                }

                if (tecla->code == Keyboard::Key::Enter) {
                    if (selected_ == 0) {
                        window_.close();
                        return 0;
                    }

                    if (selected_ == 1) {
                        screen_ = 2;
                        difficultySelected_ = 0;
                    }

                    if (selected_ == 2) {
                        screen_ = 1;
                    }

                    if (selected_ == 3) {
                        window_.close();
                        return 3;
                    }
                }
            }
        }

        if (screen_ == 0) {
            draw();
        }
        else if (screen_ == 1) {
            drawControls();
        }
        else if (screen_ == 2) {
            drawDifficulty();
        }
    }

    return 3;
}