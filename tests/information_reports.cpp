#define SDL_MAIN_HANDLED
#include "SeaWorld.h"
#include "game/Civilopedia.h"
#include "game/InformationReports.h"
#include "game/ReportView.h"
#include <cctype>
#include <filesystem>

using namespace fleettest;
namespace {
void catalog(const Rules& rules,const J& binding,const J& fixture) {
    scrp::Localization loc;std::string error;CHECK(loc.load("data/localization.json",&error,"en"));
    Civilopedia book(rules,loc,binding);
    for (const auto& group:fixture["catalog"].array) {
        CampaignDialog d;book.index(d);CHECK(d.rows.size()==6);
        d.selected=group["category"].asInt()+1;d.activate();
        for (const auto& page:group["pages"].array) {
            CHECK(d.book==CampaignDialog::Book::Index && d.rows.size()==size_t(page.at(0).asInt()));
            uint32_t hash=2166136261u;
            for (const auto& row:d.rows) {
                for (unsigned char c:row.text) hash=(hash^std::tolower(c))*16777619u;
                hash*=16777619u;
            }
            CHECK(hash==uint32_t(page.at(1).number));
            const auto label=d.rows.back().text;d.selected=int(d.rows.size())-1;d.activate();
            CHECK(d.title==label && d.book==CampaignDialog::Book::Facts);
            d.close();CHECK(d.rows[size_t(d.selected)].text==label);
            auto more=d.more;if (more) more();
        }
    }
    CampaignDialog d;book.article(d,0,"alphabet");CHECK(d.title=="Alphabet");
    auto link=std::find_if(d.rows.begin(),d.rows.end(),[](const auto& r){return bool(r.select);});
    CHECK(link!=d.rows.end());d.selected=int(link-d.rows.begin());d.activate();CHECK(d.title!="Alphabet");
    d.close();CHECK(d.title=="Alphabet");
    book.article(d,0,"alphabet",[]{},true);CHECK(d.textOnly && d.image.empty());
    book.article(d,3,"hills");CHECK(!d.textOnly);CHECK(!d.image.empty() && d.crop[2]==106);
    CHECK(std::any_of(d.rows.begin(),d.rows.end(),[](const auto& row){return row.text.find("Mining")!=std::string::npos;}));
}

void licensedCatalog() {
    CHECK(scrp::Vfs::mountDir("assets") && scrp::Vfs::mountDir("Source_Resources"));
    Rules rules;scrp::Localization loc;std::string error;
    CHECK(rules.load(error) && loc.load("data/localization.json",&error,"en"));
    const auto binding=read("assets/data/campaign.json");
    Civilopedia book(rules,loc,binding);civ1::ViewerConfig viewer;
    CHECK(civ1::loadViewerConfig(viewer,error));
    std::map<std::string,std::pair<int,int>> sizes;
    std::set<std::string> palettes;
    std::vector<std::string> missing;
    CHECK(civ1::verifyResourceBindings(missing)>150 && missing.empty());
    for (const auto& [key,topic]:binding["order_errors"].object) {
        CampaignDialog d;book.note(d,topic.str,{},true);
        CHECK(d.note && d.errorNote && !d.rows.empty());
    }
    CampaignDialog exchanged;book.article(exchanged,0,"alphabet",[]{},true);
    CHECK(exchanged.textOnly && exchanged.image.empty() && exchanged.more);
    auto facts=exchanged.more;facts();CHECK(exchanged.textOnly && exchanged.image.empty() && exchanged.book==CampaignDialog::Book::Facts);
    int articles=0,narratives=0,pictures=0;
    for (int kind=0;kind<=4;++kind) {
        CampaignDialog d;book.index(d);d.selected=kind+1;d.activate();
        const auto total=d.rows.size();
        for (size_t i=0;i<total;++i) {
            const auto title=d.rows[i].text;d.selected=int(i);d.activate();
            CHECK(d.title==title && d.section==kind);
            if (d.book==CampaignDialog::Book::Reading) {
                CHECK(!d.rows.empty() && d.more);++narratives;auto more=d.more;more();
            }
            CHECK(d.book==CampaignDialog::Book::Facts && !d.rows.empty());++articles;
            if (!d.image.empty()) {
                ++pictures;
                if (!sizes.count(d.image)) {
                    civ1::PicImage pic;std::string provenance;
                    CHECK(civ1::loadImage(d.image,viewer,pic,provenance,error));
                    sizes[d.image]={pic.image.width,pic.image.height};
                }
                if (palettes.insert(d.palette).second) {
                    std::vector<uint8_t> bytes;scrp::Palette palette{};
                    CHECK(scrp::Vfs::read(d.palette,bytes) && civ1::decodePalette(bytes,palette,error));
                }
                const auto [w,h]=sizes.at(d.image);
                CHECK(d.crop[0]>=0 && d.crop[0]<w-1 && d.crop[1]>=0 && d.crop[1]<h-1 && d.crop[2]>0 && d.crop[3]>0);
            }
            d.close();CHECK(d.selected==int(i) && d.rows[i].text==title);
        }
    }
    CHECK(articles==173 && narratives==161 && pictures==127);
    std::vector<uint8_t> bytes;CHECK(scrp::Vfs::read("HELP.TXT",bytes));
    const auto topics=civ1::decodeTextSections(bytes);CHECK(topics.size()==18);
    for (const auto& topic:topics) {
        CampaignDialog d;book.note(d,topic.first,"Rome");CHECK(d.note && !d.rows.empty());
        for (const auto& row:d.rows) CHECK(row.text.find("$US")==std::string::npos);
    }
    std::cout<<"Licensed catalog: 173 articles, 161 narratives, 127 illustrations, 18 command and advice topics\n";
    scrp::Vfs::unmountAll();
}

void cityOrder(const Rules& r,const Limits& limits,const J& fixture) {
    for (const auto& test:fixture["top"].array) {
        auto scene=json(R"({"setup":{"default_terrain":"grassland","units":[],"cities":[]},"commands":[]})");
        auto& cities=field(field(scene,"setup"),"cities");std::vector<CityOutput> outputs(test["sizes"].size());
        for (size_t i=0;i<outputs.size();++i) {
            auto c=json(R"({"id":1,"x":0,"y":8,"name":"Test","population":1,"production":"militia","buildings":[]})");
            field(c,"id")=number(int(i)+1);field(c,"x")=number(int(i)*4);field(c,"population")=test["sizes"].at(i);
            field(c,"name").str="Town "+std::to_string(i);
            for (size_t w=0;w<test["wonder_sites"].size();++w) if (test["wonder_sites"].at(w).asInt()==int(i)) {
                auto id=json(R"("")");id.str=r.buildings.at(24+w).id;field(c,"buildings").array.push_back(id);
            }
            outputs[i].happy=test["happy"].at(i).asInt();outputs[i].unhappy=test["unhappy"].at(i).asInt();
            cities.array.push_back(c);
        }
        auto game=start(r,limits,scene,true);const auto ranked=leadingCities(game,outputs);
        CHECK(ranked.size()==test["slots"].size());
        for (size_t i=0;i<ranked.size();++i) CHECK(ranked[i]==size_t(test["slots"].at(i).asInt()));
    }
}

void measures(const Rules& rules,const Limits& limits,const J& binding,const J& probe) {
    auto scene=json(R"({"setup":{"default_terrain":"grassland","explored":true,
        "known_technologies":["alphabet","writing","masonry","bronze_working"],
        "foreign_knowledge":[{"owner":2,"known":["medicine","literacy","masonry","bronze_working","pottery","currency"]}],
        "units":[{"id":1,"type":"militia","x":10,"y":10},{"id":2,"type":"settlers","x":11,"y":10},
                 {"id":3,"owner":2,"type":"militia","x":20,"y":10},{"id":4,"owner":2,"type":"militia","x":21,"y":10},
                 {"id":5,"owner":2,"type":"settlers","x":22,"y":10}],
        "cities":[{"id":10,"name":"Rome","x":10,"y":10,"population":4,"production":"militia","buildings":["granary","library"]},
                  {"id":11,"name":"Babylon","owner":2,"x":20,"y":10,"population":7,"production":"militia","buildings":["aqueduct","university"]}]},
        "commands":[]})");
    auto game=start(rules,limits,scene,true);auto state=game.snapshot();auto claims=json("[]");
    for (int x=10;x<18;++x) claims.array.push_back(json("["+std::to_string(10*rules.width+x)+",0]"));
    for (int x=20;x<24;++x) claims.array.push_back(json("["+std::to_string(10*rules.width+x)+",2]"));
    field(state,"land_claims")=claims;std::string error;CHECK(game.restore(state,error));
    CHECK(game.researchAdvanceCount()==5 && game.researchAdvanceCount(2)==7);
    CHECK(findKnownCity(game,"rOm")->id==10 && findKnownCity(game,"Bab")->id==11 && !findKnownCity(game,"Missing"));
    std::vector<CityOutput> out(2);
    for (size_t i=0;i<out.size();++i) {
        const auto& c=probe["cities"].at(i);auto& o=out[i];
        o.food=c.at(2).asInt();o.shields=c.at(3).asInt();o.trade=c.at(4).asInt();o.luxuries=c.at(5).asInt();
        o.taxes=c.at(6).asInt();o.happy=c.at(7).asInt();o.unhappy=c.at(8).asInt();
        o.pollutionChance=std::max(0,int(o.shields)-20);
    }
    const auto results=demographics(game,out,binding["information_reports"]);
    for (size_t i=0;i<results.size();++i) {
        const auto& row=results[i];
        CHECK((i==9 ? row.value/10 : row.value)==probe["metrics"].at(i).at(0).asInt());
        const int bestSlot=probe["ranks"].at(i).at(1).asInt();
        CHECK(game.participant(row.leader) && game.participant(row.leader)->slot==bestSlot);
        CHECK(row.leaderValue==probe["metrics"].at(i).at(size_t(bestSlot-1)).asInt());
        if (row.rank!=probe["ranks"].at(i).at(0).asInt()) {
            std::string roster;for (const auto& p:game.participants()) roster+=" "+std::to_string(p.owner)+"/"+std::to_string(p.slot);
            throw std::runtime_error("Metric "+std::to_string(i)+" rank "+std::to_string(row.rank)+" for roster"+roster);
        }
    }
    auto changed=state;field(changed,"military_losses")=json(R"([{"owner":0,"unit":"militia","count":3}])");
    CHECK(game.restore(changed,error) && game.combatLosses(0,rules.unit("militia"))==3);
    field(changed,"military_losses").array.push_back(field(changed,"military_losses").at(0));rejects(game,changed);
    erase(changed,"military_losses");erase(changed,"land_claims");CHECK(game.restore(changed,error));
    CHECK(!game.combatLosses(0,rules.unit("militia")) && game.tile(10,10)->landClaim==0);
}
}
int informationUI(bool licensed,bool keyboard);
int dosAdvisorPages(const char* resources,const char* saves,const std::filesystem::path& directory);
int main(int argc,char** argv) {try {
    if (argc==5 && std::string(argv[1])=="--dos-advisors") return dosAdvisorPages(argv[2],argv[3],argv[4]);
    if (argc==2) {
        const bool licensed=std::string(argv[1])=="--licensed-ui";
        const bool keyboard=std::string(argv[1])=="--keyboard";
        CHECK(licensed || keyboard || std::string(argv[1])=="--ui");
        if (licensed) licensedCatalog();
        return informationUI(licensed,keyboard);
    }
    CHECK(scrp::Vfs::mountDir("assets"));Rules rules;Limits limits;std::string error;
    CHECK(rules.load(error) && limits.load(error));
    const auto binding=read("assets/data/campaign.json"),fixture=read("tests/fixtures/information_reports.json");
    catalog(rules,binding,fixture);cityOrder(rules,limits,fixture);measures(rules,limits,binding,fixture["demographics"]);
    std::cout<<"Information report comparisons passed\n";return 0;
} catch (const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}}
