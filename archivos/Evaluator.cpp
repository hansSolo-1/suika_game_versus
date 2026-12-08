#include "ai/Evaluator.hpp"
#include "core/Config.hpp"

int fruitCount(const std::vector<Fruit>& fruits)
{
    int n = 0;

    for (const Fruit& f : fruits)
        if (f.alive)
            ++n;
    return n;
}

double heightPenalty(const std::vector<Fruit>& fruits)
{
    const double rango = 150.0;      // por debajo de esta distancia a la línea, empieza a penalizar
    double tope = cfg::floorY;       // si no hay frutas, el "tope" es el suelo
    double falta;
    double penalizacion;

    for (const Fruit& f : fruits)
    {
        if (!f.alive)
            continue;
            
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

double roughness(const std::vector<Fruit>& fruits)
{
    const int columnas = 10;
    const double ancho = (cfg::rightWall - cfg::leftWall) / columnas;   // 40 unidades

    double alturas[columnas] = {};          // todas empiezan en 0 (columna vacía)

    for (const Fruit& f : fruits)
    {
        if (!f.alive) continue;

        double altura = cfg::floorY - (f.pos.y - f.currentRadius);   // altura del borde superior
        double izq = f.pos.x - f.currentRadius;                       // borde izquierdo de la fruta
        double der = f.pos.x + f.currentRadius;                       // borde derecho

        // TODO 1: recorre las columnas c = 0 .. columnas-1
        //   - calcula el rango de la columna: [cfg::leftWall + c*ancho, cfg::leftWall + (c+1)*ancho]
        //   - si la fruta se superpone con ese rango (der > inicio  Y  izq < fin),
        //     y su altura es mayor que alturas[c], actualiza alturas[c]
    }

    // TODO 2: suma |alturas[c] - alturas[c+1]| para c = 0 .. columnas-2 y devuélvelo
}