#include "DosSave.h"
#include "scrp/Vfs.h"
#include <stdexcept>

namespace firstdawn::civ1 {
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
DosSaveHeader dosSaveHeader(const std::vector<uint8_t>& state) {
    if (state.size()!=dosSaveBytes) throw std::runtime_error("Unsupported DOS save length");
    auto word=[&](int at) {return int(state[at]) + 256*int(state[at+1]);};
    auto signedWord=[&](int at) {const int v=word(at);return v<32768 ? v : v-65536;};
    DosSaveHeader h;
    h.turn=word(0);h.human=word(2);h.seed=word(6);h.year=signedWord(8);
    h.difficulty=word(10);h.alive=word(12);h.research=signedWord(14);
    if (h.human<1 || h.human>7 || word(4)!=(1<<h.human) || !(h.alive&(1<<h.human)) ||
        h.alive>255 || h.difficulty>4 || h.research<-1 || h.research>71)
        throw std::runtime_error("Invalid DOS campaign header");
    auto name=[&](size_t at,size_t size) {
        auto value=dosName(state.data()+at,size);
        while (!value.empty() && value.back()==' ') value.pop_back();
        if (value.empty() || value.find_first_of("\r\n\t")!=std::string::npos)
            throw std::runtime_error("Invalid DOS campaign name");
        return value;
    };
    h.leader=name(16+14*h.human,14);h.tribe=name(128+12*h.human,12);
    return h;
}

std::string dosSlotFile(int slot,const char* extension) {
    if (slot<0 || slot>9) throw std::out_of_range("Invalid DOS save slot");
    return "CIVIL"+std::to_string(slot)+extension;
}

bool readDosSlot(int slot,std::vector<uint8_t>& state,std::vector<uint8_t>& map,std::string& error) {
    auto read=[&](const char* ext,std::vector<uint8_t>& bytes) {
        const auto file=dosSlotFile(slot,ext);
        if (scrp::Vfs::read(file,bytes)) return true;
        error="Missing DOS save file: "+file;return false;
    };
    return read(".SVE",state) && read(".MAP",map);
}
}
