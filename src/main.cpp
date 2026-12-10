#include "game/Game.hpp"
#include "game/Board.hpp"
#include "ai/RandomAIController.hpp"
#include <iostream>
#include <string>
#include <vector>

#include <SFML/Graphics.hpp>
#include <array>
#include <cstddef>
#include <iostream>
#include <optional>
#include <string>
#include <vector>
#include "core/Config.hpp"
#include "debug/DebugDraw.hpp"
#include "debug/Scene.hpp"
#include "physics/PhysicsWorld.hpp"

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

int main(int argc, char* argv[]) {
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

    Game juego(randomAI);
    juego.run();

    // --- Load the scene once, before the loop ---
    debug::Scene scene;
    std::vector<std::string> errors;
    if (!debug::loadScene(scenePath, scene, errors)) {
        for (const std::string& e : errors) std::cerr << e << '\n';
        std::cerr << "Scene not loaded: fix the lines above.\n";
        return 1;
    }
    debug::ScenePlayer player(scene);
    PhysicsWorld world;

    // --- Step 0.6: window ---
    sf::RenderWindow window(sf::VideoMode({1280u, 720u}), "Suika Versus");
    window.setFramerateLimit(60);

    // --- Step 0.7: font with fallback ---
    const std::array<std::string, 2> fontPaths = {
        "assets/fonts/font.ttf",
        "C:/Windows/Fonts/arial.ttf"
    };
    sf::Font font;
    std::string loadedPath;
    for (const auto& path : fontPaths) {
        if (font.openFromFile(path)) {
            loadedPath = path;
            break;
        }
    }
    if (loadedPath.empty()) {
        std::cerr << "No font found\n";
        return 1;
    }

    sf::Text info(font, "", 22);   // SFML 3: sf::Text needs the font in the constructor
    info.setFillColor(sf::Color::White);
    info.setPosition({20.f, 20.f});

    // --- Debug drawing: one board in the middle (640 x 720 px keeps the 560:630 board-view ratio) ---
    const sf::View boardView  = debug::boardView(sf::FloatRect({0.25f, 0.f}, {0.5f, 1.f}));
    const sf::View screenView = window.getDefaultView();
    bool showDebug = true;

    // --- Fixed-tick loop state ---
    sf::Clock   clock;
    float       accumulator = 0.f;   // real seconds not yet turned into ticks
    bool        paused      = false;
    float       timeScale  = 1.f;
    std::size_t mergeTotal  = 0;
    float slowMotion[4] = {1.f, 0.5f, 0.25f, 0.1f};
    int slMCount = 0;

    auto runTick = [&]() {
        player.tick(world);
        mergeTotal += world.mergeEvents().size();
        world.clearEvents();          // the caller reads and clears the events every tick
    };

    auto restart = [&]() {
        world.clear();
        player.reset();
        accumulator = 0.f;
        mergeTotal  = 0;
    };

    while (window.isOpen()) {
        // SFML 3: events are std::optional<sf::Event>, queried by type
        while (const std::optional event = window.pollEvent()) {
            if (event->is<sf::Event::Closed>()) {
                window.close();
            } else if (const auto* key = event->getIf<sf::Event::KeyPressed>()) {
                if (key->scancode == sf::Keyboard::Scan::P) paused = !paused;
                else if (key->scancode == sf::Keyboard::Scan::S) timeScale = slowMotion[++slMCount % 4];
                else if (key->scancode == sf::Keyboard::Scan::N && paused) runTick();
                else if (key->scancode == sf::Keyboard::Scan::R) restart();
                else if (key->scancode == sf::Keyboard::Scan::F1) showDebug = !showDebug;
            }
        }

        // Real time only decides HOW MANY ticks run; every tick is exactly cfg::tickDT.
        const float frameSeconds = clock.restart().asSeconds();
        if (!paused) {
            accumulator += (frameSeconds * timeScale);
            int ticksThisFrame = 0;
            while (accumulator >= cfg::tickDT && ticksThisFrame < cfg::maxTicksPerFrame) {
                runTick();
                accumulator -= cfg::tickDT;
                ++ticksThisFrame;
            }
            if (ticksThisFrame == cfg::maxTicksPerFrame) accumulator = 0.f;   // drop backlog after a slow frame
        }

        info.setString("Scene: " + scenePath
                        + "\nTick: " + std::to_string(player.currentTick())
                        + (scene.endTick >= 0 ? " / " + std::to_string(scene.endTick) : std::string())
                        + " Speed x" + std::to_string(timeScale)
                        + "\nFruits: " + std::to_string(world.fruits().size())
                        + "\nMerges: " + std::to_string(mergeTotal)
                        + (paused ? "\nPAUSED (N = one tick)" : "")
                        + (player.finished() ? "\nFIN (R = restart)" : ""));

        window.clear(sf::Color(30, 30, 40));
        if (showDebug) {
            window.setView(boardView);
            debug::drawWorld(window, world, &font);
            window.setView(screenView);
        }
        window.draw(info);
        window.display();
    }
    return 0;
}
