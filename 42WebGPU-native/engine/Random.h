#pragma once
#include <cstdint>
#include <random>

class Random {
public:

    static void Seed(uint32_t seedValue);

    static float Range(float min, float max);   // [min, max)
    static float Value();                       // [0.0f, 1.0f)

    static int Range(int min, int max);         // [min, max] 

    static bool Chance(float probability = 0.5f);
    static float Sign();

    static std::mt19937& Engine();

private:
    static thread_local std::mt19937 s_Engine;
};