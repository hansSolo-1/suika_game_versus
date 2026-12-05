#pragma once
// Scene loader for physics tests.
// A scene is a text file of timed actions, replayed tick by tick so every test is repeatable.
//
// File format (one action per line, spaces allowed around commas):
//   # comment
//   tick,place,tier,x,y     -> put a fruit at (x, y) with zero velocity (test setups)
//   tick,drop,tier,x        -> drop a fruit at x from the held height cfg::dropY (like a real drop)
//   end,tick                -> optional: stop stepping when this tick is reached
//
// No SFML here: it can be used by the game, the physics sandbox and headless tests.

#include <cstddef>
#include <string>
#include <vector>
#include "physics/PhysicsWorld.hpp"

namespace debug
{
    enum class ActionType { Place, Drop };

    struct SceneAction
    {
        int        tick = 0;
        ActionType type = ActionType::Place;
        int        tier = 0;
        float      x    = 0.f;
        float      y    = 0.f;
        int        line = 0;     // line number in the file, for messages
    };

    struct Scene
    {
        std::string              path;
        std::vector<SceneAction> actions;      // sorted by tick, file order kept for equal ticks
        int                      endTick = -1; // -1 = no end, keep stepping
    };

    // Reads and validates a scene file.
    // Returns true only if the file opened and every line was valid.
    // Each problem is added to 'errors' as "path:line: message".
    bool loadScene(const std::string& path, Scene& out, std::vector<std::string>& errors);

    // Replays a scene on a PhysicsWorld, one tick per call.
    class ScenePlayer
    {
    public:
        explicit ScenePlayer(Scene scene);

        // Applies every action scheduled for the current tick, steps the world once,
        // and advances the tick counter. Does nothing once the scene has finished.
        void tick(PhysicsWorld& world);

        // The two halves of tick(), so the bench can time only the physics step.
        // Call applyActions, then step, once per tick. Both do nothing once the scene has finished.
        void applyActions(PhysicsWorld& world);   // adds the fruits scheduled for the current tick
        void step(PhysicsWorld& world);           // steps the world once and advances the tick counter

        // Back to tick 0. The caller must also clear the world.
        void reset();

        int          currentTick() const { return tick_; }
        bool         finished() const;
        const Scene& scene() const { return scene_; }

    private:
        Scene       scene_;
        std::size_t next_ = 0;   // index of the next action to apply
        int         tick_ = 0;
    };
}
