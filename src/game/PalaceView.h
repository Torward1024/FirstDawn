#pragma once
#include "scrp/Json.h"
#include <array>
#include <string>

namespace firstdawn {
struct EndgameInk;
class Game;
using PalaceSections=std::array<int,12>;
void drawPalace(const PalaceSections& heights,const PalaceSections& styles,const scrp::JsonValue& art,const EndgameInk& ink);
void drawPalaceStyles(const Game& game,int section,const std::string& heading,const scrp::JsonValue& art,const EndgameInk& ink);
}
