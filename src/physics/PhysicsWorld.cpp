#include "physics/PhysicsWorld.hpp"
#include "core/Config.hpp"
#include "physics/FruitTypes.hpp"

#include <limits>
#include <cmath>
#include <iostream>

const float inf = std::numeric_limits<float>::infinity();

int PhysicsWorld::addFruit(int tier, Vec2 pos, bool fromMerge){
    float startFactor = fromMerge? cfg::mergeGrowStartRadius : 1.f;
    fruits_.push_back({nextId_, pos, pos, 0.0f, 0.0f, {0.0f, 0.0f}, tier, true, 0, fruitTypes[tier].radius * startFactor, false, 0});
    return nextId_++;
}

const std::vector<Fruit>& PhysicsWorld::fruits() const {
    return fruits_;
}

const std::vector<MergeEvent>& PhysicsWorld::mergeEvents() const {
    return events_;
}

void PhysicsWorld::step(){
    for(int i = 0; i < cfg::subSteps; i++){
        integrate_(cfg::gravity, cfg::maxDisplacementPerSubStep, cfg::subStepDT);
        fruitFruit_();
        floorWalls_();
    }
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

void PhysicsWorld::fruitFruit_(){
    float corr = cfg::collisionCorrection;
    float dt = cfg::subStepDT;
    int size = fruits_.size();
    for(int i = 0; i < size; i++){
        Fruit& a = fruits_[i];
        float rA = a.currentRadius;
        if(!a.alive) continue;
        for(int j = i + 1; j < size; j++){
            Fruit& b = fruits_[j];
            if(!b.alive) continue;
            float rB = b.currentRadius;
            Vec2 distance = b.pos - a.pos;
            float sumRad = (rA + rB) * (rA + rB);
            if(distance.lengthSquared() > sumRad) continue;
            
            float overlap = rA + rB - distance.length();
            
            float correctionFactor = corr * overlap;
            float massA = rA * rA, massB = rB * rB;
            Vec2 normal = normalizeOr(distance, Vec2{1.f, 0.f});
            a.pos -= normal * (shareMass_(massA, massB) * correctionFactor);
            b.pos += normal * (shareMass_(massB, massA) * correctionFactor);
            a.touched = true;
            b.touched = true;
            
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
        }
    }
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
            fruits_[i].touched = true;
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
            fruits_[i].touched = true;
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

