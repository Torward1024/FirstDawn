#pragma once
#include "Game.h"

namespace firstdawn {
enum class ReportPage {
    Closed, Cities, Military, Losses, Intelligence, Dossier, Attitude, Trade, Science,
    Wonders, TopCities, Score, WorldMap, Demographics, Spaceships, Power
};
const char* reportName(ReportPage page);
std::vector<size_t> reportCities(const Game&,bool domestic);
std::vector<size_t> leadingCities(const Game&,const std::vector<CityOutput>&);
const City* findKnownCity(const Game&,const std::string& prefix);
struct Demographic {
    int64_t value=0,leaderValue=0;
    int rank=1,leader=0;
};
std::array<Demographic,13> demographics(const Game&,const std::vector<CityOutput>&,const scrp::JsonValue&);
}
