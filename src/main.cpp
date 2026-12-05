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

// Usage: suika [--scene <name>]      loads assets/scenes/<name>.txt (default: test1)
// Keys:  P pause/resume · N one tick while paused · R restart the scene · F1 debug drawing on/off

int main(int argc, char* argv[])
{
    // --- Scene name from the command line ---
    std::string sceneName = "test1";
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--scene" && i + 1 < argc) sceneName = argv[++i];
    }
    const std::string scenePath = "assets/scenes/" + sceneName + ".txt";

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
    const array<string, 2> fontPaths = 
    {
        "assets/fonts/font.ttf",
        "C:/Windows/Fonts/arial.ttf"
    };
    sf::Font font;
    string loadedPath;
    for (const auto& path : fontPaths) {
        if (font.openFromFile(path)) {
            loadedPath = path;
            break;
        }
    }
    if (loadedPath.empty()) {
        cerr << "No font found\n";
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

    while (window.isOpen())
    {
        // SFML 3: events are std::optional<sf::Event>, queried by type
        while (const optional event = window.pollEvent())
        {
            if (event->is<sf::Event::Closed>())
            {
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
