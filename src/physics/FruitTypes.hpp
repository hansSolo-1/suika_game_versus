#pragma once

#include <cstdint>
#include <array>

struct FruitType
{
    const char* name;
    float radius;
    int points;
    std::uint8_t r, g, b;
};

inline constexpr int numTiers = 11;

inline constexpr std::array<FruitType, numTiers> fruitTypes = {{
    {"Cereza", 13.7f, 1, 180,   0,  40},
    {"Frutilla", 17.f, 3, 255,  90, 110},
    {"Uvas", 28.1f, 6, 140,  70, 200},
    {"Mandarina", 30.7f, 10, 255, 180,  40},
    {"Narnaja", 39.1f, 15, 255, 115,  20},
    {"Manzana", 50.4f, 21, 230,  30,  30},
    {"Pera", 58.5f, 28, 190, 210,  70},
    {"Durazno", 69.9f, 36, 255, 185, 185},
    {"piña", 80.3f, 45, 245, 205,  40},
    {"Melon", 98.9f, 55, 160, 220, 120},
    {"Sandia", 120.f, 66,  30, 130,  40},
}};
