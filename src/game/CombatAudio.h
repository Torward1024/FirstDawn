#pragma once
#include "core/civ1/Speaker.h"
#include "scrp/Vfs.h"
#include <SDL.h>
#include <stdexcept>
#include <cstdio>
#include <vector>

namespace firstdawn {
class CombatAudio {
public:
    CombatAudio()=default;
    CombatAudio(const CombatAudio&)=delete;
    ~CombatAudio() {
        if (device_) SDL_CloseAudioDevice(device_);
        if (initialized_) SDL_QuitSubSystem(SDL_INIT_AUDIO);
    }
    void stop() {if (device_) SDL_ClearQueuedAudio(device_);}
    void play(const std::string& driver,int command,int variation=-1) {
        if (!tried_) {
            tried_=true;
            if (!scrp::Vfs::read(driver,bytes_) || SDL_InitSubSystem(SDL_INIT_AUDIO)!=0) return;
            initialized_=true;
            SDL_AudioSpec audio{};audio.freq=22050;audio.format=AUDIO_S16SYS;audio.channels=1;audio.samples=512;
            device_=SDL_OpenAudioDevice(nullptr,0,&audio,nullptr,0);
            if (device_) SDL_PauseAudioDevice(device_,0);
        }
        if (!device_) return;
        try {
            const auto periods=civ1::speakerPeriods(bytes_,command,variation);
            std::vector<int16_t> samples;
            uint64_t phase=0;
            for (size_t i=0;i<periods.size();++i) {
                const auto divisor=periods[i];
                const uint64_t end=(i+1)*uint64_t(22050)*0x4dae/(5*1193182);
                while (samples.size()<end) {
                    if (divisor) phase=(phase+1193182)%(uint64_t(divisor)*22050);
                    samples.push_back(!divisor ? 0 : phase*2<uint64_t(divisor)*22050 ? 3600 : -3600);
                }
            }
            SDL_ClearQueuedAudio(device_);
            if (!samples.empty() && SDL_QueueAudio(device_,samples.data(),Uint32(samples.size()*sizeof(int16_t)))!=0)
                std::fprintf(stderr,"Cannot queue IBM speaker sound: %s\n",SDL_GetError());
        } catch (const std::exception& failure) {std::fprintf(stderr,"IBM speaker sound: %s\n",failure.what());}
    }
private:
    std::vector<uint8_t> bytes_;
    SDL_AudioDeviceID device_=0;
    bool tried_=false,initialized_=false;
};
}
