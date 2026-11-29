#pragma once
#include "scrp/IndexedImage.h"
#include <algorithm>
#include <cstdint>

namespace firstdawn {
inline constexpr uint64_t dosTimerTicks(uint64_t ms) {
    return ms*1193182/(1000ULL*0x4dae);
}

// The VGA resident driver stores the delay in a byte and cycles at most sixteen entries.
inline void cycleDosPalette(scrp::Palette& palette,int first,int last,int delay,uint64_t tick) {
    const int period=delay&255;
    if (first<0 || last>=256 || last<=first || delay<=0 || !period) return;
    const int count=std::min(16,last-first+1);
    auto end=palette.begin()+first+count;
    const auto shift=int(tick/uint64_t(period)%uint64_t(count));
    std::rotate(palette.begin()+first,end-shift,end);
}
}
