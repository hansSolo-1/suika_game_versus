#include "Menu/MainMenu.hpp"
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

using namespace std;
using namespace sf;

namespace {
    // Tamano "logico" del menu. La imagen de fondo es 16:9, asi que el menu tambien.
    constexpr float anchoMenu = 1280.f;
    constexpr float altoMenu = 720.f;

    // Botones: ancho, alto, separacion y donde empieza el primero (debajo del titulo del fondo)
    constexpr float anchoBoton = 380.f;
    constexpr float altoBoton = 68.f;
    constexpr float pasoBoton = 78.f;      // 5 botones en la pantalla principal: tienen que entrar hasta abajo
    constexpr float inicioBotones = 300.f;
    constexpr float sombraBoton = 8.f;     // borde inferior oscuro que da la sensacion de relieve

    constexpr float pi = 3.14159265f;

    // Los textos del codigo estan en UTF-8 (tildes): SFML necesita saberlo para mostrarlos bien
    String utf8(const string& texto) {
        return String::fromUtf8(texto.begin(), texto.end());
    }

    // Forma de pastilla: un rectangulo con los extremos completamente redondos
    ConvexShape pastilla(FloatRect caja) {
        const int pasos = 18;
        float r = caja.size.y / 2.f;
        float centroY = caja.position.y + r;
        float izquierda = caja.position.x + r;
        float derecha = caja.position.x + caja.size.x - r;

        ConvexShape forma(2 * (pasos + 1));

        // Media vuelta derecha (de arriba hacia abajo) y luego media vuelta izquierda (de abajo hacia arriba)
        for (int i = 0; i <= pasos; i++) {
            float a = -pi / 2.f + pi * i / pasos;
            forma.setPoint(i, { derecha + r * cos(a), centroY + r * sin(a) });
        }
        for (int i = 0; i <= pasos; i++) {
            float a = pi / 2.f + pi * i / pasos;
            forma.setPoint(pasos + 1 + i, { izquierda + r * cos(a), centroY + r * sin(a) });
        }

        return forma;
    }

    // Rectangulo con esquinas redondeadas (para el panel de controles)
    ConvexShape rectanguloRedondo(FloatRect caja, float radio) {
        const int pasos = 8;
        ConvexShape forma(4 * (pasos + 1));
        Vector2f centros[4] = {
            { caja.position.x + caja.size.x - radio, caja.position.y + radio },                 // arriba derecha
            { caja.position.x + caja.size.x - radio, caja.position.y + caja.size.y - radio },   // abajo derecha
            { caja.position.x + radio,               caja.position.y + caja.size.y - radio },   // abajo izquierda
            { caja.position.x + radio,               caja.position.y + radio }                  // arriba izquierda
        };

        int punto = 0;
        for (int esquina = 0; esquina < 4; esquina++) {
            float inicio = -pi / 2.f + esquina * pi / 2.f;
            for (int i = 0; i <= pasos; i++) {
                float a = inicio + (pi / 2.f) * i / pasos;
                forma.setPoint(punto++, { centros[esquina].x + radio * cos(a), centros[esquina].y + radio * sin(a) });
            }
        }

        return forma;
    }
}


MainMenu::MainMenu(int minutosMuerteSubita)
    :window_(VideoMode({ static_cast<unsigned int>(anchoMenu), static_cast<unsigned int>(altoMenu) }), "Suika Versus") {

    // Segoe UI Bold: letra clara y gruesa como la de los botones de referencia.
    // (La fuente del juego, Coiny, dibuja la "v" casi igual que la "u", por eso no se usa aqui primero.)
    fontLoaded_ = font_.openFromFile("C:/Windows/Fonts/segoeuib.ttf");
    if (!fontLoaded_) {
        fontLoaded_ = font_.openFromFile("assets/fonts/font.ttf");
    }
    if (!fontLoaded_) {
        fontLoaded_ = font_.openFromFile("C:/Windows/Fonts/arial.ttf");
    }

    fondoLoaded_ = fondo_.loadFromFile("assets/images/menu_fondo.jpg");
    if (fondoLoaded_) {
        fondo_.setSmooth(true);
    }

    for (int i = 0; i < numPaginas; i++) {
        string archivo = "assets/images/como_jugar_" + to_string(i + 1) + ".jpg";
        paginaCargada_[i] = paginas_[i].loadFromFile(archivo);
        if (paginaCargada_[i]) {
            paginas_[i].setSmooth(true);
        }
    }

    cursorMano_ = Cursor::createFromSystem(Cursor::Type::Hand);
    cursorFlecha_ = Cursor::createFromSystem(Cursor::Type::Arrow);

    // Vista fija de 1280x720: si se cambia el tamano de la ventana todo se escala igual
    window_.setView(View(FloatRect({ 0.f, 0.f }, { anchoMenu, altoMenu })));
    window_.setFramerateLimit(60);

    minutosMuerteSubita_ = std::clamp(minutosMuerteSubita, minutosMinimo, minutosMaximo);
}

void MainMenu::drawBackground() {
    window_.clear(Color(198, 143, 83));

    if (fondoLoaded_) {
        Sprite fondo(fondo_);
        Vector2u tam = fondo_.getSize();
        fondo.setScale({ anchoMenu / tam.x, altoMenu / tam.y });
        window_.draw(fondo);
    }
}

// Un boton con forma de pastilla. El activo es amarillo, los demas grises.
void MainMenu::drawButton(const std::string& texto, FloatRect caja, bool activo, unsigned int tamano) {
    Color sombra = activo ? Color(222, 150, 10) : Color(168, 168, 172);
    Color base = activo ? Color(255, 190, 28) : Color(212, 212, 216);
    Color luz = activo ? Color(255, 212, 66) : Color(232, 232, 235);
    Color contornoTexto = activo ? Color(196, 124, 8) : Color(150, 150, 156);

    // Relieve: la misma pastilla un poco mas abajo y mas oscura
    FloatRect cajaSombra = caja;
    cajaSombra.position.y += sombraBoton;
    ConvexShape fondoSombra = pastilla(cajaSombra);
    fondoSombra.setFillColor(sombra);
    window_.draw(fondoSombra);

    ConvexShape cuerpo = pastilla(caja);
    cuerpo.setFillColor(base);
    window_.draw(cuerpo);

    // Mitad superior mas clara (brillo suave)
    FloatRect cajaLuz({ caja.position.x + 6.f, caja.position.y + 4.f }, { caja.size.x - 12.f, caja.size.y * 0.55f });
    ConvexShape brillo = pastilla(cajaLuz);
    brillo.setFillColor(luz);
    window_.draw(brillo);

    // Destello blanco a la izquierda
    CircleShape destello(7.f);
    destello.setOrigin({ 7.f, 7.f });
    destello.setScale({ 1.5f, 0.8f });
    destello.setRotation(degrees(-25.f));
    destello.setPosition({ caja.position.x + caja.size.y * 0.55f, caja.position.y + caja.size.y * 0.3f });
    destello.setFillColor(Color(255, 255, 255, 235));
    window_.draw(destello);

    if (fontLoaded_) {
        Text etiqueta(font_, utf8(texto), tamano);
        etiqueta.setFillColor(Color::White);
        etiqueta.setOutlineColor(contornoTexto);
        etiqueta.setOutlineThickness(2.5f);

        FloatRect medida = etiqueta.getLocalBounds();
        etiqueta.setOrigin({ medida.position.x + medida.size.x / 2.f, medida.position.y + medida.size.y / 2.f });
        etiqueta.setPosition({ caja.position.x + caja.size.x / 2.f, caja.position.y + caja.size.y / 2.f });
        window_.draw(etiqueta);
    }
}

void MainMenu::drawButtons(const std::vector<std::string>& opciones, int seleccion) {
    for (int i = 0; i < static_cast<int>(opciones.size()); i++) {
        if (opciones[i].empty()) {
            continue;       // boton que se dibuja aparte
        }
        drawButton(opciones[i], buttonRect(i), i == seleccion);
    }
}

// Tecla dibujada como un boton cuadrado con la letra, y una etiqueta encima ("Atras", "Siguiente")
void MainMenu::drawTecla(const std::string& letra, const std::string& etiqueta, FloatRect caja, bool activo) {
    FloatRect cajaSombra({ caja.position.x, caja.position.y + 5.f }, caja.size);
    ConvexShape sombra = rectanguloRedondo(cajaSombra, 14.f);
    sombra.setFillColor(Color(214, 188, 146));
    window_.draw(sombra);

    ConvexShape tecla = rectanguloRedondo(caja, 14.f);
    tecla.setFillColor(activo ? Color(255, 236, 170) : Color(255, 252, 240));
    tecla.setOutlineThickness(3.f);
    tecla.setOutlineColor(activo ? Color(240, 170, 40) : Color(226, 202, 162));
    window_.draw(tecla);

    if (!fontLoaded_) {
        return;
    }

    Text textoLetra(font_, utf8(letra), 40);
    textoLetra.setFillColor(Color(110, 70, 30));
    FloatRect medida = textoLetra.getLocalBounds();
    textoLetra.setOrigin({ medida.position.x + medida.size.x / 2.f, medida.position.y + medida.size.y / 2.f });
    textoLetra.setPosition({ caja.position.x + caja.size.x / 2.f, caja.position.y + caja.size.y / 2.f });
    window_.draw(textoLetra);

    Text textoEtiqueta(font_, utf8(etiqueta), 26);
    textoEtiqueta.setFillColor(activo ? Color(225, 135, 10) : Color(140, 100, 60));
    FloatRect medidaEtiqueta = textoEtiqueta.getLocalBounds();
    textoEtiqueta.setOrigin({ medidaEtiqueta.position.x + medidaEtiqueta.size.x / 2.f, 0.f });
    textoEtiqueta.setPosition({ caja.position.x + caja.size.x / 2.f, caja.position.y - 44.f });
    window_.draw(textoEtiqueta);
}

void MainMenu::draw() {
    drawBackground();
    drawButtons({ "Jugador vs Jugador", "Jugador vs CPU", "C\xC3\xB3" "mo jugar", "", "Salir" }, selected_);

    // Boton de los minutos hasta la muerte subita (letra mas chica para que entre el texto)
    string minutos = "< Muerte s\xC3\xBA" "bita: " + to_string(minutosMuerteSubita_) + " min >";
    drawButton(minutos, buttonRect(botonMinutos), selected_ == botonMinutos, 24);
    window_.display();
}

// "Como jugar": la imagen de la pagina ocupa toda la ventana; encima van las teclas Q / N / X
void MainMenu::drawGuia() {
    if (paginaCargada_[pagina_]) {
        window_.clear();
        Sprite imagen(paginas_[pagina_]);
        Vector2u tam = paginas_[pagina_].getSize();
        imagen.setScale({ anchoMenu / tam.x, altoMenu / tam.y });
        window_.draw(imagen);
    }
    else {
        drawBackground();
    }

    if (botonVisible(0)) {
        drawTecla("Q", "Atr\xC3\xA1" "s", buttonRect(0), guiaHover_ == 0);
    }
    if (botonVisible(1)) {
        drawTecla("N", "Siguiente", buttonRect(1), guiaHover_ == 1);
    }

    // Puntos de pagina: el de la pagina actual en naranja
    for (int i = 0; i < numPaginas; i++) {
        CircleShape punto(6.f);
        punto.setOrigin({ 6.f, 6.f });
        punto.setPosition({ anchoMenu / 2.f + (i - (numPaginas - 1) / 2.f) * 24.f, 622.f });
        punto.setFillColor(i == pagina_ ? Color(232, 150, 40) : Color(222, 205, 175));
        window_.draw(punto);
    }

    // Abajo a la derecha: [X] Volver
    FloatRect cajaX = buttonRect(2);
    bool hoverX = guiaHover_ == 2;

    FloatRect cuadro({ cajaX.position.x + 8.f, cajaX.position.y + 7.f }, { 30.f, 30.f });
    ConvexShape teclaX = rectanguloRedondo(cuadro, 5.f);
    teclaX.setFillColor(hoverX ? Color(225, 135, 10) : Color(92, 70, 48));
    window_.draw(teclaX);

    if (fontLoaded_) {
        Text letraX(font_, "X", 20);
        letraX.setFillColor(Color::White);
        FloatRect medida = letraX.getLocalBounds();
        letraX.setOrigin({ medida.position.x + medida.size.x / 2.f, medida.position.y + medida.size.y / 2.f });
        letraX.setPosition({ cuadro.position.x + 15.f, cuadro.position.y + 15.f });
        window_.draw(letraX);

        Text textoVolver(font_, "Volver", 26);
        textoVolver.setFillColor(hoverX ? Color(225, 135, 10) : Color(92, 70, 48));
        FloatRect medidaVolver = textoVolver.getLocalBounds();
        textoVolver.setOrigin({ medidaVolver.position.x, medidaVolver.position.y + medidaVolver.size.y / 2.f });
        textoVolver.setPosition({ cuadro.position.x + 40.f, cuadro.position.y + 15.f });
        window_.draw(textoVolver);
    }

    window_.display();
}

void MainMenu::drawDifficulty() {
    drawBackground();
    drawButtons({ "F\xC3\xA1" "cil", "Medio", "Dif\xC3\xAD" "cil", "Volver" }, difficultySelected_);
    window_.display();
}

int MainMenu::numButtons() const {
    if (screen_ == 1) {
        return 3;
    }
    return screen_ == 0 ? 5 : 4;
}

// En "como jugar" no hay "Atras" en la primera pagina ni "Siguiente" en la ultima
bool MainMenu::botonVisible(int i) const {
    if (screen_ != 1) {
        return true;
    }
    if (i == 0) {
        return pagina_ > 0;
    }
    if (i == 1) {
        return pagina_ < numPaginas - 1;
    }
    return true;
}

int& MainMenu::seleccion() {
    return screen_ == 2 ? difficultySelected_ : selected_;
}

FloatRect MainMenu::buttonRect(int i) const {
    // "Como jugar": teclas a los lados de la imagen (en el hueco libre del panel) y "X Volver" abajo a la derecha
    if (screen_ == 1) {
        if (i == 0) {
            return FloatRect({ 142.f, 330.f }, { 76.f, 76.f });
        }
        if (i == 1) {
            return FloatRect({ 1062.f, 330.f }, { 76.f, 76.f });
        }
        return FloatRect({ 1120.f, 670.f }, { 150.f, 44.f });
    }

    float x = (anchoMenu - anchoBoton) / 2.f;
    return FloatRect({ x, inicioBotones + i * pasoBoton }, { anchoBoton, altoBoton });
}

// Que boton hay debajo de un punto (en coordenadas del menu); -1 si ninguno
int MainMenu::buttonAt(Vector2f punto) const {
    for (int i = 0; i < numButtons(); i++) {
        if (!botonVisible(i)) {
            continue;
        }

        FloatRect caja = buttonRect(i);
        caja.size.y += sombraBoton;    // el borde inferior tambien cuenta como parte del boton

        // Las teclas Q y N tambien se pueden pulsar sobre su etiqueta
        if (screen_ == 1 && i < 2) {
            caja.position.x -= 20.f;
            caja.size.x += 40.f;
            caja.position.y -= 50.f;
            caja.size.y += 50.f;
        }

        if (caja.contains(punto)) {
            return i;
        }
    }

    return -1;
}

void MainMenu::mover(int paso) {
    if (screen_ == 1) {
        return;
    }

    int& actual = seleccion();
    actual = (actual + paso + numButtons()) % numButtons();
}

// Sube o baja los minutos hasta la muerte subita (de minutosMinimo a minutosMaximo, da la vuelta)
void MainMenu::cambiarMinutos(int paso) {
    int cantidad = minutosMaximo - minutosMinimo + 1;
    minutosMuerteSubita_ = minutosMinimo + (minutosMuerteSubita_ - minutosMinimo + paso + cantidad) % cantidad;
    sonarPop();
}

void MainMenu::sonarPop() {
    sonidos_.reproducir(Efecto::Pop);
}

// Cierra el menu con un resultado. Espera un momento para que el "pop" se escuche antes de cerrar.
void MainMenu::cerrarCon(int resultado) {
    resultado_ = resultado;
    sonarPop();
    sleep(milliseconds(140));
    window_.close();
}

void MainMenu::volver() {
    sonarPop();
    screen_ = 0;
    guiaHover_ = -1;
    actualizarCursor(false);
}

void MainMenu::cambiarPagina(int paso) {
    int nueva = pagina_ + paso;

    if (nueva < 0 || nueva >= numPaginas) {
        return;
    }

    pagina_ = nueva;
    sonarPop();

    // El boton bajo el raton puede haber desaparecido (primera o ultima pagina)
    if (guiaHover_ >= 0 && !botonVisible(guiaHover_)) {
        guiaHover_ = -1;
        actualizarCursor(false);
    }
}

// Ejecuta el boton "opcion" de la pantalla actual
void MainMenu::activar(int opcion) {
    if (screen_ == 1) {
        if (opcion == 0) {
            cambiarPagina(-1);
        }
        else if (opcion == 1) {
            cambiarPagina(1);
        }
        else {
            volver();
        }
        return;
    }

    if (screen_ == 2) {
        if (opcion == 3) {
            volver();
        }
        else {
            cerrarCon(opcion + 4);      // 4 = facil, 5 = medio, 6 = dificil
        }
        return;
    }

    if (opcion == 0) {
        cerrarCon(0);
    }
    else if (opcion == 1) {
        sonarPop();
        screen_ = 2;
        difficultySelected_ = 0;
    }
    else if (opcion == 2) {
        sonarPop();
        screen_ = 1;
        pagina_ = 0;
        guiaHover_ = -1;
    }
    else if (opcion == botonMinutos) {
        cambiarMinutos(1);
    }
    else {
        cerrarCon(3);
    }
}

void MainMenu::actualizarCursor(bool sobreBoton) {
    if (sobreBoton == manoActiva_) {
        return;
    }

    manoActiva_ = sobreBoton;

    if (sobreBoton && cursorMano_) {
        window_.setMouseCursor(*cursorMano_);
    }
    else if (!sobreBoton && cursorFlecha_) {
        window_.setMouseCursor(*cursorFlecha_);
    }
}

int MainMenu::run() {
    while (window_.isOpen()) {
        while (auto event = window_.pollEvent()) {
            if (event->is<Event::Closed>()) {
                resultado_ = 3;
                window_.close();
                break;
            }

            // Raton: pasar por encima marca el boton, clic izquierdo lo activa
            if (auto* movimiento = event->getIf<Event::MouseMoved>()) {
                int boton = buttonAt(window_.mapPixelToCoords(movimiento->position));
                actualizarCursor(boton >= 0);

                if (screen_ == 1) {
                    guiaHover_ = boton;
                }
                else if (boton >= 0) {
                    seleccion() = boton;
                }
            }

            if (auto* clic = event->getIf<Event::MouseButtonPressed>()) {
                if (clic->button == Mouse::Button::Left) {
                    int boton = buttonAt(window_.mapPixelToCoords(clic->position));

                    if (boton >= 0) {
                        if (screen_ != 1) {
                            seleccion() = boton;
                        }

                        // Minutos de muerte subita: mitad izquierda del boton baja, mitad derecha sube
                        if (screen_ == 0 && boton == botonMinutos) {
                            Vector2f punto = window_.mapPixelToCoords(clic->position);
                            cambiarMinutos(punto.x < anchoMenu / 2.f ? -1 : 1);
                        }
                        else {
                            activar(boton);
                        }
                    }
                }
            }

            if (auto* tecla = event->getIf<Event::KeyPressed>()) {
                Keyboard::Key codigo = tecla->code;

                if (screen_ == 1) {
                    // Como jugar: Q atras, N siguiente, X o Esc volver al menu (las flechas tambien pasan pagina)
                    if (codigo == Keyboard::Key::Q || codigo == Keyboard::Key::Left) {
                        cambiarPagina(-1);
                    }
                    else if (codigo == Keyboard::Key::N || codigo == Keyboard::Key::Right) {
                        cambiarPagina(1);
                    }
                    else if (codigo == Keyboard::Key::X || codigo == Keyboard::Key::Escape) {
                        volver();
                    }
                }
                // Menus: flechas o W/S para moverse, Enter/Espacio para elegir, Esc para volver
                else if (codigo == Keyboard::Key::Up || codigo == Keyboard::Key::W) {
                    mover(-1);
                }
                else if (codigo == Keyboard::Key::Down || codigo == Keyboard::Key::S) {
                    mover(1);
                }
                else if (codigo == Keyboard::Key::Enter || codigo == Keyboard::Key::Space) {
                    activar(seleccion());
                }
                // Minutos de muerte subita: izquierda/derecha (o A/D) con ese boton marcado
                else if (screen_ == 0 && selected_ == botonMinutos &&
                         (codigo == Keyboard::Key::Left || codigo == Keyboard::Key::A)) {
                    cambiarMinutos(-1);
                }
                else if (screen_ == 0 && selected_ == botonMinutos &&
                         (codigo == Keyboard::Key::Right || codigo == Keyboard::Key::D)) {
                    cambiarMinutos(1);
                }
                else if (codigo == Keyboard::Key::Escape && screen_ != 0) {
                    volver();
                }
            }

            if (!window_.isOpen()) {
                break;
            }
        }

        if (!window_.isOpen()) {
            break;
        }

        if (screen_ == 0) {
            draw();
        }
        else if (screen_ == 1) {
            drawGuia();
        }
        else {
            drawDifficulty();
        }
    }

    return resultado_;
}
