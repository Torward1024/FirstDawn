#include "MeetingArt.h"
#include "DosPalette.h"
#include "core/civ1/Resources.h"
#include "scrp/Vfs.h"
#include <algorithm>

namespace firstdawn {
SDL_Color MeetingArt::color(int index) const {
    const auto& c=palette_.at(size_t(index));
    return {c.r,c.g,c.b,c.a};
}
bool MeetingArt::highlight(scrp::Gfx& gfx,const SDL_Rect& source,int x,int y) const {
    return selection_.valid() && gfx.drawRegionScreen(selection_,source,{x,y,source.w,source.h});
}
void MeetingArt::close() {cue_.clear();tick_=UINT64_MAX;step_=speech_=hold_=0;expression_=-1;eyes_=-1;mouth_=0;}
int MeetingArt::roll(int limit) {
    dice_=dice_*214013u+2531011u;
    return int(((dice_>>16)&32767)*unsigned(limit)>>15);
}
void MeetingArt::advance(const MeetingPerformance& p) {
    static constexpr int eyes[]={8,0,1,2,2,4,4,4,2,2,12,13,9,10,10,10,9,11};
    static constexpr int mouths[]={0,0,0,2,3,4,5,4,3,2,5,5,7,10,11,10,7,11};
    static constexpr int next[]={0,1,-1,1,1,1,0,1,1,-1,1,-2,1,1,0,1,-1,-3};
    if (speech_ && !step_) {
        mouth_=roll(2) ? 9 : 0;
        if (!(speech_%4)) mouth_=8;
        --speech_;hold_=4;
    } else {
        const int n=next[step_];
        if (n>0) ++step_;
        else if (n<0) step_=n==-1 ? 0 : n==-2 ? 6 : 14;
        else {
            const int desired=speech_ || p.tone==1 ? 0 : p.tone==0 ? 6 : 14;
            if (step_!=desired) {
                if (!step_) step_=desired==6 ? 3 : 12;
                else ++step_;
            } else expression_=step_==14 ? 1 : step_==6 ? 2 : 0;
        }
        if (!hold_ && !roll(12) && !next[step_]) step_=step_==0 ? 1 : step_==6 ? 10 : 17;
        eyes_=step_==6 && !p.refused ? 2 : eyes[step_];
        mouth_=(step_==14 || step_==17) && !p.refused ? 7 : mouths[step_];
    }
    if (hold_) --hold_;
}

bool MeetingArt::draw(scrp::Gfx& gfx,const MeetingVisual& v,const std::string& civilization,
                      const std::string& government,bool modern,int x,int y,std::string& error,const MeetingPerformance& performance) {
    const auto leader=v.portraits.find(civilization);
    const auto background=v.backgrounds.find(government);
    if(leader==v.portraits.end() || background==v.backgrounds.end()) {error="Missing leader scene binding";return false;}
    const auto& file=leader->second;const auto& backdrop=background->second[modern ? 1 : 0];
    const auto key=file+":"+backdrop;
    const auto portraitId=gfx.assets().find(v.leaderAtlas),backgroundId=gfx.assets().find(v.backgroundAtlas);
    if(!portraitId.valid() || !backgroundId.valid()) {error="Missing meeting sprite registry entry";return false;}
    const auto court=v.courts.find(backdrop);
    const bool animated=court!=v.courts.end();
    const auto councilId=gfx.assets().find(v.councilAtlas);
    if(cached_!=key) {
        civ1::ViewerConfig config;if(!civ1::loadViewerConfig(config,error)) return false;
        civ1::PicImage portrait,scene;std::string source;
        if(!civ1::loadImage(file,config,portrait,source,error) || !civ1::loadImage(backdrop,config,scene,source,error)) return false;
        const auto dot=file.find_last_of('.');const auto paletteFile=file.substr(0,dot)+".PAL";std::vector<uint8_t> bytes;
        if(!scrp::Vfs::read(paletteFile,bytes)) {error="Missing leader palette: "+paletteFile;return false;}
        auto palette=portrait.image.palette;
        if(!civ1::decodePalette(bytes,palette,error)) return false;
        if (animated) {
            civ1::PicImage council;
            const auto palettePath=backdrop.substr(0,backdrop.find_last_of('.'))+".PAL";
            auto colors=scene.image.palette;
            if (!scrp::Vfs::read(palettePath,bytes)) {error="Missing court palette: "+palettePath;return false;}
            if (!civ1::decodePalette(bytes,colors,error) || !civ1::loadImage(court->second.file,config,council,source,error)) return false;
            if (!councilId.valid() || council.image.width<320 || council.image.height<200 || scene.image.height<200) {
                error="Invalid council sprite sheet";return false;
            }
            std::copy(palette.begin()+64,palette.begin()+144,colors.begin()+64);
            palette=colors;scene.image.palette=colors;council.image.palette=colors;
            if (!gfx.assets().setIndexedImage(councilId,council.image,0,&error)) return false;
        }
        portrait.image.palette=palette;
        const auto& r=v.portrait;
        if(r.x>portrait.image.width-r.w || r.y>portrait.image.height-r.h || scene.image.width<320 || scene.image.height<128) {
            error="Leader scene region exceeds original image";return false;
        }
        if(!gfx.assets().setIndexedImage(backgroundId,scene.image,-1,&error) || !gfx.assets().setIndexedImage(portraitId,portrait.image,0,&error)) return false;
        palette_=palette;
        selection_={};
        if (!v.selectionAtlas.empty()) {
            selection_=gfx.assets().find(v.selectionAtlas);
            if (!selection_.valid()) {error="Missing court selection atlas";return false;}
            scene.image.palette[7]=palette[11];
            scene.image.palette[8]=palette[3];
            if (!gfx.assets().setIndexedImage(selection_,scene.image,-1,&error)) return false;
        }
        cached_=key;close();
    }
    auto blit=[&](auto id,int sx,int sy,int w,int h,int dx,int dy) {
        if (gfx.drawRegionScreen(id,{sx,sy,w,h},{x+dx,y+dy,w,h})) return true;
        error=SDL_GetError();return false;
    };
    gfx.fillRectScreen(x,y,320,133,{0,0,0,255});
    if (!blit(backgroundId,0,0,320,animated ? 200 : 128,0,0)) return false;
    static constexpr int positions[]={41,199,1,239};
    const int guards=animated ? std::clamp((performance.rank+1)/2,0,4) : 0;
    for (int i=0;i<guards;++i) {
        const int k=(performance.slot+i)&3;
        if (!blit(councilId,k*80+1,101,78,99,positions[i],34)) return false;
    }
    const auto& r=v.portrait;
    if (!blit(portraitId,r.x,r.y,r.w,r.h,90,0)) return false;
    if (animated) {
        const auto now=dosTimerTicks(performance.time);
        if (cue_!=performance.cue || tick_>now) {
            cue_=performance.cue;speech_=12;tick_=now;
            advance(performance);
        }
        // Overlay 6 waits ten timer interrupts after painting each expression.
        if (now-tick_>180) tick_=now-180;
        while (now-tick_>=10) {tick_+=10;advance(performance);}
        for (int i=0;expression_>=0 && i<guards;++i) {
            const int k=(performance.slot+i)&3;const auto& offset=court->second.offsets[size_t(k)];
            if (!blit(councilId,161+29*expression_,25*k+1,28,24,positions[i]+offset[0],34+offset[1])) return false;
        }
        const auto& at=v.faces.at(file);
        auto patch=[&](int frame,bool mouth) {
            if (frame<0) return true;
            const int cell=frame+(frame>=8 ? 2 : 0)+(frame>=11 ? 2 : 0);
            return blit(portraitId,1+60*(cell%5),1+50*(cell/5)+(mouth ? 20 : 0),
                        59,mouth ? 29 : 20,at[0],at[1]+(mouth ? 20 : 0));
        };
        if (!patch(eyes_,false) || !patch(mouth_,true)) return false;
    }
    error.clear();return true;
}
}
