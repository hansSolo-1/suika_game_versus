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

Game::Game(Opponent op)
    : window_(
        sf::VideoMode({
            static_cast<unsigned int>(cfg::screenWidth),
            static_cast<unsigned int>(cfg::screenHeight)
            }),
        "Suika Versus",
        sf::Style::Default
    ),
    board1_(seed_),
    board2_(seed_) {

    window_.setFramerateLimit(cfg::frameLimit);

    fontLoaded_ = font_.openFromFile("assets/fonts/font.ttf");

    if (!fontLoaded_) {
        fontLoaded_ = font_.openFromFile("C:/Windows/Fonts/arial.ttf");
    }

    ctrl1_ = std::make_unique<KeyboardController>(window_, true);

    ctrl2_ = makeController_(op);
}

std::unique_ptr<Controller> Game::makeController_(Opponent op){
    switch (op)
    {
    case Opponent::Human:
        return std::make_unique<KeyboardController>(window_, false);
    case Opponent::Easy:
        return std::make_unique<AIController>(difficultyFor(Difficulty::Easy), EvaluatorWeights{}, seed_ + 2);
    case Opponent::Medium:
        return std::make_unique<AIController>(difficultyFor(Difficulty::Medium), EvaluatorWeights{}, seed_ + 2);
    case Opponent::Hard:
        return std::make_unique<AIController>(difficultyFor(Difficulty::Hard), EvaluatorWeights{}, seed_ + 2);
    default:
        break;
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
    paused_ = false;
    escapeAnterior_ = false;
    rAnterior_ = false;
    estado_ = Estado::Countdown;
}

void Game::tick() {
    bool escape = false;
    bool r = false;

    if (window_.hasFocus()) {
        escape = sf::Keyboard::isKeyPressed(sf::Keyboard::Scan::Escape);
        r = sf::Keyboard::isKeyPressed(sf::Keyboard::Scan::R);
    }

    if (escape && !escapeAnterior_) {
        if (estado_ == Estado::Playing) {
            paused_ = !paused_;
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

    std::vector<int> basura1 = board1_.takeOutgoingGarbage();
    std::vector<int> basura2 = board2_.takeOutgoingGarbage();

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

sf::View Game::createView(int jugador) {
    sf::View view(
        sf::FloatRect(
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
        sf::FloatRect(
            { x, y },
            { w, h }
        )
    );

    return view;
}

void Game::drawBoard(const Board& board, int jugador) {
    window_.setView(createView(jugador));

    sf::RectangleShape caja({ cfg::boxWidth, cfg::boxHeight });
    caja.setPosition({ 0.f, 0.f });
    caja.setFillColor(sf::Color(35, 35, 45));
    caja.setOutlineThickness(3.f);
    caja.setOutlineColor(sf::Color::White);
    window_.draw(caja);

    sf::RectangleShape linea({ cfg::boxWidth, 2.f });
    linea.setPosition({ 0.f, cfg::dangerLineY });
    linea.setFillColor(sf::Color::Red);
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

        sf::CircleShape circulo(radio);
        circulo.setOrigin({ radio, radio });
        circulo.setPosition({ fruta.pos.x, fruta.pos.y });
        circulo.setFillColor(sf::Color(tipo.r, tipo.g, tipo.b));
        circulo.setOutlineThickness(1.f);
        circulo.setOutlineColor(sf::Color::Black);
        window_.draw(circulo);
    }

    int tier = board.heldTier();

    if (tier >= 0 && tier < numTiers && !board.isLost()) {
        float radio = fruitTypes[tier].radius;

        sf::CircleShape frutaActual(radio);
        frutaActual.setOrigin({ radio, radio });
        frutaActual.setPosition({ board.cursorX(), cfg::dropY });
        frutaActual.setFillColor(
            sf::Color(
                fruitTypes[tier].r,
                fruitTypes[tier].g,
                fruitTypes[tier].b,
                180
            )
        );
        window_.draw(frutaActual);
    }

    if (fontLoaded_) {
        std::string mensaje = "Jugador " + std::to_string(jugador) +
            "   Puntos: " + std::to_string(board.score());

        sf::Text texto(font_, mensaje, 18);
        texto.setFillColor(sf::Color::White);
        texto.setPosition({ 0.f, -30.f });
        window_.draw(texto);
    }
}

void Game::draw() {
    window_.clear(sf::Color(25, 25, 35));

    drawBoard(board1_, 1);
    drawBoard(board2_, 2);

    sf::View vistaGeneral(
        sf::FloatRect(
            { 0.f, 0.f },
            {
                static_cast<float>(window_.getSize().x),
                static_cast<float>(window_.getSize().y)
            }
        )
    );

    window_.setView(vistaGeneral);

    if (fontLoaded_) {
        std::string mensaje;

        if (estado_ == Estado::Countdown) {
            int numero = 3 - countdown_ / cfg::tickRate;

            if (numero < 1) {
                numero = 1;
            }

            mensaje = std::to_string(numero);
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
        else if (paused_) {
            mensaje = "PAUSA - ESC para continuar";
        }

        if (!mensaje.empty()) {
            sf::Text texto(font_, mensaje, 30);
            texto.setFillColor(sf::Color::White);
            texto.setPosition({
                20.f,
                static_cast<float>(window_.getSize().y) / 2.f
                });
            window_.draw(texto);
        }
    }

    window_.display();
}

void Game::run() {

    sf::SoundBuffer bufferSoltar("assets/sounds/undertale-sound-effect-intro.mp3");
    sf::Sound perdiste(bufferSoltar);
    
    sf::Clock reloj;
    float acumulador = 0.f;
    float DT = cfg::tickDT;

    
    if (musica.openFromFile("assets/sounds/attack-of-the-killer-queen.mp3"))
    {
        musica.setLooping(true);
        musica.setVolume(30.f);
        musica.play();
    }

    while (window_.isOpen())
    {
        while (auto evento = window_.pollEvent()) {
            if (evento->is<sf::Event::Closed>()) {
                window_.close();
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
    musica.stop();
    perdiste.setVolume(500.f);
    perdiste.play();
}