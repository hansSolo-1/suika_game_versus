#include <cstdio>
#include <cmath>
#include <vector>
#include "ai/Evaluator.hpp"
#include "core/Config.hpp"
#include "physics/FruitTypes.hpp"

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::printf("FALLO %s:%d  %s\n", __FILE__, __LINE__, #cond); ++failures; } } while (0)

static Fruit makeFruit(int tier, float x, float y, bool touched = true, bool alive = true) {
    Fruit f;
    f.tier = tier;
    f.pos = {x, y};
    f.prevPos = f.pos;
    f.currentRadius = fruitTypes[tier].radius;
    f.touched = touched;
    f.alive = alive;
    return f;
}

static void testHeightEmpty() {
    Evaluator e;
    CHECK(e.heightPenalty_({}) == 0.f);
}

static void testHeightSingle() {
    Evaluator e;
    const float r = fruitTypes[2].radius;
    // fruta apoyada en el suelo: tope = floorY - 2r
    std::vector<Fruit> v{makeFruit(2, 200.f, cfg::floorY - r)};
    CHECK(std::fabs(e.heightPenalty_(v) - 2 * r) < 1e-3f);
}

static void testHeightTallerIsWorse() {
    Evaluator e;
    std::vector<Fruit> low{makeFruit(2, 200.f, cfg::floorY - 28.f)};
    std::vector<Fruit> high{makeFruit(2, 200.f, cfg::floorY - 28.f),
                            makeFruit(2, 200.f, cfg::floorY - 84.f)};
    CHECK(e.heightPenalty_(high) > e.heightPenalty_(low));
}

static void testHeightIgnoresUntouchedAndDead() {
    Evaluator e;
    const float base = cfg::floorY - 28.f;
    std::vector<Fruit> v{makeFruit(2, 200.f, base),
                         makeFruit(2, 200.f, 60.f, /*touched*/ false),   // cayendo
                         makeFruit(2, 200.f, 70.f, true, /*alive*/ false)}; // fusionada
    std::vector<Fruit> onlyBase{makeFruit(2, 200.f, base)};
    CHECK(e.heightPenalty_(v) == e.heightPenalty_(onlyBase));
}

int main() {
    testHeightEmpty();
    testHeightSingle();
    testHeightTallerIsWorse();
    testHeightIgnoresUntouchedAndDead();
    if (failures) { std::printf("%d fallo(s)\n", failures); return 1; }
    std::printf("evaluator_tests: OK\n");
    return 0;
}