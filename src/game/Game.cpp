#include "game/Game.hpp"
#include "input/KeyboardController.hpp"
#include "ai/RandomAIController.hpp"
#include "ai/AIController.hpp"
#include "ai/AIConfig.hpp"
#include "ai/Evaluator.hpp"
#include "core/Config.hpp"
#include "physics/FruitTypes.hpp"
#include <string>
#include <vector>

using namespace std;
using namespace sf;

Game::Game(Opponent op)
    :window_(
        VideoMode({
            static_cast<unsigned int>(cfg::screenWidth),
            static_cast<unsigned int>(cfg::screenHeight)
            }),
        "Suika Versus",
        Style::Default
    ),
    board1_(seed_),
    board2_(seed_) {

    window_.setFramerateLimit(cfg::frameLimit);

    fontLoaded_ = font_.openFromFile("assets/fonts/font.ttf");

    if (!fontLoaded_) {
        fontLoaded_ = font_.openFromFile("C:/Windows/Fonts/arial.ttf");
    }

    ctrl1_ = make_unique<KeyboardController>(window_, true);
    ctrl2_ = makeController_(op);
}

unique_ptr<Controller> Game::makeController_(Opponent op) {
    switch (op) {
    case Opponent::Human:
        return make_unique<KeyboardController>(window_, false);

    case Opponent::Easy:
        return make_unique<AIController>(
            difficultyFor(Difficulty::Easy),
            EvaluatorWeights{},
            seed_ + 2
        );

    case Opponent::Medium:
        return make_unique<AIController>(
            difficultyFor(Difficulty::Medium),
            EvaluatorWeights{},
            seed_ + 2
        );

    case Opponent::Hard:
        return make_unique<AIController>(
            difficultyFor(Difficulty::Hard),
            EvaluatorWeights{},
            seed_ + 2
        );

    case Opponent::Random:
        return make_unique<RandomAIController>(seed_ + 1);

    default:
        return make_unique<KeyboardController>(window_, false);
    }
}

void Game::restart() {
    seed_++;

    board1_ = Board(seed_);
    board2_ = Board(seed_);

    ctrl1_->reset();
    ctrl2_->reset();

    countdown_ = 0;
    finishTimer_ = 0;
    pauseSelected_ = 0;

    paused_ = false;
    escapeAnterior_ = false;
    rAnterior_ = false;

    estado_ = Estado::Countdown;
}

void Game::tick() {
    bool escape = false;
    bool r = false;

    if (window_.hasFocus()) {
        escape = Keyboard::isKeyPressed(Keyboard::Scan::Escape);
        r = Keyboard::isKeyPressed(Keyboard::Scan::R);
    }

    if (escape && !escapeAnterior_ && estado_ == Estado::Playing) {
        paused_ = !paused_;

        if (paused_) {
            pauseSelected_ = 0;
        }
    }

    escapeAnterior_ = escape;

    if (estado_ == Estado::Finished) {
        if (r && !rAnterior_) {
            restart();
        }

        rAnterior_ = r;
        return;
    }

    rAnterior_ = r;

    if (estado_ == Estado::Finishing) {
        finishTimer_++;

        if (finishTimer_ >= cfg::gameOverScreenDelay) {
            estado_ = Estado::Finished;
        }

        return;
    }

    if (paused_) {
        return;
    }

    if (estado_ == Estado::Countdown) {
        if (!window_.hasFocus()) {
            return;
        }

        countdown_++;

        if (countdown_ >= 3 * cfg::tickRate) {
            estado_ = Estado::Playing;
        }

        return;
    }

    PlayerInput input1 = ctrl1_->update(board1_);
    PlayerInput input2 = ctrl2_->update(board2_);

    board1_.update(input1);
    board2_.update(input2);

    vector<int> basura1 = board1_.takeOutgoingGarbage();
    vector<int> basura2 = board2_.takeOutgoingGarbage();

    for (int tier : basura1) {
        board2_.receiveGarbage(tier);
    }

    for (int tier : basura2) {
        board1_.receiveGarbage(tier);
    }

    if (board1_.isLost() || board2_.isLost()) {
        finishTimer_ = 0;
        estado_ = Estado::Finishing;
    }
}

View Game::createView(int jugador) {
    View view(
        FloatRect(
            { -80.f, -35.f },
            { cfg::boxViewWidth, cfg::boxViewHeight }
        )
    );

    float ancho = static_cast<float>(window_.getSize().x);
    float alto = static_cast<float>(window_.getSize().y);
    float mitad = ancho / 2.f;

    float proporcion = cfg::boxViewWidth / cfg::boxViewHeight;
    float proporcionActual = mitad / alto;

    float x = 0.f;
    float y = 0.f;
    float w = 0.5f;
    float h = 1.f;

    if (proporcionActual > proporcion) {
        w = (alto * proporcion) / ancho;
        x = (mitad / ancho - w) / 2.f;
    }
    else {
        h = (mitad / proporcion) / alto;
        y = (1.f - h) / 2.f;
    }

    if (jugador == 2) {
        x += 0.5f;
    }

    view.setViewport(
        FloatRect(
            { x, y },
            { w, h }
        )
    );

    return view;
}

void Game::drawBoard(const Board& board, int jugador) {
    window_.setView(createView(jugador));

    RectangleShape caja({ cfg::boxWidth, cfg::boxHeight });
    caja.setPosition({ 0.f, 0.f });
    caja.setFillColor(Color(35, 35, 45));
    caja.setOutlineThickness(3.f);
    caja.setOutlineColor(Color::White);
    window_.draw(caja);

    RectangleShape linea({ cfg::boxWidth, 2.f });
    linea.setPosition({ 0.f, cfg::dangerLineY });
    linea.setFillColor(Color::Red);
    window_.draw(linea);

    for (Fruit fruta : board.fruits()) {
        if (!fruta.alive) {
            continue;
        }

        if (fruta.tier < 0 || fruta.tier >= numTiers) {
            continue;
        }

        FruitType tipo = fruitTypes[fruta.tier];
        float radio = fruta.currentRadius;

        CircleShape circulo(radio);
        circulo.setOrigin({ radio, radio });
        circulo.setPosition({ fruta.pos.x, fruta.pos.y });
        circulo.setFillColor(Color(tipo.r, tipo.g, tipo.b));
        circulo.setOutlineThickness(1.f);
        circulo.setOutlineColor(Color::Black);

        window_.draw(circulo);
    }

    int tier = board.heldTier();

    if (tier >= 0 && tier < numTiers && !board.isLost()) {
        float radio = fruitTypes[tier].radius;

        CircleShape frutaActual(radio);
        frutaActual.setOrigin({ radio, radio });
        frutaActual.setPosition({ board.cursorX(), cfg::dropY });

        frutaActual.setFillColor(
            Color(
                fruitTypes[tier].r,
                fruitTypes[tier].g,
                fruitTypes[tier].b,
                180
            )
        );

        window_.draw(frutaActual);
    }

    if (fontLoaded_) {
        string mensaje = "Jugador " + to_string(jugador) +
            "   Puntos: " + to_string(board.score());

        Text texto(font_, mensaje, 18);
        texto.setFillColor(Color::White);
        texto.setPosition({ 0.f, -30.f });

        window_.draw(texto);
    }
}

void Game::drawPause() {
    float ancho = static_cast<float>(window_.getSize().x);
    float alto = static_cast<float>(window_.getSize().y);

    RectangleShape sombra({ ancho, alto });
    sombra.setFillColor(Color(0, 0, 0, 160));
    window_.draw(sombra);

    RectangleShape fondo({ 440.f, 350.f });

    fondo.setPosition({
        (ancho - 440.f) / 2.f,
        (alto - 350.f) / 2.f
        });

    fondo.setFillColor(Color(198, 143, 83));
    fondo.setOutlineColor(Color(100, 49, 18));
    fondo.setOutlineThickness(4.f);

    window_.draw(fondo);

    if (fontLoaded_) {
        Text titulo(font_, "PAUSA", 48);

        titulo.setFillColor(Color(255, 220, 45));
        titulo.setOutlineColor(Color(100, 49, 18));
        titulo.setOutlineThickness(2.f);

        auto medida = titulo.getLocalBounds();

        titulo.setPosition({
            (ancho - medida.size.x) / 2.f - medida.position.x,
            (alto - 350.f) / 2.f + 50.f
            });

        window_.draw(titulo);

        string opciones[] = {
            "CONTINUAR",
            "MENU PRINCIPAL"
        };

        for (int i = 0; i < 2; i++) {
            Text texto(font_, opciones[i], 30);

            texto.setFillColor(Color::White);
            texto.setOutlineColor(Color(90, 50, 27));
            texto.setOutlineThickness(2.f);

            if (i == pauseSelected_) {
                texto.setFillColor(Color(255, 220, 45));
            }

            auto medida = texto.getLocalBounds();

            texto.setPosition({
                (ancho - medida.size.x) / 2.f - medida.position.x,
                (alto - 350.f) / 2.f + 160.f + i * 85.f
                });

            window_.draw(texto);
        }
    }
}

void Game::draw() {
    window_.clear(Color(25, 25, 35));

    drawBoard(board1_, 1);
    drawBoard(board2_, 2);

    View vistaGeneral(
        FloatRect(
            { 0.f, 0.f },
            {
                static_cast<float>(window_.getSize().x),
                static_cast<float>(window_.getSize().y)
            }
        )
    );

    window_.setView(vistaGeneral);

    if (fontLoaded_) {
        string mensaje;

        if (estado_ == Estado::Countdown) {
            int numero = 3 - countdown_ / cfg::tickRate;

            if (numero < 1) {
                numero = 1;
            }

            mensaje = to_string(numero);
        }
        else if (estado_ == Estado::Finished) {
            if (board1_.isLost() && board2_.isLost()) {
                if (board1_.score() > board2_.score()) {
                    mensaje = "Gana jugador 1";
                }
                else if (board2_.score() > board1_.score()) {
                    mensaje = "Gana jugador 2";
                }
                else {
                    mensaje = "Empate";
                }
            }
            else if (board1_.isLost()) {
                mensaje = "Gana jugador 2";
            }
            else {
                mensaje = "Gana jugador 1";
            }

            mensaje += " - Presiona R para revancha";
        }

        if (!mensaje.empty()) {
            Text texto(font_, mensaje, 30);
            texto.setFillColor(Color::White);

            texto.setPosition({
                20.f,
                static_cast<float>(window_.getSize().y) / 2.f
                });

            window_.draw(texto);
        }
    }

    if (paused_) {
        drawPause();
    }

    window_.display();
}

void Game::run() {
    Clock reloj;
    float acumulador = 0.f;
    float DT = cfg::tickDT;

    while (window_.isOpen()) {
        while (auto evento = window_.pollEvent()) {
            if (evento->is<Event::Closed>()) {
                window_.close();
            }

            if (paused_ && window_.hasFocus()) {
                if (auto* tecla = evento->getIf<Event::KeyPressed>()) {
                    if (tecla->code == Keyboard::Key::Up ||
                        tecla->code == Keyboard::Key::Down) {
                        pauseSelected_ = 1 - pauseSelected_;
                    }

                    if (tecla->code == Keyboard::Key::Enter) {
                        if (pauseSelected_ == 0) {
                            paused_ = false;
                        }
                        else {
                            window_.close();
                        }
                    }
                }
            }
        }

        if (!window_.isOpen()) {
            break;
        }

        acumulador += reloj.restart().asSeconds();

        if (acumulador > DT * cfg::maxTicksPerFrame) {
            acumulador = DT * cfg::maxTicksPerFrame;
        }

        int ticks = 0;

        while (acumulador >= DT && ticks < cfg::maxTicksPerFrame) {
            tick();
            acumulador -= DT;
            ticks++;
        }

        draw();
    }
}