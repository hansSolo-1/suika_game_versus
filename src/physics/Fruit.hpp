#pragma once

#include <core/Vec2.hpp>

struct Fruit
{
    int id = 0;
    Vec2 pos;
    Vec2 prevPos;
    float angle = 0.f;
    float prevAngle = 0.f;
    Vec2 accumulatedAccel;
    int tier = 0;
    bool alive = true;
    int age = 0;
    float currentRadius = 0.f;
    bool consumedSubStep = false;
    int growth = 0;
    bool touched = false;
};
