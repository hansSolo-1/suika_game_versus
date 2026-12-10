#pragma once
#include <vector>
#include <utility>
#include "core/Vec2.hpp"
#include "physics/Fruit.hpp"

struct MergeEvent {
    int  createdTier = 0;
    Vec2 pos;              
    int  idA = 0;          
    int  idB = 0;
    bool watermelonPair = false;
};

class PhysicsWorld
{
private:
    std::vector<Fruit>      fruits_;
    std::vector<int>        sweepList_;
    std::vector<std::pair<int, int>> candidates_;
    std::vector<std::pair<int, int>> toMerge_;
    std::vector<Vec2>       positionsAtBuild_;
    std::vector<MergeEvent> events_;
    int                     nextId_ = 0;
    size_t                  fruitsAtBuild_ = 0;
    bool                    merge_ = false;

    void integrate_(float g, float clamp, float dt);
    void buidCandidates_();
    bool skinMove_();
    void fruitFruit_();
    float shareMass_(float mA, float mB);
    float slip_(Fruit a, Vec2 cpA, Vec2 cpB, Vec2 tangent, Fruit b = Fruit{-1, Vec2{0.f, 0.f}, Vec2{0.f, 0.f}, 0.f, 0.f});
    float friction_(float vt, float rA, float rB);
    float normalImpulse_(float rA, float rB, float corr);
    void applyMerge_();
    void floorWalls_();
    void floorStop_();
    void insertion_sort_sweep(std::vector<int>& v);
    void grow_();
    

public:
    int addFruit(int tier, Vec2 pos, Vec2 prevPos, bool fromMerge = false, int age = 0);
    void step();
    const std::vector<Fruit>& fruits() const;
    const std::vector<MergeEvent>& mergeEvents() const;
    void clearEvents();
    void clear();
    int nextId() const;
};