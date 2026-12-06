#pragma once
#include <algorithm>
#include <array>
#include <functional>
#include <string>
#include <vector>

namespace firstdawn {
// State of a DOS-style campaign message or list, including its return action.
struct CampaignDialog {
    struct Row {std::string text;std::function<void()> select{};bool enabled=true;
        int x=12,ink=1;std::string icon{};int advance=8;bool marked=false;};
    std::string title;
    std::vector<Row> rows;
    std::function<void()> back;
    std::string image,palette;
    std::array<int,4> crop{};
    int selected=0,first=0;
    bool note=false,errorNote=false,textOnly=false,newspaper=false,barMenu=false;
    enum class Book { Closed, Index, Reading, Facts };
    Book book=Book::Closed;
    enum class FilePage { Closed, Drive, Slots, Sources, WriteError, Receipt, Error };
    FilePage filePage=FilePage::Closed;
    int column=0,section=-1;
    std::string subject;
    std::function<void()> more;
    std::string messageAdvisor;
    std::array<int,2> messageAt{{-1,-1}},choiceAt{{-1,-1}};
    bool open() const {return !title.empty();}
    void show(std::string heading,std::vector<Row> content,std::function<void()> onBack={}) {
        title=std::move(heading);rows=std::move(content);back=std::move(onBack);selected=first=0;
        book=Book::Closed;filePage=FilePage::Closed;column=0;section=-1;subject.clear();more={};
        note=errorNote=textOnly=newspaper=barMenu=false;messageAdvisor.clear();messageAt=choiceAt={-1,-1};image.clear();palette.clear();crop={};
    }
    void move(int delta,int visible) {
        selected=std::clamp(selected+delta,0,std::max(0,int(rows.size())-1));
        first=std::clamp(first,std::max(0,selected-visible+1),selected);
    }
    void close() {
        auto action=std::move(back);*this={};if (action) action();
    }
    void activate() {
        if (rows.empty()) {close();return;}
        if (!rows[size_t(selected)].enabled) return;
        auto action=rows[size_t(selected)].select;
        if (action) {*this={};action();} else close();
    }
};
}
