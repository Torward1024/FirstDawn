#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace firstdawn::civ1 {
struct DosSaveHeader {
    int turn=0, human=0, seed=0, year=0, difficulty=0, alive=0, research=-1;
    std::string leader, tribe;
};
constexpr size_t dosSaveBytes=0x93e0;
std::string dosName(const uint8_t* bytes,size_t size);
DosSaveHeader dosSaveHeader(const std::vector<uint8_t>& state);
std::string dosSlotFile(int slot,const char* extension);
bool readDosSlot(int slot,std::vector<uint8_t>& state,std::vector<uint8_t>& map,std::string& error);
}
