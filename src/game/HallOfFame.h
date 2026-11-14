#pragma once
#include "Game.h"
#include <array>
#include <filesystem>
#include <set>

namespace firstdawn {
struct FameRules {
    std::array<unsigned,5> weights{};
    std::array<unsigned,20> minimumRating{};
    explicit FameRules(const scrp::JsonValue& config);
    int historicalRank(uint64_t score,uint64_t rating,int zeroScoreRank=-1) const;
};

struct FameEntry {
    std::string leader,people;
    uint64_t score=0,rating=0;
    std::optional<uint64_t> population;
    int64_t year=0;
    int difficulty=0;
};
using FameTable=std::array<std::optional<FameEntry>,6>;
size_t insertFame(FameTable& table,const FameEntry& entry,const FameRules& rules);
std::array<size_t,5> visibleFameRows(std::optional<size_t> inserted);
FameTable readDosFame(const std::vector<uint8_t>& bytes);
std::optional<FameEntry> campaignFame(const Game& game);
std::string newFameId();
bool validFameId(const std::string& id);

class HallOfFame {
public:
    HallOfFame(const scrp::SaveStore& saves,const FameRules& rules);
    void load();
    // Returns the new slot, or no slot if this campaign was already recorded.
    std::optional<size_t> record(const std::string& campaign,const FameEntry& entry,bool clear=false);
    const FameTable& entries() const { return table_; }
    bool contains(const std::string& campaign) const { return recorded_.count(campaign)!=0; }
private:
    std::filesystem::path directory_;
    FameRules rules_;
    FameTable table_{};
    std::set<std::string> recorded_;
    uint64_t sequence_=0;
};
}
