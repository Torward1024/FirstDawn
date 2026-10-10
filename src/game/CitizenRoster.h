#pragma once
#include <algorithm>
#include <cstdint>

namespace firstdawn {
// A bounded viewport into population counters; never allocate one object per citizen.
struct CitizenRoster {
    uint64_t first = 0;
    unsigned slots = 1;
    void clamp(uint64_t population) {
        const uint64_t last=population ? ((population-1)/slots)*slots : 0;
        first=std::min(first,last);
    }
    void page(int direction,uint64_t population) {
        clamp(population);
        if (direction<0) first=first>=slots ? first-slots : 0;
        else if (population && population-1-first>=slots) first+=slots;
    }
    unsigned visible(uint64_t population) const { return unsigned(std::min<uint64_t>(slots,population>first ? population-first : 0)); }
};
} // namespace firstdawn
