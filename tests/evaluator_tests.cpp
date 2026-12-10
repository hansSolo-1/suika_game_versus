#include <cstdio>
#include <cmath>
#include <utility>
#include <vector>
#include "ai/Evaluator.hpp"
#include "core/Config.hpp"
#include "physics/FruitTypes.hpp"

// Acceso de prueba a los metodos privados de Evaluator.
// Requiere en Evaluator.hpp, dentro de la clase:  friend struct EvaluatorTestAccess;
struct EvaluatorTestAccess {
    static double danger(const Evaluator& e, const std::vector<Fruit>& f) { return e.danger_(f); }
    static int fruitCount(const Evaluator& e, const std::vector<Fruit>& f) { return e.fruitCount_(f); }
    static std::pair<double, int> anchor(const Evaluator& e, const std::vector<Fruit>& f) { return e.anchorX_(f); }
    static double evalFruits(const Evaluator& e, const std::vector<Fruit>& before, const std::vector<Fruit>& after,
                             int scoreDelta, const EvaluatorWeights& w, int junk = 0) {
        return e.evaluateFruits_(before, after, scoreDelta, junk, w);
    }
    static double vShape(const Evaluator& e, const std::vector<Fruit>& f, const EvaluatorWeights& w) {
        std::pair<double, int> a = e.anchorX_(f);
        return e.vShape_(f, a.first, a.second, w);
    }
};
using T = EvaluatorTestAccess;

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::printf("FALLO %s:%d  %s\n", __FILE__, __LINE__, #cond); ++failures; } } while (0)
#define CHECK_NEAR(a, b) do { double va_ = (a), vb_ = (b); if (std::fabs(va_ - vb_) > 1e-3) { \
    std::printf("FALLO %s:%d  %s = %.4f, %s = %.4f\n", __FILE__, __LINE__, #a, va_, #b, vb_); ++failures; } } while (0)

static int nextId = 1;

static Fruit makeFruit(int tier, float x, float y, bool touched = true, bool alive = true) {
    Fruit f;
    f.id = nextId++;
    f.tier = tier;
    f.pos = {x, y};
    f.prevPos = f.pos;
    f.currentRadius = fruitTypes[tier].radius;
    f.touched = touched;
    f.alive = alive;
    return f;
}

// Fila de frutas apoyadas en el suelo, cada una tocando a la anterior.
// fromLeft = true: la primera toca la pared izquierda; false: la pared derecha.
static std::vector<Fruit> floorRow(const std::vector<int>& tiers, bool fromLeft) {
    std::vector<Fruit> row;
    float x = 0.f;
    for (size_t i = 0; i < tiers.size(); i++) {
        float r = fruitTypes[tiers[i]].radius;
        float y = cfg::floorY - r;
        if (i == 0) {
            x = fromLeft ? cfg::leftWall + r : cfg::rightWall - r;
        } else {
            float rp = fruitTypes[tiers[i - 1]].radius;
            float dy = (cfg::floorY - rp) - y;
            float dx = std::sqrt((r + rp) * (r + rp) - dy * dy);   // distancia horizontal para que se toquen
            x += fromLeft ? dx : -dx;
        }
        row.push_back(makeFruit(tiers[i], x, y));
    }
    return row;
}

static std::vector<Fruit> mirrored(std::vector<Fruit> v) {
    for (Fruit& f : v) { f.pos.x = cfg::leftWall + cfg::rightWall - f.pos.x; f.prevPos = f.pos; }
    return v;
}

static std::vector<Fruit> reversedOrder(const std::vector<Fruit>& v) {
    return std::vector<Fruit>(v.rbegin(), v.rend());
}

static EvaluatorWeights onlyWeights(double inversions, double mergeNear, double bigCorner) {
    EvaluatorWeights w;
    w.wTierInversions = inversions;
    w.wMergeTierNear = mergeNear;
    w.wBigNearCorner = bigCorner;
    return w;
}

// ---------------- altura (Alvaro) ----------------

static void testHeightEmpty() {
    Evaluator e;
    CHECK(e.heightPenalty({}) == 0.f);
}

static void testHeightSingle() {
    Evaluator e;
    const float r = fruitTypes[2].radius;
    // fruta apoyada en el suelo: tope = floorY - 2r
    std::vector<Fruit> v{makeFruit(2, 200.f, cfg::floorY - r)};
    CHECK(std::fabs(e.heightPenalty(v) - 2 * r) < 1e-3f);
}

static void testHeightTallerIsWorse() {
    Evaluator e;
    std::vector<Fruit> low{makeFruit(2, 200.f, cfg::floorY - 28.f)};
    std::vector<Fruit> high{makeFruit(2, 200.f, cfg::floorY - 28.f),
                            makeFruit(2, 200.f, cfg::floorY - 84.f)};
    CHECK(e.heightPenalty(high) > e.heightPenalty(low));
}

static void testHeightIgnoresUntouchedAndDead() {
    Evaluator e;
    const float base = cfg::floorY - 28.f;
    std::vector<Fruit> v{makeFruit(2, 200.f, base),
                         makeFruit(2, 200.f, 60.f, /*touched*/ false),   // cayendo
                         makeFruit(2, 200.f, 70.f, true, /*alive*/ false)}; // fusionada
    std::vector<Fruit> onlyBase{makeFruit(2, 200.f, base)};
    CHECK(e.heightPenalty(v) == e.heightPenalty(onlyBase));
}

// ---------------- peligro y conteo ----------------

static void testDanger() {
    Evaluator e;
    CHECK(T::danger(e, {}) == 0.0);
    // lejos de la linea: sin penalizacion
    CHECK(T::danger(e, {makeFruit(2, 200.f, cfg::floorY - 28.f)}) == 0.0);
    // fruta cayendo en dropY: no cuenta (no esta tocada)
    CHECK(T::danger(e, {makeFruit(2, 200.f, cfg::dropY, /*touched*/ false)}) == 0.0);
    // mas cerca de la linea = peor
    double far  = T::danger(e, {makeFruit(2, 200.f, cfg::dangerLineY + 120.f)});
    double near = T::danger(e, {makeFruit(2, 200.f, cfg::dangerLineY + 50.f)});
    CHECK(far > 0.0);
    CHECK(near > far);
}

static void testFruitCount() {
    Evaluator e;
    CHECK(T::fruitCount(e, {}) == 0);
    CHECK(T::fruitCount(e, {makeFruit(0, 100.f, 500.f), makeFruit(1, 200.f, 500.f),
                            makeFruit(1, 300.f, 500.f, true, /*alive*/ false)}) == 2);
}

// ---------------- esquina ancla ----------------

static void testAnchorSide() {
    Evaluator e;
    std::vector<Fruit> left = floorRow({7, 5, 3}, true);
    CHECK(T::anchor(e, left).first == cfg::leftWall);
    CHECK(T::anchor(e, left).second == 7);
    CHECK(T::anchor(e, mirrored(left)).first == cfg::rightWall);
}

static void testAnchorTieTakesLowest() {
    Evaluator e;
    // dos frutas tier 5: la de la derecha esta mas abajo -> ancla derecha
    std::vector<Fruit> v{makeFruit(5, 60.f, 300.f), makeFruit(5, 340.f, cfg::floorY - 50.4f)};
    CHECK(T::anchor(e, v).first == cfg::rightWall);
    CHECK(T::anchor(e, reversedOrder(v)).first == cfg::rightWall);   // no depende del orden
}

static void testAnchorIgnoresUntouched() {
    Evaluator e;
    // la grande esta cayendo a la izquierda: no debe decidir el ancla
    std::vector<Fruit> v{makeFruit(4, 340.f, cfg::floorY - 39.1f),
                         makeFruit(8, 80.f, cfg::dropY, /*touched*/ false)};
    CHECK(T::anchor(e, v).first == cfg::rightWall);
    CHECK(T::anchor(e, v).second == 4);
}

// ---------------- forma de V ----------------

static void testSortedBeatsWedged() {
    Evaluator e;
    EvaluatorWeights w;   // pesos por defecto
    std::vector<Fruit> sorted = floorRow({7, 5, 3, 0}, true);   // grande en la esquina, bajando
    std::vector<Fruit> wedged = floorRow({0, 7, 5, 3}, true);   // cereza metida en la esquina
    CHECK(T::vShape(e, sorted, w) > T::vShape(e, wedged, w));
}

static void testMirrorSameScore() {
    Evaluator e;
    EvaluatorWeights w;
    std::vector<Fruit> sorted = floorRow({7, 5, 3, 0}, true);
    std::vector<Fruit> wedged = floorRow({0, 7, 5, 3}, true);
    CHECK_NEAR(T::vShape(e, sorted, w), T::vShape(e, mirrored(sorted), w));
    CHECK_NEAR(T::vShape(e, wedged, w), T::vShape(e, mirrored(wedged), w));
}

static void testInversionValue() {
    Evaluator e;
    EvaluatorWeights w = onlyWeights(3.0, 0.0, 0.0);
    // cereza (0) en la esquina tocando un durazno (7): 1 inversion de 7 tiers -> -7 * 3
    std::vector<Fruit> v = floorRow({0, 7}, true);
    CHECK_NEAR(T::vShape(e, v, w), -21.0);
    // ordenado al reves: sin inversiones
    CHECK_NEAR(T::vShape(e, floorRow({7, 0}, true), w), 0.0);
}

static void testInversionOrderIndependent() {
    Evaluator e;
    EvaluatorWeights w = onlyWeights(3.0, 0.0, 0.0);
    std::vector<Fruit> v = floorRow({0, 7}, true);
    // el mismo tablero con el vector en otro orden debe dar lo mismo
    CHECK_NEAR(T::vShape(e, reversedOrder(v), w), T::vShape(e, v, w));
    std::vector<Fruit> big = floorRow({0, 7, 5, 3}, true);
    CHECK_NEAR(T::vShape(e, reversedOrder(big), w), T::vShape(e, big, w));
}

static void testMergeTierNear() {
    Evaluator e;
    EvaluatorWeights w = onlyWeights(0.0, 2.0, 0.0);
    std::vector<Fruit> touching = floorRow({0, 0}, true);
    std::vector<Fruit> apart{makeFruit(0, 13.7f, cfg::floorY - 13.7f), makeFruit(0, 300.f, cfg::floorY - 13.7f)};
    CHECK(T::vShape(e, touching, w) > T::vShape(e, apart, w));
    CHECK_NEAR(T::vShape(e, apart, w), 0.0);
    // tier vecino (diferencia 1) tambien cuenta; diferencia 2 no
    CHECK(T::vShape(e, floorRow({1, 0}, true), w) > 0.0);
    CHECK_NEAR(T::vShape(e, floorRow({2, 0}, true), w), 0.0);
}

static void testBigNearCorner() {
    Evaluator e;
    EvaluatorWeights w = onlyWeights(0.0, 0.0, 0.05);
    // misma fruta grande sola: en la esquina es mejor que en el centro
    std::vector<Fruit> corner{makeFruit(7, cfg::leftWall + 69.9f, cfg::floorY - 69.9f)};
    std::vector<Fruit> center{makeFruit(7, 190.f, cfg::floorY - 69.9f)};   // sigue del lado izquierdo
    CHECK(T::vShape(e, corner, w) > T::vShape(e, center, w));
    // la mas grande en la esquina gana a la segunda en la esquina
    CHECK(T::vShape(e, floorRow({7, 6}, true), w) > T::vShape(e, floorRow({6, 7}, true), w));
}


// ---------------- fusionar lejos de la esquina ----------------

// A: la fruta soltada se fusiona con otra del mismo tier lejos de la esquina.
// B: la fruta soltada queda al lado (tocandose) pero sin fusionarse.
// Fusionar siempre debe valer mas que dejar el par "listo para fusionar".
static void testMergeFarFromCornerIsWorthIt() {
    Evaluator e;
    EvaluatorWeights w;   // pesos por defecto
    for (int t = 0; t <= 4; t++) {
        const float r = fruitTypes[t].radius;
        std::vector<Fruit> before{makeFruit(7, cfg::leftWall + 69.9f, cfg::floorY - 69.9f),   // durazno ancla la esquina izquierda
                                  makeFruit(t, 330.f, cfg::floorY - r)};                       // fruta que espera su pareja
        std::vector<Fruit> merged{before[0], makeFruit(t + 1, 330.f, cfg::floorY - fruitTypes[t + 1].radius)};
        std::vector<Fruit> beside{before[0], before[1], makeFruit(t, 330.f - 2.f * r, cfg::floorY - r)};

        double a = T::evalFruits(e, before, merged, fruitTypes[t].points, w);
        double b = T::evalFruits(e, before, beside, 0, w);
        if (!(a > b)) std::printf("  tier %d: fusion %.2f <= sin fusion %.2f\n", t, a, b);
        CHECK(a > b);
    }
}

int main() {
    testHeightEmpty();
    testHeightSingle();
    testHeightTallerIsWorse();
    testHeightIgnoresUntouchedAndDead();

    testDanger();
    testFruitCount();

    testAnchorSide();
    testAnchorTieTakesLowest();
    testAnchorIgnoresUntouched();

    testSortedBeatsWedged();
    testMirrorSameScore();
    testInversionValue();
    testInversionOrderIndependent();
    testMergeTierNear();
    testBigNearCorner();
    testMergeFarFromCornerIsWorthIt();

    if (failures) { std::printf("%d fallo(s)\n", failures); return 1; }
    std::printf("evaluator_tests: OK\n");
    return 0;
}
