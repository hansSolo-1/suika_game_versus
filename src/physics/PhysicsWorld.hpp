#pragma once
#include <vector>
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
    std::vector<MergeEvent> events_;
    int                     nextId_ = 0;

    void integrate_(float g, float clamp, float dt);
    void fruitFruit_();
    float shareMass_(float mA, float mB);
    void floorWalls_();
    void floorStop_();
    float slip_(Fruit a, Vec2 cpA, Vec2 cpB, Vec2 tangent, Fruit b = Fruit{-1, Vec2{0.f, 0.f}, Vec2{0.f, 0.f}, 0.f, 0.f});
    float friction_(float vt, float rA, float rB);
    float normalImpulse_(float rA, float rB, float corr);

public:
    int addFruit(int tier, Vec2 pos, bool fromMerge = false);
    void step();
    const std::vector<Fruit>& fruits() const;
    const std::vector<MergeEvent>& mergeEvents() const;
    void clearEvents();
    void clear();
};