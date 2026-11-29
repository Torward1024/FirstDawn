#pragma once
#include "DosPalette.h"
#include "scrp/Json.h"
#include <algorithm>
#include <stdexcept>

namespace firstdawn {
struct CreationStory {
    struct Caption {size_t page;std::string text;uint64_t start,end;};
    struct Cycle {int first,last,period;};
    std::vector<Caption> captions;
    std::vector<std::vector<Cycle>> cycles;
    std::vector<uint64_t> pageStarts;
    void load(const std::vector<std::vector<std::string>>& pages,const scrp::JsonValue& data) {
        captions.clear();cycles.clear();pageStarts.clear();
        const auto& timings=data["story_cues"];
        const auto& ranges=data["story_cycles"];
        if (!timings.isArray() || !ranges.isArray() || pages.size()>data["creation"].size())
            throw std::runtime_error("Invalid creation story bindings");
        uint64_t tick=0;
        for (size_t page=0;page<pages.size();++page) {
            pageStarts.push_back(tick);
            cycles.emplace_back();
            for (const auto& row:ranges.at(page).array) {
                const int a=row.at(0).asInt(),b=row.at(1).asInt(),rate=row.at(2).asInt();
                if (row.size()!=3 || a<0 || a>b || b>255 || rate<1 || rate>300)
                    throw std::runtime_error("Invalid creation palette cycle");
                cycles.back().push_back({a,b,300/rate});
            }
            for (const auto& text:pages[page]) {
                const int cue=timings.at(captions.size()+1).asInt(-1);
                const auto minimum=tick+(text.size()>19 ? 135 : 90);
                const auto end=cue>=0 && cue<32768 ? std::max(minimum,uint64_t(cue)) : minimum;
                captions.push_back({page,text,tick,end});tick=end;
            }
        }
    }
    const Caption* at(uint64_t ms) const {
        const auto tick=dosTimerTicks(ms);
        auto it=std::upper_bound(captions.begin(),captions.end(),tick,
            [](uint64_t t,const Caption& c){return t<c.end;});
        return it==captions.end() ? nullptr : &*it;
    }
    scrp::Palette palette(const scrp::Palette& original,size_t page,uint64_t ms) const {
        auto result=original;
        const auto clock=dosTimerTicks(ms);
        const auto elapsed=clock-std::min(clock,pageStarts.at(page));
        for (const auto& range:cycles.at(page))
            cycleDosPalette(result,range.first,range.last,range.period,elapsed);
        return result;
    }
};
}
