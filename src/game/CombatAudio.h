#pragma once
#include "core/civ1/Speaker.h"
#include "scrp/Vfs.h"
#include "scrp/Json.h"
#include <memory>
#include <stdexcept>
#include <SDL.h>
#include <algorithm>
#include <array>
#include <cstdio>
#include <climits>
#include <vector>

namespace firstdawn {
// The DOS sound dispatcher has one voice. A scene may silence only its own last command.
class DosAudio {
public:
    using Ticket=uint64_t;
    DosAudio()=default;
    DosAudio(const DosAudio&)=delete;
    ~DosAudio() {
        if (device_) SDL_CloseAudioDevice(device_);
        if (initialized_) SDL_QuitSubSystem(SDL_INIT_AUDIO);
    }

    void stop(Ticket owner=0) {
        if (owner && owner!=current_) return;
        if (device_) {
            SDL_LockAudioDevice(device_);
            next_=samples_.size();loop_=SIZE_MAX;
            resumeNext_=resume_.size();
            SDL_UnlockAudioDevice(device_);
        }
        current_=0;
    }
    void volume(int percent) {
        if (device_) SDL_LockAudioDevice(device_);
        volume_=std::clamp(percent,0,100);
        if (device_) SDL_UnlockAudioDevice(device_);
    }
    Ticket play(const std::string& driver,int command,int variation=-1) {
        if (command<3 || command>44 || !open(driver)) return 0;
        try {
            std::vector<int16_t> samples;
            size_t loop=SIZE_MAX;
            if (bank_.isObject()) {
                const auto& variants=bank_["variants"][std::to_string(command).c_str()];
                if (variants.asInt()>0) variation=int(sequence_[size_t(command)]++%unsigned(variants.asInt()));
                loadRecording(command,variation,samples,loop);
            }
            else synthesize(command,variation,samples);
            SDL_LockAudioDevice(device_);
            if (bank_.isObject() && command==33) {
                if (resumeNext_>=resume_.size()) {
                    resume_.swap(samples_);
                    resumeNext_=next_;
                    resumeLoop_=loop_;
                }
            } else resumeNext_=resume_.size();
            samples_.swap(samples);
            next_=0;loop_=loop;
            SDL_UnlockAudioDevice(device_);
            current_=++serial_;
            return current_;
        } catch (const std::exception& failure) {
            std::fprintf(stderr,"DOS audio: %s\n",failure.what());
            return 0;
        }
    }
private:
    static constexpr int rate=22050;
    SDL_AudioDeviceID device_=0;
    bool initialized_=false,tried_=false;
    Ticket serial_=0,current_=0;
    std::vector<uint8_t> bytes_;
    scrp::JsonValue bank_;
    std::vector<int16_t> samples_;
    std::vector<int16_t> resume_;
    size_t next_=0,loop_=SIZE_MAX,resumeNext_=0,resumeLoop_=SIZE_MAX;
    std::array<unsigned,45> sequence_{};
    int volume_=100;

    void synthesize(int command,int variation,std::vector<int16_t>& samples) const {
        const auto periods=civ1::speakerPeriods(bytes_,command,variation);
        uint64_t phase=0;
        for (size_t i=0;i<periods.size();++i) {
            const auto divisor=periods[i];
            const uint64_t end=(i+1)*uint64_t(rate)*0x4dae/(5*1193182);
            while (samples.size()/2<end) {
                if (divisor) phase=(phase+1193182)%(uint64_t(divisor)*rate);
                const int16_t level=!divisor ? 0 : phase*2<uint64_t(divisor)*rate ? 3600 : -3600;
                samples.push_back(level);samples.push_back(level);
            }
        }
    }
    void loadRecording(int cue,int variation,std::vector<int16_t>& samples,size_t& loop) const {
        char key[16];
        const int variants=bank_["variants"].isObject() ? bank_["variants"][std::to_string(cue).c_str()].asInt(1) :
            (cue==33 || cue==36 ? 4 : 1);
        std::snprintf(key,sizeof(key),"%02d-%d",cue,std::max(0,variation)%std::max(1,variants));
        const auto& recording=bank_["cues"][key];
        const auto& parts=recording["parts"];
        if (parts.isArray()) {
            if (parts.array.empty()) throw std::runtime_error("Empty DOS recording "+std::string(key));
            for (const auto& part:parts.array) appendRecording(part.str,samples);
        } else appendRecording(recording["file"].asString(),samples);
        const int first=recording["loop"].asInt(-1),last=recording["end"].asInt(-1);
        if (first>=0 && last>first && size_t(last)*2<=samples.size()+2) {
            samples.resize(std::min(samples.size(),size_t(last)*2));
            loop=size_t(first)*2;
        }
    }
    static void appendRecording(const std::string& path,std::vector<int16_t>& samples) {
        std::vector<uint8_t> file;
        if (path.empty() || !scrp::Vfs::read(path,file) || file.empty() || file.size()>INT_MAX)
            throw std::runtime_error("Missing DOS recording "+path);
        SDL_AudioSpec format{};
        Uint8* buffer=nullptr;Uint32 length=0;
        auto* stream=SDL_RWFromConstMem(file.data(),int(file.size()));
        if (!stream || !SDL_LoadWAV_RW(stream,1,&format,&buffer,&length)) throw std::runtime_error(SDL_GetError());
        std::unique_ptr<Uint8,decltype(&SDL_FreeWAV)> wav(buffer,SDL_FreeWAV);
        SDL_AudioCVT cvt{};
        if (SDL_BuildAudioCVT(&cvt,format.format,format.channels,format.freq,AUDIO_S16SYS,2,rate)<0)
            throw std::runtime_error(SDL_GetError());
        if (length>Uint32(INT_MAX/std::max(1,cvt.len_mult))) throw std::runtime_error("DOS recording is too large");
        const size_t start=samples.size();
        samples.resize(start+(size_t(length)*std::max(1,cvt.len_mult)+1)/2);
        if (!length) return;
        cvt.buf=reinterpret_cast<Uint8*>(samples.data()+start);cvt.len=int(length);
        SDL_memcpy(cvt.buf,wav.get(),length);
        if (SDL_ConvertAudio(&cvt)<0) throw std::runtime_error(SDL_GetError());
        samples.resize(start+size_t(cvt.needed ? cvt.len_cvt : cvt.len)/2);
    }
    bool open(const std::string& driver) {
        if (tried_) return device_!=0;
        tried_=true;
        std::vector<uint8_t> config;
        if (scrp::Vfs::read("data/dos-audio-bank.json",config)) {
            if (!scrp::Json::parse(std::string(config.begin(),config.end()),bank_) || !bank_["cues"].isObject()) return false;
        } else if (!scrp::Vfs::read(driver,bytes_)) return false;
        if (SDL_InitSubSystem(SDL_INIT_AUDIO)!=0) return false;
        initialized_=true;
        SDL_AudioSpec audio{};
        audio.freq=rate;audio.format=AUDIO_S16SYS;audio.channels=2;audio.samples=512;
        audio.callback=mix;audio.userdata=this;
        device_=SDL_OpenAudioDevice(nullptr,0,&audio,nullptr,0);
        if (device_) SDL_PauseAudioDevice(device_,0);
        return device_!=0;
    }
    static void SDLCALL mix(void* context,Uint8* output,int length) {
        auto& voice=*static_cast<DosAudio*>(context);
        SDL_memset(output,0,size_t(length));
        const size_t count=size_t(length)/sizeof(int16_t);
        auto* pcm=reinterpret_cast<int16_t*>(output);
        for (size_t i=0;i<count;++i) {
            if (voice.next_==voice.samples_.size()) {
                if (voice.loop_<voice.samples_.size()) voice.next_=voice.loop_;
                else if (voice.resumeNext_<voice.resume_.size()) {
                    voice.samples_.swap(voice.resume_);voice.next_=voice.resumeNext_;
                    voice.loop_=voice.resumeLoop_;voice.resumeNext_=voice.resume_.size();
                } else break;
            }
            pcm[i]=int16_t(int(voice.samples_[voice.next_++])*voice.volume_/100);
        }
    }
};
}
