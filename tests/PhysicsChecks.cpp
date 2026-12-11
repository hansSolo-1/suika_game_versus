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
    // Expected values come from a reference Verlet loop below, which repeats PhysicsWorld::integrate_
    // for one fruit falling alone: same order of operations, 32-bit floats, and the current Config values
    // (gravity, subStepDT, linearDampingPerSubStep, maxDisplacementPerSubStep). Tuning Config no longer
    // breaks this check; a change in how integrate_ works does.
    // With damping 1.0 it gives the old constants: y = 201.558, speed = 639.67 at tick 30,
    // floor contact at ticks 54, 54, 53, 53, 52.

    struct FallReference { double y30; double v30; int contactTick; };

    FallReference fallReference(float radius)
    {
        const float a    = cfg::gravity * (cfg::subStepDT * cfg::subStepDT);
        const float rest = restY(radius);
        float y = cfg::dropY, prev = cfg::dropY;
        FallReference ref{0.0, 0.0, -1};
        for (int tick = 1; tick <= 120; ++tick) {
            for (int s = 0; s < cfg::subSteps; ++s) {
                float d = (y - prev) * cfg::linearDampingPerSubStep;
                if (d > cfg::maxDisplacementPerSubStep) d = cfg::maxDisplacementPerSubStep;
                prev = y;
                y += d + a;
                if (y > rest) { y = rest; prev = y; }   // floor: stop without bounce
            }
            if (tick == 30) {
                ref.y30 = y;
                ref.v30 = (static_cast<double>(y) - prev) / cfg::subStepDT;
            }
            if (ref.contactTick < 0 && y >= rest - 1e-3f) ref.contactTick = tick;
        }
        return ref;
    }

    void step1(Report& rep)
    {
        std::printf("\nStep 1: free fall\n");
        int expectedContact[5];
        for (int tier = 0; tier < 5; ++tier) expectedContact[tier] = fallReference(fruitTypes[tier].radius).contactTick;
        const FallReference top = fallReference(fruitTypes[0].radius);   // tick 30 is mid-air for every tier
        const double y30 = top.y30, v30 = top.v30;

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

        rep.result(worstY30 < 0.02 && worstV30 < 0.2, fmt("tick 30: y = %.3f and speed = %.2f for all tiers", y30, v30),
                   fmt("worst error: y %.4f (limit 0.02), speed %.3f units/s (limit 0.2)", worstY30, worstV30));

        bool contactOk = true;
        std::string got, want;
        for (int i = 0; i < 5; ++i) {
            contactOk = contactOk && contact[i] == expectedContact[i];
            got  += std::to_string(contact[i]) + (i < 4 ? ", " : "");
            want += std::to_string(expectedContact[i]) + (i < 4 ? ", " : "");
        }
        rep.result(contactOk, "floor contact during ticks " + want + " (tiers 0-4)", "got " + got);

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
    // The scenes only place fruits at rest, so every scene here gets its motion from gravity:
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

    // ---------------- broad phase: sweep-and-prune + neighbour list ----------------
    // The broad phase only decides WHICH pairs reach the contact code. If it misses a pair,
    // the two fruits pass through each other, so every check here looks for overlap that the
    // contact code would never allow. Measured with brute force (the reference) and with the
    // buggy versions from 5 Dec 2026, so each limit sits between "correct" and "broken".

    double overlapOf(const Fruit& a, const Fruit& b)
    {
        const double dx = static_cast<double>(b.pos.x) - a.pos.x, dy = static_cast<double>(b.pos.y) - a.pos.y;
        return a.currentRadius + b.currentRadius - std::sqrt(dx * dx + dy * dy);
    }

    // Worst overlap of any live pair, divided by the smaller radius (1.0 = the small fruit is halfway inside).
    double worstOverlapRatio(const PhysicsWorld& w)
    {
        const auto& f = w.fruits();
        double worst = 0.0;
        for (std::size_t i = 0; i < f.size(); ++i) {
            if (!f[i].alive) continue;
            for (std::size_t j = i + 1; j < f.size(); ++j) {
                if (!f[j].alive) continue;
                const double smaller = std::min(f[i].currentRadius, f[j].currentRadius);
                worst = std::max(worst, overlapOf(f[i], f[j]) / smaller);
            }
        }
        return worst;
    }

    void broadphase(Report& rep)
    {
        std::printf("\nBroad phase: sweep-and-prune + neighbour list\n");

        // B.1 Big fruit (tier 4) falls onto a small one (tier 0) at the same x.
        //     The big fruit has the smaller left edge, so it comes FIRST in the sweep list and the
        //     small one is BELOW it: the case the wrong y test (bottom vs bottom) skipped.
        //     Correct: worst overlap 1.29, final 0.08. Wrong y test: worst 26.9, the orange sinks onto the floor.
        {
            const float r0 = radiusOfTier(0), r4 = radiusOfTier(4);
            const debug::Scene scene = makeScene("big on small", {place(0, 0, 200.f, restY(r0)),
                                                                  place(0, 4, 200.f, restY(r0) - r0 - r4 - 20.f)}, 240);
            double worst = 0.0, last = 0.0;
            bool bigAbove = true;
            simulate(scene, 240, [&](int, const PhysicsWorld& w) {
                const Fruit& small = w.fruits()[0];
                const Fruit& big   = w.fruits()[1];
                last  = overlapOf(small, big);
                worst = std::max(worst, last);
                bigAbove = bigAbove && big.pos.y < small.pos.y;
            });
            rep.result(worst < 2.5 && last < 0.5 && bigAbove,
                       "big fruit dropped on a small one: no pass-through (pair found when the lower fruit is second in the sweep)",
                       fmt("worst overlap %.3f (limit 2.5), final overlap %.3f (limit 0.5), big stays above: %.0f",
                           worst, last, bigAbove ? 1.0 : 0.0));
        }

        // B.2 A fruit appears INSIDE another one after the neighbour list was built (tick 60, 1 unit deep).
        //     Nothing has moved yet, so only the "fruit count changed" rule can rebuild the list.
        //     Correct: worst overlap 0.18 after the spawn, cherry ends on top (y 468.1).
        //     Without the count rule: overlap 52.7, the cherry falls through the orange to the floor.
        //     (This is also the path a merge will take: a new fruit spawned between contacts.)
        {
            const float rB = radiusOfTier(4), rA = radiusOfTier(0);
            const float cherryY = restY(rB) - rB - rA + 1.f;   // 1 unit inside the orange
            const debug::Scene scene = makeScene("spawn inside", {place(0, 4, 200.f, restY(rB)),
                                                                  place(60, 0, 200.f, cherryY)}, 120);
            double worst = 0.0;
            bool onTop = true;
            simulate(scene, 120, [&](int tick, const PhysicsWorld& w) {
                if (tick <= 60 || w.fruits().size() < 2) return;
                worst = std::max(worst, overlapOf(w.fruits()[0], w.fruits()[1]));
                onTop = onTop && w.fruits()[1].pos.y < w.fruits()[0].pos.y;
            });
            rep.result(worst < 0.5 && onTop, "fruit spawned inside another after the list was built: pushed out, not lost",
                       fmt("worst overlap ticks 61-120 %.3f (limit 0.5), cherry stays above the orange: %.0f",
                           worst, onTop ? 1.0 : 0.0));
        }

        // B.3 Dense piles from the scene files: no pair ever sinks deeper than half the smaller radius.
        //     Correct (= brute force): determinism 0.311, bench 0.256, test3 0.163.
        //     Any missed pair: 2.0 (one fruit completely inside the other).
        struct FileScene { const char* path; int ticks; };
        const FileScene files[] = {{"assets/scenes/determinism.txt", 0},
                                   {"assets/scenes/bench.txt", 0},
                                   {"assets/scenes/test3.txt", 3000}};   // the first 3000 ticks hold all 20 drops
        for (const FileScene& fs : files) {
            debug::Scene scene;
            std::vector<std::string> errors;
            if (!debug::loadScene(fs.path, scene, errors)) {
                rep.result(false, std::string("dense pile ") + fs.path, "could not load the scene (run from the exe folder)");
                continue;
            }
            const int ticks = fs.ticks > 0 ? fs.ticks : scene.endTick;
            double worst = 0.0;
            int worstTick = 0;
            simulate(scene, ticks, [&](int tick, const PhysicsWorld& w) {
                const double r = worstOverlapRatio(w);
                if (r > worst) { worst = r; worstTick = tick; }
            });
            rep.result(worst < 0.5, std::string("dense pile, no pass-through: ") + fs.path,
                       fmt("%.0f ticks, worst overlap / smaller radius %.3f at tick %.0f (limit 0.5)",
                           static_cast<double>(ticks), worst, static_cast<double>(worstTick)));
        }
    }

    // ---------------- merges ----------------
    // Fruits are created with addFruit and stepped directly, so every check can read the merge events
    // before they are cleared. Same-tier fruits start 0.5 units overlapped: exactly touching
    // (distance = r1 + r2) may or may not merge depending on float rounding.

    // A fruit at rest: prevPos = pos (addFruit takes the previous position since 7 Dec 2026).
    int addAtRest(PhysicsWorld& w, int tier, Vec2 pos) { return w.addFruit(tier, pos, pos); }

    struct MergeRun
    {
        std::vector<MergeEvent> events;    // every event, in order
        std::vector<int> eventTick;        // tick of each event (1 = first step)
    };

    // Steps 'ticks' times, collecting the events of every tick before clearing them.
    MergeRun stepCollect(PhysicsWorld& w, int ticks, int firstTick = 1)
    {
        MergeRun run;
        for (int t = 0; t < ticks; ++t) {
            w.step();
            for (const MergeEvent& e : w.mergeEvents()) {
                run.events.push_back(e);
                run.eventTick.push_back(firstTick + t);
            }
            w.clearEvents();
        }
        return run;
    }

    std::string fruitList(const PhysicsWorld& w)
    {
        std::string out;
        for (const Fruit& f : w.fruits())
            out += fmt("[id %.0f tier %.0f] ", static_cast<double>(f.id), static_cast<double>(f.tier));
        return out.empty() ? "none" : out;
    }

    void merges(Report& rep)
    {
        std::printf("\nMerges\n");
        const float r0 = radiusOfTier(0), r1 = radiusOfTier(1), r4 = radiusOfTier(4), r10 = radiusOfTier(10);
        const float touch = 0.5f;   // overlap used to make "touching" independent of float rounding

        // M.1 Two cherries touching -> one strawberry at the midpoint, one event with both ids.
        {
            PhysicsWorld w;
            addAtRest(w, 0, {200.f - r0 + touch / 2, restY(r0)});
            addAtRest(w, 0, {200.f + r0 - touch / 2, restY(r0)});
            const MergeRun run = stepCollect(w, 1);
            const bool oneEvent = run.events.size() == 1;
            const MergeEvent e = oneEvent ? run.events[0] : MergeEvent{};
            const bool okEvent = oneEvent && e.createdTier == 1 && e.idA == 0 && e.idB == 1 && !e.watermelonPair &&
                                 std::fabs(e.pos.x - 200.f) < 0.01f && std::fabs(e.pos.y - restY(r0)) < 0.5f;
            const bool okFruits = w.fruits().size() == 1 && w.fruits()[0].tier == 1 && w.fruits()[0].id == 2 &&
                                  std::fabs(w.fruits()[0].pos.x - 200.f) < 0.01f;
            rep.result(okEvent && okFruits, "two cherries touching -> one strawberry at the midpoint, one event",
                       fmt("events %.0f", static_cast<double>(run.events.size())) +
                       (oneEvent ? fmt(" (tier %.0f, ids %.0f+%.0f, ", e.createdTier, static_cast<double>(e.idA),
                                       static_cast<double>(e.idB)) + fmt("pos %.2f, %.2f)", e.pos.x, e.pos.y)
                                 : std::string()) +
                       "; fruits after the tick: " + fruitList(w));
        }

        // M.2 Chain (roadmap): a strawberry resting on two cherries. The cherries merge into a strawberry
        //     that touches the first one, so a grape must follow in the next ticks.
        {
            PhysicsWorld w;
            addAtRest(w, 0, {150.f - r0 + touch / 2, restY(r0)});
            addAtRest(w, 0, {150.f + r0 - touch / 2, restY(r0)});
            addAtRest(w, 1, {150.f, restY(r0) - r0 - r1 + 3.f});
            const MergeRun run = stepCollect(w, 30);
            const bool ok = run.events.size() == 2 && run.events[0].createdTier == 1 && run.events[1].createdTier == 2 &&
                            run.eventTick[1] <= 10 && w.fruits().size() == 1 && w.fruits()[0].tier == 2;
            rep.result(ok, "chain: two cherries -> strawberry -> grape with the strawberry above",
                       fmt("events %.0f", static_cast<double>(run.events.size())) +
                       (run.events.size() >= 2 ? fmt(" (tier %.0f at tick %.0f, ", run.events[0].createdTier,
                                                     static_cast<double>(run.eventTick[0])) +
                                                 fmt("tier %.0f at tick %.0f; need the grape by tick 10)",
                                                     run.events[1].createdTier, static_cast<double>(run.eventTick[1]))
                                               : std::string()) +
                       "; fruits after 30 ticks: " + fruitList(w));
        }

        // M.3 Three cherries in a row, all touching: exactly one merge (lowest ids 0+1) and one cherry left.
        //     Catches a fruit taking part in two merges in the same substep (consumedSubStep).
        {
            PhysicsWorld w;
            for (int k = 0; k < 3; ++k) addAtRest(w, 0, {150.f + k * (2.f * r0 - touch), restY(r0)});
            const MergeRun run = stepCollect(w, 1);
            int cherries = 0, strawberries = 0;
            for (const Fruit& f : w.fruits()) { cherries += f.tier == 0; strawberries += f.tier == 1; }
            const bool ok = run.events.size() == 1 && run.events[0].idA == 0 && run.events[0].idB == 1 &&
                            cherries == 1 && strawberries == 1 && w.fruits().size() == 2;
            rep.result(ok, "three cherries touching -> exactly one merge (ids 0+1) and one leftover cherry",
                       fmt("events %.0f", static_cast<double>(run.events.size())) +
                       (run.events.empty() ? std::string()
                                           : fmt(" (ids %.0f+%.0f)", static_cast<double>(run.events[0].idA),
                                                 static_cast<double>(run.events[0].idB))) +
                       "; fruits: " + fruitList(w));
        }

        // M.4 Two watermelons: both disappear, no new fruit, one event flagged as a watermelon pair.
        {
            PhysicsWorld w;
            addAtRest(w, 10, {200.f - r10 + touch / 2, restY(r10)});
            addAtRest(w, 10, {200.f + r10 - touch / 2, restY(r10)});
            const MergeRun run = stepCollect(w, 1);
            const bool ok = run.events.size() == 1 && run.events[0].watermelonPair && w.fruits().empty();
            rep.result(ok, "two watermelons -> both removed, one event with watermelonPair",
                       fmt("events %.0f", static_cast<double>(run.events.size())) +
                       (run.events.empty() ? std::string()
                                           : fmt(", watermelonPair %.0f, createdTier %.0f",
                                                 run.events[0].watermelonPair ? 1.0 : 0.0,
                                                 static_cast<double>(run.events[0].createdTier))) +
                       "; fruits left: " + fruitList(w));
        }

        // M.5 Growth: the new fruit appears at mergeGrowStartRadius x R and reaches exactly R after
        //     mergeGrowTicks more ticks, in equal steps, then stays at R. Two oranges -> one apple (tier 5).
        {
            PhysicsWorld w;
            addAtRest(w, 4, {200.f - r4 + touch / 2, restY(r4)});
            addAtRest(w, 4, {200.f + r4 - touch / 2, restY(r4)});
            const float R = radiusOfTier(5);
            const float start = cfg::mergeGrowStartRadius;
            const int growTicks = cfg::mergeGrowTicks;
            std::string seen;
            bool ok = true;
            for (int t = 1; t <= growTicks + 3; ++t) {
                w.step();
                w.clearEvents();
                if (w.fruits().size() != 1) { ok = false; seen += "wrong fruit count "; break; }
                const int grown = std::min(t - 1, growTicks);            // tick 1 = creation tick
                const float expected = R * (start + (1.f - start) * static_cast<float>(grown) / growTicks);
                const float r = w.fruits()[0].currentRadius;
                ok = ok && std::fabs(r - expected) < 1e-3f;
                seen += fmt("%.2f ", r);
            }
            rep.result(ok, "growth: new fruit goes from start x R to exactly R in mergeGrowTicks ticks",
                       fmt("tier 5, R %.2f; radius per tick: ", R) + seen +
                       fmt("(expected %.2f first, then +%.2f per tick)", R * start, R * (1.f - start) / growTicks));
        }

        // M.6 Order after removing dead fruits: survivors keep their ids, the vector stays sorted by id,
        //     and fruits that did not merge do not move. An orange (id 0) and a strawberry (id 3) at rest
        //     on the floor, two cherries (ids 1, 2) merging between them.
        {
            PhysicsWorld w;
            addAtRest(w, 4, {60.f, restY(r4)});
            addAtRest(w, 0, {200.f - r0 + touch / 2, restY(r0)});
            addAtRest(w, 0, {200.f + r0 - touch / 2, restY(r0)});
            addAtRest(w, 1, {340.f, restY(r1)});
            stepCollect(w, 10);
            const auto& f = w.fruits();
            const bool ids = f.size() == 3 && f[0].id == 0 && f[1].id == 3 && f[2].id == 4;
            const bool still = ids && std::fabs(f[0].pos.x - 60.f) < 0.01f && std::fabs(f[1].pos.x - 340.f) < 0.01f &&
                               f[2].tier == 1 && std::fabs(f[2].pos.x - 200.f) < 0.01f;
            rep.result(ids && still, "after a merge: survivors keep ids and order, non-merging fruits do not move",
                       "fruits after 10 ticks: " + fruitList(w) +
                       (f.size() == 3 ? fmt("; x: %.2f, ", f[0].pos.x) + fmt("%.2f, %.2f", f[1].pos.x, f[2].pos.x)
                                      : std::string()));
        }

        // M.7 Bookkeeping in a real pile (determinism scene): every tick the fruits are sorted by id with
        //     no duplicates, all alive, and the count matches the events:
        //     fruits = fruits added - (normal merges) - 2 x (watermelon pairs).
        {
            debug::Scene scene;
            std::vector<std::string> errors;
            if (!debug::loadScene("assets/scenes/determinism.txt", scene, errors)) {
                rep.result(false, "pile bookkeeping (determinism scene)", "could not load the scene (run from the exe folder)");
                return;
            }
            PhysicsWorld w;
            debug::ScenePlayer player(scene);
            int added = 0, normal = 0, pairs = 0, badTick = 0;
            std::size_t before = 0;
            std::string problem;
            for (int t = 1; t <= scene.endTick && problem.empty(); ++t) {
                before = w.fruits().size();
                player.applyActions(w);
                added += static_cast<int>(w.fruits().size() - before);
                player.step(w);
                for (const MergeEvent& e : w.mergeEvents()) (e.watermelonPair ? pairs : normal)++;
                w.clearEvents();
                const auto& f = w.fruits();
                for (std::size_t i = 0; i < f.size() && problem.empty(); ++i) {
                    if (!f[i].alive) problem = fmt("dead fruit id %.0f still in the vector", static_cast<double>(f[i].id));
                    else if (i > 0 && f[i].id <= f[i - 1].id) problem = "ids not strictly increasing: " + fruitList(w);
                }
                if (problem.empty() && static_cast<int>(f.size()) != added - normal - 2 * pairs)
                    problem = fmt("%.0f fruits but ", static_cast<double>(f.size())) +
                              fmt("added %.0f - merges %.0f", static_cast<double>(added), static_cast<double>(normal)) +
                              fmt(" - 2 x pairs %.0f", static_cast<double>(pairs));
                if (!problem.empty()) badTick = t;
            }
            rep.result(problem.empty(), "pile bookkeeping: ids sorted and unique, no dead fruits, count matches events",
                       problem.empty() ? fmt("%.0f ticks, ", static_cast<double>(scene.endTick)) +
                                             fmt("%.0f fruits added, ", static_cast<double>(added)) +
                                             fmt("%.0f merges, ", static_cast<double>(normal)) +
                                             fmt("%.0f watermelon pairs", static_cast<double>(pairs))
                                       : fmt("tick %.0f: ", static_cast<double>(badTick)) + problem);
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
        if (all || which == "broadphase") broadphase(rep);
        if (all || which == "merges") merges(rep);
        if (rep.passed + rep.failed == 0) {
            std::printf("Unknown check '%s' (use step1, step2, step4, broadphase, merges or all)\n", which.c_str());
            return 2;
        }
        std::printf("\n%d passed, %d failed\n", rep.passed, rep.failed);
        return rep.failed == 0 ? 0 : 1;
    }
}
