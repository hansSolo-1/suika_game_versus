#include "debug/Scene.hpp"

#include <algorithm>
#include <exception>
#include <fstream>
#include <sstream>
#include <utility>
#include "core/Config.hpp"

namespace
{
    constexpr int kTierCount = 11;   // tiers 0-10 (cherry to watermelon), see FruitTypes.hpp

    std::string trim(const std::string& s)
    {
        const char* ws = " \t\r\n";          // \r: files saved with Windows line endings
        const std::size_t b = s.find_first_not_of(ws);
        if (b == std::string::npos) return {};
        const std::size_t e = s.find_last_not_of(ws);
        return s.substr(b, e - b + 1);
    }

    std::vector<std::string> split(const std::string& s, char sep)
    {
        std::vector<std::string> fields;
        std::istringstream ss(s);
        std::string field;
        while (std::getline(ss, field, sep)) fields.push_back(trim(field));
        return fields;
    }

    // The whole text must be a number: "12a" or "" are rejected instead of throwing.
    bool toInt(const std::string& text, int& out)
    {
        try {
            std::size_t used = 0;
            out = std::stoi(text, &used);
            return used == text.size();
        } catch (const std::exception&) {
            return false;
        }
    }

    bool toFloat(const std::string& text, float& out)
    {
        try {
            std::size_t used = 0;
            out = std::stof(text, &used);
            return used == text.size();
        } catch (const std::exception&) {
            return false;
        }
    }
}

namespace debug
{
    bool loadScene(const std::string& path, Scene& out, std::vector<std::string>& errors)
    {
        out = Scene{};
        out.path = path;

        std::ifstream file(path);
        if (!file) {
            errors.push_back(path + ": cannot open file");
            return false;
        }

        const std::size_t errorsBefore = errors.size();
        std::string raw;
        int lineNo = 0;

        while (std::getline(file, raw)) {
            ++lineNo;
            const std::string line = trim(raw);
            if (line.empty() || line[0] == '#') continue;

            const std::vector<std::string> f = split(line, ',');
            auto fail = [&](const std::string& msg) {
                errors.push_back(path + ":" + std::to_string(lineNo) + ": " + msg + "   -> \"" + line + "\"");
            };

            // end,<tick>
            if (f[0] == "end") {
                int t = 0;
                if (f.size() != 2 || !toInt(f[1], t) || t < 0) { fail("expected: end,<tick>"); continue; }
                out.endTick = t;
                continue;
            }

            if (f.size() < 4) { fail("expected: tick,place,tier,x,y  or  tick,drop,tier,x"); continue; }

            SceneAction a;
            a.line = lineNo;

            if (!toInt(f[0], a.tick) || a.tick < 0) { fail("tick must be an integer >= 0"); continue; }

            if      (f[1] == "place") a.type = ActionType::Place;
            else if (f[1] == "drop")  a.type = ActionType::Drop;
            else { fail("unknown action '" + f[1] + "' (use place or drop)"); continue; }

            if (!toInt(f[2], a.tier) || a.tier < 0 || a.tier >= kTierCount) {
                fail("tier must be an integer from 0 to " + std::to_string(kTierCount - 1));
                continue;
            }

            if (!toFloat(f[3], a.x) || a.x < cfg::leftWall || a.x > cfg::rightWall) {
                fail("x must be a number inside the box");
                continue;
            }

            if (a.type == ActionType::Place) {
                if (f.size() != 5 || !toFloat(f[4], a.y) || a.y < 0.f || a.y > cfg::floorY) {
                    fail("place needs y, a number from 0 to floorY");
                    continue;
                }
            } else {
                if (f.size() != 4) { fail("drop takes no y (it always starts at dropY)"); continue; }
                a.y = cfg::dropY;
            }

            out.actions.push_back(a);
        }

        // Equal ticks keep file order, so the same file always gives the same insertion order.
        std::stable_sort(out.actions.begin(), out.actions.end(), [](const SceneAction& l, const SceneAction& r) { return l.tick < r.tick; });

        return errors.size() == errorsBefore;
    }

    ScenePlayer::ScenePlayer(Scene scene) : scene_(std::move(scene)) {}

    bool ScenePlayer::finished() const
    {
        return scene_.endTick >= 0 && tick_ >= scene_.endTick;
    }

    void ScenePlayer::reset()
    {
        next_ = 0;
        tick_ = 0;
    }

    void ScenePlayer::tick(PhysicsWorld& world)
    {
        if (finished()) return;
        applyActions(world);
        step(world);
    }

    void ScenePlayer::applyActions(PhysicsWorld& world){
        if (finished()) return;

        const std::vector<SceneAction>& actions = scene_.actions;
        // Actions are sorted and every tick is visited once, so only "== tick_" can match here.
        while (next_ < actions.size() && actions[next_].tick == tick_) {
            const SceneAction& a = actions[next_];
            world.addFruit(a.tier, Vec2{a.x, a.y}, Vec2{a.x, a.y});
            ++next_;
        }
    }

    void ScenePlayer::step(PhysicsWorld& world){
        if (finished()) return;
        world.step();
        ++tick_;
    }
}
