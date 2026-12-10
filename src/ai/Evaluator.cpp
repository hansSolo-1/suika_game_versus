#include "ai/Evaluator.hpp"
#include "core/Config.hpp"

double Evaluator::evaluate(const Board& before, const Board& after, const EvaluatorWeights& w) const
{
    return -heightPenalty_(after.fruits()) * w.wHeightPenalty;
}

float Evaluator::heightPenalty_(const std::vector<Fruit>& fruits) const {
    int size = fruits.size();
    float maxHeight = cfg::floorY;
    
    for(int i = 0; i < size; i++)
    {
        if(fruits[i].alive && fruits[i].touched && fruits[i].pos.y - fruits[i].currentRadius < maxHeight){
            maxHeight = fruits[i].pos.y - fruits[i].currentRadius;
        }
    }
    return cfg::floorY - maxHeight;
}