// physics_bench: times the physics step per tick, for comparing contact methods.
//
// Two executables are built from this same file (see CMakeLists.txt):
//   physics_bench         your current contacts (sweep-and-prune + neighbour list)
//   physics_bench_brute   the same physics compiled with PHYSICS_BRUTE_FORCE (every pair, every substep)
//
// Usage (run from the exe folder, so assets/scenes/ is found; use a Release build):
//   physics_bench                              default scenes: test3 bench30 bench40 bench60 bench90
//   physics_bench --runs 9 bench40 bench90     choose scenes and number of runs
//
// Each scene is split in two phases, timed separately:
//   fill  = from the first action to the last one (fruits falling and landing, many rebuilds)
//   full  = from 2 s after the last action to the end (all fruits on the board, pile settling)
// Every scene runs --runs times in a fresh world; the table shows the median run (less noise than the mean)
// and the fastest run. The hash at the end must be IDENTICAL in both executables: same simulation,
// only the way of finding pairs changes. If it differs, the speed comparison is meaningless.
//
// No SFML: it only needs the physics, the scene loader and the state hash.

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
#include "debug/Scene.hpp"
#include "debug/StateHash.hpp"
#include "physics/PhysicsWorld.hpp"

namespace
{
    using Clock = std::chrono::steady_clock;

    struct RunResult
    {
        double fillUs = 0.0;   // µs per tick in the fill phase
        double fullUs = 0.0;   // µs per tick in the full phase
        std::size_t fruits = 0;
        std::uint64_t hash = 0;
    };

    double microseconds(Clock::duration d) { return std::chrono::duration<double, std::micro>(d).count(); }

    RunResult runOnce(const debug::Scene& scene, int firstAction, int lastAction)
    {
        PhysicsWorld world;
        debug::ScenePlayer player(scene);
        const int fullStart = lastAction + 120;   // 2 s for the last fruit to land
        Clock::duration fill{}, full{};
        int fillTicks = 0, fullTicks = 0;

        for (int t = 0; t < scene.endTick; ++t) {
            player.applyActions(world);            // adding fruits is not physics: not timed
            const Clock::time_point start = Clock::now();
            player.step(world);
            const Clock::duration took = Clock::now() - start;
            world.clearEvents();

            if (t >= firstAction && t <= lastAction) { fill += took; ++fillTicks; }
            else if (t >= fullStart)                 { full += took; ++fullTicks; }
        }

        RunResult r;
        r.fillUs = fillTicks > 0 ? microseconds(fill) / fillTicks : 0.0;
        r.fullUs = fullTicks > 0 ? microseconds(full) / fullTicks : 0.0;
        r.fruits = world.fruits().size();
        r.hash   = debug::hashWorld(world);
        return r;
    }

    double median(std::vector<double> v)
    {
        std::sort(v.begin(), v.end());
        return v[v.size() / 2];
    }
}

int main(int argc, char* argv[])
{
    int runs = 7;
    std::vector<std::string> names;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--runs" && i + 1 < argc) runs = std::max(1, std::atoi(argv[++i]));
        else names.push_back(arg);
    }
    if (names.empty()) names = {"test3", "bench30", "bench40", "bench60", "bench90"};

#ifdef PHYSICS_BRUTE_FORCE
    std::printf("contacts: BRUTE FORCE (every pair, every substep)\n");
#else
    std::printf("contacts: SWEEP-AND-PRUNE + NEIGHBOUR LIST\n");
#endif
#ifdef NDEBUG
    std::printf("build: Release, %d runs per scene, median and fastest run\n\n", runs);
#else
    std::printf("build: DEBUG - timings are not representative, use a Release build. %d runs per scene\n\n", runs);
#endif
    std::printf("%-9s %6s | %-26s | %-26s | %s\n", "scene", "fruits", "fill: us/tick median (min)", "full: us/tick median (min)", "final hash");

    int exitCode = 0;
    for (const std::string& name : names) {
        const std::string path = "assets/scenes/" + name + ".txt";
        debug::Scene scene;
        std::vector<std::string> errors;
        if (!debug::loadScene(path, scene, errors) || scene.endTick <= 0 || scene.actions.empty()) {
            std::printf("%-9s could not load %s (or it has no actions / no 'end' line)\n", name.c_str(), path.c_str());
            exitCode = 2;
            continue;
        }
        const int firstAction = scene.actions.front().tick;
        const int lastAction  = scene.actions.back().tick;

        runOnce(scene, firstAction, lastAction);   // warm-up run, not counted (caches, page faults)

        std::vector<double> fill, full;
        RunResult last;
        for (int r = 0; r < runs; ++r) {
            last = runOnce(scene, firstAction, lastAction);
            fill.push_back(last.fillUs);
            full.push_back(last.fullUs);
        }
        char fillText[40], fullText[40];
        std::snprintf(fillText, sizeof fillText, "%8.2f (%.2f)", median(fill), *std::min_element(fill.begin(), fill.end()));
        std::snprintf(fullText, sizeof fullText, "%8.2f (%.2f)", median(full), *std::min_element(full.begin(), full.end()));
        std::printf("%-9s %6zu | %-26s | %-26s | 0x%016llx\n", name.c_str(), last.fruits, fillText, fullText,
                    static_cast<unsigned long long>(last.hash));
    }
    return exitCode;
}
