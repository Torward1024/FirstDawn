#pragma once
#include "scrp/Json.h"
#include "scrp/Localization.h"
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace firstdawn {
class Game;
struct Rules;
enum class HistoryKind { Existing, Found, Capture, Destroy, Transfer, War, Peace, Discovery,
                         FirstUnit, Government, Wonder, Census, Standings, Elimination };
struct HistoryEvent {
    HistoryEvent(HistoryKind type,uint64_t when):kind(type),turn(when) {}
    HistoryKind kind;
    uint64_t turn;
    // Historical identity and native colour slot survive replacement of a civilization.
    std::string nation, detail;
    int slot=0, x=-1, y=-1;
    uint64_t cities=0;
    std::optional<uint64_t> population;
    std::vector<std::string> standings;
    bool changesMap() const;
    bool visible() const;
};
struct CampaignHistory {
    uint64_t start=0;
    bool partial=false;
    size_t dosEntries=0; // Original files may contain older dates later in the log.
    std::vector<HistoryEvent> events;
};

struct ReplayStyle {
    explicit ReplayStyle(const scrp::JsonValue& config);
    std::vector<int> colors;
    std::vector<std::string> wondersWithArticle;
    int quickMs,completeMs,radius,ocean,land,city,whiteCity;
    bool menuAccess;
    std::vector<std::pair<int,int>> calendar;
    int initialYear;
    std::string date(uint64_t turn,const scrp::Localization& locale,bool compact=false) const;
};

class ReplayMap {
public:
    ReplayMap(const Game& game,const ReplayStyle& style,const std::vector<size_t>& originalRegions={});
    void apply(const HistoryEvent& event);
    const std::vector<uint8_t>& pixels() const {return pixels_;}
private:
    struct Site {int x,y,slot;};
    int width_,height_;
    const ReplayStyle& style_;
    std::vector<size_t> regions_;
    std::vector<uint8_t> pixels_;
    std::vector<bool> land_;
    std::vector<Site> sites_;
};
std::string replayLine(const HistoryEvent&,const ReplayStyle&,const Game&,const scrp::Localization&);
std::string replayReport(const Game&,const ReplayStyle&,const scrp::Localization&);
}
