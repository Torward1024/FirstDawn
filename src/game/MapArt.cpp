#include "scrp/Utf8.h"
#include "MapArt.h"
#include "core/civ1/Resources.h"
#include "scrp/Vfs.h"
#include <algorithm>

namespace firstdawn {
bool MapArt::load(scrp::Gfx& gfx, const Visuals& visuals, std::string& error) {
    civ1::ViewerConfig viewer;
    if (!civ1::loadViewerConfig(viewer, error)) return false;
    std::map<std::string,scrp::IndexedImage> originals;
    civilizationAtlases_.clear();civilizationCities_.clear();
    for (const auto& a : visuals.atlases) {
        const auto id = gfx.assets().find(a.id);
        if (!id.valid()) { error = "Missing atlas registry entry: " + a.id; return false; }
        civ1::PicImage image; std::string paletteSource;
        if (!civ1::loadImage(gfx.assets().def(id).file, viewer, image, paletteSource, error)) return false;
        // The world scene uses one palette even when a PIC carries another M0 block.
        std::vector<uint8_t> bytes;
        if (!scrp::Vfs::read(a.palette, bytes)) { error = "Missing scene palette: " + a.palette; return false; }
        if (!civ1::decodePalette(bytes, image.image.palette, error)) return false;
        const auto originalPalette = image.image.palette;
        originals[a.id]=image.image;
        if (a.id==visuals.targetCursor.atlas) {
            const auto r=visuals.targetCursor.source;
            if (r.x+r.w>image.image.width || r.y+r.h>image.image.height) {error="Target cursor exceeds its atlas";return false;}
            cursorWidth_=r.w;cursorHeight_=r.h;cursorPixels_.clear();
            for (int y=0;y<r.h;++y) for (int x=0;x<r.w;++x) {
                const auto index=image.image.pixels[size_t(y+r.y)*image.image.width+x+r.x];
                const auto c=originalPalette[index];
                cursorPixels_.push_back({c.r,c.g,c.b,Uint8(index==a.transparent ? 0 : 255)});
            }
        }
        if (a.id==visuals.atlases.front().id || a.id==visuals.city.icon.atlas) palette_=originalPalette;
        const auto hill=visuals.panorama.atlases.find("hill");
        if (hill!=visuals.panorama.atlases.end() && a.id==hill->second) panoramaPalette_=originalPalette;
        for (const auto& remap : a.remap) image.image.palette[remap.first] = originalPalette[remap.second];
        for (const auto& layer : visuals.allLayers()) if (layer.atlas == a.id) {
            const auto& r = layer.source;
            if (r.w > image.image.width || r.h > image.image.height || r.x > image.image.width - r.w || r.y > image.image.height - r.h) {
                error = "Sprite region exceeds atlas: " + a.id; return false;
            }
        }
        if (!gfx.assets().setIndexedImage(id, image.image, a.transparent, &error)) return false;
        atlases_[a.id] = id;
    }
    for (const auto& nation:visuals.civilizationAtlases) {
        auto selected=visuals;
        if (!selected.selectCivilization(nation.first)) {error="Invalid civilization palette";return false;}
        civilizationCities_[nation.first]=selected.city;
        for (const auto& binding:nation.second) {
            const auto id=gfx.assets().find(binding.second);
            if (!id.valid()) {error="Missing civilization atlas: "+binding.second;return false;}
            auto image=originals.at(binding.first);
            const auto original=image.palette;
            const auto& config=*std::find_if(selected.atlases.begin(),selected.atlases.end(),[&](const auto& a){return a.id==binding.first;});
            for (const auto& remap:config.remap) image.palette[remap.first]=original[remap.second];
            if (!gfx.assets().setIndexedImage(id,image,config.transparent,&error)) return false;
            civilizationAtlases_[nation.first][binding.first]=id;
        }
    }
    fontAtlas_ = gfx.assets().find(visuals.fontAtlas);
    if (!fontAtlas_.valid()) { error = "Missing font registry entry"; return false; }
    std::vector<uint8_t> bytes;
    if (!scrp::Vfs::read(gfx.assets().def(fontAtlas_).file, bytes)) { error = "Missing original FONTS file"; return false; }
    if (!civ1::decodeFont(bytes, visuals.fontIndex, font_, error) || !gfx.assets().setIndexedImage(fontAtlas_, font_.image, 0, &error)) return false;
    std::map<std::string, int> fontIndices{{visuals.fontAtlas, visuals.fontIndex}};
    for (const auto& role : visuals.fonts) {
        const auto id = gfx.assets().find(role.second.atlas);
        if (!id.valid()) { error = "Missing UI font registry entry: " + role.second.atlas; return false; }
        auto existing = fontIndices.find(role.second.atlas);
        if (existing != fontIndices.end() && existing->second != role.second.index) {
            error = "Different font sets cannot share an atlas registry ID"; return false;
        }
        std::vector<uint8_t> fontBytes;
        if (!scrp::Vfs::read(gfx.assets().def(id).file, fontBytes)) { error = "Missing UI font resource"; return false; }
        civ1::FontImage decoded;
        if (!civ1::decodeFont(fontBytes, role.second.index, decoded, error) ||
            !gfx.assets().setIndexedImage(id, decoded.image, 0, &error)) return false;
        std::map<uint32_t, scrp::BitmapGlyph> glyphs;
        for (int code = decoded.first; code <= decoded.last; ++code) {
            const auto& glyph = decoded.glyphs[code];
            glyphs[uint32_t(code)] = {{glyph.x, glyph.y, glyph.width, decoded.height}, glyph.advance};
        }
        for (const auto& mapping : role.second.codepoints) {
            if (mapping.second < decoded.first || mapping.second > decoded.last) { error = "Font mapping references an unavailable character"; return false; }
            const auto& glyph = decoded.glyphs[mapping.second];
            glyphs[mapping.first] = {{glyph.x, glyph.y, glyph.width, decoded.height}, glyph.advance};
        }
        if (!fonts_[role.first].configure(id, decoded.height + decoded.spacingY, std::move(glyphs))) { error = "Invalid UI font metrics"; return false; }
        fontIndices[role.second.atlas] = role.second.index;
    }
    error.clear(); return true;
}
int MapArt::textWidth(const std::string& text, const std::string& role) const {
    return fonts_.at(role).textWidth(text);
}
std::string dosCaption(std::string value,int pixels,const MapArt* art,const std::string& font) {
    // The DOS menus and reports shorten the last word and preserve the preceding space.
    auto width=[&](){return art ? art->textWidth(value,font) : int(value.size())*4;};
    while (!value.empty() && width()>pixels) {
        if (!scrp::Utf8::popBack(value)) break;
        auto prefix=value;scrp::Utf8::popBack(prefix);
        if (prefix.empty()) value.clear();
        else if (prefix.back()!=' ') value=prefix+".";
    }
    return value;
}
bool MapArt::drawText(scrp::Gfx& gfx, int x, int y, const std::string& text, SDL_Color color,
                      int maxWidth, const std::string& role) const {
    return fonts_.at(role).draw(gfx, x, y, text, color, maxWidth);
}
SDL_Cursor* MapArt::targetCursor(int scale) const {
    if (cursorPixels_.empty() || scale<1) return nullptr;
    auto* surface=SDL_CreateRGBSurfaceWithFormat(0,cursorWidth_*scale,cursorHeight_*scale,32,SDL_PIXELFORMAT_RGBA32);
    if (!surface) return nullptr;
    for (int y=0;y<surface->h;++y) {
        auto* row=reinterpret_cast<Uint32*>(static_cast<Uint8*>(surface->pixels)+y*surface->pitch);
        for (int x=0;x<surface->w;++x) {
            const auto& c=cursorPixels_[size_t(y/scale)*cursorWidth_+x/scale];
            row[x]=SDL_MapRGBA(surface->format,c.r,c.g,c.b,c.a);
        }
    }
    auto* cursor=SDL_CreateColorCursor(surface,0,0);SDL_FreeSurface(surface);return cursor;
}
bool MapArt::drawNative(scrp::Gfx& gfx,const SpriteLayer& layer,int x,int y,SDL_Color tint) const {
    const auto& r=layer.source;
    return gfx.drawRegionScreen(atlases_.at(layer.atlas),{r.x,r.y,r.w,r.h},{x,y,r.w,r.h},tint);
}
bool MapArt::draw(scrp::Gfx& gfx, const SpriteLayer& l, int x, int y, int size, SDL_Color tint,const std::string& civilization) const {
    const auto& r = l.source; const auto& d = l.destination;
    const int left = d.x * size / 16, top = d.y * size / 16;
    const int right = (d.x + d.w) * size / 16, bottom = (d.y + d.h) * size / 16;
    auto id=atlases_.at(l.atlas);
    const auto nation=civilizationAtlases_.find(civilization);
    if (nation!=civilizationAtlases_.end()) {
        const auto variant=nation->second.find(l.atlas);if (variant!=nation->second.end()) id=variant->second;
    }
    return gfx.drawRegionScreen(id, {r.x, r.y, r.w, r.h}, {x + left, y + top, right - left, bottom - top}, tint);
}
bool MapArt::drawUnit(scrp::Gfx& gfx, const SpriteLayer& layer, const UnitActivityVisual& visual,
                      bool sentry, bool fortified, int x, int y, int size,const std::string& civilization) const {
    const auto& c = visual.sentryTint;
    const SDL_Color tint = sentry ? SDL_Color{Uint8(c[0]),Uint8(c[1]),Uint8(c[2]),255} : SDL_Color{255,255,255,255};
    if (!draw(gfx,layer,x,y,size,tint,civilization)) return false;
    if (fortified) {
        const auto& color = visual.fortifyColor;
        const int thickness = std::max(1, visual.fortifyThickness * size / 16);
        for (int n=0;n<thickness && size-2*n>0;++n)
            gfx.drawRectScreen(x+n,y+n,size-2*n,size-2*n,{Uint8(color[0]),Uint8(color[1]),Uint8(color[2]),255});
    }
    return true;
}
bool MapArt::drawImprovements(scrp::Gfx& gfx,const ImprovementVisual& visual,bool road,
                              bool mine,bool pollution,bool railroad,bool fortress,bool hut,unsigned connections,unsigned rails,
                              const SpriteLayer* resource,int x,int y,int size,SDL_Color tint) const {
    if (pollution) for (const auto& layer:visual.pollution) {
        const auto& d=layer.destination;const auto& c=palette_[layer.palette];
        gfx.fillRectScreen(x+d.x*size/16,y+d.y*size/16,(d.x+d.w)*size/16-d.x*size/16,(d.y+d.h)*size/16-d.y*size/16,
            {Uint8(c.r*tint.r/255),Uint8(c.g*tint.g/255),Uint8(c.b*tint.b/255),c.a});
    }
    if (road && connections) {
        for (size_t i=0;i<8;++i) if ((connections & (1u<<i)) && !draw(gfx,(rails & (1u<<i)) ? visual.railroads[i] : visual.roads[i],x,y,size,tint)) return false;
    } else if (road) {
        const auto& dot=railroad ? visual.isolatedRailroad : visual.isolatedRoad;const auto& d=dot.destination;const auto& c=palette_[dot.palette];
        const int left=d.x*size/16,top=d.y*size/16;
        gfx.fillRectScreen(x+left,y+top,(d.x+d.w)*size/16-left,(d.y+d.h)*size/16-top,
            {Uint8(c.r*tint.r/255),Uint8(c.g*tint.g/255),Uint8(c.b*tint.b/255),Uint8(c.a*tint.a/255)});
    }
    if (mine && !draw(gfx,visual.mine,x,y,size,tint)) return false;
    if (resource && !draw(gfx,*resource,x,y,size,tint)) return false;
    if (hut && visual.hut && !draw(gfx,*visual.hut,x,y,size,tint)) return false;
    if (fortress && !draw(gfx,visual.fortress,x,y,size,tint)) return false;
    return true;
}
bool MapArt::drawCity(scrp::Gfx& gfx, const CityVisual& visual, uint64_t population, bool walls, bool garrison, int x, int y, int size,const std::string& civilization,bool cityPanel) const {
    const auto selected=civilizationCities_.find(civilization);
    const auto& v=selected==civilizationCities_.end() ? visual : selected->second;
    auto fill = [&](const FlatLayer& l) {
        const auto& d = l.destination; const auto& c = palette_[l.palette];
        const int left = d.x * size / 16, top = d.y * size / 16;
        gfx.fillRectScreen(x + left, y + top, (d.x + d.w) * size / 16 - left, (d.y + d.h) * size / 16 - top, {c.r, c.g, c.b, c.a});
    };
    if (garrison) fill(v.garrisonFrame);
    for (const auto& b : v.background) fill(b);
    if (!draw(gfx, v.icon, x, y, size,{255,255,255,255},civilization)) return false;
    auto text = std::to_string(population);
    auto width = [&]() { int w = 0; for (unsigned char c : text) w += font_.glyphs[c].advance; return w ? w - 1 : 0; };
    // The badge is sixteen pixels wide; the city panel retains the full count.
    if (width() > 14) text = "+";
    int cursor=text.size()==1 ? v.populationX : text.size()==2 ? v.populationX-3 : 8-width()/2;
    const auto& color = palette_[v.populationColor];
    if (cityPanel && size==16) {
        if (!drawText(gfx,x+cursor,y+v.populationY,text,{color.r,color.g,color.b,color.a},14,"small")) return false;
    } else for (unsigned char c : text) {
        const auto& glyph = font_.glyphs[c];
        const int glyphWidth = glyph.width * size / 16, glyphHeight = font_.height * size / 16;
        if (glyphWidth && glyphHeight && !gfx.drawRegionScreen(fontAtlas_, {glyph.x, glyph.y, glyph.width, font_.height},
            {x + cursor * size / 16, y + v.populationY * size / 16, glyphWidth, glyphHeight}, {color.r, color.g, color.b, color.a})) return false;
        cursor += glyph.advance;
    }
    return !walls || draw(gfx, v.walls, x, y, size,{255,255,255,255},civilization);
}
}
