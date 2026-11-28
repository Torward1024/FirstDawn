#pragma once
#include <cstdint>
#include <vector>

namespace firstdawn::civ1 {
// PIT channel 2 reloads for the IBM driver's music and effects, one per fast timer interrupt.
std::vector<uint16_t> speakerPeriods(const std::vector<uint8_t>& driver,int command,int variation=-1);
}
