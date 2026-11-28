#include "Speaker.h"
#include <stdexcept>

namespace firstdawn::civ1 {
std::vector<uint16_t> combatSpeakerPeriods(const std::vector<uint8_t>& file,int command) {
    auto byte=[&](size_t p) {return file.at(p);};
    auto word=[&](size_t p) {return uint16_t(byte(p)|(uint16_t(byte(p+1))<<8));};
    if (word(0)!=0x5a4d || command<0 || command>44) throw std::runtime_error("Invalid IBM sound driver or command");
    const size_t header=16u*word(8),code=header+16u*word(header+40),data=header+16u*word(header+42);
    const size_t dispatch=code+word(header+52);
    if (word(header+46)!=100 || word(header+48)<5 || byte(dispatch+21)!=0x2e ||
        byte(dispatch+22)!=0xff || byte(dispatch+23)!=0x97) throw std::runtime_error("Unknown IBM sound dispatcher");
    const size_t entry=code+word(code+word(dispatch+24)+2u*unsigned(command));
    if (word(entry)!=0x1e8d || byte(entry+4)!=0xe9) throw std::runtime_error("Unsupported IBM sound command");
    const int decoder=int(entry+7-code)+int16_t(word(entry+5));
    const bool compact=decoder==0x4bb;
    if (!compact && decoder!=0x423) throw std::runtime_error("Unsupported IBM sound sequence");
    size_t cursor=data+word(entry+2);
    uint16_t base=0,mask=0,slope=0,noise=0;
    int remaining=0,modulation=0;
    uint16_t centre=0;
    auto note=[&]() {
        if (!word(cursor)) return false;
        remaining=compact ? byte(cursor+1) : word(cursor+2);
        if (remaining<=0) throw std::runtime_error("Empty IBM sound note");
        if (compact) {
            base=word(cursor+2);mask=base ? 1 : 0;slope=0;
            const auto priority=byte(cursor);
            if (priority>=101 && priority<126) slope=word(code+0x4a5+2u*(priority-101));
            cursor+=4;
        } else {
            mask=word(cursor+4);base=mask ? word(cursor+6) : 0;slope=mask ? word(cursor+8) : 0;
            cursor+=mask ? 10 : 6;
        }
        noise=0;modulation=0;centre=base;return true;
    };
    auto nextNoise=[&]() {
        const uint16_t value=uint16_t(noise+0x9248);
        noise=uint16_t((value>>3)|(value<<13));
        return uint16_t(base+(noise&mask));
    };
    std::vector<uint16_t> periods;
    if (!note()) return periods;
    for (int tick=0;tick<3600;++tick) {
        if (!--remaining) {
            if (!note()) {periods.push_back(0);return periods;}
        } else if (mask) {
            if (remaining==1 && !word(cursor)) {base=mask=UINT16_MAX;slope=0;noise=0;}
            if ((slope&0xf000)==0x8000) {
                const int radius=slope&255,step=(slope>>8)&15;
                if (!modulation || int16_t(base)<int16_t(centre-radius)) modulation=1;
                else if (int16_t(base)>int16_t(centre+radius)) modulation=-1;
                base=uint16_t(base+step*modulation);
            } else base=uint16_t(base+slope);
            nextNoise();
        }
        for (int fast=0;fast<5;++fast) periods.push_back(mask ? nextNoise() : 0);
    }
    throw std::runtime_error("IBM sound sequence exceeds the timer limit");
}
}
