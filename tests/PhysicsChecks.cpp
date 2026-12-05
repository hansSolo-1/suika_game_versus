#include "PhysicsChecks.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>
#include "core/Config.hpp"
#include "debug/Scene.hpp"
#include "physics/FruitTypes.hpp"
#include "physics/PhysicsWorld.hpp"

namespace
{
    // ---------------- helpers ----------------

    float radiusOfTier(int tier) { return fruitTypes[static_cast<std::size_t>(tier)].radius; }
    float restY(float r)         { return cfg::floorY - r; }

    debug::SceneAction place(int tick, int tier, float x, float y)
    {
        debug::SceneAction a;
        a.tick = tick; a.type = debug::ActionType::Place; a.tier = tier; a.x = x; a.y = y;
        return a;
    }

    debug::Scene makeScene(const std::string& name, std::vector<debug::SceneAction> actions, int endTick)
    {
        debug::Scene s;
        s.path    = "(built in code) " + name;
        s.actions = std::move(actions);
        s.endTick = endTick;
        return s;
    }

    // Velocity in units/s from the last Verlet displacement.
    double vx(const Fruit& f) { return (static_cast<double>(f.pos.x) - f.prevPos.x) / cfg::subStepDT; }
    double vy(const Fruit& f) { return (static_cast<double>(f.pos.y) - f.prevPos.y) / cfg::subStepDT; }
    double spin(const Fruit& f) { return (static_cast<double>(f.angle) - f.prevAngle) / cfg::subStepDT; }   // rad/s

    // Runs a scene and calls onTick(ticksCompleted, world) after every tick.
    void simulate(const debug::Scene& scene, int ticks,
                  const std::function<void(int, const PhysicsWorld&)>& onTick)
    {
        PhysicsWorld world;
        debug::ScenePlayer player(scene);
        for (int t = 0; t < ticks; ++t) {
            player.applyActions(world);
            player.step(world);
            world.clearEvents();
            onTick(t + 1, world);
        }
    }

    struct Report
    {
        int passed = 0;
        int failed = 0;

        void result(bool ok, const std::string& name, const std::string& detail)
        {
            std::printf("  %s  %s\n        %s\n", ok ? "PASS" : "FAIL", name.c_str(), detail.c_str());
            (ok ? passed : failed)++;
        }
    };

    std::string fmt(const char* f, double a)                     { char b[160]; std::snprintf(b, sizeof b, f, a); return b; }
    std::string fmt(const char* f, double a, double b2)          { char b[160]; std::snprintf(b, sizeof b, f, a, b2); return b; }
    std::string fmt(const char* f, double a, double b2, double c) { char b[200]; std::snprintf(b, sizeof b, f, a, b2, c); return b; }

    // Five fruits, tiers 0-4, at the drop height, 80 units apart: they never touch.
    debug::Scene fallScene()
    {
        std::vector<debug::SceneAction> a;
        for (int tier = 0; tier < 5; ++tier) a.push_back(place(0, tier, 40.f + 80.f * static_cast<float>(tier), cfg::dropY));
        return makeScene("fall", a, 120);
    }

    // ---------------- step 1: free fall ----------------
    // Expected values come from Verlet with g = 1279, dt = 1/480 s, damping 1.0, in 32-bit floats.

    void step1(Report& rep)
    {
        std::printf("\nStep 1: free fall\n");
        const int   expectedContact[5] = {54, 54, 53, 53, 52};
        const double y30 = 201.558, v30 = 639.67;

        double worstY30 = 0.0, worstV30 = 0.0;
        int    contact[5] = {-1, -1, -1, -1, -1};
        double worstRest = 0.0;

        simulate(fallScene(), 120, [&](int tick, const PhysicsWorld& w) {
            const auto& fr = w.fruits();
            for (std::size_t i = 0; i < fr.size() && i < 5; ++i) {
                const Fruit& f = fr[i];
                const double rest = restY(f.currentRadius);
                if (tick == 30) {
                    worstY30 = std::max(worstY30, std::fabs(static_cast<double>(f.pos.y) - y30));
                    worstV30 = std::max(worstV30, std::fabs(vy(f) - v30));
                }
                if (contact[i] < 0 && f.pos.y >= rest - 1e-3) contact[i] = tick;
                if (tick == 120) worstRest = std::max(worstRest, std::fabs(static_cast<double>(f.pos.y) - rest));
            }
        });

        rep.result(worstY30 < 0.02 && worstV30 < 0.2, "tick 30: y = 201.558 and speed = 639.67 for all tiers",
                   fmt("worst error: y %.4f (limit 0.02), speed %.3f units/s (limit 0.2)", worstY30, worstV30));

        bool contactOk = true;
        std::string got;
        for (int i = 0; i < 5; ++i) {
            contactOk = contactOk && contact[i] == expectedContact[i];
            got += std::to_string(contact[i]) + (i < 4 ? ", " : "");
        }
        rep.result(contactOk, "floor contact during ticks 54, 54, 53, 53, 52 (tiers 0-4)", "got " + got);

        rep.result(worstRest < 0.01, "resting at y = 560 - r", fmt("worst error at tick 120: %.4f (limit 0.01)", worstRest));
    }

    // ---------------- step 2: floor and walls, no bounce ----------------

    void step2(Report& rep)
    {
        std::printf("\nStep 2: floor and walls, no bounce\n");

        // 2.1 No rebound on the floor: after contact a fruit never moves up and never sinks.
        {
            int    contact[5] = {-1, -1, -1, -1, -1};
            double maxUp = 0.0, maxSink = 0.0, minVy = 0.0;
            simulate(fallScene(), 120, [&](int tick, const PhysicsWorld& w) {
                const auto& fr = w.fruits();
                for (std::size_t i = 0; i < fr.size() && i < 5; ++i) {
                    const Fruit& f = fr[i];
                    const double rest = restY(f.currentRadius);
                    if (contact[i] < 0 && f.pos.y >= rest - 1e-3) contact[i] = tick;
                    if (contact[i] < 0) continue;
                    maxUp   = std::max(maxUp, rest - f.pos.y);     // > 0 = above the floor again (bounce)
                    maxSink = std::max(maxSink, f.pos.y - rest);   // > 0 = inside the floor at the end of a tick
                    minVy   = std::min(minVy, vy(f));              // < 0 = moving up
                }
            });
            rep.result(maxUp < 0.01 && maxSink < 0.01 && minVy > -0.5,
                       "floor: no rebound after a drop from y = 41 (impact ~1,110-1,140 units/s)",
                       fmt("highest lift %.4f, deepest sink %.4f (limits 0.01), most upward speed %.3f units/s (limit -0.5)",
                           maxUp, maxSink, minVy));
        }

        // 2.2 A fruit placed at rest stays exactly still.
        {
            std::vector<debug::SceneAction> a;
            for (int tier = 0; tier < 5; ++tier)
                a.push_back(place(0, tier, 40.f + 80.f * static_cast<float>(tier), restY(radiusOfTier(tier))));
            double maxMove = 0.0;
            simulate(makeScene("rest", a, 600), 600, [&](int, const PhysicsWorld& w) {
                const auto& fr = w.fruits();
                for (std::size_t i = 0; i < fr.size(); ++i) {
                    const double x0 = 40.0 + 80.0 * static_cast<double>(i);
                    const double y0 = restY(radiusOfTier(static_cast<int>(i)));
                    maxMove = std::max({maxMove, std::fabs(fr[i].pos.x - x0), std::fabs(fr[i].pos.y - y0)});
                }
            });
            rep.result(maxMove < 1e-3, "floor: fruits placed at rest stay still for 600 ticks (10 s)",
                       fmt("largest movement %.6f units (limit 0.001)", maxMove));
        }

        // 2.3 A fruit touching a wall falls straight down and lands.
        {
            const float r = radiusOfTier(4);
            const float xl = cfg::leftWall + r, xr = cfg::rightWall - r;
            double maxDx = 0.0, endErr = 0.0;
            simulate(makeScene("wall slide", {place(0, 4, xl, cfg::dropY), place(0, 4, xr, cfg::dropY)}, 120), 120,
                     [&](int tick, const PhysicsWorld& w) {
                         const auto& fr = w.fruits();
                         if (fr.size() < 2) return;
                         maxDx = std::max({maxDx, std::fabs(static_cast<double>(fr[0].pos.x) - xl),
                                          std::fabs(static_cast<double>(fr[1].pos.x) - xr)});
                         if (tick == 120) endErr = std::max(std::fabs(static_cast<double>(fr[0].pos.y) - restY(r)),
                                                           std::fabs(static_cast<double>(fr[1].pos.y) - restY(r)));
                     });
            rep.result(maxDx < 1e-3 && endErr < 0.01, "walls: a persimmon touching each wall falls straight and lands",
                       fmt("largest sideways movement %.6f (limit 0.001), landing error %.4f (limit 0.01)", maxDx, endErr));
        }

        // 2.4 A fruit placed overlapping the left wall (the cursor limit x = 26.9 is smaller than the radius of
        //     tiers 2-4) is pushed back inside without being launched across the box.
        //     Original game: a persimmon at the limit drifted to about x = 64.5 and stayed near the wall (c3).
        for (int tier = 2; tier <= 4; ++tier) {
            const float r = radiusOfTier(tier);
            double minInside = 1e9, maxVx = 0.0, endX = 0.0;
            simulate(makeScene("wall overlap", {place(0, tier, cfg::minCursor, restY(r))}, 180), 180,
                     [&](int tick, const PhysicsWorld& w) {
                         const Fruit& f = w.fruits().front();
                         minInside = std::min(minInside, static_cast<double>(f.pos.x) - (cfg::leftWall + r));
                         maxVx     = std::max(maxVx, std::fabs(vx(f)));
                         if (tick == 180) endX = f.pos.x;
                     });
            const bool ok = minInside > -0.01 && maxVx < 300.0 && endX >= r - 0.01 && endX <= r + 30.0;
            rep.result(ok, "walls: tier " + std::to_string(tier) + " placed at x = 26.9 (overlapping the wall) is pushed inside, not launched",
                       fmt("end x %.2f (allowed %.1f to %.1f), ", endX, r, r + 30.0) +
                       fmt("fastest sideways speed %.1f units/s (limit 300), deepest in wall at a tick end %.3f",
                           maxVx, minInside < 0.0 ? -minInside : 0.0));
        }

        // 2.5 Every fruit of the determinism scene stays inside the box at the end of every tick.
        {
            debug::Scene scene;
            std::vector<std::string> errors;
            if (!debug::loadScene("assets/scenes/determinism.txt", scene, errors)) {
                rep.result(false, "walls: everything stays inside (determinism scene)",
                           "could not load assets/scenes/determinism.txt (run from the exe folder)");
                return;
            }
            double worst = 0.0;
            int worstTick = 0;
            simulate(scene, scene.endTick, [&](int tick, const PhysicsWorld& w) {
                for (const Fruit& f : w.fruits()) {
                    if (!f.alive) continue;
                    const double r = f.currentRadius;
                    const double out = std::max({(cfg::leftWall + r) - f.pos.x,
                                                 f.pos.x - (cfg::rightWall - r),
                                                 f.pos.y - (cfg::floorY - r), 0.0});
                    if (out > worst) { worst = out; worstTick = tick; }
                }
            });
            rep.result(worst < 0.01, "walls: every fruit of the determinism scene stays inside at every tick end",
                       fmt("deepest outside %.4f units (limit 0.01) at tick %.0f", worst, static_cast<double>(worstTick)));
        }
    }

    // ---------------- step 4: fruit-fruit friction ----------------
    // addFruit only creates fruits at rest, so every scene here gets its motion from gravity:
    // a small fruit (tier 2, r 28.1) dropped onto a bigger one (tier 4, r 39.1) resting on the floor.
    // Without fruit-fruit friction the contact force points through both centers, so the small fruit
    // could not start spinning until it reached the floor.

    // B rests on the floor at x = 200; A starts 20 units above it, shifted right by 'offset'.
    debug::Scene dropOnto(float offset, int endTick)
    {
        const float rB = radiusOfTier(4), rA = radiusOfTier(2);
        return makeScene("drop onto", {place(0, 4, 200.f, restY(rB)),
                                       place(0, 2, 200.f + offset, restY(rB) - rB - rA - 20.f)}, endTick);
    }

    // Slip speed at the contact point, same formula as PhysicsWorld::slip_ (units/s).
    // n points from A to B, cpA = n*rA, cpB = -n*rB, t = perp(n).
    double contactSlip(const Fruit& a, const Fruit& b)
    {
        const double dx = static_cast<double>(b.pos.x) - a.pos.x, dy = static_cast<double>(b.pos.y) - a.pos.y;
        const double d  = std::sqrt(dx * dx + dy * dy);
        const double nx = dx / d, ny = dy / d, tx = -ny, ty = nx;
        const double rA = a.currentRadius, rB = b.currentRadius;
        // velocity of a point at offset c on a spinning fruit: v + perp(c) * w, with perp(c) = (-c.y, c.x)
        const double pAx = vx(a) - (ny * rA) * spin(a), pAy = vy(a) + (nx * rA) * spin(a);
        const double pBx = vx(b) + (ny * rB) * spin(b), pBy = vy(b) - (nx * rB) * spin(b);
        return (pAx - pBx) * tx + (pAy - pBy) * ty;
    }

    double gapBetween(const Fruit& a, const Fruit& b)
    {
        const double dx = static_cast<double>(b.pos.x) - a.pos.x, dy = static_cast<double>(b.pos.y) - a.pos.y;
        return std::sqrt(dx * dx + dy * dy) - a.currentRadius - b.currentRadius;
    }

    void step4(Report& rep)
    {
        std::printf("\nStep 4: fruit-fruit friction\n");

        // 4.1 A centered drop has no tangential motion, so friction must not create any spin.
        //     Catches: spin created where there is no slip, NaN or a jump when the two fruits are exactly aligned.
        {
            double maxAngle = 0.0;
            simulate(dropOnto(0.f, 120), 120, [&](int, const PhysicsWorld& w) {
                for (const Fruit& f : w.fruits()) maxAngle = std::max(maxAngle, std::fabs(static_cast<double>(f.angle)));
            });
            rep.result(maxAngle < 1e-4, "centered drop: neither fruit spins",
                       fmt("largest |angle| in 120 ticks %.6f rad (limit 0.0001)", maxAngle));
        }

        // 4.2 Off-center drop (+15): A rolls over B instead of sliding.
        //     Rolling window: A touches B, A is off the floor, contact angle below 40 degrees
        //     (a solid disc on a slope rolls without slipping while tan(angle) <= 3*mu = 1.8, i.e. up to 61),
        //     counting only ticks after 3 ticks of unbroken contact, so impacts and small bounces are excluded.
        //     Measured with the correct code: slip 1.7-2.6 units/s while A moves at 78-173 units/s.
        //     With no friction the slip would equal A's tangential speed; with mu = 0.1 rolling stops near 17.
        {
            int contactStreak = 0, windowTicks = 0;
            double maxSlip = 0.0, minSpeed = 1e9, angle30 = 0.0;
            bool finite = true;
            simulate(dropOnto(15.f, 60), 60, [&](int tick, const PhysicsWorld& w) {
                const Fruit& b = w.fruits()[0];
                const Fruit& a = w.fruits()[1];
                finite = finite && std::isfinite(a.angle) && std::isfinite(a.pos.x) && std::isfinite(b.angle);
                if (tick == 30) angle30 = a.angle;
                const double gap = gapBetween(a, b);
                contactStreak = gap < 0.05 ? contactStreak + 1 : 0;
                const double dx = static_cast<double>(a.pos.x) - b.pos.x, dy = static_cast<double>(b.pos.y) - a.pos.y;
                const double contactDeg = std::atan2(std::fabs(dx), dy) * 57.29578;
                const bool offFloor = a.pos.y < restY(a.currentRadius) - 0.01;
                if (contactStreak < 3 || !offFloor || contactDeg > 40.0) return;
                ++windowTicks;
                maxSlip  = std::max(maxSlip, std::fabs(contactSlip(a, b)));
                minSpeed = std::min(minSpeed, std::hypot(vx(a), vy(a)));
            });
            rep.result(finite && windowTicks >= 5 && maxSlip < 5.0,
                       "off-center drop: the small fruit rolls over the big one (contact slip stays near 0)",
                       fmt("rolling ticks %.0f (need 5+), largest slip %.3f units/s (limit 5), ", windowTicks, maxSlip) +
                       fmt("slowest A speed in the window %.1f units/s, values finite: %.0f", windowTicks ? minSpeed : 0.0,
                           finite ? 1.0 : 0.0));
            rep.result(angle30 > 0.5 && angle30 < 2.0, "off-center drop: the small fruit has turned the right way by tick 30",
                       fmt("angle at tick 30 %.4f rad (allowed 0.5 to 2.0; correct code gives about 0.92)", angle30));
        }

        // 4.3 Mirror: a drop at -15 must be the mirror of a drop at +15 (x -> 400 - x, angle -> -angle).
        //     Catches friction that behaves differently on the left and right side of a contact.
        //     Only ticks 1-45 (until A leaves B): later, float rounding differs at x = 100 and x = 300
        //     (different float spacing), so the rolls drift apart by ~0.007 units by tick 60 with correct code.
        //     Correct code: x error 0.0006 by tick 45. The x limit is loose; the angle limit is the strict part.
        {
            std::vector<std::vector<Fruit>> right;
            simulate(dropOnto(15.f, 45), 45, [&](int, const PhysicsWorld& w) { right.push_back(w.fruits()); });
            double worstX = 0.0, worstAngle = 0.0;
            simulate(dropOnto(-15.f, 45), 45, [&](int tick, const PhysicsWorld& w) {
                const auto& L = w.fruits();
                const auto& R = right[static_cast<std::size_t>(tick - 1)];
                for (std::size_t i = 0; i < L.size() && i < R.size(); ++i) {
                    worstX     = std::max(worstX, std::fabs((cfg::leftWall + cfg::rightWall - static_cast<double>(L[i].pos.x)) - R[i].pos.x));
                    worstAngle = std::max(worstAngle, std::fabs(static_cast<double>(L[i].angle) + R[i].angle));
                }
            });
            rep.result(worstX < 0.005 && worstAngle < 1e-4, "mirror: drops at -15 and +15 are mirror images (ticks 1-45)",
                       fmt("worst x error %.6f (limit 0.005), worst angle error %.6f rad (limit 0.0001)", worstX, worstAngle));
        }

        // 4.4 No blow-up in a real pile (determinism scene): every value finite and spin within physical range.
        //     The fastest possible fruit (6 units/substep = 2,880 units/s) rolling with the smallest radius (13.7)
        //     spins at 210 rad/s, so anything above that is energy created by the friction code.
        {
            debug::Scene scene;
            std::vector<std::string> errors;
            if (!debug::loadScene("assets/scenes/determinism.txt", scene, errors)) {
                rep.result(false, "pile: no blow-up (determinism scene)",
                           "could not load assets/scenes/determinism.txt (run from the exe folder)");
                return;
            }
            double maxW = 0.0;
            bool finite = true;
            int worstTick = 0;
            simulate(scene, scene.endTick, [&](int tick, const PhysicsWorld& w) {
                for (const Fruit& f : w.fruits()) {
                    if (!f.alive) continue;
                    finite = finite && std::isfinite(f.pos.x) && std::isfinite(f.pos.y) && std::isfinite(f.angle);
                    const double s = std::fabs(spin(f));
                    if (s > maxW) { maxW = s; worstTick = tick; }
                }
            });
            rep.result(finite && maxW < 210.0, "pile: values stay finite and no fruit spins faster than 210 rad/s",
                       fmt("fastest spin %.1f rad/s at tick %.0f, values finite: %.0f", maxW, static_cast<double>(worstTick),
                           finite ? 1.0 : 0.0));
        }
    }
}

namespace checks
{
    int run(const std::string& which)
    {
        Report rep;
        const bool all = which == "all";
        if (all || which == "step1") step1(rep);
        if (all || which == "step2") step2(rep);
        if (all || which == "step4") step4(rep);
        if (rep.passed + rep.failed == 0) {
            std::printf("Unknown check '%s' (use step1, step2, step4 or all)\n", which.c_str());
            return 2;
        }
        std::printf("\n%d passed, %d failed\n", rep.passed, rep.failed);
        return rep.failed == 0 ? 0 : 1;
    }
}
