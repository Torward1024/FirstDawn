#pragma once
#include "CityPanorama.h"
#include <SDL.h>
#include <algorithm>
#include <memory>
#include <stdexcept>

namespace firstdawn {
// MGRAPHIC calibrates against a VGA retrace and visits 64,000 addresses in LFSR order.
class VgaDissolve {
public:
    static constexpr int durationMs(int speed) {
        return (64000000+(0x2260/speed)*70-1)/((0x2260/speed)*70);
    }
    void reset() {before_.clear();after_.clear();revealed_=0;state_=1;}
    bool active() const {return !after_.empty();}
    void before(SDL_Renderer* renderer) {reset();capture(renderer,before_);}
    void after(SDL_Renderer* renderer) {capture(renderer,after_);}
    SDL_Texture* frame(SDL_Renderer* renderer,size_t count) {
        while (revealed_<std::min(count,before_.size())) {
            const auto i=nextPanoramaPixel(state_);
            before_[i]=after_[i];
            ++revealed_;
        }
        if (!texture_) texture_.reset(SDL_CreateTexture(renderer,SDL_PIXELFORMAT_RGBA8888,SDL_TEXTUREACCESS_STREAMING,320,200));
        if (!texture_ || SDL_UpdateTexture(texture_.get(),nullptr,before_.data(),320*4)!=0)
            throw std::runtime_error(SDL_GetError());
        return texture_.get();
    }
private:
    static void capture(SDL_Renderer* renderer,std::vector<uint32_t>& pixels) {
        pixels.resize(320*200);
        if (SDL_RenderReadPixels(renderer,nullptr,SDL_PIXELFORMAT_RGBA8888,pixels.data(),320*4)!=0)
            throw std::runtime_error(SDL_GetError());
    }
    std::unique_ptr<SDL_Texture,decltype(&SDL_DestroyTexture)> texture_{nullptr,SDL_DestroyTexture};
    std::vector<uint32_t> before_,after_;
    size_t revealed_=0;
    uint16_t state_=1;
};
}
