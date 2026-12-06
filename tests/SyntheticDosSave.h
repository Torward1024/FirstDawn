#pragma once
#include "SyntheticPic.h"
#include "core/civ1/DosSave.h"
#include <algorithm>
#include <string>

namespace firstdawn::test::dos {
using Bytes=std::vector<uint8_t>;
inline void setWord(Bytes& b,int at,int value) {b.at(at)=uint8_t(value);b.at(at+1)=uint8_t(unsigned(value)>>8);}
inline void setName(Bytes& b,size_t at,const std::string& name) {std::copy(name.begin(),name.end(),b.begin()+at);}
inline Bytes state() {
    Bytes b(civ1::dosSaveBytes);
    std::fill_n(b.begin()+0x6660,128,uint8_t(255));
    setWord(b,0,1);setWord(b,2,2);setWord(b,4,4);setWord(b,6,99);setWord(b,8,-3980);
    setWord(b,10,2);setWord(b,12,6);setWord(b,14,-1);
    setName(b,16+28,"Tester");setName(b,128+24,"Babylonians");setName(b,0x6970,"Fixture");
    for (int slot=0;slot<8;++slot) {
        setWord(b,0x778+2*slot,slot==1 || slot==2 ? slot : -1);
        setWord(b,0x538+slot*2,1);setWord(b,0x4d8+slot*2,1);
        setWord(b,0x738+slot*2,3);setWord(b,0x8bb0+slot*2,5);setWord(b,0x758+2*slot,-1);
    }
    for (int i=0;i<128;++i) b[0x1508+28*i+6]=255;
    for (int i=0;i<1024;++i) b[0x26c0+12*i+3]=255;
    for (int i=0;i<22;++i) setWord(b,0x8672+2*i,-1);
    for (int i:{0,1,2,6,7,8}) setWord(b,0x9188+2*i,-1);
    setWord(b,0x93bc,2);setWord(b,0x138+2*2,105);
    setWord(b,0x0a88+2,234);setWord(b,0x0b88+2,17);
    const int c=0x1508+28*6;
    b[c]=1;b[c+4]=8;b[c+5]=9;b[c+6]=4;b[c+7]=1;b[c+8]=1;b[c+11]=2;
    setWord(b,c+12,7);b[c+16]=1;b[c+18]=16;
    std::fill_n(b.begin()+c+23,5,uint8_t(255));b[c+26]=65;
    b[0x56c0+8*50+9]=4;b[0x56c0+8*50+8]=4;
    const int u=0x26c0+12*(128+4);
    b[u+1]=21;b[u+2]=20;b[u+3]=0;b[u+4]=3;b[u+6]=22;b[u+7]=20;b[u+10]=b[u+11]=255;
    return b;
}
inline Bytes mapPage(bool markCity) {
    Bytes pixels(320*200);
    for (int y=0;y<50;++y) std::fill_n(pixels.begin()+320*y,80,uint8_t(10));
    if (markCity) pixels[109*320+8]=9;
    pixels[(50+9)*320+8]=1;pixels[(50+9)*320+80+8]=12;pixels[9*320+160+10]=2;
    std::vector<unsigned> codes;
    for (size_t at=0;at<pixels.size();) {
        size_t end=at+1;
        while (end<pixels.size() && pixels[at]==pixels[end] && end-at<255) ++end;
        codes.push_back(pixels[at]);
        if (end>at+1) {codes.push_back(0x90);codes.push_back(unsigned(end-at));}
        at=end;
    }
    return test::imageBlock(codes,320,200,false,9);
}
}
