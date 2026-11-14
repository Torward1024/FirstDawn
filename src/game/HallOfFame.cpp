#include "HallOfFame.h"
#include "scrp/Utf8.h"
#include "scrp/Vfs.h"
#include <algorithm>
#include <iomanip>
#include <random>
#include <sstream>
#include <stdexcept>

namespace firstdawn {
namespace fs=std::filesystem;
namespace {
using J=scrp::JsonValue;
constexpr char originalFile[]="FAME.DTA";
J stringField(const std::string& text) { J j;j.type=J::Type::String;j.str=text;return j; }
uint64_t counter(const J& value) {
    uint64_t out;
    if (!scrp::Json::readUInt64(value,out)) throw std::runtime_error("Invalid Hall of Fame number");
    return out;
}
bool validText(const std::string& text) {
    return !text.empty() && scrp::Utf8::valid(text) &&
        std::none_of(text.begin(),text.end(),[](unsigned char c){return c<32 || c==127;});
}
// Original records contain fixed-width, zero-terminated DOS names.
std::string dosName(const uint8_t* bytes,size_t size) {
    static constexpr uint16_t high[]={
        0x00c7,0x00fc,0x00e9,0x00e2,0x00e4,0x00e0,0x00e5,0x00e7,0x00ea,0x00eb,0x00e8,0x00ef,0x00ee,0x00ec,0x00c4,0x00c5,
        0x00c9,0x00e6,0x00c6,0x00f4,0x00f6,0x00f2,0x00fb,0x00f9,0x00ff,0x00d6,0x00dc,0x00a2,0x00a3,0x00a5,0x20a7,0x0192,
        0x00e1,0x00ed,0x00f3,0x00fa,0x00f1,0x00d1,0x00aa,0x00ba,0x00bf,0x2310,0x00ac,0x00bd,0x00bc,0x00a1,0x00ab,0x00bb,
        0x2591,0x2592,0x2593,0x2502,0x2524,0x2561,0x2562,0x2556,0x2555,0x2563,0x2551,0x2557,0x255d,0x255c,0x255b,0x2510,
        0x2514,0x2534,0x252c,0x251c,0x2500,0x253c,0x255e,0x255f,0x255a,0x2554,0x2569,0x2566,0x2560,0x2550,0x256c,0x2567,
        0x2568,0x2564,0x2565,0x2559,0x2558,0x2552,0x2553,0x256b,0x256a,0x2518,0x250c,0x2588,0x2584,0x258c,0x2590,0x2580,
        0x03b1,0x00df,0x0393,0x03c0,0x03a3,0x03c3,0x00b5,0x03c4,0x03a6,0x0398,0x03a9,0x03b4,0x221e,0x03c6,0x03b5,0x2229,
        0x2261,0x00b1,0x2265,0x2264,0x2320,0x2321,0x00f7,0x2248,0x00b0,0x2219,0x00b7,0x221a,0x207f,0x00b2,0x25a0,0x00a0
    };
    std::string out;
    for (size_t i=0;i<size && bytes[i];++i) {
        unsigned c=bytes[i];
        if (c<128) out+=char(c);
        else {
            c=high[c-128];
            if (c>=2048) {out+=char(0xe0|(c>>12));out+=char(0x80|((c>>6)&63));}
            else out+=char(0xc0|(c>>6));
            out+=char(0x80|(c&63));
        }
    }
    return out;
}
void validate(const FameEntry& e) {
    if (e.difficulty<0 || e.difficulty>4 || !e.year || !validText(e.leader) || !validText(e.people))
        throw std::runtime_error("Invalid Hall of Fame entry");
}
J encode(const FameEntry& e) {
    validate(e);
    J j;j.type=J::Type::Object;
    j.object={{"leader",stringField(e.leader)},{"people",stringField(e.people)},
              {"score",scrp::Json::uint64Value(e.score)},{"rating",scrp::Json::uint64Value(e.rating)},
              {"difficulty",scrp::Json::uint64Value(e.difficulty)},{"year",stringField(std::to_string(e.year))},
              {"population",e.population ? scrp::Json::uint64Value(*e.population) : J{}}};
    return j;
}
FameEntry decode(const J& j) {
    if (!j.isObject() || !j.contains("population")) throw std::runtime_error("Invalid Hall of Fame fields");
    FameEntry e;
    e.leader=j["leader"].asString();e.people=j["people"].asString();
    e.score=counter(j["score"]);e.rating=counter(j["rating"]);
    const auto level=counter(j["difficulty"]);
    if (level>4) throw std::runtime_error("Invalid Hall of Fame difficulty");
    e.difficulty=int(level);
    const auto year=j["year"].asString();
    size_t end=0;e.year=std::stoll(year,&end);
    if (end!=year.size() || std::to_string(e.year)!=year) throw std::runtime_error("Invalid Hall of Fame year");
    if (!j["population"].isNull()) e.population=counter(j["population"]);
    validate(e);return e;
}
// Two limbs preserve the original ordering for extended 64-bit scores.
std::pair<uint64_t,uint64_t> weight(uint64_t score,unsigned factor) {
    const auto low=uint64_t(uint32_t(score))*factor;
    const auto high=(score>>32)*factor+(low>>32);
    return {high>>32,(high<<32)|uint32_t(low)};
}
std::string placeName(uint64_t sequence) {
    std::ostringstream name;name<<std::setfill('0')<<std::setw(20)<<sequence;return name.str();
}
void placeEntry(FameTable& rows,size_t slot,const FameEntry& entry) {
    std::move_backward(rows.begin()+slot,rows.end()-1,rows.end());
    rows[slot]=entry;
}
bool recordName(const std::string& name) {
    return name.size()==20 && std::all_of(name.begin(),name.end(),[](char c){return c>='0' && c<='9';});
}
FameTable originalTable() {
    if (!scrp::Vfs::exists(originalFile)) return {};
    std::vector<uint8_t> bytes;
    if (!scrp::Vfs::read(originalFile,bytes)) throw std::runtime_error("Could not read original Hall of Fame");
    return readDosFame(bytes);
}
J encodeTable(const FameTable& rows) {
    J rowsJson;rowsJson.type=J::Type::Array;
    for (const auto& row:rows) rowsJson.array.push_back(row ? encode(*row) : J{});
    return rowsJson;
}
FameTable decodeTable(const J& j) {
    FameTable table;
    if (!j.isArray() || j.size()!=table.size()) throw std::runtime_error("Invalid initial Hall of Fame");
    for (size_t i=0;i<table.size();++i) if (!j.at(i).isNull()) table[i]=decode(j.at(i));
    return table;
}
}

FameRules::FameRules(const J& config) {
    const auto& w=config["difficulty_weights"];const auto& levels=config["minimum_ratings"];
    if (!w.isArray() || w.size()!=weights.size() || !levels.isArray() || levels.size()!=minimumRating.size())
        throw std::runtime_error("Invalid Hall of Fame rules");
    for (size_t i=0;i<weights.size();++i) {
        const auto n=counter(w.at(i));if (!n || n>UINT32_MAX) throw std::runtime_error("Invalid Hall of Fame weight");
        weights[i]=unsigned(n);
    }
    for (size_t i=0;i<minimumRating.size();++i) {
        const auto n=counter(levels.at(i));
        if (!n || n>UINT32_MAX || (i && n<minimumRating[i-1])) throw std::runtime_error("Invalid historical rating threshold");
        minimumRating[i]=unsigned(n);
    }
}
int FameRules::historicalRank(uint64_t score,uint64_t rating,int zeroScoreRank) const {
    if (!score) return std::clamp(zeroScoreRank,-1,int(minimumRating.size())-1);
    return int(std::upper_bound(minimumRating.begin(),minimumRating.end(),rating)-minimumRating.begin())-1;
}
size_t insertFame(FameTable& table,const FameEntry& entry,const FameRules& rules) {
    validate(entry);
    const auto value=weight(entry.score,rules.weights[size_t(entry.difficulty)]);
    size_t slot=0;
    while (slot+1<table.size() && table[slot] && weight(table[slot]->score,rules.weights[size_t(table[slot]->difficulty)])>=value) ++slot;
    placeEntry(table,slot,entry);return slot;
}
FameTable readDosFame(const std::vector<uint8_t>& bytes) {
    FameTable table;
    if (bytes.size()!=46*table.size()) throw std::runtime_error("Invalid FAME.DTA size");
    for (size_t i=0;i<table.size();++i) {
        const auto* p=bytes.data()+46*i;
        auto word=[p](int pos){const int v=p[pos]+256*p[pos+1];return v>=32768 ? v-65536 : v;};
        const int score=word(0);
        if (score<0) continue;
        FameEntry e;e.score=uint64_t(score);e.difficulty=word(2);e.year=word(6);
        e.leader=dosName(p+14,16);e.people=dosName(p+30,16);
        // Uninitialized and zero-score rows both appear blank on the DOS screen.
        if (!score && (!e.year || e.leader.empty() || e.people.empty())) continue;
        validate(e);
        e.rating=e.score*uint64_t(e.difficulty+1)/50;
        const int population=word(12);
        if (population>=0) e.population=uint64_t(population)*10000;
        table[i]=std::move(e);
    }
    return table;
}
std::array<size_t,5> visibleFameRows(std::optional<size_t> inserted) {
    return {0,1,2,3,inserted==5 ? size_t(5) : size_t(4)};
}
std::optional<FameEntry> campaignFame(const Game& game) {
    if (game.continuedAfterYearLimit() || !game.rules().civilizationScore.enabled) return {};
    const auto points=game.finalScore();if (!points) return {};
    FameEntry e;e.leader=game.leader();
    e.people=game.rules().civilizations.at(size_t(game.rules().civilization(game.civilization()))).name;
    e.score=*points;e.difficulty=game.difficulty();e.year=game.year();
    e.population=game.population().inhabitants;
    e.rating=civilizationRating(*points,e.difficulty,game.rules().civilizationScore);
    return e;
}
std::string newFameId() {
    std::random_device source;std::uniform_int_distribution<uint32_t> draw;
    std::ostringstream id;id<<std::hex<<std::setfill('0');
    for(int i=0;i<4;++i) id<<std::setw(8)<<draw(source);
    return id.str();
}
bool validFameId(const std::string& id) {
    return id.size()==32 && std::all_of(id.begin(),id.end(),[](char c){return (c>='0' && c<='9') || (c>='a' && c<='f');});
}
HallOfFame::HallOfFame(const scrp::SaveStore& saves,const FameRules& rules)
    : directory_(fs::u8path(saves.dir())/"hall-of-fame"),rules_(rules) {}
void HallOfFame::load() {
    FameTable rows;std::set<std::string> seen;
    uint64_t last=0;
    if (fs::exists(directory_)) for (const auto& file:fs::directory_iterator(directory_)) {
        const auto name=file.path().filename().u8string();
        if (recordName(name)) last=std::max<uint64_t>(last,std::stoull(name));
    }
    if (!last) rows=originalTable();
    for (uint64_t i=0;i<last;++i) {
        scrp::SaveStore store((directory_/placeName(i+1)).u8string());
        J j;std::string error;
        if (!store.read("result.json",j,&error) || counter(j["version"])!=1 || j["clear"].type!=J::Type::Bool ||
            j.contains("initial")!=(i==0))
            throw std::runtime_error("Invalid Hall of Fame history");
        const auto id=j["campaign"].asString();
        if (!validFameId(id) || (!seen.insert(id).second && !j["clear"].boolean)) throw std::runtime_error("Invalid Hall of Fame campaign");
        if (!i) rows=decodeTable(j["initial"]);
        if (j["clear"].boolean) rows={};
        const auto slot=counter(j["slot"]);const auto entry=decode(j["entry"]);
        if (slot>=rows.size() || (j["clear"].boolean && slot)) throw std::runtime_error("Invalid Hall of Fame position");
        placeEntry(rows,size_t(slot),entry);
    }
    table_=std::move(rows);recorded_=std::move(seen);sequence_=last;
}
std::optional<size_t> HallOfFame::record(const std::string& campaign,const FameEntry& entry,bool clear) {
    if (!validFameId(campaign)) throw std::runtime_error("Invalid Hall of Fame campaign");
    fs::create_directories(directory_);
    for (;;) {
        load();
        if (recorded_.count(campaign) && !clear) return {};
        auto next=clear ? FameTable{} : table_;
        const auto slot=insertFame(next,entry,rules_);
        J j;j.type=J::Type::Object;
        j.object={{"version",scrp::Json::uint64Value(1)},{"campaign",stringField(campaign)},{"entry",encode(entry)},
                  {"slot",scrp::Json::uint64Value(slot)},{"clear",J{}}};
        j.object.back().second.type=J::Type::Bool;j.object.back().second.boolean=clear;
        if (!sequence_) j.object.emplace_back("initial",encodeTable(table_));
        std::string contents;
        if (!scrp::Json::stringify(j,contents)) throw std::runtime_error("Could not encode Hall of Fame");
        const auto target=directory_/placeName(sequence_+1), temporary=directory_/("pending-"+newFameId());
        scrp::SaveStore store(temporary.u8string());
        if (!store.writeAtomic("result.json",contents)) throw std::runtime_error("Could not write Hall of Fame");
        // A complete, nonempty directory cannot replace another nonempty directory.
        // Concurrent finishers retry in commit order; an interruption leaves only
        // an ignored pending directory and the last fully published standings.
        std::error_code ec;fs::rename(temporary,target,ec);
        if (!ec) {table_=std::move(next);recorded_.insert(campaign);++sequence_;return slot;}
        std::error_code cleanup;fs::remove(temporary/"result.json",cleanup);fs::remove(temporary,cleanup);
        if (!fs::exists(target/"result.json")) throw std::runtime_error("Could not publish Hall of Fame record: "+ec.message());
    }
}
} // namespace firstdawn
