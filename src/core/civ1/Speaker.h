#pragma once
#include <cstdint>
#include <vector>

namespace firstdawn::civ1 {
// PIT channel 2 reloads for the IBM driver's combat commands, one per fast timer interrupt.
std::vector<uint16_t> combatSpeakerPeriods(const std::vector<uint8_t>& driver,int command);
}
