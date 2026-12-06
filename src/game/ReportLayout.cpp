#include "ReportLayout.h"
#include <algorithm>

namespace firstdawn {
PowerPlot powerPlot(const PowerStandingRules& p,uint64_t turn,const PowerHistory& history,const std::vector<bool>& visible) {
    PowerPlot plot;
    const uint64_t span=uint64_t(p.turnsPerSample)*p.graphSamples;
    const uint64_t step=(span+11)/12;
    for (uint64_t t=0;t<=std::min(turn,span);t+=step)
        plot.ticks.push_back({t,4+int(t*300/span),(t/step)%2==0});
    const auto end=history.lower_bound(unsigned(std::min<uint64_t>(turn/p.turnsPerSample,p.graphSamples)));
    for (auto row=history.begin();row!=end;++row)
        for (size_t i=0;i<visible.size();++i) if (visible[i])
            plot.maximum=std::max(plot.maximum,int(row->second.at(i)));
    for (size_t i=0;i<visible.size();++i) {
        if (!visible[i]) continue;
        int previousX=4,previousY=192;
        unsigned next=0;
        for (auto row=history.begin();row!=end;++row) {
            const int x=4+int(uint64_t(row->first)*300/p.graphSamples);
            const int y=192-180*row->second.at(i)/plot.maximum;
            // A migrated save can start mid-campaign. Never connect across missing observations.
            if (row->first!=next) {previousX=x;previousY=y;}
            plot.lines.push_back({int(i)+1,previousX,previousY,x,y});
            previousX=x;previousY=y;next=row->first+1;
        }
    }
    return plot;
}

ScoreLayout scoreLayout(const ScoreDetails& details,bool ship,bool bonuses) {
    ScoreLayout layout;
    constexpr int perRow=35;
    // At the densest DOS spacing fewer than 200 rows can fit on a 200-line screen.
    constexpr unsigned capacity=perRow*200;
    unsigned count=0;
    for (const auto& city:details.cities) for (auto group:city.groups)
        count+=unsigned(std::min<uint64_t>(group,capacity-count));
    const int rows=int((count+perRow-1)/perRow);
    const int footer=16+10+(ship ? 10 : 0)+(bonuses ? 10 : 0);
    const int wonderCount=int(std::min<size_t>(details.wonders.size(),2*((185-26-footer)/8)));
    const int wonderRows=(wonderCount+1)/2;
    auto totalLine=[&](int portraitRows,int pitch) {
        const int y=26+portraitRows*pitch+16+wonderRows*std::max(8,pitch+2)+10+(ship ? 10 : 0);
        return y+(bonuses && y<184 ? 10 : 0);
    };
    int step=8;
    while (step>1 && totalLine(rows,step)>=186) --step;
    const int wonderStep=std::max(8,step+2);
    int visibleRows=rows;
    while (visibleRows>0 && totalLine(visibleRows,step)>=186) --visibleRows;
    const size_t limit=size_t(std::max(0,visibleRows))*perRow;
    for (const auto& city:details.cities) {
        for (size_t group=0;group<city.groups.size();++group) {
            const auto visible=std::min<uint64_t>(city.groups[group],limit-layout.portraits.size());
            layout.moreCitizens|=visible<city.groups[group];
            for (uint64_t i=0;i<visible;++i) {
                int sprite=int(2*group+i%2);
                if (group==3) {
                    const auto role=city.roles.find(i);
                    sprite=6+(role==city.roles.end() ? 0 : int(role->second));
                }
                const int index=int(layout.portraits.size()),y=26+(index/perRow+1)*step;
                layout.portraits.push_back({sprite,16+((y/2)&4)+8*(index%perRow),y});
            }
        }
    }
    int y=26+visibleRows*step+16;
    layout.achievementsY=y;
    for (int i=0;i<wonderCount;++i) {
        if (!(i%2)) y+=wonderStep;
        layout.wonders.push_back({details.wonders[size_t(i)],16+(i%2)*152,y-2});
    }
    layout.moreWonders=details.wonders.size()>layout.wonders.size();
    y+=10;
    if (ship) {layout.shipY=y;y+=10;}
    if (bonuses && y<184) {layout.bonusesY=y;y+=10;}
    layout.totalY=y;
    return layout;
}
}
