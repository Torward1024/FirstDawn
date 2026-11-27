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

inline size_t nameCharacters(const std::string& name) {
    size_t count=0;
    for (size_t pos=0;pos<name.size();++count) {
        uint32_t code;if (!scrp::Utf8::next(name,pos,code)) return std::string::npos;
    }
    return count;
}
inline bool validTribeName(const std::string& name) {
    return nameCharacters(name)<=11 && validLeaderName(name,Limits{});
}
struct Startup {
    enum class Step { Closed, Main, Size, LandMass, Temperature, Climate, Age, Difficulty, Competition, Civilization, Tribe, Leader };
    enum class Action { None, Start, Load, Quit, HallOfFame };
    Step step=Step::Closed;
    size_t selected=0, civilization=0, civilizationRow=0;
    int difficulty=0;
    int competition=1;
    bool competitionAvailable=false;
    size_t competitionIndex=0;
    std::string leader,tribe;
    bool edited=false, resume=false;
    bool customize=false, sizesAvailable=false;
    size_t size=0;
    WorldSettings world;

    void begin(const Game& game,bool canResume) {
        step=Step::Main;selected=0;resume=canResume;difficulty=game.rules().research.difficulty;
        civilization=size_t(game.rules().civilization(game.rules().defaultCivilization));
        leader=game.rules().civilizations[civilization].leader;tribe.clear();edited=false;
        world=game.rules().generation.defaults;customize=false;size=0;sizesAvailable=!game.rules().worldSizes.empty();
        const auto& config=game.rules().competition;
        competitionAvailable=game.rules().generation.native && !config.choices.empty();
        competition=config.defaultCount;competitionIndex=0;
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
        case Step::Main: return hallRow()+2+size_t(resume);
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
            selected=size_t(std::clamp(int64_t(selected)+delta,int64_t(0),int64_t(count)-1));
        }
    }
    Action choose(const Rules& rules,const Limits& limits) {
        if (step==Step::Leader) return validLeaderName(leader,limits) ? Action::Start : Action::None;
        if (step==Step::Tribe) {
            if (validTribeName(tribe)) {step=Step::Leader;edited=false;}
            return Action::None;
        }
        if (selected>=rows(rules)) return Action::None;
        if (step==Step::Main) {
            if (selected==1) return Action::Load;
            if (resume && selected==hallRow()+1) {step=Step::Closed;return Action::None;}
            if (selected==hallRow()) return Action::HallOfFame;
            customize=rules.generation.native && selected==3;
            const bool earth=rules.generation.native && selected==2;
            if (selected && !customize && !earth) return Action::Quit;
            world=rules.generation.defaults;world.earth=earth;tribe.clear();
            step=customize ? Step::LandMass : Step::Difficulty;
            selected=size_t(difficulty);
            if (customize) selected=size_t(world.landMass);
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
            civilization=chosen;civilizationRow=selected;step=Step::Leader;caret=0;
        }
        return Action::None;
    }
    size_t hallRow() const { return competitionAvailable ? 4 : 2; }
    void openSize() {if (step==Step::LandMass && sizesAvailable) {step=Step::Size;selected=size;}}
    bool naming() const {return step==Step::Leader || step==Step::Tribe;}
    void customIdentity(const Rules& rules,const std::string& id) {
        civilization=size_t(rules.civilization(id));
        leader=rules.civilizations.at(civilization).leader;tribe=rules.civilizations[civilization].name;
        step=Step::Tribe;edited=false;
    }
    void back() {
        switch (step) {
        case Step::Leader: case Step::Tribe: step=Step::Civilization;tribe.clear();selected=civilizationRow;break;
        case Step::Civilization: step=competitionAvailable ? Step::Competition : Step::Difficulty;
            selected=competitionAvailable ? competitionIndex : size_t(difficulty);break;
        case Step::Competition: step=Step::Difficulty;selected=size_t(difficulty);break;
        case Step::Difficulty: step=customize ? Step::Age : Step::Main;
            selected=customize ? size_t(world.age) : 0;break;
        case Step::Age: step=Step::Climate;selected=size_t(world.climate);break;
        case Step::Climate: step=Step::Temperature;selected=size_t(world.temperature);break;
        case Step::Temperature: step=Step::LandMass;selected=size_t(world.landMass);break;
        case Step::LandMass: step=Step::Main;selected=3;break;
        case Step::Size: step=Step::LandMass;selected=size_t(world.landMass);break;
        case Step::Main: if (resume) step=Step::Closed;break;
        default: break;
        }
    }
    size_t caret=0;
    void moveCaret(int delta) {
        if (!naming()) return;
        const auto& name=step==Step::Tribe ? tribe : leader;
        const size_t length=nameCharacters(name);
        if (!edited) caret=0;
        edited=true;caret=size_t(std::clamp(int64_t(caret)+delta,int64_t(0),int64_t(length)));
    }
    size_t caretByte(const std::string& value) const {
        size_t pos=0;
        for (size_t i=0;i<caret && pos<value.size();++i) {uint32_t code;if (!scrp::Utf8::next(value,pos,code)) break;}
        return pos;
    }
    void eraseCharacter(bool before) {
        if (!naming()) return;
        auto& name=step==Step::Tribe ? tribe : leader;
        if (!edited) caret=0;
        edited=true;
        if (before && !caret) return;
        if (before) --caret;
        const auto start=caretByte(name);size_t end=start;uint32_t code;
        if (scrp::Utf8::next(name,end,code)) name.erase(start,end-start);
    }
    void insertBlank(const Limits& limits) {
        if (!naming()) return;
        auto& name=step==Step::Tribe ? tribe : leader;
        if (nameCharacters(name)>=(step==Step::Tribe ? 11u : 13u) ||
            (step==Step::Leader && !Limits::allows(limits.leaderNameBytes,name.size()+1))) return;
        if (!edited) caret=0;
        edited=true;name.insert(caretByte(name),1,' ');
    }
    void input(const std::string& text,const Limits& limits) {
        if (!naming()) return;
        auto& name=step==Step::Tribe ? tribe : leader;
        for (size_t pos=0;pos<text.size();) {
            const size_t first=pos;uint32_t code;
            if (!scrp::Utf8::next(text,pos,code)) break;
            if (code<32 || code==127) continue;
            const size_t at=edited ? caretByte(name) : 0;
            size_t next=at;uint32_t old;
            if (edited && at<name.size()) scrp::Utf8::next(name,next,old);
            const size_t bytes=(edited ? name.size()-(next-at) : 0)+pos-first;
            const size_t maximum=step==Step::Tribe ? 11 : 13;
            if ((edited && at==name.size() && nameCharacters(name)>=maximum) ||
                (step==Step::Leader && !Limits::allows(limits.leaderNameBytes,bytes))) continue;
            if (!edited) {name.clear();caret=0;edited=true;}
            name.replace(at,next-at,text,first,pos-first);++caret;
        }
    }
    void backspace() {eraseCharacter(true);}
    bool open() const { return step!=Step::Closed; }
};
} // namespace firstdawn
