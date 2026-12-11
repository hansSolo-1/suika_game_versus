#include "game/Game.hpp"
#include "input/KeyboardController.hpp"
#include "ai/RandomAIController.hpp"
#include "ai/AIController.hpp"
#include "ai/AIConfig.hpp"
#include "ai/Evaluator.hpp"
#include "core/Config.hpp"
#include <algorithm>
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
    renderer_(window_),
    board1_(seed_),
    board2_(seed_) {

    window_.setFramerateLimit(cfg::frameLimit);

    ctrl1_ = std::make_unique<KeyboardController>(window_, true);
    ctrl2_ = makeController_(op);
    contraIA_ = (op != Opponent::Human);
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
    case Opponent::Random:
        return std::make_unique<RandomAIController>(seed_ + 1);
    default:
        return std::make_unique<KeyboardController>(window_, false);
    }
}

// Activa o desactiva la pausa. La musica tambien se pausa y se reanuda.
void Game::setPausa(bool activa) {
    paused_ = activa;
    opcionPausa_ = 0;

    sonidos_.pausarMusica(activa);
}

// Se llama una vez por cada tecla pulsada (viene de los eventos de la ventana).
void Game::teclaPulsada(sf::Keyboard::Key codigo) {
    // Pantalla final: Esc cierra el juego
    if (estado_ == Estado::Finished && codigo == sf::Keyboard::Key::Escape) {
        window_.close();
        return;
    }

    // El resto solo vale con el menu de pausa abierto
    if (!(paused_ && estado_ == Estado::Playing)) {
        return;
    }

    if (codigo == sf::Keyboard::Key::Up || codigo == sf::Keyboard::Key::W) {
        opcionPausa_ = (opcionPausa_ + GameRenderer::numOpcionesPausa - 1) % GameRenderer::numOpcionesPausa;
    }
    else if (codigo == sf::Keyboard::Key::Down || codigo == sf::Keyboard::Key::S) {
        opcionPausa_ = (opcionPausa_ + 1) % GameRenderer::numOpcionesPausa;
    }
    else if (codigo == sf::Keyboard::Key::Enter || codigo == sf::Keyboard::Key::Space) {
        elegirPausa();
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

    ganancia1_ = 0;
    ganancia2_ = 0;
    edadGanancia1_ = ticksGanancia_;
    edadGanancia2_ = ticksGanancia_;
    comboEdad1_ = ticksCombo_;
    comboEdad2_ = ticksCombo_;
    opcionPausa_ = 0;

    sonidos_.iniciarMusica();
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
            setPausa(!paused_);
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

    int caidas1 = board1_.heldFruitId();
    int caidas2 = board2_.heldFruitId();
    int puntos1 = board1_.score();
    int puntos2 = board2_.score();

    board1_.update(input1);
    board2_.update(input2);

    // Sonidos (antes de procesar la basura, que tambien mueve heldFruitId)
    if (board1_.heldFruitId() != caidas1 || board2_.heldFruitId() != caidas2) {
        sonidos_.reproducir(Efecto::Soltar);
    }
    if (board1_.score() > puntos1 || board2_.score() > puntos2) {
        sonidos_.reproducir(Efecto::Fusion);
    }

    // Puntos ganados en este tick: se suman al "+N" si todavia se esta mostrando
    if (edadGanancia1_ < ticksGanancia_) {
        edadGanancia1_++;
    }
    if (edadGanancia2_ < ticksGanancia_) {
        edadGanancia2_++;
    }
    if (comboEdad1_ < ticksCombo_) {
        comboEdad1_++;
    }
    if (comboEdad2_ < ticksCombo_) {
        comboEdad2_++;
    }

    int delta1 = board1_.score() - puntos1;
    int delta2 = board2_.score() - puntos2;

    if (delta1 > 0) {
        ganancia1_ = (edadGanancia1_ < ticksGanancia_) ? ganancia1_ + delta1 : delta1;
        edadGanancia1_ = 0;
    }
    if (delta2 > 0) {
        ganancia2_ = (edadGanancia2_ < ticksGanancia_) ? ganancia2_ + delta2 : delta2;
        edadGanancia2_ = 0;
    }

    std::vector<int> basura1 = board1_.takeOutgoingGarbage();
    std::vector<int> basura2 = board2_.takeOutgoingGarbage();

    // Un combo que manda fruta al rival (basura) hace sonar el efecto de combo
    if (!basura1.empty() || !basura2.empty()) {
        sonidos_.reproducir(Efecto::Combo);
    }

    // Se reinicia el contador del aviso del jugador que hizo el combo
    if (!basura1.empty()) {
        comboEdad1_ = 0;
    }
    if (!basura2.empty()) {
        comboEdad2_ = 0;
    }

    for (int tier : basura1) {
        board2_.receiveGarbage(tier);
    }

    for (int tier : basura2) {
        board1_.receiveGarbage(tier);
    }

    if (board1_.isLost() || board2_.isLost()) {
        finishTimer_ = 0;
        estado_ = Estado::Finishing;
        sonidos_.pararMusica();

        // Quien gana: si pierde solo uno, gana el otro; si pierden a la vez, decide el puntaje
        bool gana1 = board2_.isLost() && !board1_.isLost();
        if (board1_.isLost() && board2_.isLost()) {
            gana1 = board1_.score() > board2_.score();
        }

        // Contra la IA: victoria si gana el jugador 1, derrota si pierde. En 1 vs 1 siempre hay un ganador.
        if (contraIA_ && !gana1) {
            sonidos_.reproducir(Efecto::Perder);
        }
        else {
            sonidos_.reproducir(Efecto::Victoria);
        }
    }
}

// Lo que el renderer necesita para dibujar este cuadro
VistaPartida Game::vista() const {
    VistaPartida v{ board1_, board2_ };
    v.contraIA = contraIA_;

    if (estado_ == Estado::Countdown) {
        v.fase = VistaPartida::Fase::Countdown;
        v.numeroCuenta = std::max(1, 3 - countdown_ / cfg::tickRate);
    }
    else if (estado_ == Estado::Finished) {
        v.fase = VistaPartida::Fase::Final;
    }
    else {
        v.fase = VistaPartida::Fase::Jugando;
    }

    v.pausa = paused_;
    v.opcionPausa = opcionPausa_;

    v.ganancia = { ganancia1_, ganancia2_ };
    v.edadGanancia = { edadGanancia1_, edadGanancia2_ };
    v.duracionGanancia = ticksGanancia_;

    v.edadCombo = { comboEdad1_, comboEdad2_ };
    v.duracionCombo = ticksCombo_;
    return v;
}

void Game::draw() {
    renderer_.dibujar(vista());
    window_.display();
}

// Ejecuta la opcion marcada del menu de pausa
void Game::elegirPausa() {
    if (opcionPausa_ == 0) {
        setPausa(false);
    }
    else if (opcionPausa_ == 1) {
        restart();
    }
    else {
        window_.close();
    }
}

void Game::run() {

    sf::Clock reloj;
    float acumulador = 0.f;
    float DT = cfg::tickDT;

    sonidos_.iniciarMusica();

    while (window_.isOpen())
    {
        while (auto evento = window_.pollEvent()) {
            if (evento->is<sf::Event::Closed>()) {
                window_.close();
            }

            if (const auto* tecla = evento->getIf<sf::Event::KeyPressed>()) {
                teclaPulsada(tecla->code);
            }

            // Raton en el menu de pausa: pasar por encima marca el boton, clic izquierdo lo elige
            if (paused_ && estado_ == Estado::Playing) {
                if (const auto* movimiento = evento->getIf<sf::Event::MouseMoved>()) {
                    int boton = GameRenderer::botonPausaEn(window_.mapPixelToCoords(movimiento->position));
                    if (boton >= 0) {
                        opcionPausa_ = boton;
                    }
                }

                if (const auto* clic = evento->getIf<sf::Event::MouseButtonPressed>()) {
                    int boton = GameRenderer::botonPausaEn(window_.mapPixelToCoords(clic->position));
                    if (clic->button == sf::Mouse::Button::Left && boton >= 0) {
                        opcionPausa_ = boton;
                        elegirPausa();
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
    sonidos_.pararMusica();
}
