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
    int tikcs = cfg::planHorizonTicks;
    std::vector<float> xs = candidates_(board, level.candidates);
    std::vector<double> results(xs.size());
    std::vector<std::future<void>> works;
    int xSize = xs.size();

    Board copy = board;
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
    testWorld.addFruit(board.heldTier(), Vec2{cfg::boxWidth / 2, cfg::dropY}, Vec2{cfg::boxWidth / 2, cfg::dropY});
    std::vector<std::pair<float, float>> yPerTick;
    for(int i = 0; i <= tikcs; i++){
        yPerTick.push_back({testWorld.fruits()[0].pos.y, testWorld.fruits()[0].prevPos.y});
        testWorld.step();
    }

    float radius = fruitTypes[board.heldTier()].radius;
    std::vector<int> ts;
    for(int i = 0; i < xSize; i++){
        for(int j = 0; j <= tikcs; j++){
            if(yPerTick[j].first + radius >= cfg::floorY || touch_(boardsTick[j].fruits(), Vec2{xs[i], yPerTick[j].first}, radius)){
                ts.push_back(std::min(std::max(0, j - cfg::contactMarginTicks), mergeTick));
                break;
            }
        }
    }
    


    int threads = int(std::thread::hardware_concurrency() - 1);
    int k = threads > 0? std::min(cfg::maxPlannerThreads, threads) : 2;
    for(int t = 0; t < k; t++){
        int from = t * xSize / k;
        int to = (t + 1) * xSize / k;
        works.push_back(std::async(std::launch::async, [&, from, to]{
            for(int i = from; i < to; i++){
                Board copy = boardsTick[ts[i]];
                copy.insertFallingFruit(copy.heldTier(), Vec2{xs[i], yPerTick[ts[i]].first}, Vec2{xs[i], yPerTick[ts[i]].second}, ts[i]);
                results[i] = simulate_(board, copy, w, ts[i]);
            }
        }));
    }
    for(auto& work : works) work.get();
    
    int best = 0;
    double bestEv = cfg::infDoubleN;
    for(int i = 0; i < xSize; i++){
        if(results[i] > bestEv){
            best = i;
            bestEv = results[i];
        } else if(results[i] == bestEv && std::abs(board.cursorX() - xs[best]) > std::abs(board.cursorX() - xs[i])){
            best = i;
        }
    }
    
    return xs[best];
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
    for(int j = tickFrom; j < cfg::planHorizonTicks && !start.isSettled(cfg::settleTicks) && !start.isLost(); j++){
        start.stepHeadless();
    }
    return start.isLost()? cfg::infDoubleN : e_.evaluate(before, start, w);
}

bool Planner::touch_(const std::vector<Fruit>& fruits, Vec2 fruit, float radius) const {
    int size = fruits.size();
    for(int i = 0; i < size; i++){
        if(!fruits[i].alive) continue;
        if((fruits[i].pos - fruit).lengthSquared() < (fruits[i].currentRadius + radius) * (fruits[i].currentRadius + radius)) return true;
    }
    return false;
}