// physics_sandbox: always uses the REAL physics (see CMakeLists.txt).
//
// Headless determinism test (used by ctest):
//   physics_sandbox --headless [--scene <name>] [--ticks <n>] [--expect <hash>]
//   Runs the scene twice in two fresh worlds, hashes both final states and compares.
//   Exit code 0 = same hash (and equal to --expect if given), 1 = mismatch, 2 = scene error.
//
// Trace (exact numbers per tick, for checking the physics steps):
//   physics_sandbox --trace [--scene <name>] [--ticks <n>] [--at <t1,t2,...>]
//   Prints one CSV line per fruit per tick: tick, id, tier, x, y, vx, vy, speed, angleDeg, radius, touched, alive.
//   "tick" = ticks completed (0 = after the tick-0 actions, before any step). Speeds are in units/s.
//   --at prints only the listed ticks, e.g. --at 30,52,53,54. Merge events are printed as "# merge" lines.
//   Save it with:  physics_sandbox --trace --scene fall > fall_trace.csv
//
// Step checks (pass/fail, also run by ctest):
//   physics_sandbox --check step1|step2|all     see tests/PhysicsChecks.cpp
//
// Window mode (debug drawing):
//   physics_sandbox [--scene <name>]
//   Keys: P pause · N one tick while paused · R restart · F1 ids · F2 velocity · F3 rotation
//         H print the current hash to the console
//
// Scenes are read from assets/scenes/<name>.txt (default: determinism).

#include <SFML/Graphics.hpp>
#include <array>
#include <cstddef>
#include <exception>
#include <cstdint>
#include <cstdio>
#include <cmath>
#include <sstream>
#include <algorithm>
#include <iostream>
#include <optional>
#include <string>
#include <vector>
#include "core/Config.hpp"
#include "debug/DebugDraw.hpp"
#include "debug/Scene.hpp"
#include "debug/StateHash.hpp"
#include "physics/PhysicsWorld.hpp"
#include "PhysicsChecks.hpp"

namespace
{
    struct Args
    {
        bool          headless  = false;
        bool          bench = false;
        bool          trace = false;
        std::string   check;               // --check step1|step2|all
        std::vector<int> atTicks;          // --trace --at: only print these ticks (empty = all)
        std::string   sceneName = "determinism";
        int           ticks     = -1;      // -1 = use the scene's end tick
        bool          hasExpect = false;
        std::uint64_t expect    = 0;
    };

    struct StepTime
    {
        int fruitCount;
        double µs;
    };
    

    std::string hex(std::uint64_t h)
    {
        char buf[19];
        std::snprintf(buf, sizeof(buf), "0x%016llx", static_cast<unsigned long long>(h));
        return buf;
    }

    bool parseArgs(int argc, char* argv[], Args& a)
    {
        try {
        for (int i = 1; i < argc; ++i) {
            const std::string arg = argv[i];
            if (arg == "--headless") {
                a.headless = true;
            }else if (arg == "--bench"){
                a.bench = true;
            } else if (arg == "--check" && i + 1 < argc) {
                a.check = argv[++i];
            } else if (arg == "--trace") {
                a.trace = true;
            } else if (arg == "--at" && i + 1 < argc) {
                std::stringstream list(argv[++i]);
                std::string item;
                while (std::getline(list, item, ',')) a.atTicks.push_back(std::stoi(item));
            } else if (arg == "--scene" && i + 1 < argc) {
                a.sceneName = argv[++i];
            } else if (arg == "--ticks" && i + 1 < argc) {
                a.ticks = std::stoi(argv[++i]);
            } else if (arg == "--expect" && i + 1 < argc) {
                a.expect    = std::stoull(argv[++i], nullptr, 0);   // accepts 0x... or decimal
                a.hasExpect = true;
            } else {
                std::cerr << "Unknown or incomplete argument: " << arg << '\n';
                return false;
            }
        }
        } catch (const std::exception&) {   // stoi / stoull on text that is not a number
            std::cerr << "--ticks, --expect and --at need numbers\n";
            return false;
        }
        return true;
    }

    // Runs one full replay in a fresh world and returns the final hash.
    std::uint64_t runOnce(const debug::Scene& scene, int ticks)
    {
        PhysicsWorld world;
        debug::ScenePlayer player(scene);
        for (int t = 0; t < ticks; ++t) {
            player.tick(world);
            world.clearEvents();
        }
        return debug::hashWorld(world);
    }

    int runHeadless(const debug::Scene& scene, const Args& args)
    {
        const int ticks = args.ticks >= 0 ? args.ticks : scene.endTick;
        if (ticks < 0) {
            std::cerr << "No tick count: give --ticks <n> or add 'end,<tick>' to the scene.\n";
            return 2;
        }

        const std::uint64_t a = runOnce(scene, ticks);
        const std::uint64_t b = runOnce(scene, ticks);

        std::cout << "scene " << scene.path << ", " << ticks << " ticks\n"
                  << "run 1: " << hex(a) << '\n'
                  << "run 2: " << hex(b) << '\n';

        if (a != b) {
            std::cout << "FAIL: the two runs differ -> the simulation is not deterministic\n";
            return 1;
        }
        if (args.hasExpect && a != args.expect) {
            std::cout << "FAIL: expected " << hex(args.expect)
                      << " (physics changed since the baseline; re-save it if that was intended)\n";
            return 1;
        }
        std::cout << "OK\n";
        return 0;
    }

    int runBench(const debug::Scene& scene, const Args& args){
        const int ticks = args.ticks >= 0 ? args.ticks : scene.endTick;
        if (ticks < 0) {
            std::cerr << "No tick count: give --ticks <n> or add 'end,<tick>' to the scene.\n";
            return 2;
        }
        if (ticks < 60) {
            std::cerr << "Tick count less than 60: give --ticks <n> or add 'end,<tick>' to the scene with at least 60.\n";
            return 3;
        }

        PhysicsWorld physicsWorld;
        debug::ScenePlayer player(scene);
        
        using clock = std::chrono::steady_clock;
        using double_mc = std::chrono::duration<double, std::micro>;
        std::vector<StepTime> table;
        for(int i = 0; i < ticks; i++){
            if(i < 60){
                player.tick(physicsWorld);
                continue;
            }
            player.applyActions(physicsWorld);
            const auto start = clock::now();
            player.step(physicsWorld);
            const auto end = clock::now();
            const auto elapsed_double_mc = std::chrono::duration_cast<double_mc>(end - start);
            StepTime s = {physicsWorld.fruits().size(), elapsed_double_mc.count()};
            table.push_back(s);
        }

        std::vector<StepTime> tableFiltered;
        double total = 0;
        StepTime max = table[0];
        for(size_t i = 0; i < table.size(); i++){
            StepTime step = table[i];
            if(step.fruitCount < 10) continue;
            total += step.µs;
            if(step.µs > max.µs) max = step;
            tableFiltered.push_back(step);
        }
        double mean = total/tableFiltered.size();
    }

    // ---------------- Trace ----------------

    // One CSV line per alive-or-dead fruit, so a fruit that dies in a merge is still visible that tick.
    void printFruits(const PhysicsWorld& world, int tick)
    {
        constexpr double kRadToDeg = 57.29577951308232;
        for (const Fruit& f : world.fruits()) {
            const double vx = (static_cast<double>(f.pos.x) - f.prevPos.x) / cfg::subStepDT;   // units/s
            const double vy = (static_cast<double>(f.pos.y) - f.prevPos.y) / cfg::subStepDT;
            const double angleDeg = static_cast<double>(f.angle) * kRadToDeg;   // total angle, not wrapped: 720 = two turns clockwise
            std::printf("%d,%d,%d,%.4f,%.4f,%.3f,%.3f,%.3f,%.3f,%.4f,%d,%d\n",
                        tick, f.id, f.tier, f.pos.x, f.pos.y, vx, vy, std::sqrt(vx * vx + vy * vy),
                        angleDeg, f.currentRadius, f.touched ? 1 : 0, f.alive ? 1 : 0);
        }
    }

    void printMerges(const PhysicsWorld& world, int tick)
    {
        for (const MergeEvent& e : world.mergeEvents()) {
            std::printf("# merge at tick %d: ids %d + %d -> %s at (%.4f, %.4f)\n", tick, e.idA, e.idB,
                        e.watermelonPair ? "watermelon pair (no new fruit)" : ("tier " + std::to_string(e.createdTier)).c_str(),
                        e.pos.x, e.pos.y);
        }
    }

    int runTrace(const debug::Scene& scene, const Args& args)
    {
        const int ticks = args.ticks >= 0 ? args.ticks : scene.endTick;
        if (ticks < 0) {
            std::cerr << "No tick count: give --ticks <n> or add 'end,<tick>' to the scene.\n";
            return 2;
        }
        auto wanted = [&](int t) {
            return args.atTicks.empty() ||
                   std::find(args.atTicks.begin(), args.atTicks.end(), t) != args.atTicks.end();
        };

        PhysicsWorld world;
        debug::ScenePlayer player(scene);

        std::printf("# trace: %s, %d ticks. tick = ticks completed; v = (pos - prevPos) / subStepDT in units/s\n",
                    scene.path.c_str(), ticks);
        std::printf("tick,id,tier,x,y,vx,vy,speed,angleDeg,radius,touched,alive\n");

        for (int t = 0; t < ticks; ++t) {
            player.applyActions(world);
            if (t == 0 && wanted(0)) printFruits(world, 0);   // starting state, before any step

            player.step(world);
            if (wanted(t + 1)) {
                printMerges(world, t + 1);
                printFruits(world, t + 1);
            }
            world.clearEvents();
        }
        return 0;
    }

    int runWindow(const debug::Scene& scene)
    {
        sf::RenderWindow window(sf::VideoMode({1280u, 720u}), "Suika Versus - physics sandbox");
        window.setFramerateLimit(cfg::frameLimit);

        const std::array<std::string, 2> fontPaths = {"assets/fonts/font.ttf", "C:/Windows/Fonts/arial.ttf"};
        sf::Font font;
        bool fontOk = false;
        for (const auto& path : fontPaths) {
            if (font.openFromFile(path)) { fontOk = true; break; }
        }
        if (!fontOk) std::cerr << "No font found: ids and text are not drawn\n";

        // One board in the middle: 640 x 720 px keeps the 560:630 ratio of the board view.
        const sf::View board = debug::boardView(sf::FloatRect({0.25f, 0.f}, {0.5f, 1.f}));
        const sf::View screen = window.getDefaultView();

        PhysicsWorld world;
        debug::ScenePlayer player(scene);
        debug::DebugDrawOptions opts;

        sf::Clock   clock;
        float       accumulator = 0.f;
        bool        paused      = false;
        std::size_t mergeTotal  = 0;

        auto runTick = [&]() {
            player.tick(world);
            mergeTotal += world.mergeEvents().size();
            world.clearEvents();
        };
        auto restart = [&]() {
            world.clear();
            player.reset();
            accumulator = 0.f;
            mergeTotal  = 0;
        };

        while (window.isOpen()) {
            while (const std::optional event = window.pollEvent()) {
                if (event->is<sf::Event::Closed>()) {
                    window.close();
                } else if (const auto* key = event->getIf<sf::Event::KeyPressed>()) {
                    switch (key->scancode) {
                        case sf::Keyboard::Scan::P:  paused = !paused; break;
                        case sf::Keyboard::Scan::N:  if (paused) runTick(); break;
                        case sf::Keyboard::Scan::R:  restart(); break;
                        case sf::Keyboard::Scan::F1: opts.showIds      = !opts.showIds; break;
                        case sf::Keyboard::Scan::F2: opts.showVelocity = !opts.showVelocity; break;
                        case sf::Keyboard::Scan::F3: opts.showRotation = !opts.showRotation; break;
                        case sf::Keyboard::Scan::H:
                            std::cout << "tick " << player.currentTick() << ": " << hex(debug::hashWorld(world)) << '\n';
                            break;
                        default: break;
                    }
                }
            }

            const float frameSeconds = clock.restart().asSeconds();
            if (!paused) {
                accumulator += frameSeconds;
                int ticksThisFrame = 0;
                while (accumulator >= cfg::tickDT && ticksThisFrame < cfg::maxTicksPerFrame) {
                    runTick();
                    accumulator -= cfg::tickDT;
                    ++ticksThisFrame;
                }
                if (ticksThisFrame == cfg::maxTicksPerFrame) accumulator = 0.f;
            }

            window.clear(sf::Color(30, 30, 40));

            window.setView(board);
            debug::drawWorld(window, world, fontOk ? &font : nullptr, opts);

            window.setView(screen);
            if (fontOk) {
                sf::Text info(font, "", 18);
                info.setFillColor(sf::Color::White);
                info.setPosition({12.f, 12.f});
                info.setString("Scene: " + scene.path
                               + "\nTick: " + std::to_string(player.currentTick())
                               + (scene.endTick >= 0 ? " / " + std::to_string(scene.endTick) : std::string())
                               + "\nFruits: " + std::to_string(world.fruits().size())
                               + "\nMerges: " + std::to_string(mergeTotal)
                               + (paused ? "\nPAUSED (N = one tick)" : "")
                               + (player.finished() ? "\nFINISHED (R = restart)" : "")
                               + "\n\nP pause  N step  R restart\nF1 ids  F2 velocity  F3 rotation\nH print hash");
                window.draw(info);
            }
            window.display();
        }
        return 0;
    }
}

int main(int argc, char* argv[])
{
    Args args;
    if (!parseArgs(argc, argv, args)) return 2;
    if (!args.check.empty()) return checks::run(args.check);   // builds its own scenes

    const std::string path = "assets/scenes/" + args.sceneName + ".txt";
    debug::Scene scene;
    std::vector<std::string> errors;
    if (!debug::loadScene(path, scene, errors)) {
        for (const std::string& e : errors) std::cerr << e << '\n';
        std::cerr << "Scene not loaded.\n";
        return 2;
    }

    if (args.trace) return runTrace(scene, args);
    return args.headless ? runHeadless(scene, args) : runWindow(scene);
}
