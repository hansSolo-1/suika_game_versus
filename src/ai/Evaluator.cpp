#include "ai/Evaluator.hpp"
#include "core/Config.hpp"

#include<cmath>

double Evaluator::evaluate(const Board& before, const Board& after, const EvaluatorWeights& w) const {
    return evaluateFruits_(before.fruits(), after.fruits(), after.score() - before.score(), after.junkFruit(), w);
}

double Evaluator::evaluateFruits_(const std::vector<Fruit>& before, const std::vector<Fruit>& after, int scoreDelta, int junkFruit, const EvaluatorWeights& w) const{
    std::pair<double, int> cornerXBigTier = anchorX_(after);
    return -heightPenalty(after) * w.wHeightPenalty 
    - danger_(after) * w.wDanger 
    - (fruitCount_(after) - fruitCount_(before)) * w.wFruitCount
    + scoreDelta * w.wPoints 
    + vShape_(after, cornerXBigTier.first, cornerXBigTier.second, w)
    + junkFruit * w.wJunk;
}

double Evaluator::heightPenalty(const std::vector<Fruit>& fruits) const {
    int size = fruits.size();
    float maxHeight = cfg::floorY;
    for(int i = 0; i < size; i++){
        if(fruits[i].alive && fruits[i].touched && fruits[i].pos.y - fruits[i].currentRadius < maxHeight){
            maxHeight = fruits[i].pos.y - fruits[i].currentRadius;
        }
    }
    return cfg::floorY - maxHeight;
}

int Evaluator::fruitCount_(const std::vector<Fruit>& fruits) const {
    int n = 0;

    for (const Fruit& f : fruits)
        if (f.alive)
            ++n;
    return n;
}

double Evaluator::danger_ (const std::vector<Fruit>& fruits) const {
    const double rango = cfg::dangerRange;      // por debajo de esta distancia a la línea, empieza a penalizar
    double tope = cfg::floorY;       // si no hay frutas, el "tope" es el suelo
    double falta;
    double penalizacion;

    for (const Fruit& f : fruits)
    {
        if (!f.alive || !f.touched) continue;
            
        double borde = f.pos.y - f.currentRadius;   // borde superior de la fruta
        if (borde < tope)
            tope = borde;             // y más chica = más alto
    }

    double dist = tope - cfg::dangerLineY;          // distancia a la línea de peligro
    if (dist >= rango)
        penalizacion = 0.0;
    else
    {
        falta = rango - dist; // lejos: sin penalización
        penalizacion = falta * falta; // al cuadrado: "muy cerca" es mucho peor
    }
    return(penalizacion);
}

std::pair<double, int> Evaluator::anchorX_(const std::vector<Fruit>& fruits) const{
    int biggest = 0;
    float biggestX = 0, biggestY = 0;
    
    for(const Fruit& fruit : fruits){
        if(!fruit.alive || !fruit.touched) continue;

        if(fruit.tier == biggest && fruit.pos.y > biggestY) {
            biggestX = fruit.pos.x;
            biggestY = fruit.pos.y;
        }
        
        if(fruit.tier > biggest){
            biggest = fruit.tier;
            biggestX = fruit.pos.x;
            biggestY = fruit.pos.y;
        }
    }
    
    return {biggestX < cfg::boxWidth / 2.f? cfg::leftWall : cfg::rightWall, biggest};
}

double Evaluator::vShape_(const std::vector<Fruit>& fruits, const double cornerX, const int bigTier, const EvaluatorWeights& w) const{
    size_t size = fruits.size();
    double inversions = 0, bigNearCorner = 0, mergeTierNear = 0;
    for(size_t i = 0; i < size; i++){
        const Fruit& a  = fruits[i];
        if(!a.alive || !a.touched) continue;
        
        double distanceA = distanceCorner(a.pos.x, cornerX, a.pos.y);
        bigNearCorner += std::pow(2, a.tier - bigTier) * distanceA * w.wBigNearCorner;

        for(size_t j = i + 1; j < size; j++){
            const Fruit& b  = fruits[j];
            if(!b.alive || !b.touched || a.id == b.id) continue;
            
            float range = (a.currentRadius + b.currentRadius + cfg::nearFruitMargin) * (a.currentRadius + b.currentRadius + cfg::nearFruitMargin);
            if((a.pos - b.pos).lengthSquared() > range) continue;
            double distanceB = distanceCorner(b.pos.x, cornerX, b.pos.y);
            if(distanceA < distanceB && a.tier < b.tier) inversions += (b.tier - a.tier) * w.wTierInversions;
            if(distanceB < distanceA && b.tier < a.tier) inversions += (a.tier - b.tier) * w.wTierInversions;
            if(std::abs(a.tier - b.tier) <= 1) mergeTierNear += w.wMergeTierNear;
        }
    }
    return mergeTierNear - inversions - bigNearCorner;
}

double Evaluator::distanceCorner(const double x, const double cornerX, const double y) const {
    return std::abs(x - cornerX) + cfg::floorY - y;
}

