#include "ai/Planner.hpp"
#include "ai/Evaluator.hpp"
#include "core/Config.hpp"
#include "physics/FruitTypes.hpp"
#include "physics/Fruit.hpp"

#include <algorithm>
#include <cmath>
#include <future>
#include <thread>
#include <chrono>

float Planner::plan(const Board& board, const AIConfig& level, const EvaluatorWeights& w) const{
    std::vector<std::future<void>> works;
    
    int threads = int(std::thread::hardware_concurrency() - 1);
    int workers = threads > 0? std::min(cfg::maxPlannerThreads, threads) : 2;
    if(level.workers > 0) workers = level.workers;

    Depth1 depth1 = depth1_(board, board, level, w, workers);
    
    std::pair<float, double> best = best_(board.cursorX(), depth1.xs, depth1.scores);
    if(level.depth == 1) return best.first;

    std::sort(depth1.scores.begin(), depth1.scores.end(), [](auto& a, auto& b){
        return a.first != b.first? a.first > b.first : a.second < b.second;
    });

    std::vector<std::pair<double, int>> values(cfg::maxDepth2Best, {cfg::infDoubleN, 0});
    std::vector<float> xs(cfg::maxDepth2Best);
    size_t size = depth1.scores.size();
    int k = 0;
    for(size_t i = 0; i < size && k < cfg::maxDepth2Best; i++){
        if(depth1.scores[i].first == cfg::infDoubleN) continue;
        int j = depth1.scores[i].second;
        works.push_back(std::async(std::launch::async, [&, j, k]{
            Depth1 depth2 =  depth1_(depth1.afterBoards[j], board, level, w, 1);
            std::pair<float, double> innerBest = best_(board.cursorX(), depth2.xs, depth2.scores); 
            xs[k] = depth1.xs[j];
            values[k] = {innerBest.second, 0};
        }));
        k++;
    }

    for(auto& work : works) work.get();

    if(k == 0) return best.first;
    float bestDepth2 = best_(board.cursorX(), xs, values).first; 

    return bestDepth2 != cfg::infDoubleN? bestDepth2 : best.first;
}

Depth1 Planner::depth1_(const Board& root, const Board& reference, const AIConfig& level, const EvaluatorWeights& w, const int workers) const{
    int tikcs = cfg::planHorizonTicks;
    std::vector<float> xs = candidates_(root, level.candidates);
    std::vector<std::pair<double, int>> results(xs.size());
    std::vector<Board> afterBoards(xs.size(), root);
    std::vector<std::future<void>> works;
    
    int xSize = xs.size();
    Board copy = root;
    
    std::vector<Board> boardsTick;
    int lastNextId = copy.nextWorldId();
    int mergeTick = tikcs + 1;
    for(int i = 0; i <= tikcs; i++){
        boardsTick.push_back(copy);
        copy.stepHeadless();
        if(mergeTick > tikcs && lastNextId != copy.nextWorldId()){
            mergeTick = i;
            lastNextId = copy.nextWorldId();
        }
    }

    PhysicsWorld testWorld;
    testWorld.addFruit(root.heldTier(), Vec2{cfg::boxWidth / 2, cfg::dropY}, Vec2{cfg::boxWidth / 2, cfg::dropY});
    std::vector<std::pair<float, float>> yPerTick;
    for(int i = 0; i <= tikcs; i++){
        yPerTick.push_back({testWorld.fruits()[0].pos.y, testWorld.fruits()[0].prevPos.y});
        testWorld.step();
    }

    float radius = fruitTypes[root.heldTier()].radius;
    std::vector<int> ts;
    for(int i = 0; i < xSize; i++){
        for(int j = 0; j <= tikcs; j++){
            if(yPerTick[j].first + radius >= cfg::floorY || touch_(boardsTick[j].fruits(), Vec2{xs[i], yPerTick[j].first}, radius)){
                ts.push_back(std::min(std::max(0, j - cfg::contactMarginTicks), mergeTick));
                break;
            }
        }
    }
    
    
    for(int t = 0; t < workers; t++){
        int from = t * xSize / workers;
        int to = (t + 1) * xSize / workers;
        works.push_back(std::async(std::launch::async, [&, from, to]{
            for(int i = from; i < to; i++){
                Board copy = boardsTick[ts[i]];
                copy.insertFallingFruit(copy.heldTier(), Vec2{xs[i], yPerTick[ts[i]].first}, Vec2{xs[i], yPerTick[ts[i]].second}, ts[i]);
                results[i].first = simulate_(reference, copy, w, ts[i]); 
                results[i].second = i;
                afterBoards[i] = std::move(copy);
            }
        }));
    }
    for(auto& work : works) work.get();

    return Depth1{std::move(xs), std::move(results), std::move(afterBoards)};
}

std::pair<float, double> Planner::best_(const float cursorX, const std::vector<float>& xs, const std::vector<std::pair<double, int>>& scores) const{
    int xSize = xs.size();
    int best = 0;
    double bestEv = cfg::infDoubleN;
    for(int i = 0; i < xSize; i++){
        if(scores[i].first > bestEv){
            best = i;
            bestEv = scores[i].first;
        } else if(scores[i].first == bestEv && std::abs(cursorX - xs[best]) > std::abs(cursorX - xs[i])){
            best = i;
        }
    }
        
    return {xs[best], bestEv};
}

std::vector<float> Planner::candidates_(const Board& board, const int nCandidates) const {
    const std::vector<Fruit>& fruits = board.fruits();
    size_t size = fruits.size();
    float radius = fruitTypes[board.heldTier()].radius; 
    float from = std::max(cfg::leftWall + radius, cfg::minCursor);
    float to = std::min(cfg::rightWall - radius, cfg::maxCursor);
    float xDist = (to - from) / (nCandidates - 1);

    std::vector<float> xs;
    for(int i = 0; i < nCandidates; i++){
        xs.push_back(from + (i * xDist));
    }

    for(size_t i = 0; i < size; i++){
        if(!fruits[i].alive || fruits[i].tier != board.heldTier() || !fruits[i].touched || (fruits[i].pos.x < from || fruits[i].pos.x > to)) continue;
        
        bool reachebleY = reachable_(fruits, i, fruits[i].pos.x, fruits[i].currentRadius, 1.f, 0.8f);
        if(reachebleY){
            xs.push_back(fruits[i].pos.x);
        }else{
            float newX = fruits[i].pos.x - fruits[i].currentRadius * 0.9f - radius;
            if(newX >= from && newX <= to && reachable_(fruits, i, newX, radius, 0.8f, 1.f)) xs.push_back(newX);
            newX = fruits[i].pos.x + fruits[i].currentRadius * 0.9f + radius;
            if(newX >= from && newX <= to && reachable_(fruits, i, newX, radius, 0.8f, 1.f)) xs.push_back(newX);
        }
    }
    return xs;
}

bool Planner::reachable_(const std::vector<Fruit>& fruits, const size_t i, const float x, const float radius, const float overlapJ, const float overlapI) const{
    size_t size = fruits.size();
    for(size_t j = 0; j < size; j++){
        if(!fruits[j].alive || j == i) continue;
        if(fruits[j].pos.y < fruits[i].pos.y && std::abs(fruits[j].pos.x - x) < fruits[j].currentRadius * overlapJ + radius * overlapI){
            return false;
        }
    }
    return true;
}



double Planner::simulate_(const Board& before, Board& start, const EvaluatorWeights& w, const int tickFrom) const {
    for(int j = tickFrom; j < cfg::planHorizonTicks && !start.isSettled(cfg::settleTicksAI) && !start.isLost(); j++){
        start.stepHeadless();
    }
    return start.isLost()? cfg::infDoubleN : evaluator_.evaluate(before, start, w);
}

bool Planner::touch_(const std::vector<Fruit>& fruits, Vec2 fruit, float radius) const {
    int size = fruits.size();
    for(int i = 0; i < size; i++){
        if(!fruits[i].alive) continue;
        if((fruits[i].pos - fruit).lengthSquared() < (fruits[i].currentRadius + radius) * (fruits[i].currentRadius + radius)) return true;
    }
    return false;
}