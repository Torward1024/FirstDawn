#pragma once
#include "Game.h"
#include "scrp/Utf8.h"
#include <algorithm>

namespace firstdawn {
// Civ startup policy. Text decoding and rendering are provided by SCRP.
inline bool validLeaderName(const std::string& name,const Limits& limits) {
    if (name.empty() || !Limits::allows(limits.leaderNameBytes,name.size())) return false;
    bool visible=false;
    for (size_t pos=0;pos<name.size();) {
        uint32_t code;
        if (!scrp::Utf8::next(name,pos,code) || code<32 || code==127) return false;
        if (code!=32) visible=true;
    }
    return visible;
}

struct Startup {
    enum class Step { Closed, Main, Size, LandMass, Temperature, Climate, Age, Difficulty, Competition, Civilization, Leader };
    enum class Action { None, Start, Load, Quit, HallOfFame };
    Step step=Step::Closed;
    size_t selected=0, civilization=0, civilizationRow=0;
    int difficulty=0;
    int competition=1;
    bool competitionAvailable=false;
    size_t competitionIndex=0;
    std::string leader;
    bool edited=false, resume=false;
    bool customize=false, sizesAvailable=false;
    size_t size=0;
    WorldSettings world;

    void begin(const Game& game,bool canResume) {
        step=Step::Main;selected=0;resume=canResume;difficulty=game.difficulty();
        civilization=size_t(game.rules().civilization(game.civilization()));
        leader=game.leader();edited=false;
        world=game.worldSettings();customize=false;size=0;sizesAvailable=!game.rules().worldSizes.empty();
        const auto& config=game.rules().competition;
        competitionAvailable=game.rules().generation.native && !config.choices.empty();
        competition=game.competition();competitionIndex=0;
        auto option=std::find(config.choices.begin(),config.choices.end(),competition);
        if (option==config.choices.end()) {competition=config.defaultCount;option=std::find(config.choices.begin(),config.choices.end(),competition);}
        if (option!=config.choices.end()) competitionIndex=size_t(option-config.choices.begin());
        const auto available=civilizationChoices(game.rules());
        const auto current=std::find(available.begin(),available.end(),civilization);
        civilizationRow=current==available.end() ? 0 : size_t(current-available.begin());
        for (size_t i=0;i<game.rules().worldSizes.size();++i) {
            const auto& preset=game.rules().worldSizes[i];
            if (preset.width==world.width && preset.height==world.height) size=i;
        }
    }
    std::vector<size_t> civilizationChoices(const Rules& rules) const {
        std::vector<size_t> choices;
        if (!competitionAvailable) {
            for (size_t i=0;i<rules.civilizations.size();++i) choices.push_back(i);
        } else {
            const size_t count=competition==1 ? rules.competition.slots.size() : size_t(competition);
            for (size_t alternate=0;alternate<2;++alternate) for (size_t slot=0;slot<count;++slot)
                choices.push_back(size_t(rules.civilization(rules.competition.slots[slot][alternate])));
        }
        return choices;
    }
    void showCivilizations(const Rules& rules) {
        const auto choices=civilizationChoices(rules);
        const auto current=std::find(choices.begin(),choices.end(),civilization);
        selected=current==choices.end() ? 0 : size_t(current-choices.begin());civilizationRow=selected;
        step=Step::Civilization;
    }
    size_t rows(const Rules& rules) const {
        switch (step) {
        case Step::Main: return (resume ? 5 : 4)+(rules.generation.native ? 1 : 0);
        case Step::Size: return rules.worldSizes.size();
        case Step::LandMass: case Step::Temperature: case Step::Climate: case Step::Age: return 3;
        case Step::Difficulty: return 5;
        case Step::Competition: return rules.competition.choices.size();
        case Step::Civilization: return civilizationChoices(rules).size();
        default: return 0;
        }
    }
    void move(int delta,const Rules& rules) {
        const auto count=rows(rules);
        if (count) {
            auto next=(int64_t(selected)+delta)%int64_t(count);
            if (next<0) next+=int64_t(count);
            selected=size_t(next);
        }
    }
    Action choose(const Rules& rules,const Limits& limits) {
        if (step==Step::Leader) return validLeaderName(leader,limits) ? Action::Start : Action::None;
        if (selected>=rows(rules)) return Action::None;
        if (step==Step::Main) {
            if (selected==1) return Action::Load;
            if (resume && selected==2) {step=Step::Closed;return Action::None;}
            if (selected==hallRow()) return Action::HallOfFame;
            customize=rules.generation.native && selected==rows(rules)-1;
            if (selected && !customize) return Action::Quit;
            if (!customize) {
                const int w=world.width,h=world.height;
                world=rules.generation.defaults;world.width=w;world.height=h;
            }
            step=rules.worldSizes.empty() ? Step::Difficulty : Step::Size;
            selected=step==Step::Size ? size : size_t(difficulty);
        } else if (step==Step::Size) {
            size=selected;const auto& preset=rules.worldSizes[size];
            world.width=preset.width;world.height=preset.height;
            step=customize ? Step::LandMass : Step::Difficulty;
            selected=size_t(customize ? world.landMass : difficulty);
        } else if (step==Step::LandMass) {
            world.landMass=int(selected);step=Step::Temperature;selected=size_t(world.temperature);
        } else if (step==Step::Temperature) {
            world.temperature=int(selected);step=Step::Climate;selected=size_t(world.climate);
        } else if (step==Step::Climate) {
            world.climate=int(selected);step=Step::Age;selected=size_t(world.age);
        } else if (step==Step::Age) {
            world.age=int(selected);step=Step::Difficulty;selected=size_t(difficulty);
        } else if (step==Step::Difficulty) {
            difficulty=int(selected);
            if (competitionAvailable) {step=Step::Competition;selected=competitionIndex;}
            else showCivilizations(rules);
        } else if (step==Step::Competition) {
            competitionIndex=selected;competition=rules.competition.choices[selected];showCivilizations(rules);
        } else if (step==Step::Civilization) {
            const auto chosen=civilizationChoices(rules)[selected];
            if (civilization!=chosen || leader.empty()) {
                leader=rules.civilizations[chosen].leader;edited=false;
            }
            civilization=chosen;civilizationRow=selected;step=Step::Leader;
        }
        return Action::None;
    }
    size_t hallRow() const { return resume ? 4 : 3; }
    void back() {
        switch (step) {
        case Step::Leader: step=Step::Civilization;selected=civilizationRow;break;
        case Step::Civilization: step=competitionAvailable ? Step::Competition : Step::Difficulty;
            selected=competitionAvailable ? competitionIndex : size_t(difficulty);break;
        case Step::Competition: step=Step::Difficulty;selected=size_t(difficulty);break;
        case Step::Difficulty: step=customize ? Step::Age : sizesAvailable ? Step::Size : Step::Main;
            selected=customize ? size_t(world.age) : sizesAvailable ? size : 0;break;
        case Step::Age: step=Step::Climate;selected=size_t(world.climate);break;
        case Step::Climate: step=Step::Temperature;selected=size_t(world.temperature);break;
        case Step::Temperature: step=Step::LandMass;selected=size_t(world.landMass);break;
        case Step::LandMass: step=Step::Size;selected=size;break;
        case Step::Size: step=Step::Main;selected=0;break;
        case Step::Main: if (resume) step=Step::Closed;break;
        default: break;
        }
    }
    void input(const std::string& text,const Limits& limits) {
        if (step!=Step::Leader) return;
        for (size_t pos=0;pos<text.size();) {
            const size_t first=pos;uint32_t code;
            if (!scrp::Utf8::next(text,pos,code)) break;
            if (code<32 || code==127) continue;
            const auto size=edited ? leader.size() : 0;
            if (!Limits::allows(limits.leaderNameBytes,uint64_t(size)+pos-first)) continue;
            if (!edited) {leader.clear();edited=true;}
            leader.append(text,first,pos-first);
        }
    }
    void backspace() {
        if (step==Step::Leader) {scrp::Utf8::popBack(leader);edited=true;}
    }
    bool open() const { return step!=Step::Closed; }
};
} // namespace firstdawn
