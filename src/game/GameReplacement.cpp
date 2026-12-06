#include "Game.h"
#include <algorithm>
#include <stdexcept>

namespace firstdawn {
namespace {
using J=scrp::JsonValue;
J array() {J j;j.type=J::Type::Array;return j;}
J object() {J j;j.type=J::Type::Object;return j;}
J number(size_t n) {J j;j.type=J::Type::Number;j.number=double(n);return j;}
J text(const std::string& s) {J j;j.type=J::Type::String;j.str=s;return j;}
size_t bounded(const J& j,size_t maximum) {
    uint64_t n=0;
    if(j.type!=J::Type::Number || !scrp::Json::readUInt64(j,n) || n>maximum) throw std::runtime_error("Invalid saved replacement integer");
    return size_t(n);
}
}
void Game::writeReplacementState(J& root) const {
    if(!rules_.replacementSearch.enabled || !rules_.generation.native) return;
    auto sites=array();
    for(size_t i=0;i<replacementSites_.quality.size();++i) {
        auto cell=array();cell.array={number(size_t(replacementSites_.quality[i])),number(replacementSites_.region.at(i))};
        sites.array.push_back(std::move(cell));
    }
    auto cache=object(),counts=array();
    for(size_t n:replacementSites_.siteCounts) counts.array.push_back(number(n));
    cache.object.emplace_back("cells",std::move(sites));cache.object.emplace_back("site_counts",std::move(counts));
    if (!replacementSites_.dosRanks.empty()) {
        auto original=array();
        for (size_t i=0;i<replacementSites_.dosRanks.size();++i) {
            auto region=array();region.array={number(replacementSites_.dosRanks[i]),number(replacementSites_.regionAreas[i])};
            original.array.push_back(std::move(region));
        }
        cache.object.emplace_back("dos_regions",std::move(original));
        if (dosRegionPlans_) {
            auto owners=array();
            for (const auto& owner:*dosRegionPlans_) {
                auto regions=array();
                for (const auto& plan:owner) {
                    auto row=array();row.array={number(plan.posture),scrp::Json::uint64Value(plan.defense),
                        scrp::Json::uint64Value(plan.attack),scrp::Json::uint64Value(plan.cities)};
                    regions.array.push_back(std::move(row));
                }
                owners.array.push_back(std::move(regions));
            }
            cache.object.emplace_back("dos_plans",std::move(owners));
        }
    }
    root.object.emplace_back("replacement_sites",std::move(cache));
    if(replacements_.empty()) return;
    auto history=array();
    for(const auto& r:replacements_) {
        auto entry=object();entry.object={{"owner",number(r.owner)},{"captor",r.captor<0 ? J{} : number(r.captor)},
            {"x",number(r.x)},{"y",number(r.y)},{"turn",scrp::Json::uint64Value(r.turn)},
            {"previous",text(r.previous)},{"civilization",text(r.civilization)}};
        if(r.generation) entry.object.emplace_back("generation",scrp::Json::uint64Value(r.generation));
        history.array.push_back(std::move(entry));
    }
    root.object.emplace_back("replacements",std::move(history));
}
void Game::readReplacementState(const J& root) {
    replacementSites_={};replacements_.clear();dosRegionPlans_.reset();
    if(!rules_.replacementSearch.enabled || !rules_.generation.native) {
        if(root.contains("replacement_sites") || root.contains("replacements")) throw std::runtime_error("Unavailable saved replacement state");
        return;
    }
    if(!root.contains("replacement_sites")) {
        // Legacy saves have no pre-polar cache. Migrate once from their current map.
        std::vector<int> terrain;for(const auto& t:tiles_) terrain.push_back(t.terrain);
        replacementSites_=evaluateWorldSites(rules_,seed_,terrain);
    } else {
        const auto& cache=root["replacement_sites"];const auto& cells=cache["cells"];const auto& counts=cache["site_counts"];
        if(!cache.isObject() || cache.object.size()!=2u+cache.contains("dos_regions")+cache.contains("dos_plans") || !cells.isArray() || cells.size()!=tiles_.size() ||
           !counts.isArray() || counts.array.empty() || counts.size()>tiles_.size()) throw std::runtime_error("Invalid saved replacement site cache");
        for(const auto& n:counts.array) replacementSites_.siteCounts.push_back(bounded(n,tiles_.size()));
        const size_t regions=counts.size();
        const auto& s=rules_.generation.start;
        const size_t maxQuality=size_t(s.scoreMaximum/s.qualityDivisor+s.qualityBase);
        for(const auto& cell:cells.array) {
            if(!cell.isArray() || cell.size()!=2) throw std::runtime_error("Invalid saved replacement site");
            replacementSites_.quality.push_back(int(bounded(cell.at(0),maxQuality)));
            replacementSites_.region.push_back(bounded(cell.at(1),regions-1));
        }
        std::vector<size_t> area(regions,0);
        for(size_t i=0;i<tiles_.size();++i) {
            ++area[replacementSites_.region[i]];
        }
        const auto& original=cache["dos_regions"];
        if (cache.contains("dos_regions") && (!dosTribeFlags_ || !original.isArray() || original.size()!=regions || regions>32))
            throw std::runtime_error("Invalid saved DOS region table");
        for (size_t r=0;r<regions;++r) {
            if (!area[r]) throw std::runtime_error("Unused replacement region");
            if (cache.contains("dos_regions")) {
                const auto& pair=original.at(r);
                if (!pair.isArray() || pair.size()!=2) throw std::runtime_error("Invalid saved DOS region");
                replacementSites_.dosRanks.push_back(int(bounded(pair.at(0),15)));
                area[r]=bounded(pair.at(1),tiles_.size());
            } else if (replacementSites_.siteCounts[r]>area[r]) throw std::runtime_error("Invalid saved replacement region size");
        }
        if (cache.contains("dos_plans")) {
            const auto& owners=cache["dos_plans"];auto& plans=dosRegionPlans_.emplace();
            if (!cache.contains("dos_regions") || !owners.isArray() || owners.size()!=plans.size())
                throw std::runtime_error("Invalid saved DOS strategy roster");
            for (size_t slot=0;slot<plans.size();++slot) {
                const auto& rows=owners.at(slot);
                if (!rows.isArray() || rows.size()!=plans[slot].size()) throw std::runtime_error("Invalid saved DOS strategy regions");
                for (size_t r=0;r<rows.size();++r) {
                    const auto& row=rows.at(r);
                    if (!row.isArray() || row.size()!=4) throw std::runtime_error("Invalid saved DOS region assessment");
                    auto& plan=plans[slot][r];plan.posture=int(bounded(row.at(0),5));
                    if (plan.posture==3 || plan.posture==4) throw std::runtime_error("Invalid saved DOS posture");
                    auto force=[&](size_t index) {
                        uint64_t n=0;
                        if (!scrp::Json::readUInt64(row.at(index),n) || n>uint64_t(INT64_MAX)) throw std::runtime_error("Invalid saved DOS regional force");
                        return int64_t(n);
                    };
                    plan.defense=force(1);plan.attack=force(2);plan.cities=force(3);
                }
            }
        }
        replacementSites_.regionAreas=std::move(area);
        replacementSites_.indexNorthRow(rules_);
    }
    if(!root.contains("replacements")) return;
    const auto& history=root["replacements"];
    if(!history.isArray() || history.size()>participants_.size()+civilWars_.size()) throw std::runtime_error("Invalid saved replacements");
    std::set<std::pair<int,size_t>> owners;
    for(const auto& entry:history.array) {
        if(!entry.isObject() || entry.object.size()!=7u+entry.contains("generation")) throw std::runtime_error("Invalid saved replacement entry");
        CivilizationReplacement r;
        r.owner=int(bounded(entry["owner"],rules_.civilizations.size()-1));
        r.captor=entry.contains("captor") && entry["captor"].type==J::Type::Null ? -1 : int(bounded(entry["captor"],rules_.civilizations.size()-1));
        r.x=int(bounded(entry["x"],size_t(rules_.width-1)));r.y=int(bounded(entry["y"],size_t(rules_.height-1)));
        r.previous=entry["previous"].asString();r.civilization=entry["civilization"].asString();
        const auto* player=participant(r.owner);
        if(entry.contains("generation")) r.generation=bounded(entry["generation"],generation(r.owner));
        const auto* start=succession(r.owner,r.generation);
        const auto* end=succession(r.owner,r.generation+1);
        if(!r.owner || !player || (r.captor<0 ? !rules_.civilizationLifecycle.nonMilitaryLoss : !participant(r.captor)) || r.owner==r.captor || !owners.emplace(r.owner,r.generation).second ||
           !scrp::Json::readUInt64(entry["turn"],r.turn) || !r.turn || r.turn>turn_ ||
           permanentRivalLoss(rules_.rivalElimination,r.turn,difficulty_,false,false,false) ||
           (!replacements_.empty() && r.turn<replacements_.back().turn) ||
           !withinGeneration(r.owner,r.generation,r.turn) || (start && start->civilization!=r.previous) ||
           r.civilization!=(end ? end->previous : player->civilization) || r.previous==r.civilization ||
           rules_.competition.slot(r.previous)!=player->slot || (!end && (player->x!=r.x || player->y!=r.y)) ||
           (r.generation && replacementVariantUsed(r.owner,r.generation,r.previous)))
            throw std::runtime_error("Inconsistent saved replacement identity");
        replacements_.push_back(std::move(r));
    }
}
}
