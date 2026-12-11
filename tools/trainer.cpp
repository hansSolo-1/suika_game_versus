// Suika Versus — AI weight trainer (headless, no SFML).
// Plan: claude/ai-training-plan.md (10 Dec 2026).
//
//   trainer --run A|B [--threads 14] [--start "<7 weights>"]
//   trainer --validate "<7 weights>" [--threads 14]
//   trainer --smoke [--threads 14]
//
// Weight string order (7 values, space or comma separated):
//   wJunk wHeightPenalty wDanger wFruitCount wMergeTierNear wTierInversions wBigNearCorner
//
// Determinism: every game is a pure function of (weights, seed). Games run on a fixed
// pool of threads pulling indices from an atomic counter and write only their own slot,
// so results do not depend on thread count or scheduling.

#ifdef _MSC_VER
#define _CRT_SECURE_NO_WARNINGS  // fopen / localtime are fine here
#endif

#include "ai/AIConfig.hpp"
#include "ai/AIController.hpp"
#include "ai/Evaluator.hpp"
#include "core/PlayerInput.hpp"
#include "game/Board.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <deque>
#include <random>
#include <string>
#include <thread>
#include <vector>

namespace {

using EW = EvaluatorWeights;
using Clock = std::chrono::steady_clock;

constexpr int kMaxTicks = 54000;           // 15 min of game time
constexpr std::uint32_t kTrainSeed0 = 10000;
constexpr std::uint32_t kValidSeed0 = 20000;
constexpr std::uint32_t kH2HValidSeed0 = 30000;   // validation h2h: 30000–30099
constexpr std::uint32_t kH2HJunkSeed0 = 30100;    // phase 4 h2h:    30100–30129 (no overlap with validation)
constexpr int kMaxTrainSeeds = 100;   // training seeds 10000-10099

int gThreads = 14;
std::string gRunLabel = "run";
std::string gLogPath = "training_log.csv";
std::string gSeedsPath = "training_seeds.csv";

// Per-seed solo scores: run,id,seed,score
void logSeedScore(int id, std::uint32_t seed, int score) {
    FILE* f = std::fopen(gSeedsPath.c_str(), "rb");
    bool fresh = (f == nullptr);
    if (f) std::fclose(f);
    f = std::fopen(gSeedsPath.c_str(), "ab");
    if (!f) return;
    if (fresh) std::fprintf(f, "run,id,seed,score\n");
    std::fprintf(f, "%s,%d,%u,%d\n", gRunLabel.c_str(), id, seed, score);
    std::fclose(f);
}

// ---------------------------------------------------------------- weights
struct Range { double EW::*m; const char* name; double lo, hi; };
const Range kRanges[6] = {
    {&EW::wHeightPenalty,  "wHeightPenalty",  0.05,  1.5},
    {&EW::wDanger,         "wDanger",         0.002, 0.05},
    {&EW::wFruitCount,     "wFruitCount",     2.0,   20.0},
    {&EW::wMergeTierNear,  "wMergeTierNear",  0.5,   6.0},
    {&EW::wTierInversions, "wTierInversions", 0.3,   5.0},
    {&EW::wBigNearCorner,  "wBigNearCorner",  0.01,  0.2},
};
const double kJunkValues[5] = {0, 0.5, 2, 5, 15};

bool validWeights(const EW& w) {
    // cherry-merge rule (evaluator_tests: testMergeFarFromCornerIsWorthIt)
    return w.wPoints * 1 + w.wFruitCount > 2 * w.wMergeTierNear;
}

bool sameWeights(const EW& a, const EW& b) {
    return a.wPoints == b.wPoints && a.wJunk == b.wJunk && a.wHeightPenalty == b.wHeightPenalty &&
           a.wDanger == b.wDanger && a.wFruitCount == b.wFruitCount && a.wMergeTierNear == b.wMergeTierNear &&
           a.wTierInversions == b.wTierInversions && a.wBigNearCorner == b.wBigNearCorner;
}

std::string weightString(const EW& w) {
    char buf[256];
    std::snprintf(buf, sizeof buf, "%.6g %.6g %.6g %.6g %.6g %.6g %.6g", w.wJunk, w.wHeightPenalty, w.wDanger,
                  w.wFruitCount, w.wMergeTierNear, w.wTierInversions, w.wBigNearCorner);
    return buf;
}

bool parseWeights(const std::string& s, EW& out) {
    std::string t = s;
    for (char& c : t) if (c == ',' || c == ';') c = ' ';
    double v[7];
    const char* p = t.c_str();
    for (int i = 0; i < 7; ++i) {
        char* end = nullptr;
        v[i] = std::strtod(p, &end);
        if (end == p) return false;
        p = end;
    }
    out = EW{};
    out.wJunk = v[0]; out.wHeightPenalty = v[1]; out.wDanger = v[2]; out.wFruitCount = v[3];
    out.wMergeTierNear = v[4]; out.wTierInversions = v[5]; out.wBigNearCorner = v[6];
    return true;
}

EW sampleWeights(std::mt19937& rng) {
    for (;;) {
        EW w{};
        w.wPoints = 1;
        w.wJunk = 0.5;
        for (const Range& r : kRanges) {
            double u = rng() / 4294967296.0;
            w.*(r.m) = r.lo * std::pow(r.hi / r.lo, u);
        }
        if (validWeights(w)) return w;
    }
}

// ---------------------------------------------------------------- games
AIConfig trainingConfig(int workers = 1) {
    AIConfig cfg = difficultyFor(Difficulty::Hard);
    cfg.depth = 1;
    cfg.workers = workers;
    return cfg;
}

int soloScore(const EW& w, std::uint32_t seed, int workers = 1) {
    Board b(seed);
    AIController ai(nullptr, trainingConfig(workers), w, seed + 1);
    for (int t = 0; t < kMaxTicks && !b.isLost(); ++t) {
        b.update(ai.update(b));
        b.takeOutgoingGarbage();
    }
    return b.score();
}

// +1 = A wins, -1 = B wins, 0 = draw
int h2h(const EW& wA, const EW& wB, std::uint32_t seed) {
    AIConfig cfg = trainingConfig();
    Board a(seed), b(seed);
    AIController ca(&b, cfg, wA, seed + 1), cb(&a, cfg, wB, seed + 2);
    for (int t = 0; t < kMaxTicks && !a.isLost() && !b.isLost(); ++t) {
        PlayerInput ia = ca.update(a);
        PlayerInput ib = cb.update(b);
        a.update(ia);
        b.update(ib);
        std::vector<int> ga = a.takeOutgoingGarbage();
        std::vector<int> gb = b.takeOutgoingGarbage();
        for (int tier : ga) b.receiveGarbage(tier);
        for (int tier : gb) a.receiveGarbage(tier);
    }
    if (a.isLost() && !b.isLost()) return -1;
    if (b.isLost() && !a.isLost()) return 1;
    if (a.score() != b.score()) return a.score() > b.score() ? 1 : -1;
    return 0;
}

template <class F>
void parallelFor(int n, int threads, F&& f) {
    std::atomic<int> next{0};
    std::vector<std::thread> pool;
    int k = std::max(1, std::min(threads, n));
    for (int t = 0; t < k; ++t)
        pool.emplace_back([&] {
            for (;;) {
                int i = next.fetch_add(1);
                if (i >= n) break;
                f(i);
            }
        });
    for (auto& th : pool) th.join();
}

double secondsSince(Clock::time_point t0) {
    return std::chrono::duration<double>(Clock::now() - t0).count();
}

// ---------------------------------------------------------------- candidates / log
struct Candidate {
    int id = 0;
    EW w{};
    std::vector<int> scores = std::vector<int>(kMaxTrainSeeds, -1);  // per training seed index, -1 = not played
    double seconds = 0;  // summed game time spent on this candidate (thread-seconds)
    int n() const { int c = 0; for (int s : scores) if (s >= 0) ++c; return c; }
    double mean() const { double s = 0; int c = 0; for (int x : scores) if (x >= 0) { s += x; ++c; } return c ? s / c : 0; }
    double sd() const {
        int c = n(); if (c < 2) return 0;
        double m = mean(), s = 0;
        for (int x : scores) if (x >= 0) s += (x - m) * (x - m);
        return std::sqrt(s / (c - 1));
    }
};

void logRow(const char* phase, int id, const EW& w, int seeds, double mean, double sd, double seconds) {
    FILE* f = std::fopen(gLogPath.c_str(), "rb");
    bool fresh = (f == nullptr);
    if (f) std::fclose(f);
    f = std::fopen(gLogPath.c_str(), "ab");
    if (!f) { std::printf("WARNING: cannot write %s\n", gLogPath.c_str()); return; }
    if (fresh)
        std::fprintf(f, "run,phase,id,wJunk,wHeightPenalty,wDanger,wFruitCount,wMergeTierNear,wTierInversions,"
                        "wBigNearCorner,seeds,meanScore,sdScore,seconds\n");
    std::fprintf(f, "%s,%s,%d,%.6g,%.6g,%.6g,%.6g,%.6g,%.6g,%.6g,%d,%.2f,%.2f,%.1f\n", gRunLabel.c_str(), phase, id,
                 w.wJunk, w.wHeightPenalty, w.wDanger, w.wFruitCount, w.wMergeTierNear, w.wTierInversions,
                 w.wBigNearCorner, seeds, mean, sd, seconds);
    std::fclose(f);
}

// Plays every missing (candidate, seed index < nSeeds) solo game. Returns number of games played.
int evaluateSolo(std::vector<Candidate*>& cands, int nSeeds) {
    struct Job { Candidate* c; int s; };
    std::vector<Job> jobs;
    for (Candidate* c : cands)
        for (int s = 0; s < nSeeds; ++s)
            if (c->scores[s] < 0) jobs.push_back({c, s});
    std::vector<int> res(jobs.size());
    std::vector<double> secs(jobs.size());
    parallelFor(int(jobs.size()), gThreads, [&](int i) {
        auto t0 = Clock::now();
        res[i] = soloScore(jobs[i].c->w, kTrainSeed0 + std::uint32_t(jobs[i].s));
        secs[i] = secondsSince(t0);
    });
    for (size_t i = 0; i < jobs.size(); ++i) {
        jobs[i].c->scores[jobs[i].s] = res[i];
        jobs[i].c->seconds += secs[i];
        logSeedScore(jobs[i].c->id, kTrainSeed0 + std::uint32_t(jobs[i].s), res[i]);
    }
    return int(jobs.size());
}

void sortByMean(std::vector<Candidate*>& v) {
    std::stable_sort(v.begin(), v.end(), [](const Candidate* a, const Candidate* b) {
        if (a->mean() != b->mean()) return a->mean() > b->mean();
        return a->id < b->id;
    });
}

void printHeader() {
    std::printf("%4s %7s %8s %8s %8s %8s %8s %8s %8s | %8s %7s %5s %8s\n", "id", "wJunk", "wHeight", "wDanger",
                "wFruit", "wMerge", "wInv", "wCorner", "", "mean", "sd", "games", "sec");
}
void printCandidate(const Candidate& c) {
    std::printf("%4d %7.3g %8.4g %8.4g %8.4g %8.4g %8.4g %8.4g %8s | %8.1f %7.1f %5d %8.1f\n", c.id, c.w.wJunk,
                c.w.wHeightPenalty, c.w.wDanger, c.w.wFruitCount, c.w.wMergeTierNear, c.w.wTierInversions,
                c.w.wBigNearCorner, "", c.mean(), c.sd(), c.n(), c.seconds);
}

void printInitializer(const EW& w) {
    std::printf("\n// Paste into struct EvaluatorWeights (ai/Evaluator.hpp):\n");
    std::printf("    double wPoints = %.6g;\n", w.wPoints);
    std::printf("    double wJunk = %.6g;\n", w.wJunk);
    std::printf("    double wHeightPenalty = %.6g;\n", w.wHeightPenalty);
    std::printf("    double wDanger = %.6g;\n", w.wDanger);
    std::printf("    double wFruitCount = %.6g;\n", w.wFruitCount);
    std::printf("    double wMergeTierNear = %.6g;\n", w.wMergeTierNear);
    std::printf("    double wTierInversions = %.6g;\n", w.wTierInversions);
    std::printf("    double wBigNearCorner = %.6g;\n", w.wBigNearCorner);
    std::printf("// As a --start / --validate string: \"%s\"\n\n", weightString(w).c_str());
}

// ---------------------------------------------------------------- h2h batches
struct H2HResult { int wins = 0, draws = 0, losses = 0; double seconds = 0; };

// trained vs other on nSeeds seeds starting at seed0, both sides (2 * nSeeds games).
H2HResult h2hBatch(const EW& trained, const EW& other, std::uint32_t seed0, int nSeeds) {
    int n = 2 * nSeeds;
    std::vector<int> res(n);
    std::vector<double> secs(n);
    parallelFor(n, gThreads, [&](int i) {
        auto t0 = Clock::now();
        std::uint32_t seed = seed0 + std::uint32_t(i / 2);
        res[i] = (i % 2 == 0) ? h2h(trained, other, seed) : -h2h(other, trained, seed);
        secs[i] = secondsSince(t0);
    });
    H2HResult r;
    for (int i = 0; i < n; ++i) {
        if (res[i] > 0) ++r.wins; else if (res[i] < 0) ++r.losses; else ++r.draws;
        r.seconds += secs[i];
    }
    return r;
}

// Solo held-out: returns per-seed scores
std::vector<int> soloHeldOut(const EW& w, double& seconds) {
    std::vector<int> res(100);
    std::vector<double> secs(100);
    parallelFor(100, gThreads, [&](int i) {
        auto t0 = Clock::now();
        res[i] = soloScore(w, kValidSeed0 + std::uint32_t(i));
        secs[i] = secondsSince(t0);
    });
    seconds = 0;
    for (double s : secs) seconds += s;
    return res;
}

void meanSd(const std::vector<int>& v, double& m, double& sd) {
    m = 0; for (int x : v) m += x; m /= double(v.size());
    double s = 0; for (int x : v) s += (x - m) * (x - m);
    sd = v.size() > 1 ? std::sqrt(s / double(v.size() - 1)) : 0;
}

// Phase 5. Returns true if both criteria pass. heldOutMean receives trained held-out solo mean.
bool validate(const EW& trained, double& heldOutMean) {
    auto t0 = Clock::now();
    std::printf("\n=== Phase 5: validation (trained vs defaults) ===\n");
    EW def{};
    double sDef = 0, sTr = 0, mDef, sdDef, mTr, sdTr;
    std::vector<int> vDef = soloHeldOut(def, sDef);
    std::vector<int> vTr = soloHeldOut(trained, sTr);
    meanSd(vDef, mDef, sdDef);
    meanSd(vTr, mTr, sdTr);
    heldOutMean = mTr;
    double gain = (mTr / mDef - 1) * 100;
    bool passA = gain >= 3.0;
    logRow("5-solo-defaults", 0, def, 100, mDef, sdDef, sDef);
    logRow("5-solo-trained", 1, trained, 100, mTr, sdTr, sTr);
    std::printf("(a) solo held-out 20000-20099: defaults %.1f (sd %.1f), trained %.1f (sd %.1f), gain %+.2f%% "
                "(need >= +3%%) -> %s\n", mDef, sdDef, mTr, sdTr, gain, passA ? "PASS" : "FAIL");

    H2HResult r = h2hBatch(trained, def, kH2HValidSeed0, 100);
    bool passB = r.wins >= 115;
    logRow("5-h2h-vs-defaults", 1, trained, 200, r.wins, 0, r.seconds);  // meanScore = wins of 200
    std::printf("(b) h2h 30000-30099 x2 sides: trained %d W / %d D / %d L of 200 (need >= 115 W) -> %s\n", r.wins,
                r.draws, r.losses, passB ? "PASS" : "FAIL");
    std::printf("Validation %s  (%.0f s wall)\n", (passA && passB) ? "PASSED" : "FAILED", secondsSince(t0));
    return passA && passB;
}

// ---------------------------------------------------------------- run A / B
int doRun(char which, bool haveStart, const EW& start) {
    const bool B = (which == 'B');
    const int nSamples = B ? 120 : 40;
    const int topK = B ? 20 : 10;
    const int passes = B ? 4 : 2;
    auto tRun = Clock::now();

    std::printf("Run %c: %d samples, top %d, %d local passes, %d threads\n", which, nSamples, topK, passes, gThreads);

    std::deque<Candidate> archive;  // deque: pointers stay valid on push_back
    auto add = [&](const EW& w) -> Candidate* {
        for (Candidate& c : archive) if (sameWeights(c.w, w)) return &c;
        Candidate c; c.id = int(archive.size()); c.w = w;
        archive.push_back(c);
        return &archive.back();
    };

    // ---- Phase 1
    auto t1 = Clock::now();
    std::mt19937 rng(424242);
    std::vector<Candidate*> p1;
    p1.push_back(add(EW{}));
    if (haveStart) { EW s = start; s.wJunk = 0.5; p1.push_back(add(s)); }
    for (int i = 0; i < nSamples; ++i) p1.push_back(add(sampleWeights(rng)));
    int games1 = evaluateSolo(p1, 10);
    double wall1 = secondsSince(t1);
    sortByMean(p1);
    std::printf("\n=== Phase 1: random search, %d candidates x 10 seeds (%d games, %.0f s) ===\n", int(p1.size()),
                games1, wall1);
    printHeader();
    for (Candidate* c : p1) { printCandidate(*c); logRow("1", c->id, c->w, c->n(), c->mean(), c->sd(), c->seconds); }

    double sPerGame = wall1 / std::max(1, games1);
    // h2h counted as 2 solo-games of work
    double remaining = topK * 20 + passes * 12 * 30 + 2.0 * 5 * 60 + 200 + (B && haveStart ? 100 : 0) + 2.0 * 200;
    double threadSecs = 0;
    for (Candidate* c : p1) threadSecs += c->seconds;
    std::printf("\nMeasured: %.3f s/game effective (wall / games, %d threads), %.2f s/game per thread.\n", sPerGame,
                gThreads, games1 ? threadSecs / games1 : 0.0);
    std::printf("Projected remaining: ~%.0f solo-game equivalents -> ~%.1f min (upper bound; local search reuses "
                "games and may stop early)\n", remaining, remaining * sPerGame / 60.0);
    std::fflush(stdout);

    // ---- Phase 2
    auto t2 = Clock::now();
    std::vector<Candidate*> p2(p1.begin(), p1.begin() + std::min<size_t>(topK, p1.size()));
    int games2 = evaluateSolo(p2, 30);
    sortByMean(p2);
    std::printf("\n=== Phase 2: top %d x 30 seeds (%d games, %.0f s) ===\n", int(p2.size()), games2, secondsSince(t2));
    printHeader();
    for (Candidate* c : p2) { printCandidate(*c); logRow("2", c->id, c->w, c->n(), c->mean(), c->sd(), c->seconds); }
    std::fflush(stdout);

    // ---- Phase 3
    Candidate* cur = p2.front();
    for (int pass = 1; pass <= passes; ++pass) {
        auto t3 = Clock::now();
        std::vector<Candidate*> vars;
        for (const Range& r : kRanges)
            for (double f : {1.5, 1.0 / 1.5}) {
                EW w = cur->w;
                w.*(r.m) = std::clamp(w.*(r.m) * f, r.lo, r.hi);
                if (sameWeights(w, cur->w) || !validWeights(w)) continue;
                Candidate* c = add(w);
                if (std::find(vars.begin(), vars.end(), c) == vars.end()) vars.push_back(c);
            }
        int g = evaluateSolo(vars, 30);
        sortByMean(vars);
        std::printf("\n=== Phase 3 pass %d: %d variants of id %d (mean %.1f) x 30 seeds (%d new games, %.0f s) ===\n",
                    pass, int(vars.size()), cur->id, cur->mean(), g, secondsSince(t3));
        printHeader();
        char ph[16]; std::snprintf(ph, sizeof ph, "3.%d", pass);
        for (Candidate* c : vars) { printCandidate(*c); logRow(ph, c->id, c->w, c->n(), c->mean(), c->sd(), c->seconds); }
        if (!vars.empty() && vars.front()->mean() > cur->mean()) {
            std::printf("-> move to id %d (%.1f > %.1f)\n", vars.front()->id, vars.front()->mean(), cur->mean());
            cur = vars.front();
        } else {
            std::printf("-> no improvement, local search stops\n");
            break;
        }
        std::fflush(stdout);
    }

    // ---- Phase 4
    auto t4 = Clock::now();
    std::printf("\n=== Phase 4: wJunk, h2h vs defaults, seeds 30100-30129 x 2 sides ===\n");
    std::printf("%7s %5s %5s %5s %7s\n", "wJunk", "W", "D", "L", "points");
    EW best = cur->w;
    double bestPts = -1;
    for (double j : kJunkValues) {
        EW w = cur->w; w.wJunk = j;
        H2HResult r = h2hBatch(w, EW{}, kH2HJunkSeed0, 30);
        double pts = r.wins + 0.5 * r.draws;
        std::printf("%7.3g %5d %5d %5d %7.1f\n", j, r.wins, r.draws, r.losses, pts);
        logRow("4-h2h", cur->id, w, 60, pts, 0, r.seconds);  // meanScore = wins + 0.5*draws of 60
        if (pts > bestPts) { bestPts = pts; best = w; }
    }
    std::printf("-> wJunk = %.3g (%.0f s)\n", best.wJunk, secondsSince(t4));
    std::fflush(stdout);

    std::printf("\n=== Best weights after phases 1-4 ===\n");
    printInitializer(best);
    std::fflush(stdout);

    // ---- Phase 5
    double heldOut = 0;
    bool ok = validate(best, heldOut);
    bool keep = ok;
    if (B && haveStart) {
        double secs = 0, mA, sdA;
        std::vector<int> vA = soloHeldOut(start, secs);
        meanSd(vA, mA, sdA);
        logRow("5-solo-runA", -1, start, 100, mA, sdA, secs);
        double gain = (heldOut / mA - 1) * 100;
        bool beatsA = gain >= 3.0;
        std::printf("Run B vs run A held-out solo: B %.1f, A %.1f, gain %+.2f%% (need >= +3%%) -> %s\n", heldOut, mA,
                    gain, beatsA ? "PASS" : "FAIL");
        keep = ok && beatsA;
        std::printf("Decision: keep %s\n", keep ? "run B weights" : "run A weights");
    } else {
        std::printf("Decision: %s\n", ok ? "trained weights pass; confirm with Daniel before changing defaults"
                                          : "keep defaults");
    }
    printInitializer(best);
    std::printf("Total run time: %.1f min\n", secondsSince(tRun) / 60.0);
    return 0;
}

// ---------------------------------------------------------------- recheck
// Defaults + the given run-A sample ids (regenerated exactly from rng 424242: id k = k-th sample)
// on all 100 training seeds; paired difference vs defaults per seed; validate the best qualifier.
int doRecheck(const std::vector<int>& ids) {
    auto t0 = Clock::now();
    int maxId = 0;
    for (int id : ids) maxId = std::max(maxId, id);
    std::mt19937 rng(424242);
    std::vector<EW> samples(maxId + 1);
    samples[0] = EW{};
    for (int k = 1; k <= maxId; ++k) samples[k] = sampleWeights(rng);

    std::deque<Candidate> store;
    std::vector<Candidate*> cands;
    { Candidate c; c.id = 0; c.w = EW{}; store.push_back(c); cands.push_back(&store.back()); }
    for (int id : ids) {
        if (id <= 0) continue;
        Candidate c; c.id = id; c.w = samples[id]; store.push_back(c); cands.push_back(&store.back());
    }
    int games = evaluateSolo(cands, 100);
    std::printf("\n=== Re-check: %d candidates x 100 training seeds 10000-10099 (%d games, %.0f s) ===\n",
                int(cands.size()), games, secondsSince(t0));

    const Candidate& def = *cands[0];
    const double defMean = def.mean();
    auto mean30 = [](const Candidate& c) { double s = 0; for (int i = 0; i < 30; ++i) s += c.scores[i]; return s / 30; };
    std::printf("%4s %8s %8s %8s %8s %8s %8s | %8s %8s %8s %8s %8s %6s %5s %4s\n", "id", "wHeight", "wDanger",
                "wFruit", "wMerge", "wInv", "wCorner", "mean100", "mean30", "mean(d)", "d%", "SD(d)", "SE(d)", "corr",
                "ok");
    Candidate* pick = nullptr;
    double pickD = 0;
    for (Candidate* c : cands) {
        double md = 0, sd = 0, ma = c->mean(), sab = 0, saa = 0, sbb = 0;
        for (int i = 0; i < 100; ++i) md += c->scores[i] - def.scores[i];
        md /= 100;
        for (int i = 0; i < 100; ++i) {
            double d = (c->scores[i] - def.scores[i]) - md;
            sd += d * d;
            double a = c->scores[i] - ma, b = def.scores[i] - defMean;
            sab += a * b; saa += a * a; sbb += b * b;
        }
        sd = std::sqrt(sd / 99);
        double se = sd / 10.0;
        double corr = (saa > 0 && sbb > 0) ? sab / std::sqrt(saa * sbb) : 1.0;
        bool ok = c->id != 0 && md >= 0.03 * defMean && md >= 2 * se;
        std::printf("%4d %8.4g %8.4g %8.4g %8.4g %8.4g %8.4g | %8.1f %8.1f %8.1f %+7.2f%% %8.1f %6.1f %5.2f %4s\n",
                    c->id, c->w.wHeightPenalty, c->w.wDanger, c->w.wFruitCount, c->w.wMergeTierNear,
                    c->w.wTierInversions, c->w.wBigNearCorner, ma, mean30(*c), md, md / defMean * 100, sd, se, corr,
                    c->id == 0 ? "-" : (ok ? "YES" : "no"));
        logRow("R-100", c->id, c->w, 100, ma, c->sd(), c->seconds);
        if (ok && (!pick || md > pickD)) { pick = c; pickD = md; }
    }
    std::printf("Rule: qualify if mean(d) >= 3%% of defaults (%.1f) and mean(d) >= 2*SE(d).\n", 0.03 * defMean);
    std::fflush(stdout);

    if (!pick) {
        std::printf("\nNo candidate qualifies -> close training, ship the defaults.\n");
        std::printf("Total: %.1f min\n", secondsSince(t0) / 60.0);
        return 1;
    }
    std::printf("\nPicked id %d (mean(d) %+.1f). Validating:\n", pick->id, pickD);
    printInitializer(pick->w);
    double held = 0;
    bool ok = validate(pick->w, held);
    std::printf("\nDecision: %s\n", ok ? "trained weights pass; confirm with Daniel before changing defaults"
                                        : "validation failed -> close training, ship the defaults");
    std::printf("Total: %.1f min\n", secondsSince(t0) / 60.0);
    return ok ? 0 : 1;
}

// ---------------------------------------------------------------- smoke
std::vector<int> smokeOnce(int threads) {
    int saved = gThreads;
    gThreads = threads;
    std::mt19937 rng(424242);
    EW sets[3] = {EW{}, sampleWeights(rng), sampleWeights(rng)};
    std::vector<int> out(3 * 4 + 2);
    parallelFor(14, gThreads, [&](int i) {
        if (i < 12) out[i] = soloScore(sets[i / 4], kTrainSeed0 + std::uint32_t(i % 4));
        else if (i == 12) out[i] = h2h(sets[0], sets[1], kH2HJunkSeed0);
        else out[i] = h2h(sets[1], sets[0], kH2HJunkSeed0);
    });
    gThreads = saved;
    return out;
}

void printSmoke(const char* label, const std::vector<int>& v, double secs) {
    std::printf("%-22s solo:", label);
    for (int i = 0; i < 12; ++i) std::printf(" %d", v[i]);
    std::printf(" | h2h: %+d %+d  (%.1f s)\n", v[12], v[13], secs);
}

int doSmoke() {
    std::printf("Smoke: 3 weight sets x 4 seeds solo + 2 h2h; 1 thread twice, then %d threads.\n", gThreads);
    auto t = Clock::now();
    std::vector<int> a = smokeOnce(1);   printSmoke("run 1 (1 thread)", a, secondsSince(t));
    t = Clock::now();
    std::vector<int> b = smokeOnce(1);   printSmoke("run 2 (1 thread)", b, secondsSince(t));
    t = Clock::now();
    std::vector<int> c = smokeOnce(gThreads);
    char lbl[32]; std::snprintf(lbl, sizeof lbl, "run 3 (%d threads)", gThreads);
    printSmoke(lbl, c, secondsSince(t));
    bool same = (a == b) && (a == c);

    // Planner workers=1 (training) vs workers=auto (game): defaults, seeds 10000-10003
    t = Clock::now();
    std::vector<int> autoW(4);
    parallelFor(4, gThreads, [&](int i) { autoW[i] = soloScore(EW{}, kTrainSeed0 + std::uint32_t(i), 0); });
    bool sameWorkers = true;
    std::printf("planner workers=auto  solo:");
    for (int i = 0; i < 4; ++i) { std::printf(" %d", autoW[i]); if (autoW[i] != a[i]) sameWorkers = false; }
    std::printf("  (workers=1: %d %d %d %d)  (%.1f s)\n", a[0], a[1], a[2], a[3], secondsSince(t));

    std::printf("Determinism across thread counts: %s\n", same ? "PASS" : "FAIL");
    std::printf("Planner workers 1 vs auto:        %s\n", sameWorkers ? "PASS" : "FAIL");
    return (same && sameWorkers) ? 0 : 1;
}

void usage() {
    std::printf("usage:\n  trainer --run A|B [--threads N] [--start \"<7 weights>\"]\n"
                "  trainer --validate \"<7 weights>\" [--threads N]\n  trainer --smoke [--threads N]\n"
                "  trainer --recheck \"<run A sample ids>\" [--threads N]   (100-seed paired re-check)\n"
                "weights order: wJunk wHeightPenalty wDanger wFruitCount wMergeTierNear wTierInversions "
                "wBigNearCorner\n");
}

}  // namespace

int main(int argc, char** argv) {
    // training_log.csv next to the exe
    std::string exe = argv[0];
    size_t slash = exe.find_last_of("/\\");
    if (slash != std::string::npos) {
        gLogPath = exe.substr(0, slash + 1) + "training_log.csv";
        gSeedsPath = exe.substr(0, slash + 1) + "training_seeds.csv";
    }

    std::string mode, runArg, startArg, validateArg;
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        auto next = [&]() -> std::string { return (i + 1 < argc) ? argv[++i] : std::string(); };
        if (a == "--run") { mode = "run"; runArg = next(); }
        else if (a == "--validate") { mode = "validate"; validateArg = next(); }
        else if (a == "--smoke") mode = "smoke";
        else if (a == "--recheck") { mode = "recheck"; runArg = next(); }
        else if (a == "--threads") gThreads = std::max(1, std::atoi(next().c_str()));
        else if (a == "--start") startArg = next();
        else { usage(); return 2; }
    }

    char stamp[32];
    std::time_t now = std::time(nullptr);
    std::strftime(stamp, sizeof stamp, "%Y%m%d-%H%M%S", std::localtime(&now));

    if (mode == "smoke") return doSmoke();
    if (mode == "recheck") {
        std::vector<int> ids;
        std::string t = runArg;
        for (char& ch : t) if (ch == ',') ch = ' ';
        const char* p = t.c_str();
        for (;;) {
            char* end = nullptr;
            long v = std::strtol(p, &end, 10);
            if (end == p) break;
            ids.push_back(int(v));
            p = end;
        }
        if (ids.empty()) { usage(); return 2; }
        gRunLabel = std::string("R-") + stamp;
        std::printf("Log: %s, %s (run label %s)\n", gLogPath.c_str(), gSeedsPath.c_str(), gRunLabel.c_str());
        return doRecheck(ids);
    }
    if (mode == "validate") {
        EW w;
        if (!parseWeights(validateArg, w)) { usage(); return 2; }
        gRunLabel = std::string("V-") + stamp;
        double held;
        bool ok = validate(w, held);
        return ok ? 0 : 1;
    }
    if (mode == "run" && (runArg == "A" || runArg == "B")) {
        EW start{};
        bool haveStart = false;
        if (!startArg.empty()) {
            if (!parseWeights(startArg, start)) { usage(); return 2; }
            haveStart = true;
        }
        gRunLabel = runArg + "-" + stamp;
        std::printf("Log: %s (run label %s)\n", gLogPath.c_str(), gRunLabel.c_str());
        return doRun(runArg[0], haveStart, start);
    }
    usage();
    return 2;
}
