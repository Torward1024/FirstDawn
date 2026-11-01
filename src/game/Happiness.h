#pragma once
#include <algorithm>
#include <cstdint>
#include <utility>

namespace firstdawn {
enum class HappinessStage { Base, Luxury, Buildings, Military, Wonders };
struct CityMood {
    uint64_t happy=0,unhappy=0;
    std::pair<bool,uint64_t> balance() const {
        return happy>=unhappy ? std::make_pair(true,happy-unhappy) : std::make_pair(false,unhappy-happy);
    }
};
struct HappinessStep { CityMood mood;bool visible=false; };

// Native 0D07:6CE6 cancels pairs until the moods fit the non-specialists.
// Solve the loop directly so unlimited populations never cause unbounded work.
inline CityMood normalizeMood(CityMood mood,uint64_t population,uint64_t specialists) {
    mood.happy=std::min(mood.happy,population);mood.unhappy=std::min(mood.unhappy,population);
    const auto available=population-std::min(population,specialists);
    if (mood.happy<=available && mood.unhappy<=available-mood.happy) return mood;
    const auto balance=mood.balance();
    const auto common=balance.second<available ? (available-balance.second)/2 : 0;
    const auto larger=std::min(available,balance.second)+common;
    return balance.first ? CityMood{larger,common} : CityMood{common,larger};
}
}
