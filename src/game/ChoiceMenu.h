#pragma once
#include <algorithm>
#include <string>
#include <vector>

namespace firstdawn {
// DOS menus share their text measurements with their pointer hit regions.
struct ChoiceMenu {
    int x=0,y=0,w=0,h=0,line=8,visible=0,first=0;
    std::vector<std::string> heading,items;
    std::vector<bool> disabled,marked;
    bool help=false;
    template<class Measure>
    void layout(int left,int top,int lineHeight,int selected,bool withHelp,Measure measure) {
        x=left;y=top;line=lineHeight==9 ? 8 : std::max(1,lineHeight);help=withHelp;
        visible=std::min(int(items.size()),std::max(1,(192-y)/line-int(heading.size())));
        first=std::clamp(selected-visible+1,0,std::max(0,int(items.size())-visible));
        int longest=0;
        for (const auto& s:heading) longest=std::max(longest,measure(s));
        for (size_t i=0;i<items.size();++i) longest=std::max(longest,measure((i<marked.size() && marked[i] ? "^" : " ")+items[i]));
        w=std::max(1,std::min(320-x,longest+9));
        h=(int(heading.size())+visible)*line+7+(help ? 2 : 0);
        if (y+h>200) y=std::max(0,200-h);
    }
    std::string helpText;
    int rowY(int index) const {return y+5+(int(heading.size())+index-first)*line;}
    int hit(int px,int py) const {
        const int offset=py-(rowY(first)-1);
        return px>=x && px<x+w && offset>=0 && offset<visible*line ? first+offset/line : -1;
    }
};
}
