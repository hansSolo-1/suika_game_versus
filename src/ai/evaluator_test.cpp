#include <iostream>
#include "ai/Evaluator.hpp"

int main()
{
    std::vector<Fruit> vacio;
    float s = evaluate(vacio);

    std::cout << "tablero vacio -> " << s << "\n";
    
    return 0;
}