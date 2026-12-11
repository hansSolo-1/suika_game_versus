#include "game/Game.hpp"
#include "input/KeyboardController.hpp"
#include "ai/RandomAIController.hpp"
#include "ai/AIController.hpp"
#include "ai/AIConfig.hpp"
#include "ai/Evaluator.hpp"
#include "core/Config.hpp"
#include <algorithm>
#include <vector>

Game::Game(Opponent op, int minutosMuerteSubita)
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
    board2_(semillaJugador2(seed_)) {

    window_.setFramerateLimit(cfg::frameLimit);

    ctrl1_ = std::make_unique<KeyboardController>(window_, true);
    ctrl2_ = makeController_(op);
    contraIA_ = (op != Opponent::Human);

    limiteSoltar_ = limiteSoltarPara(op);

    ticksMuerteSubita_ = std::max(1, minutosMuerteSubita) * ticksPorMinuto_;
    ticksFinPrimerMinuto_ = ticksMuerteSubita_ + ticksPorMinuto_;
    intervaloBasura_ = intervaloBasuraPara(op);
    ultimaFruta1_ = board1_.heldFruitId();
    ultimaFruta2_ = board2_.heldFruitId();

    nuevaSemillaBasura();
}

// Ticks entre frutas basura en muerte subita, segun el rival
int Game::intervaloBasuraPara(Opponent op) {
    switch (op) {
    case Opponent::Easy:
        return intervaloBasuraFacil_;
    case Opponent::Hard:
        return intervaloBasuraDificil_;
    default:                       // Medium, Human (1 vs 1) y Random
        return intervaloBasuraMedio_;
    }
}

// Semillas de la basura de muerte subita (a partir de seed_): distintas en cada partida y para cada jugador
void Game::nuevaSemillaBasura() {
    semillaBasura_ = seed_;
    rngBasura1_.seed(semillaBasura_ ^ mezclaSemillaBasura1_);
    rngBasura2_.seed(semillaBasura_ ^ mezclaSemillaBasura2_);
}

// Tier de una fruta basura: 2-5 el primer minuto de muerte subita, despues 2-6
int Game::tierBasura(std::mt19937& rng) const {
    if (relojPartida_ <= ticksFinPrimerMinuto_) {
        return 2 + static_cast<int>(rng() % 4);
    }
    return 2 + static_cast<int>(rng() % 5);
}

// Ticks sin soltar antes de la caida forzada, segun el rival
int Game::limiteSoltarPara(Opponent op) {
    switch (op) {
    case Opponent::Easy:
        return ticksSoltarFacil_;
    case Opponent::Hard:
        return ticksSoltarDificil_;
    default:                       // Medium, Human (1 vs 1) y Random
        return ticksSoltarMedio_;
    }
}

// Segundos que faltan para la caida forzada (3, 2, 1) en los ultimos 3 s; 0 = no se muestra
int Game::segundosParaSoltar(int sinSoltar) const {
    int faltan = limiteSoltar_ - sinSoltar;
    if (faltan <= 0 || faltan > ticksAvisoSoltar_) {
        return 0;
    }
    return (faltan + cfg::tickRate - 1) / cfg::tickRate;
}

std::unique_ptr<Controller> Game::makeController_(Opponent op){
    switch (op)
    {
    case Opponent::Human:
        return std::make_unique<KeyboardController>(window_, false);
    case Opponent::Easy:
        return std::make_unique<AIController>(&board1_, difficultyFor(Difficulty::Easy), EvaluatorWeights{}, seed_ + 2);
    case Opponent::Medium:
        return std::make_unique<AIController>(&board1_, difficultyFor(Difficulty::Medium), EvaluatorWeights{}, seed_ + 2);
    case Opponent::Hard:
        return std::make_unique<AIController>(&board1_, difficultyFor(Difficulty::Hard), EvaluatorWeights{}, seed_ + 2);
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
    seed_ = std::random_device{}();     // revancha: frutas nuevas

    board1_ = Board(seed_);
    board2_ = Board(semillaJugador2(seed_));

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

    sinSoltar1_ = 0;
    sinSoltar2_ = 0;
    ultimaFruta1_ = board1_.heldFruitId();
    ultimaFruta2_ = board2_.heldFruitId();

    relojPartida_ = 0;
    ticksDesdeBasura_ = 0;
    nuevaSemillaBasura();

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

    // Caida forzada: se cuentan los ticks desde que cambio la fruta en la mano. Al llegar al limite se
    // pide soltar en cada tick hasta que caiga (el cooldown normal de Board sigue valiendo).
    if (board1_.heldFruitId() != ultimaFruta1_) {
        ultimaFruta1_ = board1_.heldFruitId();
        sinSoltar1_ = 0;
    }
    if (board2_.heldFruitId() != ultimaFruta2_) {
        ultimaFruta2_ = board2_.heldFruitId();
        sinSoltar2_ = 0;
    }
    sinSoltar1_ = std::min(sinSoltar1_ + 1, limiteSoltar_);
    sinSoltar2_ = std::min(sinSoltar2_ + 1, limiteSoltar_);
    if (sinSoltar1_ >= limiteSoltar_) {
        input1.drop = true;
    }
    if (sinSoltar2_ >= limiteSoltar_) {
        input2.drop = true;
    }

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

    // Reloj de la partida y muerte subita
    relojPartida_++;
    if (relojPartida_ > ticksMuerteSubita_) {
        ticksDesdeBasura_++;

        // Una fruta basura a cada tablero a la vez; el tier sale del generador de cada jugador
        if (ticksDesdeBasura_ >= intervaloBasura_) {
            ticksDesdeBasura_ = 0;
            board1_.receiveGarbage(tierBasura(rngBasura1_));
            board2_.receiveGarbage(tierBasura(rngBasura2_));
        }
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

    v.ticksPartida = relojPartida_;
    v.muerteSubita = relojPartida_ >= ticksMuerteSubita_;

    if (estado_ == Estado::Playing) {
        v.segundosSoltar = { segundosParaSoltar(sinSoltar1_), segundosParaSoltar(sinSoltar2_) };
    }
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
