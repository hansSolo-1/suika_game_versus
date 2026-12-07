#include <iostream>
#include "ai/Evaluator.hpp"

static int fallos = 0;
#define CHECK(cond) do { if (!(cond)) { std::cout << "FALLO linea " << __LINE__ << ": " #cond "\n"; ++fallos; } } while (0)

static Fruit crear(int tier, float x, float y, float r)
{
    Fruit f;

    f.tier = tier;
    f.pos.x = x;
    f.pos.y = y;
    f.currentRadius = r;

    return f;
}

int main()
{
    std::vector<Fruit> vacio;
    
    CHECK(fruitCount(vacio) == 0);
    CHECK(heightPenalty(vacio) == 0.0);

    Fruit muerta = crear(0, 100.f, 500.f, 10.f);
    muerta.alive = false;
    CHECK(fruitCount({muerta}) == 0);                                          // las muertas no cuentan
    CHECK(fruitCount({crear(0, 100.f, 500.f, 10.f), crear(1, 200.f, 500.f, 15.f)}) == 2);

    double abajo  = heightPenalty({crear(0, 200.f, 500.f, 20.f)});   // lejos de la línea
    double medio  = heightPenalty({crear(0, 200.f, 100.f, 20.f)});   // cerca
    double casi   = heightPenalty({crear(0, 200.f,  80.f, 20.f)});   // casi tocando
    CHECK(abajo == 0.0);
    CHECK(medio > abajo);
    CHECK(casi > medio);                                              // más cerca = peor

    if (fallos == 0) { std::cout << "Todas las pruebas pasaron\n"; return 0; }
    return 1;
}