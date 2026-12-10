#include "physics/PhysicsWorld.hpp"
#include "core/Config.hpp"
#include "physics/FruitTypes.hpp"

#include <limits>
#include <cmath>
#include <iostream>
#include <algorithm>

const float inf = std::numeric_limits<float>::infinity();
const float margin = 1.f;
const float skin = 4.f;

int PhysicsWorld::addFruit(int tier, Vec2 pos, Vec2 prevPos, bool fromMerge, int age){
    float startFactor = fromMerge? cfg::mergeGrowStartRadius : 1.f;
    fruits_.push_back({nextId_, pos, prevPos, 0.0f, 0.0f, {0.0f, 0.0f}, tier, true, age, fruitTypes[tier].radius * startFactor, false, fromMerge? 0 : cfg::mergeGrowTicks, fromMerge});
    return nextId_++;
}

const std::vector<Fruit>& PhysicsWorld::fruits() const {
    return fruits_;
}

const std::vector<MergeEvent>& PhysicsWorld::mergeEvents() const {
    return events_;
}

void PhysicsWorld::step(){
    int size = fruits_.size();
    grow_();
#ifndef PHYSICS_BRUTE_FORCE
    sweepList_.clear();
    for(int i = 0; i < size; i++){
        sweepList_.push_back(i);
    }
    insertion_sort_sweep(sweepList_);
#endif
    for(int i = 0; i < cfg::subSteps; i++){
        size = fruits_.size();
        for(int j = 0; j < size; j++){
            fruits_[j].consumedSubStep = false;
        }
        integrate_(cfg::gravity, cfg::maxDisplacementPerSubStep, cfg::subStepDT);
#ifndef PHYSICS_BRUTE_FORCE   // brute force (physics_bench_brute) skips the broad phase
        if(fruits_.size() != fruitsAtBuild_ || merge_ || skinMove_()) buidCandidates_();
#endif
        fruitFruit_();
        floorWalls_();
        applyMerge_();
    }
    auto newEnd = std::remove_if(fruits_.begin(), fruits_.end(), [](Fruit& f){return !f.alive;});
    merge_ = merge_ || (newEnd != fruits_.end());
    fruits_.erase(newEnd, fruits_.end());
}

void PhysicsWorld::integrate_(float g, float clamp, float dt){
    for(size_t i = 0; i < fruits_.size(); i++){
        Fruit& fruit = fruits_[i];
        Vec2 displacement = (fruit.pos - fruit.prevPos) * cfg::linearDampingPerSubStep;
        if(displacement.lengthSquared() > clamp * clamp) displacement = normalizeOr(displacement) * clamp;
        fruit.prevPos = fruit.pos;
        fruit.pos += displacement + Vec2{0.0f, g * (dt * dt)};

        float angularDisplacement = (fruit.angle - fruit.prevAngle) * cfg::angularDampingPerSubStep;
        fruit.prevAngle = fruit.angle;
        fruit.angle += angularDisplacement;
    }
}

void PhysicsWorld::buidCandidates_(){
    int size = fruits_.size();
    int swSize = sweepList_.size();
    for(int i = swSize; i < size; i++){
        sweepList_.push_back(i);
    }
    swSize = sweepList_.size();
    fruitsAtBuild_ = fruits_.size();
    insertion_sort_sweep(sweepList_);
    candidates_.clear();
    for(int j = 0; j < swSize; j++){
        if(!fruits_[sweepList_[j]].alive) continue;
        float right = fruits_[sweepList_[j]].pos.x + fruits_[sweepList_[j]].currentRadius + skin;
        float top = fruits_[sweepList_[j]].pos.y - fruits_[sweepList_[j]].currentRadius - skin;
        float buttom = fruits_[sweepList_[j]].pos.y + fruits_[sweepList_[j]].currentRadius + skin;
        for(int k = j + 1; k < swSize; k++){
            if(fruits_[sweepList_[k]].pos.x - fruits_[sweepList_[k]].currentRadius - skin > right) break;
            if(!fruits_[sweepList_[k]].alive) continue;
            if(fruits_[sweepList_[k]].pos.y + fruits_[sweepList_[k]].currentRadius + skin < top) continue;
            if(fruits_[sweepList_[k]].pos.y - fruits_[sweepList_[k]].currentRadius - skin > buttom) continue;

            if(sweepList_[k] < sweepList_[j]){
                candidates_.push_back({sweepList_[k], sweepList_[j]});
            }else{
                candidates_.push_back({sweepList_[j], sweepList_[k]});
            }
        }
    }
    std::sort(candidates_.begin(), candidates_.end());
    positionsAtBuild_.clear();
    for(int i = 0; i < size; i++){
        positionsAtBuild_.push_back(fruits_[i].pos); 
    }
    merge_ = false;
}

void PhysicsWorld::fruitFruit_(){
    float corr = cfg::collisionCorrection;
    float dt = cfg::subStepDT;

    // One contact between fruits_[ia] and fruits_[ib] (ia < ib). Same code for both pair loops below.
    auto contact = [&](int ia, int ib){
        Fruit& a = fruits_[ia];
        float rA = a.currentRadius;
        if(!a.alive) return;
        Fruit& b = fruits_[ib];
        if(!b.alive) return;
        float rB = b.currentRadius;
        Vec2 distance = b.pos - a.pos;
        float sumRad = (rA + rB) * (rA + rB);
        if(distance.lengthSquared() > sumRad) return;
        
        if(a.tier == b.tier && !a.consumedSubStep && !b.consumedSubStep){
            toMerge_.push_back({ia, ib});
            a.consumedSubStep = true;
            b.consumedSubStep = true;
            return;
        }

        float overlap = rA + rB - distance.length();
            
        float correctionFactor = corr * overlap;
        float massA = rA * rA, massB = rB * rB;
        Vec2 normal = normalizeOr(distance, Vec2{1.f, 0.f});
        a.pos -= normal * (shareMass_(massA, massB) * correctionFactor);
        b.pos += normal * (shareMass_(massB, massA) * correctionFactor);
        if(a.touched || b.touched){
            a.touched = true;
            b.touched = true;
        }

        float normalVelocity = dot((b.pos - b.prevPos) - (a.pos - a.prevPos), normal) / dt;
        if (normalVelocity > cfg::maxSeparation){
            float excess = normalVelocity - cfg::maxSeparation;
            float wa = shareMass_(rA * rA, rB * rB), wb = shareMass_(rB * rB, rA * rA);
            a.prevPos -= normal * (excess * wa * dt);  
            b.prevPos += normal * (excess * wb * dt);  
        }
            
        Vec2 cpA = normal * rA;
        Vec2 cpB = normal * -rB;
        Vec2 tangent = perp(normal);
        float normalImpulse = normalImpulse_(rA, rB, correctionFactor);
        float vt = slip_(a, cpA, cpB, tangent, b);
        float friction = friction_(vt, rA, rB);
        if(std::abs(friction) > normalImpulse * cfg::fruitFruitFriction) friction = std::copysign(normalImpulse * cfg::fruitFruitFriction, friction);
        a.prevPos -= tangent * (friction * dt / massA);
        b.prevPos += tangent * (friction * dt / massB);
        a.prevAngle -= (2.f * cross(cpA, tangent * friction) * dt / (massA * massA));
        b.prevAngle += (2.f * cross(cpB, tangent * friction) * dt / (massB * massB));
    };

#ifdef PHYSICS_BRUTE_FORCE
    // Reference: every pair, in (i, j) order. Used by physics_bench_brute and to re-record the ctest hashes.
    int n = static_cast<int>(fruits_.size());
    for(int i = 0; i < n; i++){
        for(int j = i + 1; j < n; j++) contact(i, j);
    }
#else
    // Pairs from the sweep / neighbour list, already sorted by (i, j): same order as brute force.
    for(const std::pair<int, int>& p : candidates_) contact(p.first, p.second);
#endif
}

float PhysicsWorld::shareMass_(float mA, float mB){
    return mB / (mA + mB);
}

void PhysicsWorld::floorWalls_(){
    float dt = cfg::subStepDT;
    for(size_t i = 0; i < fruits_.size(); i++){
        Fruit fruit = fruits_[i];
        float radius = fruit.currentRadius;
        Vec2 tangent = {1.f, 0.f}, cp = {0.f, radius}, dummy = {0.f, 0.f};
        if(fruit.pos.y > cfg::floorY - radius){
            fruits_[i].pos.y = cfg::floorY - radius;
            fruits_[i].prevPos.y = fruits_[i].pos.y;
            fruits_[i].touched = true;
            float corr = fruit.pos.y - fruits_[i].pos.y;
            float normalImpulse = normalImpulse_(radius, inf, corr);
            float vt = slip_(fruits_[i], cp, dummy, tangent);
            float friction = friction_(vt, radius, inf);
            if(std::abs(friction) > normalImpulse * cfg::floorFriction) friction = std::copysign(normalImpulse * cfg::floorFriction, friction);
            fruits_[i].prevPos -= tangent * (friction * dt / (radius * radius));
            fruits_[i].prevAngle -= (2.f * cross(cp, tangent * friction) * dt / (radius*radius*radius*radius));
        }
        
        tangent = {0.f, 1.f};
        cp = {-radius, 0.f};
        if(fruit.pos.x < cfg::leftWall + radius){
            fruits_[i].pos.x = cfg::leftWall + radius;
            fruits_[i].prevPos.x = fruits_[i].pos.x;
            float corr = cfg::leftWall + radius - fruit.pos.x;
            float normalImpulse = normalImpulse_(radius, inf, corr);
            float vt = slip_(fruits_[i], cp, dummy, tangent);
            float friction = friction_(vt, radius, inf);
            if(std::abs(friction) > normalImpulse * cfg::wallFriction) friction = std::copysign(normalImpulse * cfg::wallFriction, friction);
            fruits_[i].prevPos -= tangent * (friction * dt / (radius * radius));
            fruits_[i].prevAngle -= (2.f * cross(cp, tangent * friction) * dt / (radius*radius*radius*radius));
        }
        
        cp = {radius, 0.f};
        if(fruit.pos.x > cfg::rightWall - radius){
            fruits_[i].pos.x = cfg::rightWall - radius;
            fruits_[i].prevPos.x = fruits_[i].pos.x;
            float corr = fruit.pos.x - fruits_[i].pos.x;
            float normalImpulse = normalImpulse_(radius, inf, corr);
            float vt = slip_(fruits_[i], cp, dummy, tangent);
            float friction = friction_(vt, radius, inf);
            if(std::abs(friction) > normalImpulse * cfg::wallFriction) friction = std::copysign(normalImpulse * cfg::wallFriction, friction);
            fruits_[i].prevPos -= tangent * (friction * dt / (radius * radius));
            fruits_[i].prevAngle -= (2.f * cross(cp, tangent * friction) * dt / (radius*radius*radius*radius));
        } 
    }
}

float PhysicsWorld::slip_(Fruit a, Vec2 cpA, Vec2 cpB, Vec2 tangent, Fruit b){
    float wA, wB, dt = cfg::subStepDT;
    Vec2 vA, vB;
    wA = (a.angle - a.prevAngle) / dt;
    wB = (b.angle - b.prevAngle) / dt;
    vA = (a.pos - a.prevPos) / dt;
    vB = (b.pos - b.prevPos) / dt;
    return dot((vA + perp(cpA) * wA) - (vB + perp(cpB) * wB), tangent);
}

float PhysicsWorld::friction_(float vt, float rA, float rB){
    return (vt * -1.f) / ((3.f / (rA * rA)) + (3.f / (rB * rB)));
}

float PhysicsWorld::normalImpulse_(float rA, float rB, float corr){
    return ((1 / ((1 / (rA * rA)) + (1 / (rB * rB)))) * corr) / cfg::subStepDT;
}

void PhysicsWorld::floorStop_(){
    for(size_t i = 0; i < fruits_.size(); i++){
        Fruit fruit = fruits_[i];
        if(fruit.pos.y > cfg::floorY - fruit.currentRadius) fruits_[i].pos.y = cfg::floorY - fruit.currentRadius;
    }
}

void PhysicsWorld::clearEvents(){
    events_.clear();
}

void PhysicsWorld::clear(){
    events_.clear();
    fruits_.clear();
    nextId_ = 0;
}

bool PhysicsWorld::skinMove_(){
    int size = fruits_.size();
    for(int i = 0; i < size; i++){
        if((fruits_[i].pos - positionsAtBuild_[i]).lengthSquared() > ((skin - margin)/ 2) * ((skin - margin)/ 2)) return true;
    }
    return false;
}

void PhysicsWorld::applyMerge_(){
    int size = toMerge_.size();
    for(int i = 0; i < size; i++){
        Fruit& a = fruits_[toMerge_[i].first];
        Fruit& b = fruits_[toMerge_[i].second];
        a.alive = false;
        b.alive = false;
        MergeEvent e = {a.tier + 1, (a.pos + b.pos) / 2, a.id, b.id, a.tier == 10};
        if(!e.watermelonPair) addFruit(e.createdTier, e.pos, e.pos, true);
        events_.push_back(e);
    }
    toMerge_.clear();
}

void PhysicsWorld::grow_(){
    int size = fruits_.size();
    float startR = cfg::mergeGrowStartRadius;
    float mergeTicks = cfg::mergeGrowTicks;
    for(int i = 0; i < size; i++){
        Fruit& fruit = fruits_[i];
        fruit.age++;
        if(fruit.growth >= mergeTicks) continue;
        float radius = fruitTypes[fruit.tier].radius;
        fruit.growth++;
        fruit.currentRadius = radius * (startR + (1.f - startR) * (fruit.growth / mergeTicks));
        merge_ = true;
    }
}

void PhysicsWorld::insertion_sort_sweep(std::vector<int>& v){
    int size = v.size() - 1;
    for(int i = 1; i <= size ; i++){
        float left = fruits_[v[i]].pos.x - fruits_[v[i]].currentRadius - margin;
        int j = i-1;
        int index = v[i];
        while (j >= 0 && left < fruits_[v[j]].pos.x - fruits_[v[j]].currentRadius - margin)
        {
            v[j+1] = v[j];
            j--;
        }
        v[j+1] = index;
    }
}

int PhysicsWorld::nextId() const {
    return nextId_;
}