#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace firstdawn {
enum class PanoramaLayer { Road, House, Building };
struct PanoramaTile {
    PanoramaLayer layer;
    int x, y, style, era = 0;
};
struct PanoramaTown {
    std::string name;
    uint64_t population = 1, discoveries = 0, slot = 0;
    std::array<bool,24> improvements{};
    std::array<bool,22> wonders{};
};
std::vector<PanoramaTile> arrangePanorama(const PanoramaTown& town);
bool horizonWonder(int index);
// Next screen address visited by the DOS VGA page transition.
inline unsigned nextPanoramaPixel(uint16_t& state) {
    do {state=uint16_t((state>>1)^((state&1) ? 0xb400 : 0));} while (state>64000);
    return unsigned(state)-1;
}
}
