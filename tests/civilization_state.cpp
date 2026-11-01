#include "game/Game.h"
#include "DevelopmentWorld.h"
#include "scrp/Vfs.h"
#include <algorithm>
#include <iostream>
#include <stdexcept>
#include <tuple>

using namespace firstdawn;
using J=scrp::JsonValue;
static int checks=0;
#define CHECK(x) do {++checks;if (!(x)) throw std::runtime_error("Check failed at line "+std::to_string(__LINE__)+": " #x);} while(false)
J parsed(const std::string& text) {J value;CHECK(scrp::Json::parse(text,value));return value;}
J& field(J& value,const char* key) {for (auto& p:value.object) if (p.first==key) return p.second;throw std::runtime_error(key);}
void erase(J& value,const char* key) {value.object.erase(std::remove_if(value.object.begin(),value.object.end(),[&](const auto& p){return p.first==key;}),value.object.end());}
std::string encoded(const J& value) {std::string text;CHECK(scrp::Json::stringify(value,text));return text;}
bool same(const CityOutput& a,const CityOutput& b) {
    auto values=[](const CityOutput& c) {return std::tie(c.food,c.shields,c.trade,c.consumption,c.foodBox,c.specialists,
        c.luxuries,c.taxes,c.science,c.corruption,c.unhappy,c.happy,c.support,c.pollutionChance,c.disorder,c.worked,c.available);};
    return values(a)==values(b);
}

int main() {
    try {
        CHECK(scrp::Vfs::mountDir("assets"));Rules rules;Limits limits;std::string error;
        CHECK(rules.load(error));CHECK(limits.load(error));useDevelopmentWorld(rules);
        Game game(rules,limits);game.newGame(1,"romans",2);
        CHECK(game.scenario(parsed(R"({"setup":{
            "default_terrain":"river","explored":false,"units":[],"known_technologies":[],
            "foreign_knowledge":[{"owner":1,"known":["bronze_working","ceremonial_burial"]},{"owner":2,"known":["writing"]}],
            "tiles":[{"x":10,"y":10,"irrigation":true}],
            "cities":[
                {"id":10,"x":10,"y":10,"owner":1,"name":"Rival","population":6,"buildings":["palace","temple"]},
                {"id":20,"x":40,"y":30,"name":"Home","buildings":["palace"],"production":"settlers"},
                {"id":30,"x":60,"y":20,"owner":2,"name":"Other","buildings":["palace"]}
            ]},"commands":[]})"),error));
        const auto original=game.snapshot();const auto rival=game.cityOutput(10),other=game.cityOutput(30);
        CHECK(!game.tile(10,10)->explored);CHECK(rival.worked.size()==6);
        CHECK(rival.food==14 && rival.trade==7 && rival.taxes==3 && rival.science==4);
        CHECK(rival.happiness[0].mood.unhappy==3 && rival.unhappy==2);CHECK(game.canProduce(10,"phalanx"));
        CHECK(!game.canProduce(20,"phalanx"));CHECK(!game.canProduce(10,"library"));
        CHECK(game.canProduce(30,"library"));CHECK(!game.canProduce(20,"library"));

        // Difficulty changes food-box prices, but not the native rival mood baseline.
        auto difficulty=original;field(field(difficulty,"setup"),"difficulty")=parsed("4");
        CHECK(game.restore(difficulty,error));CHECK(game.cityOutput(10).unhappy==rival.unhappy);
        // Human government, discoveries, rates and exploration cannot change rival output.
        auto changed=original;field(changed,"government")=parsed("\"democracy\"");
        field(field(changed,"knowledge"),"known")=parsed(R"(["democracy","gunpowder","mysticism","industrialization"])");
        field(changed,"trade_rates")=parsed("[10,0,0]");
        for (auto& t:field(changed,"tiles").array) t.array[1].number=1;
        CHECK(game.restore(changed,error));CHECK(same(rival,game.cityOutput(10)));CHECK(same(other,game.cityOutput(30)));
        CHECK(game.canProduce(10,"militia"));CHECK(!game.canProduce(20,"militia"));
        CHECK(game.technologyEffect("temple_bonus")==1 && game.technologyEffect("temple_bonus",1)==0);
        CHECK(game.canGovern("democracy") && !game.canGovern("democracy",1));
        CHECK(game.government(1)==rules.defaultGovernment && game.tradeRates(1)==rules.economy.tradeRates);

        // Foreign policies have independent, persistent values and affect their own city.
        CHECK(game.restore(original,error));const auto human=game.cityOutput(20);
        CHECK(game.scenario(parsed(R"({"setup":{"foreign_economies":[
            {"owner":1,"government":"republic","trade_rates":[0,10,0]},
            {"owner":2,"government":"despotism","trade_rates":[0,0,10]}
        ]},"commands":[]})"),error));
        CHECK(game.government()==rules.defaultGovernment && game.government(1)=="republic");
        const auto republican=game.cityOutput(10);
        CHECK(republican.food==15 && republican.trade==14 && republican.taxes==14 && republican.science==0);
        CHECK(same(human,game.cityOutput(20)));CHECK(game.cityOutput(30).taxes==0 && game.cityOutput(30).science==other.trade);
        CHECK(game.scenario(parsed(R"({"setup":{"foreign_knowledge":[
            {"owner":1,"known":["mysticism","gunpowder"]},{"owner":2,"known":["writing"]}
        ]},"commands":[]})"),error));
        CHECK(game.cityOutput(10).unhappy==1 && !game.canProduce(10,"militia"));
        CHECK(game.canProduce(20,"militia") && !game.knows("mysticism"));
        CHECK(game.technologyEffect("temple_bonus",1)==1);

        // Availability queries do not grant the human command authority.
        const auto beforeOrder=encoded(game.snapshot());CHECK(game.canProduce(30,"library"));
        CHECK(!game.apply({Order::Production,0,0,0,"library",30},error));
        CHECK(encoded(game.snapshot())==beforeOrder);
        Game resumed(rules,limits);CHECK(resumed.restore(game.snapshot(),error));
        CHECK(encoded(game.snapshot())==encoded(resumed.snapshot()));CHECK(same(game.cityOutput(10),resumed.cityOutput(10)));
        CHECK(game.apply({Order::EndTurn},error));CHECK(resumed.apply({Order::EndTurn},error));
        CHECK(encoded(game.snapshot())==encoded(resumed.snapshot()));

        // Old snapshots start rivals from JSON policy defaults, not the human's state.
        auto legacy=changed;erase(legacy,"foreign_economies");CHECK(resumed.restore(legacy,error));
        CHECK(resumed.government(1)==rules.defaultGovernment && resumed.tradeRates(1)==rules.economy.tradeRates);
        CHECK(same(rival,resumed.cityOutput(10)));
        auto manual=original;
        field(field(manual,"cities").array[0],"labor")=parsed(R"({"mode":"manual","tiles":[[9,8]],"specialists":[]})");
        CHECK(resumed.restore(manual,error));CHECK(!resumed.tile(9,8)->explored);
        CHECK(resumed.cityOutput(10).worked.size()==1);CHECK(resumed.apply({Order::EndTurn},error));
        CHECK(resumed.cities()[0].workers.size()==1);

        // Human-wide wonders work even when the first city in the roster is foreign.
        auto wonder=original;field(field(wonder,"cities").array[1],"buildings")=parsed(R"(["palace","pyramids","great_library"])");
        field(wonder,"foreign_knowledge")=parsed(R"([{"owner":1,"known":["bronze_working"]},{"owner":2,"known":["bronze_working"]}])");
        CHECK(resumed.restore(wonder,error));CHECK(resumed.canGovern("democracy"));CHECK(!resumed.canGovern("democracy",1));
        CHECK(resumed.apply({Order::EndTurn},error));CHECK(resumed.knows("bronze_working"));
        field(field(wonder,"cities").array[1],"buildings")=parsed(R"(["palace"])");
        field(field(wonder,"cities").array[0],"buildings")=parsed(R"(["palace","pyramids","great_library"])");
        CHECK(resumed.restore(wonder,error));CHECK(!resumed.canGovern("democracy") && resumed.canGovern("democracy",1));
        CHECK(resumed.apply({Order::EndTurn},error));CHECK(!resumed.knows("bronze_working"));

        // Government support costs and population pollution follow the city's owner.
        CHECK(resumed.restore(original,error));
        CHECK(resumed.scenario(parsed(R"({"setup":{"units":[
            {"id":101,"type":"settlers","x":13,"y":10,"owner":1,"home":10},
            {"id":102,"type":"militia","x":13,"y":10,"owner":1,"home":10}
        ]},"commands":[]})"),error));
        const auto supported=resumed.cityOutput(10);CHECK(supported.support==0 && supported.consumption==13);
        CHECK(resumed.scenario(parsed(R"({"setup":{"foreign_economies":[
            {"owner":1,"government":"republic","trade_rates":[0,4,6]}
        ]},"commands":[]})"),error));
        CHECK(resumed.cityOutput(10).support==2 && resumed.cityOutput(10).consumption==14);
        auto polluted=original;field(field(polluted,"cities").array[0],"population")=scrp::Json::uint64Value(100);
        field(field(polluted,"knowledge"),"known")=parsed(R"(["automobile","industrialization","mass_production","plastics"])");
        CHECK(resumed.restore(polluted,error));CHECK(resumed.cityOutput(10).pollutionChance==0);
        field(polluted,"foreign_knowledge")=parsed(R"([{"owner":1,"known":["automobile","industrialization","mass_production","plastics"]}])");
        CHECK(resumed.restore(polluted,error));CHECK(resumed.cityOutput(10).pollutionChance>=80);

        // Reject malformed policies without publishing a partial restore or scenario.
        const auto stable=encoded(game.snapshot());
        for (const auto* invalid:{"null","{}","[null]",
            R"([{"owner":0,"government":"despotism","trade_rates":[0,4,6]}])",
            R"([{"owner":99,"government":"despotism","trade_rates":[0,4,6]}])",
            R"([{"owner":1.5,"government":"despotism","trade_rates":[0,4,6]}])",
            R"([{"owner":1,"government":"missing","trade_rates":[0,4,6]}])",
            R"([{"owner":1,"government":"despotism","trade_rates":[0,4,5]}])",
            R"([{"owner":1,"government":"despotism","trade_rates":[-1,5,6]}])",
            R"([{"owner":1,"government":"despotism","trade_rates":[0,11,-1]}])",
            R"([{"owner":1,"government":"despotism","trade_rates":[0,4.5,5.5]}])",
            R"([{"owner":1,"government":"despotism","trade_rates":[0,"4",6]}])",
            R"([{"owner":1,"government":"despotism","trade_rates":[0,10]}])",
            R"([{"owner":1,"government":"despotism"}])",
            R"([{"owner":1,"trade_rates":[0,4,6]}])",
            R"([{"owner":1,"government":"despotism","trade_rates":[0,4,6],"typo":0}])",
            R"([{"owner":1,"government":"despotism","trade_rates":[0,4,6]},{"owner":1,"government":"republic","trade_rates":[0,4,6]}])"}) {
            auto bad=game.snapshot();field(bad,"foreign_economies")=parsed(invalid);
            CHECK(!game.restore(bad,error));CHECK(encoded(game.snapshot())==stable);
            CHECK(!game.scenario(parsed(std::string("{\"setup\":{\"foreign_economies\":")+invalid+"},\"commands\":[]}"),error));
            CHECK(encoded(game.snapshot())==stable);
        }
        auto duplicate=game.snapshot();auto& nation=field(duplicate,"foreign_economies").array.front();
        nation.object.emplace_back("owner",parsed("2"));
        CHECK(!game.restore(duplicate,error));CHECK(encoded(game.snapshot())==stable);
        game.newGame(2);CHECK(game.snapshot()["foreign_economies"].size()==0);
        CHECK(game.government(1)==rules.defaultGovernment && game.tradeRates(1)==rules.economy.tradeRates);
        std::cout<<"Civilization state: "<<checks<<" checks passed\n";return 0;
    } catch (const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
}
