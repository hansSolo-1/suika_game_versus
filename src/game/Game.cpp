#include "game/Game.hpp"
#include "input/KeyboardController.hpp"
#include "ai/RandomAIController.hpp"
#include "ai/AIController.hpp"
#include "ai/AIConfig.hpp"
#include "ai/Evaluator.hpp"
#include "core/Config.hpp"
#include "physics/FruitTypes.hpp"
#include <algorithm>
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

    contraIA_ = (op != Opponent::Human);

    cargarSonidos();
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

// Carga un efecto; si el archivo no existe, deja el puntero vacio y el juego sigue sin ese sonido.
static void cargarEfecto(sf::SoundBuffer& buffer, std::unique_ptr<sf::Sound>& sonido,
                         const char* archivo, float volumen) {
    if (buffer.loadFromFile(archivo)) {
        sonido = std::make_unique<sf::Sound>(buffer);
        sonido->setVolume(volumen);
    }
}

void Game::cargarSonidos() {
    cargarEfecto(bufferSoltar_, sonidoSoltar_, "assets/sounds/soltar.wav", 60.f);
    cargarEfecto(bufferFusion_, sonidoFusion_, "assets/sounds/fusion.wav", 70.f);
    cargarEfecto(bufferFin_, sonidoFin_, "assets/sounds/perder.wav", 100.f);
    cargarEfecto(bufferVictoria_, sonidoVictoria_, "assets/sounds/victoria.wav", 100.f);
    cargarEfecto(bufferCombo_, sonidoCombo_, "assets/sounds/combo.wav", 80.f);
}

void Game::sonar(const std::unique_ptr<sf::Sound>& sonido) {
    if (sonido) {
        sonido->play();
    }
}

// Activa o desactiva la pausa. La musica tambien se pausa y se reanuda.
void Game::setPausa(bool activa) {
    paused_ = activa;
    opcionPausa_ = 0;

    if (musicaCargada_) {
        if (activa) {
            musica.pause();
        }
        else {
            musica.play();
        }
    }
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
        opcionPausa_ = (opcionPausa_ + 2) % 3;
    }
    else if (codigo == sf::Keyboard::Key::Down || codigo == sf::Keyboard::Key::S) {
        opcionPausa_ = (opcionPausa_ + 1) % 3;
    }
    else if (codigo == sf::Keyboard::Key::Enter || codigo == sf::Keyboard::Key::Space) {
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
}

// Escribe un texto centrado horizontalmente (en pixeles de la ventana, no en unidades del tablero).
// Si no se indica centroX, se centra en toda la ventana.
void Game::escribirCentrado(const std::string& mensaje, float y, unsigned int tamano, sf::Color color, float centroX) {
    if (!fontLoaded_) {
        return;
    }

    if (centroX < 0.f) {
        centroX = static_cast<float>(window_.getSize().x) / 2.f;
    }

    sf::Text texto(font_, mensaje, tamano);
    texto.setFillColor(color);
    texto.setOutlineColor(sf::Color(0, 0, 0, color.a));   // contorno negro: se lee sobre cualquier fondo
    texto.setOutlineThickness(2.f);

    sf::FloatRect caja = texto.getLocalBounds();
    texto.setOrigin({ caja.position.x + caja.size.x / 2.f, 0.f });
    texto.setPosition({ centroX, y });

    window_.draw(texto);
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

    if (musicaCargada_) {
        musica.stop();
        musica.play();
    }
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
        sonar(sonidoSoltar_);
    }
    if (board1_.score() > puntos1 || board2_.score() > puntos2) {
        sonar(sonidoFusion_);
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
        sonar(sonidoCombo_);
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
        musica.stop();

        // Quien gana: si pierde solo uno, gana el otro; si pierden a la vez, decide el puntaje
        bool gana1 = board2_.isLost() && !board1_.isLost();
        if (board1_.isLost() && board2_.isLost()) {
            gana1 = board1_.score() > board2_.score();
        }

        // Contra la IA: victoria si gana el jugador 1, derrota si pierde. En 1 vs 1 siempre hay un ganador.
        if (contraIA_ && !gana1) {
            sonar(sonidoFin_);
        }
        else {
            sonar(sonidoVictoria_);
        }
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
    linea.setFillColor(sf::Color(220, 60, 60, 170));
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
        // Encabezado: nombre a la izquierda y puntos a la derecha
        sf::Text etiqueta(font_, "JUGADOR " + std::to_string(jugador), 15);
        etiqueta.setFillColor(sf::Color(150, 150, 170));
        etiqueta.setPosition({ 0.f, -30.f });
        window_.draw(etiqueta);

        sf::Text puntos(font_, std::to_string(board.score()), 24);
        puntos.setFillColor(sf::Color::White);
        sf::FloatRect cajaPuntos = puntos.getLocalBounds();
        puntos.setOrigin({ cajaPuntos.position.x + cajaPuntos.size.x, 0.f });   // alineado a la derecha
        puntos.setPosition({ cfg::boxWidth, -34.f });
        window_.draw(puntos);

        // "+N" de los ultimos puntos ganados: se va desvaneciendo
        int ganancia = (jugador == 1) ? ganancia1_ : ganancia2_;
        int edad = (jugador == 1) ? edadGanancia1_ : edadGanancia2_;

        if (ganancia > 0 && edad < ticksGanancia_) {
            float restante = 1.f - static_cast<float>(edad) / ticksGanancia_;   // 1 = recien ganado, 0 = desaparece

            sf::Text plus(font_, "+" + std::to_string(ganancia), 20);
            plus.setFillColor(sf::Color(255, 220, 80, static_cast<std::uint8_t>(255.f * restante)));
            sf::FloatRect cajaPlus = plus.getLocalBounds();
            plus.setOrigin({ cajaPlus.position.x + cajaPlus.size.x, 0.f });
            plus.setPosition({ cfg::boxWidth - cajaPuntos.size.x - 14.f, -31.f - 6.f * (1.f - restante) });
            window_.draw(plus);
        }
    }
}

// Recuadro con la siguiente fruta del jugador, al tamano real, en el centro de la pantalla
// (entre los dos tableros hay un hueco libre). "y" es donde empieza el recuadro.
void Game::drawSiguiente(const Board& board, int jugador, float y) {
    int tier = board.nextTier();

    if (tier < 0 || tier >= numTiers) {
        return;
    }

    float ancho = static_cast<float>(window_.getSize().x);
    float alto = static_cast<float>(window_.getSize().y);
    float centro = ancho / 2.f;

    // Cuantos pixeles mide una unidad del tablero (para dibujar la fruta del mismo tamano que en el tablero)
    float escala = std::min((ancho / 2.f) / cfg::boxViewWidth, alto / cfg::boxViewHeight);

    sf::RectangleShape recuadro({ 150.f, 150.f });
    recuadro.setOrigin({ 75.f, 0.f });
    recuadro.setPosition({ centro, y });
    recuadro.setFillColor(sf::Color(20, 20, 32, 190));
    recuadro.setOutlineThickness(2.f);
    recuadro.setOutlineColor(sf::Color(90, 90, 110));
    window_.draw(recuadro);

    escribirCentrado("JUGADOR " + std::to_string(jugador), y + 6.f, 14, sf::Color::White);
    escribirCentrado("SIGUIENTE", y + 24.f, 14, sf::Color(150, 150, 170));

    float radio = fruitTypes[tier].radius * escala;

    sf::CircleShape fruta(radio);
    fruta.setOrigin({ radio, radio });
    fruta.setPosition({ centro, y + 98.f });    // centrada en la parte de abajo del recuadro
    fruta.setFillColor(sf::Color(fruitTypes[tier].r, fruitTypes[tier].g, fruitTypes[tier].b));
    fruta.setOutlineThickness(1.f);
    fruta.setOutlineColor(sf::Color::Black);
    window_.draw(fruta);
}

// Aviso de combo sobre el tablero del jugador: destello amarillo y texto que aparece grande y se desvanece.
// "edad" = ticks desde el combo.
void Game::drawCombo(int jugador, int edad) {
    if (edad >= ticksCombo_) {
        return;
    }

    float ancho = static_cast<float>(window_.getSize().x);
    float alto = static_cast<float>(window_.getSize().y);
    float centroTablero = (jugador == 1) ? ancho / 4.f : ancho * 3.f / 4.f;

    // Destello: solo los primeros 18 ticks, cada vez mas transparente
    if (edad < 18) {
        sf::RectangleShape destello({ ancho / 2.f, alto });
        destello.setPosition({ (jugador == 1) ? 0.f : ancho / 2.f, 0.f });
        destello.setFillColor(sf::Color(255, 230, 120, static_cast<std::uint8_t>(90 * (1.f - edad / 18.f))));
        window_.draw(destello);
    }

    // Texto: empieza grande y se achica ("golpe"); desaparece poco a poco al final
    unsigned int tamano = 56 + (edad < 12 ? (12 - edad) * 3 : 0);
    float opacidad = 1.f;
    if (edad > 50) {
        opacidad = 1.f - (edad - 50) / 40.f;
    }
    std::uint8_t alfa = static_cast<std::uint8_t>(255.f * opacidad);
    float y = alto * 0.30f - edad * 0.4f;     // sube un poquito mientras dura

    escribirCentrado("COMBO!", y, tamano, sf::Color(255, 200, 40, alfa), centroTablero);
    escribirCentrado("Fruta enviada al rival", y + 90.f, 24, sf::Color(255, 255, 255, alfa), centroTablero);
}

// Menu de pausa: fondo oscuro, titulo y tres botones.
void Game::drawPausa() {
    float ancho = static_cast<float>(window_.getSize().x);
    float alto = static_cast<float>(window_.getSize().y);

    sf::RectangleShape velo({ ancho, alto });
    velo.setFillColor(sf::Color(0, 0, 0, 170));
    window_.draw(velo);

    escribirCentrado("PAUSA", alto * 0.18f, 64, sf::Color::White);

    const std::string opciones[3] = { "Continuar", "Reiniciar", "Menu principal" };

    for (int i = 0; i < 3; i++) {
        float y = alto * 0.38f + i * 85.f;

        sf::RectangleShape boton({ 360.f, 60.f });
        boton.setOrigin({ 180.f, 0.f });
        boton.setPosition({ ancho / 2.f, y });

        if (i == opcionPausa_) {
            boton.setFillColor(sf::Color(70, 110, 190));
            boton.setOutlineThickness(3.f);
            boton.setOutlineColor(sf::Color::White);
        }
        else {
            boton.setFillColor(sf::Color(55, 55, 70));
        }

        window_.draw(boton);
        escribirCentrado(opciones[i], y + 10.f, 30, sf::Color::White);
    }

    escribirCentrado("Flechas arriba/abajo + Enter     Esc: continuar", alto * 0.38f + 3 * 85.f + 20.f, 20, sf::Color(170, 170, 185));
}

// Pantalla de fin de partida: ganador, puntos de cada uno y opciones.
void Game::drawFinal() {
    float ancho = static_cast<float>(window_.getSize().x);
    float alto = static_cast<float>(window_.getSize().y);

    sf::RectangleShape velo({ ancho, alto });
    velo.setFillColor(sf::Color(0, 0, 0, 170));
    window_.draw(velo);

    std::string titulo;

    if (board1_.isLost() && board2_.isLost()) {
        if (board1_.score() > board2_.score()) {
            titulo = "GANA EL JUGADOR 1";
        }
        else if (board2_.score() > board1_.score()) {
            titulo = "GANA EL JUGADOR 2";
        }
        else {
            titulo = "EMPATE";
        }
    }
    else if (board1_.isLost()) {
        titulo = "GANA EL JUGADOR 2";
    }
    else {
        titulo = "GANA EL JUGADOR 1";
    }

    escribirCentrado(titulo, alto * 0.25f, 60, sf::Color(255, 220, 80));
    escribirCentrado("Jugador 1: " + std::to_string(board1_.score()) +
                     "      Jugador 2: " + std::to_string(board2_.score()),
                     alto * 0.25f + 100.f, 32, sf::Color::White);
    escribirCentrado("R: revancha        Esc: menu principal", alto * 0.25f + 190.f, 26, sf::Color(170, 170, 185));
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

    // Siguiente fruta de cada jugador, en el centro (uno encima del otro)
    float centroY = static_cast<float>(window_.getSize().y) / 2.f;
    drawSiguiente(board1_, 1, centroY - 160.f);
    drawSiguiente(board2_, 2, centroY + 10.f);

    // Aviso de combo
    drawCombo(1, comboEdad1_);
    drawCombo(2, comboEdad2_);

    if (estado_ == Estado::Countdown) {
        int numero = 3 - countdown_ / cfg::tickRate;

        if (numero < 1) {
            numero = 1;
        }

        escribirCentrado(std::to_string(numero), window_.getSize().y / 2.f - 90.f, 140, sf::Color::White);
    }
    else if (estado_ == Estado::Finished) {
        drawFinal();
    }
    else if (paused_) {
        drawPausa();
    }

    window_.display();
}

void Game::run() {

    sf::Clock reloj;
    float acumulador = 0.f;
    float DT = cfg::tickDT;

    
    musicaCargada_ = musica.openFromFile("assets/sounds/bossanova-brawl.mp3");
    if (musicaCargada_)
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

            if (const auto* tecla = evento->getIf<sf::Event::KeyPressed>()) {
                teclaPulsada(tecla->code);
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
}