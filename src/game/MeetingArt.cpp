#include "MeetingArt.h"
#include "core/civ1/Resources.h"
#include "scrp/Vfs.h"

namespace firstdawn {
bool MeetingArt::draw(scrp::Gfx& gfx,const MeetingVisual& v,const std::string& civilization,
                      const std::string& government,bool modern,int x,int y,std::string& error) {
    const auto leader=v.portraits.find(civilization);
    const auto background=v.backgrounds.find(government);
    if(leader==v.portraits.end() || background==v.backgrounds.end()) {error="Missing leader scene binding";return false;}
    const auto& file=leader->second;const auto& backdrop=background->second[modern ? 1 : 0];
    const auto key=file+":"+backdrop;
    const auto portraitId=gfx.assets().find(v.leaderAtlas),backgroundId=gfx.assets().find(v.backgroundAtlas);
    if(!portraitId.valid() || !backgroundId.valid()) {error="Missing meeting sprite registry entry";return false;}
    if(cached_!=key) {
        civ1::ViewerConfig config;if(!civ1::loadViewerConfig(config,error)) return false;
        civ1::PicImage portrait,scene;std::string source;
        if(!civ1::loadImage(file,config,portrait,source,error) || !civ1::loadImage(backdrop,config,scene,source,error)) return false;
        const auto dot=file.find_last_of('.');const auto paletteFile=file.substr(0,dot)+".PAL";std::vector<uint8_t> bytes;
        if(!scrp::Vfs::read(paletteFile,bytes)) {error="Missing leader palette: "+paletteFile;return false;}
        auto palette=portrait.image.palette;
        if(!civ1::decodePalette(bytes,palette,error)) return false;
        portrait.image.palette=palette;
        const auto& r=v.portrait;
        if(r.x>portrait.image.width-r.w || r.y>portrait.image.height-r.h || scene.image.width<320 || scene.image.height<128) {
            error="Leader scene region exceeds original image";return false;
        }
        if(!gfx.assets().setIndexedImage(backgroundId,scene.image,-1,&error) || !gfx.assets().setIndexedImage(portraitId,portrait.image,0,&error)) return false;
        cached_=key;
    }
    gfx.fillRectScreen(x,y,320,133,{0,0,0,255});
    const auto& r=v.portrait;
    if(!gfx.drawRegionScreen(backgroundId,{0,0,320,128},{x,y,320,128}) ||
        !gfx.drawRegionScreen(portraitId,{r.x,r.y,r.w,r.h},{x+90,y,r.w,r.h})) {error=SDL_GetError();return false;}
    error.clear();return true;
}
}
