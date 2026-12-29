#include "Random.h"

thread_local std::mt19937 Random::s_Engine{ std::random_device{}() };

void Random::Seed(uint32_t seedValue) {
    s_Engine.seed(seedValue);
}

float Random::Range(float min, float max) {
    if (min > max) {
        std::swap(min, max);
    }
    std::uniform_real_distribution<float> dist(min, max);
    return dist(s_Engine);
}

float Random::Value() {
    return Range(0.0f, 1.0f);
}

int Random::Range(int min, int max) {
    if (min > max) {
        std::swap(min, max);
    }
    std::uniform_int_distribution<int> dist(min, max);
    return dist(s_Engine);
}

bool Random::Chance(float probability) {
    std::bernoulli_distribution dist(std::clamp(probability, 0.0f, 1.0f));
    return dist(s_Engine);
}

float Random::Sign() {
    return Chance(0.5f) ? 1.0f : -1.0f;
}

std::mt19937& Random::Engine() {
    return s_Engine;
}