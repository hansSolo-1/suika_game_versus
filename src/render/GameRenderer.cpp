#include "render/GameRenderer.hpp"
#include "core/Config.hpp"
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

// Cada tablero se dibuja en sus propias unidades (0..400 x 0..560) con una transformacion
// que lo escala y lo coloca a un lado; asi queda libre el centro para puntos y siguiente fruta.

namespace {
    constexpr float escalaTablero = 1.05f;       // pixeles por unidad del tablero
    constexpr float margenLateral = 40.f;        // distancia de cada caja al borde de la ventana
    constexpr float arribaTablero = 62.f;        // y donde empieza el interior de la caja
    constexpr float piPantalla = 3.14159265f;

    // Las imagenes de las frutas estan recortadas con el cuerpo de la fruta en el centro: el radio del
    // cuerpo es 1/1.85 de la mitad del PNG, el resto es margen para tallos y hojas.
    constexpr float margenImagenFruta = 1.85f;

    // Esquina superior izquierda del interior de la caja de cada jugador (en pixeles)
    sf::Vector2f origenTablero(int jugador) {
        float ancho = cfg::boxWidth * escalaTablero;
        float x = (jugador == 1) ? margenLateral : cfg::screenWidth - margenLateral - ancho;
        return { x, arribaTablero };
    }

    sf::RenderStates estadoTablero(int jugador) {
        sf::Transform t;
        t.translate(origenTablero(jugador));
        t.scale({ escalaTablero, escalaTablero });
        return sf::RenderStates(t);
    }

    sf::Color oscurecer(sf::Color c, float factor) {
        return sf::Color(
            static_cast<std::uint8_t>(c.r * factor),
            static_cast<std::uint8_t>(c.g * factor),
            static_cast<std::uint8_t>(c.b * factor),
            c.a);
    }

    // Rectangulo con radio distinto arriba y abajo (la caja tiene la base mas redonda)
    sf::ConvexShape rectanguloRedondeado(sf::FloatRect caja, float radioArriba, float radioAbajo) {
        const int pasos = 8;
        sf::ConvexShape forma(4 * (pasos + 1));
        float radios[4] = { radioArriba, radioAbajo, radioAbajo, radioArriba };
        float x0 = caja.position.x;
        float y0 = caja.position.y;
        float x1 = x0 + caja.size.x;
        float y1 = y0 + caja.size.y;
        sf::Vector2f centros[4] = {
            { x1 - radios[0], y0 + radios[0] },    // arriba derecha
            { x1 - radios[1], y1 - radios[1] },    // abajo derecha
            { x0 + radios[2], y1 - radios[2] },    // abajo izquierda
            { x0 + radios[3], y0 + radios[3] }     // arriba izquierda
        };

        int punto = 0;
        for (int esquina = 0; esquina < 4; esquina++) {
            float inicio = -piPantalla / 2.f + esquina * piPantalla / 2.f;
            for (int i = 0; i <= pasos; i++) {
                float a = inicio + (piPantalla / 2.f) * i / pasos;
                forma.setPoint(punto++, { centros[esquina].x + radios[esquina] * std::cos(a),
                                          centros[esquina].y + radios[esquina] * std::sin(a) });
            }
        }
        return forma;
    }

    // Pastilla: rectangulo con los extremos completamente redondos (botones del menu de pausa)
    sf::ConvexShape pastilla(sf::FloatRect caja) {
        return rectanguloRedondeado(caja, caja.size.y / 2.f, caja.size.y / 2.f);
    }

    // Borde en forma de U (caja abierta arriba): pared izquierda, base con esquinas redondeadas y pared derecha.
    // El rectangulo va de (x0, arriba) a (x1, abajo); el grosor crece hacia afuera.
    sf::VertexArray bordeAbierto(float x0, float x1, float arriba, float abajo, float radio, float grosor, sf::Color color) {
        std::vector<sf::Vector2f> puntos;
        std::vector<sf::Vector2f> normales;
        const int pasos = 10;

        puntos.push_back({ x0, arriba });
        normales.push_back({ -1.f, 0.f });

        // Esquina inferior izquierda (de la izquierda hacia abajo) y luego inferior derecha (de abajo hacia la derecha)
        sf::Vector2f centros[2] = { { x0 + radio, abajo - radio }, { x1 - radio, abajo - radio } };
        float inicios[2] = { piPantalla, piPantalla / 2.f };
        for (int esquina = 0; esquina < 2; esquina++) {
            for (int i = 0; i <= pasos; i++) {
                float a = inicios[esquina] - (piPantalla / 2.f) * i / pasos;
                sf::Vector2f n(std::cos(a), std::sin(a));
                puntos.push_back(centros[esquina] + n * radio);
                normales.push_back(n);
            }
        }

        puntos.push_back({ x1, arriba });
        normales.push_back({ 1.f, 0.f });

        sf::VertexArray tira(sf::PrimitiveType::TriangleStrip);
        for (std::size_t i = 0; i < puntos.size(); i++) {
            tira.append(sf::Vertex{ puntos[i], color });
            tira.append(sf::Vertex{ puntos[i] + normales[i] * grosor, color });
        }
        return tira;
    }

    // Burbuja con brillo: circulo base, zona clara arriba a la izquierda y destello blanco
    void dibujarBurbuja(sf::RenderWindow& ventana, sf::Vector2f centro, float radio,
                        sf::Color base, sf::Color luz, sf::Color borde) {
        sf::CircleShape cuerpo(radio);
        cuerpo.setOrigin({ radio, radio });
        cuerpo.setPosition(centro);
        cuerpo.setFillColor(base);
        cuerpo.setOutlineThickness(3.f);
        cuerpo.setOutlineColor(borde);
        ventana.draw(cuerpo);

        float radioLuz = radio * 0.72f;
        sf::CircleShape claro(radioLuz);
        claro.setOrigin({ radioLuz, radioLuz });
        claro.setPosition({ centro.x - radio * 0.16f, centro.y - radio * 0.18f });
        claro.setFillColor(luz);
        ventana.draw(claro);

        sf::CircleShape destello(radio * 0.13f);
        destello.setOrigin({ radio * 0.13f, radio * 0.13f });
        destello.setScale({ 1.5f, 0.85f });
        destello.setRotation(sf::degrees(-40.f));
        destello.setPosition({ centro.x - radio * 0.55f, centro.y - radio * 0.5f });
        destello.setFillColor(sf::Color(255, 255, 255, 220));
        ventana.draw(destello);
    }

    // Botones del menu de pausa (en la pantalla logica de 1280x720)
    sf::FloatRect cajaBotonPausa(int i) {
        const float ancho = 320.f;
        const float alto = 66.f;
        return sf::FloatRect({ (cfg::screenWidth - ancho) / 2.f, 262.f + i * 100.f }, { ancho, alto });
    }
}

GameRenderer::GameRenderer(sf::RenderWindow& window)
    : window_(window) {

    fontLoaded_ = font_.openFromFile("assets/fonts/font.ttf");
    if (!fontLoaded_) {
        fontLoaded_ = font_.openFromFile("C:/Windows/Fonts/arial.ttf");
    }

    fondoCargado_ = fondo_.loadFromFile("assets/images/juego_fondo.jpg");
    if (fondoCargado_) {
        fondo_.setSmooth(true);
    }

    // Imagenes de las frutas, en orden de tamano (si falta alguna, esa fruta se dibuja como circulo de color)
    const char* archivosFrutas[] = {
        "00_cereza", "01_frutilla", "02_uvas", "03_mandarina", "04_naranja", "05_manzana",
        "06_pera", "07_durazno", "08_pina", "09_melon", "10_sandia"
    };
    constexpr int numArchivos = static_cast<int>(sizeof(archivosFrutas) / sizeof(archivosFrutas[0]));

    for (int i = 0; i < numTiers && i < numArchivos; ++i) {
        std::string ruta = std::string("assets/images/frutas/") + archivosFrutas[i] + ".png";
        frutaCargada_[i] = texturasFrutas_[i].loadFromFile(ruta);
        if (frutaCargada_[i]) {
            texturasFrutas_[i].setSmooth(true);
            (void)texturasFrutas_[i].generateMipmap();
        }
    }
}

void GameRenderer::dibujar(const VistaPartida& vista) {
    // Pantalla logica fija de 1280x720: si la ventana cambia de tamano, todo se escala igual
    window_.setView(sf::View(sf::FloatRect({ 0.f, 0.f }, { cfg::screenWidth, cfg::screenHeight })));
    window_.clear(sf::Color(198, 143, 83));

    if (fondoCargado_) {
        sf::Sprite fondo(fondo_);
        sf::Vector2u tam = fondo_.getSize();
        fondo.setScale({ cfg::screenWidth / tam.x, cfg::screenHeight / tam.y });
        window_.draw(fondo);
    }

    drawBoard(vista, 1);
    drawBoard(vista, 2);

    // Puntos y siguiente fruta de cada jugador, en el centro
    drawCentro(vista);

    // Aviso de combo
    drawCombo(1, vista.edadCombo[0], vista.duracionCombo);
    drawCombo(2, vista.edadCombo[1], vista.duracionCombo);

    // Cuenta de la caida forzada
    drawAvisoSoltar(1, vista.segundosSoltar[0]);
    drawAvisoSoltar(2, vista.segundosSoltar[1]);

    // Tiempo de partida y aviso de muerte subita, en el centro
    drawReloj(vista);

    if (vista.fase == VistaPartida::Fase::Countdown) {
        escribirCentrado(std::to_string(vista.numeroCuenta), cfg::screenHeight / 2.f - 90.f, 140, sf::Color::White);
    }
    else if (vista.fase == VistaPartida::Fase::Final) {
        drawFinal(vista);
    }
    else if (vista.pausa) {
        drawPausa(vista.opcionPausa);
    }
}

// Escribe un texto centrado horizontalmente (en la pantalla logica, no en unidades del tablero).
// Si no se indica centroX, se centra en toda la ventana.
void GameRenderer::escribirCentrado(const std::string& mensaje, float y, unsigned int tamano, sf::Color color, float centroX) {
    if (!fontLoaded_) {
        return;
    }

    if (centroX < 0.f) {
        centroX = cfg::screenWidth / 2.f;
    }

    sf::Text texto(font_, mensaje, tamano);
    texto.setFillColor(color);
    texto.setOutlineColor(sf::Color(110, 66, 24, color.a));   // contorno cafe: se lee sobre cualquier fondo
    texto.setOutlineThickness(2.f);

    sf::FloatRect caja = texto.getLocalBounds();
    texto.setOrigin({ caja.position.x + caja.size.x / 2.f, 0.f });
    texto.setPosition({ centroX, y });

    window_.draw(texto);
}

// Dibuja una fruta con su imagen (girada segun "angulo", en radianes) o, si no hay imagen, como circulo.
void GameRenderer::drawFruta(int tier, sf::Vector2f centro, float radio, float angulo, const sf::RenderStates& estado) {
    if (tier < 0 || tier >= numTiers) {
        return;
    }

    if (frutaCargada_[tier]) {
        sf::Vector2u tam = texturasFrutas_[tier].getSize();
        sf::Sprite sprite(texturasFrutas_[tier]);
        sprite.setOrigin({ tam.x * 0.5f, tam.y * 0.5f });
        float escala = (2.f * radio * margenImagenFruta) / static_cast<float>(tam.x);
        sprite.setScale({ escala, escala });
        sprite.setPosition(centro);
        sprite.setRotation(sf::radians(angulo));
        window_.draw(sprite, estado);
        return;
    }

    sf::Color color(fruitTypes[tier].r, fruitTypes[tier].g, fruitTypes[tier].b);
    sf::CircleShape circulo(radio);
    circulo.setOrigin({ radio, radio });
    circulo.setPosition(centro);
    circulo.setRotation(sf::radians(angulo));
    circulo.setFillColor(color);
    circulo.setOutlineThickness(2.f);
    circulo.setOutlineColor(oscurecer(color, 0.7f));
    window_.draw(circulo, estado);
}

// Caja de vidrio de un jugador, con sus frutas, la linea de apuntar, la fruta en la mano y su nombre debajo
void GameRenderer::drawBoard(const VistaPartida& vista, int jugador) {
    const Board& board = (jugador == 1) ? vista.tablero1 : vista.tablero2;
    sf::RenderStates estado = estadoTablero(jugador);
    const float w = cfg::boxWidth;
    const float h = cfg::boxHeight;
    const float arriba = cfg::dangerLineY;        // la caja se corta en la linea de peligro: lo que sobresale, se pierde
    const float alto = h - arriba;
    const sf::Color colorBorde(246, 214, 138, 240);

    // La caja (vidrio y borde) va primero: asi las frutas, tambien las que sobresalen por arriba, quedan delante
    sf::ConvexShape fondoCaja = rectanguloRedondeado({ { 0.f, arriba }, { w, alto } }, 6.f, 22.f);
    fondoCaja.setFillColor(sf::Color(255, 250, 235, 70));
    window_.draw(fondoCaja, estado);

    // Paneles laterales del vidrio, un poco mas blancos
    sf::RectangleShape ladoIzquierdo({ 24.f, alto - 30.f });
    ladoIzquierdo.setPosition({ 4.f, arriba + 6.f });
    ladoIzquierdo.setFillColor(sf::Color(255, 255, 255, 55));
    window_.draw(ladoIzquierdo, estado);

    sf::RectangleShape ladoDerecho({ 24.f, alto - 30.f });
    ladoDerecho.setPosition({ w - 28.f, arriba + 6.f });
    ladoDerecho.setFillColor(sf::Color(255, 255, 255, 55));
    window_.draw(ladoDerecho, estado);

    // Borde de la caja en forma de U: abierta arriba, sin linea que la cierre
    window_.draw(bordeAbierto(0.f, w, arriba, h, 22.f, 9.f, colorBorde), estado);

    // Puntas redondeadas arriba de cada pared
    for (float xPared : { -4.5f, w + 4.5f }) {
        sf::CircleShape punta(4.5f);
        punta.setOrigin({ 4.5f, 4.5f });
        punta.setPosition({ xPared, arriba });
        punta.setFillColor(colorBorde);
        window_.draw(punta, estado);
    }

    // Reflejo fino del vidrio por dentro del borde, tambien abierto arriba
    window_.draw(bordeAbierto(10.f, w - 10.f, arriba + 10.f, h - 10.f, 16.f, 1.5f, sf::Color(255, 255, 255, 90)), estado);

    int tier = board.heldTier();
    bool tieneFruta = tier >= 0 && tier < numTiers && !board.isLost();

    // Linea blanca para apuntar: desde la fruta en la mano hasta el fondo.
    // Se dibuja antes que las frutas, asi las frutas la tapan.
    if (tieneFruta) {
        sf::RectangleShape apuntar({ 3.f, h - cfg::dropY });
        apuntar.setOrigin({ 1.5f, 0.f });
        apuntar.setPosition({ board.cursorX(), cfg::dropY });
        apuntar.setFillColor(sf::Color(255, 255, 255, 220));
        window_.draw(apuntar, estado);
    }

    for (const Fruit& fruta : board.fruits()) {
        if (!fruta.alive) {
            continue;
        }

        drawFruta(fruta.tier, { fruta.pos.x, fruta.pos.y }, fruta.currentRadius, fruta.angle, estado);
    }

    if (tieneFruta) {
        drawFruta(tier, { board.cursorX(), cfg::dropY }, fruitTypes[tier].radius, 0.f, estado);
    }

    // Nombre del jugador en una barra debajo de la caja
    sf::Vector2f origen = origenTablero(jugador);
    float anchoCaja = w * escalaTablero;
    float abajoCaja = origen.y + h * escalaTablero;

    sf::FloatRect cajaNombre({ origen.x - 14.f, abajoCaja + 14.f }, { anchoCaja + 28.f, 40.f });
    sf::ConvexShape barra = rectanguloRedondeado(cajaNombre, 20.f, 20.f);
    barra.setFillColor(sf::Color(150, 98, 48, 170));
    barra.setOutlineThickness(2.f);
    barra.setOutlineColor(sf::Color(255, 235, 200, 120));
    window_.draw(barra);

    sf::RectangleShape brilloBarra({ cajaNombre.size.x - 60.f, 3.f });
    brilloBarra.setPosition({ cajaNombre.position.x + 30.f, cajaNombre.position.y + 6.f });
    brilloBarra.setFillColor(sf::Color(255, 255, 255, 60));
    window_.draw(brilloBarra);

    std::string nombre = "Jugador " + std::to_string(jugador);
    if (jugador == 2 && vista.contraIA) {
        nombre = "CPU";
    }
    escribirCentrado(nombre, cajaNombre.position.y + 4.f, 26, sf::Color::White,
                     cajaNombre.position.x + cajaNombre.size.x / 2.f);
}

// Centro de la pantalla: puntos de cada jugador (burbujas azul y rosa) y su siguiente fruta debajo
void GameRenderer::drawCentro(const VistaPartida& vista) {
    const float centro = cfg::screenWidth / 2.f;
    const float separacion = 80.f;            // distancia del centro a cada columna
    const float yPuntos = 112.f;
    const float ySiguiente = 290.f;

    for (int jugador = 1; jugador <= 2; jugador++) {
        const Board& board = (jugador == 1) ? vista.tablero1 : vista.tablero2;
        float x = (jugador == 1) ? centro - separacion : centro + separacion;

        // Puntos
        escribirCentrado("Puntos", yPuntos - 98.f, 28, sf::Color::White, x);

        if (jugador == 1) {
            dibujarBurbuja(window_, { x, yPuntos }, 60.f,
                           sf::Color(104, 146, 232), sf::Color(150, 186, 248), sf::Color(196, 214, 255));
        }
        else {
            dibujarBurbuja(window_, { x, yPuntos }, 60.f,
                           sf::Color(238, 112, 128), sf::Color(250, 160, 168), sf::Color(255, 206, 210));
        }

        if (fontLoaded_) {
            sf::Text puntos(font_, std::to_string(board.score()), 34);
            puntos.setFillColor(sf::Color(245, 245, 250));
            puntos.setOutlineThickness(2.5f);
            puntos.setOutlineColor(jugador == 1 ? sf::Color(60, 88, 170) : sf::Color(176, 62, 80));
            sf::FloatRect medida = puntos.getLocalBounds();
            puntos.setOrigin({ medida.position.x + medida.size.x / 2.f, medida.position.y + medida.size.y / 2.f });
            puntos.setPosition({ x, yPuntos });
            window_.draw(puntos);
        }

        // "+N" de los ultimos puntos ganados, debajo de la burbuja, se va desvaneciendo
        int ganancia = vista.ganancia[jugador - 1];
        int edad = vista.edadGanancia[jugador - 1];

        if (ganancia > 0 && edad < vista.duracionGanancia) {
            float restante = 1.f - static_cast<float>(edad) / vista.duracionGanancia;   // 1 = recien ganado, 0 = desaparece
            escribirCentrado("+" + std::to_string(ganancia), yPuntos + 62.f - 6.f * (1.f - restante), 22,
                             sf::Color(255, 220, 80, static_cast<std::uint8_t>(255.f * restante)), x);
        }

        // Siguiente fruta, al mismo tamano que en el tablero, dentro de una burbuja transparente
        escribirCentrado("Siguiente", ySiguiente - 92.f, 26, sf::Color::White, x);

        sf::CircleShape burbuja(52.f);
        burbuja.setOrigin({ 52.f, 52.f });
        burbuja.setPosition({ x, ySiguiente });
        burbuja.setFillColor(sf::Color(255, 236, 205, 90));
        burbuja.setOutlineThickness(3.f);
        burbuja.setOutlineColor(sf::Color(255, 240, 215, 170));
        window_.draw(burbuja);

        sf::CircleShape destello(7.f);
        destello.setOrigin({ 7.f, 7.f });
        destello.setScale({ 1.5f, 0.85f });
        destello.setRotation(sf::degrees(-40.f));
        destello.setPosition({ x - 30.f, ySiguiente - 28.f });
        destello.setFillColor(sf::Color(255, 255, 255, 200));
        window_.draw(destello);

        int tier = board.nextTier();
        if (tier >= 0 && tier < numTiers) {
            drawFruta(tier, { x, ySiguiente }, fruitTypes[tier].radius * escalaTablero, 0.f, sf::RenderStates::Default);
        }
    }
}

// Aviso de combo sobre el tablero del jugador: destello amarillo y texto que aparece grande y se desvanece.
// "edad" = ticks desde el combo.
void GameRenderer::drawCombo(int jugador, int edad, int duracion) {
    if (edad >= duracion) {
        return;
    }

    float alto = cfg::screenHeight;
    sf::Vector2f origen = origenTablero(jugador);
    float anchoCaja = cfg::boxWidth * escalaTablero;
    float centroTablero = origen.x + anchoCaja / 2.f;

    // Destello sobre la caja del jugador: solo los primeros 18 ticks, cada vez mas transparente
    if (edad < 18) {
        sf::RectangleShape destello({ anchoCaja, (cfg::boxHeight - cfg::dangerLineY) * escalaTablero });
        destello.setPosition({ origen.x, origen.y + cfg::dangerLineY * escalaTablero });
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

// Aviso de caida forzada: "Suelta en" y un numero grande (3, 2, 1) arriba dentro de la caja del jugador
void GameRenderer::drawAvisoSoltar(int jugador, int segundos) {
    if (segundos <= 0) {
        return;
    }

    sf::Vector2f origen = origenTablero(jugador);
    float centroTablero = origen.x + cfg::boxWidth * escalaTablero / 2.f;
    float y = origen.y + cfg::dangerLineY * escalaTablero + 14.f;

    escribirCentrado("Suelta en", y, 24, sf::Color::White, centroTablero);
    escribirCentrado(std::to_string(segundos), y + 28.f, 64, sf::Color(255, 110, 80), centroTablero);
}

// Reloj de la partida (mm:ss) debajo de las burbujas de "Siguiente" y, en muerte subita, el aviso
void GameRenderer::drawReloj(const VistaPartida& vista) {
    if (!fontLoaded_) {
        return;
    }

    const float centro = cfg::screenWidth / 2.f;
    int segundos = vista.ticksPartida / cfg::tickRate;
    int minutos = segundos / 60;
    segundos %= 60;

    std::string tiempo = (minutos < 10 ? "0" : "") + std::to_string(minutos) + ":" +
                         (segundos < 10 ? "0" : "") + std::to_string(segundos);
    // Placa redondeada (como la barra del nombre) para que se lea sobre el fondo; en muerte subita
    // es roja, mas alta, y lleva el aviso arriba del tiempo
    bool muerte = vista.muerteSubita;
    sf::FloatRect caja({ centro - (muerte ? 135.f : 70.f), 352.f }, { muerte ? 270.f : 140.f, muerte ? 86.f : 48.f });
    sf::ConvexShape placa = rectanguloRedondeado(caja, 20.f, 20.f);
    placa.setFillColor(muerte ? sf::Color(196, 62, 46, 225) : sf::Color(150, 98, 48, 200));
    placa.setOutlineThickness(2.f);
    placa.setOutlineColor(sf::Color(255, 235, 200, 150));
    window_.draw(placa);

    if (muerte) {
        sf::Text aviso(font_, sf::String::fromUtf8(std::begin("MUERTE S\xC3\x9A" "BITA"), std::end("MUERTE S\xC3\x9A" "BITA") - 1), 26);
        aviso.setFillColor(sf::Color(255, 230, 120));
        aviso.setOutlineColor(sf::Color(110, 30, 20));
        aviso.setOutlineThickness(2.f);
        sf::FloatRect medida = aviso.getLocalBounds();
        aviso.setOrigin({ medida.position.x + medida.size.x / 2.f, 0.f });
        aviso.setPosition({ centro, caja.position.y + 6.f });
        window_.draw(aviso);
    }

    escribirCentrado(tiempo, caja.position.y + (muerte ? 40.f : 4.f), 32, sf::Color::White, centro);
}

// Boton con forma de pastilla, igual que en el menu principal: el marcado es amarillo, los demas grises
void GameRenderer::drawBotonPausa(const sf::String& texto, sf::FloatRect caja, bool activo) {
    sf::Color sombra = activo ? sf::Color(222, 150, 10) : sf::Color(168, 168, 172);
    sf::Color base = activo ? sf::Color(255, 190, 28) : sf::Color(212, 212, 216);
    sf::Color luz = activo ? sf::Color(255, 212, 66) : sf::Color(232, 232, 235);
    sf::Color contornoTexto = activo ? sf::Color(196, 124, 8) : sf::Color(150, 150, 156);

    // Relieve: la misma pastilla un poco mas abajo y mas oscura
    sf::ConvexShape fondoSombra = pastilla({ { caja.position.x, caja.position.y + 8.f }, caja.size });
    fondoSombra.setFillColor(sombra);
    window_.draw(fondoSombra);

    sf::ConvexShape cuerpo = pastilla(caja);
    cuerpo.setFillColor(base);
    window_.draw(cuerpo);

    // Mitad superior mas clara (brillo suave)
    sf::ConvexShape brillo = pastilla({ { caja.position.x + 6.f, caja.position.y + 4.f },
                                        { caja.size.x - 12.f, caja.size.y * 0.55f } });
    brillo.setFillColor(luz);
    window_.draw(brillo);

    // Destello blanco a la izquierda
    sf::CircleShape destello(7.f);
    destello.setOrigin({ 7.f, 7.f });
    destello.setScale({ 1.5f, 0.8f });
    destello.setRotation(sf::degrees(-25.f));
    destello.setPosition({ caja.position.x + caja.size.y * 0.55f, caja.position.y + caja.size.y * 0.3f });
    destello.setFillColor(sf::Color(255, 255, 255, 235));
    window_.draw(destello);

    if (fontLoaded_) {
        sf::Text etiqueta(font_, texto, 30);
        etiqueta.setFillColor(sf::Color::White);
        etiqueta.setOutlineColor(contornoTexto);
        etiqueta.setOutlineThickness(2.5f);

        sf::FloatRect medida = etiqueta.getLocalBounds();
        etiqueta.setOrigin({ medida.position.x + medida.size.x / 2.f, medida.position.y + medida.size.y / 2.f });
        etiqueta.setPosition({ caja.position.x + caja.size.x / 2.f, caja.position.y + caja.size.y / 2.f });
        window_.draw(etiqueta);
    }
}

// Menu de pausa: el juego se ve detras con un velo claro, y encima una tarjeta crema
// con borde naranja, una cinta con el titulo y tres botones.
void GameRenderer::drawPausa(int opcionMarcada) {
    // Velo claro y suave: el juego sigue viendose detras
    sf::RectangleShape velo({ cfg::screenWidth, cfg::screenHeight });
    velo.setFillColor(sf::Color(255, 244, 222, 120));
    window_.draw(velo);

    // Tarjeta: sombra, borde naranja claro y fondo crema
    sf::FloatRect cajaTarjeta({ 430.f, 118.f }, { 420.f, 500.f });

    sf::ConvexShape sombraTarjeta = rectanguloRedondeado({ { cajaTarjeta.position.x, cajaTarjeta.position.y + 10.f }, cajaTarjeta.size }, 56.f, 56.f);
    sombraTarjeta.setFillColor(sf::Color(170, 110, 50, 90));
    window_.draw(sombraTarjeta);

    sf::ConvexShape tarjeta = rectanguloRedondeado(cajaTarjeta, 56.f, 56.f);
    tarjeta.setFillColor(sf::Color(255, 247, 220));
    tarjeta.setOutlineThickness(14.f);
    tarjeta.setOutlineColor(sf::Color(232, 168, 88));
    window_.draw(tarjeta);

    // Cinta del titulo: puntas mas oscuras a los lados y la cinta naranja encima
    const float centroX = cfg::screenWidth / 2.f;
    sf::FloatRect cajaCinta({ centroX - 180.f, 92.f }, { 360.f, 84.f });

    for (int lado = -1; lado <= 1; lado += 2) {
        float borde = (lado < 0) ? cajaCinta.position.x : cajaCinta.position.x + cajaCinta.size.x;
        sf::ConvexShape punta(4);
        punta.setPoint(0, { borde - lado * 30.f, cajaCinta.position.y + 30.f });
        punta.setPoint(1, { borde + lado * 14.f, cajaCinta.position.y + 46.f });
        punta.setPoint(2, { borde + lado * 4.f, cajaCinta.position.y + cajaCinta.size.y + 14.f });
        punta.setPoint(3, { borde - lado * 30.f, cajaCinta.position.y + cajaCinta.size.y + 4.f });
        punta.setFillColor(sf::Color(236, 122, 28));
        window_.draw(punta);
    }

    sf::ConvexShape cinta = rectanguloRedondeado(cajaCinta, 34.f, 26.f);
    cinta.setFillColor(sf::Color(250, 146, 36));
    window_.draw(cinta);

    sf::ConvexShape cintaLuz = rectanguloRedondeado({ { cajaCinta.position.x + 6.f, cajaCinta.position.y + 5.f },
                                                      { cajaCinta.size.x - 12.f, cajaCinta.size.y * 0.5f } }, 28.f, 14.f);
    cintaLuz.setFillColor(sf::Color(255, 178, 60));
    window_.draw(cintaLuz);

    if (fontLoaded_) {
        sf::Text titulo(font_, "Pausa", 50);
        titulo.setFillColor(sf::Color::White);
        titulo.setOutlineColor(sf::Color(176, 84, 14));
        titulo.setOutlineThickness(3.f);
        sf::FloatRect medida = titulo.getLocalBounds();
        titulo.setOrigin({ medida.position.x + medida.size.x / 2.f, medida.position.y + medida.size.y / 2.f });
        titulo.setPosition({ centroX, cajaCinta.position.y + cajaCinta.size.y / 2.f });
        window_.draw(titulo);
    }

    // Los textos con tilde van en UTF-8 (escapados, para que el compilador no dependa de la codificacion del archivo)
    const std::string opciones[numOpcionesPausa] = { "Continuar", "Reiniciar", "Men\xC3\xBA" " principal" };

    for (int i = 0; i < numOpcionesPausa; i++) {
        drawBotonPausa(sf::String::fromUtf8(opciones[i].begin(), opciones[i].end()), cajaBotonPausa(i), i == opcionMarcada);
    }
}

int GameRenderer::botonPausaEn(sf::Vector2f punto) {
    for (int i = 0; i < numOpcionesPausa; i++) {
        sf::FloatRect caja = cajaBotonPausa(i);
        caja.size.y += 8.f;    // el borde inferior tambien cuenta

        if (caja.contains(punto)) {
            return i;
        }
    }
    return -1;
}

// Pantalla de fin de partida: ganador, puntos de cada uno y opciones.
void GameRenderer::drawFinal(const VistaPartida& vista) {
    const Board& board1 = vista.tablero1;
    const Board& board2 = vista.tablero2;
    float ancho = cfg::screenWidth;
    float alto = cfg::screenHeight;

    sf::RectangleShape velo({ ancho, alto });
    velo.setFillColor(sf::Color(0, 0, 0, 170));
    window_.draw(velo);

    std::string titulo;

    if (board1.isLost() && board2.isLost()) {
        if (board1.score() > board2.score()) {
            titulo = "GANA EL JUGADOR 1";
        }
        else if (board2.score() > board1.score()) {
            titulo = "GANA EL JUGADOR 2";
        }
        else {
            titulo = "EMPATE";
        }
    }
    else if (board1.isLost()) {
        titulo = "GANA EL JUGADOR 2";
    }
    else {
        titulo = "GANA EL JUGADOR 1";
    }

    escribirCentrado(titulo, alto * 0.25f, 60, sf::Color(255, 220, 80));
    escribirCentrado("Jugador 1: " + std::to_string(board1.score()) +
                     "      Jugador 2: " + std::to_string(board2.score()),
                     alto * 0.25f + 100.f, 32, sf::Color::White);
    escribirCentrado("R: revancha        Esc: menu principal", alto * 0.25f + 190.f, 26, sf::Color(170, 170, 185));
}
