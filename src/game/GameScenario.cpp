#include "Game.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <set>
#include <stdexcept>

namespace firstdawn {
namespace {
using J = scrp::JsonValue;
J number(double n) { J value; value.type=J::Type::Number; value.number=n; return value; }
J text(const std::string& s) { J value; value.type=J::Type::String; value.str=s; return value; }
J array() { J value; value.type=J::Type::Array; return value; }
J boolean(bool b) { J value; value.type=J::Type::Bool; value.boolean=b; return value; }
J& field(J& value,const char* key) {
    for (auto& entry:value.object) if (entry.first==key) return entry.second;
    value.object.emplace_back(key,J{}); return value.object.back().second;
}
void fields(const J& node,std::initializer_list<const char*> allowed) {
    if (!node.isObject()) throw std::runtime_error("Scenario entry must be an object");
    std::set<std::string> seen;
    for (const auto& entry:node.object) {
        if (!seen.insert(entry.first).second ||
            std::none_of(allowed.begin(),allowed.end(),[&](const char* key){return entry.first==key;}))
            throw std::runtime_error("Unknown or duplicate scenario field: "+entry.first);
    }
}
int integer(const J& node,const char* key,int low,int high) {
    const auto& value=node[key];
    if (value.type!=J::Type::Number || !std::isfinite(value.number) || std::floor(value.number)!=value.number ||
        value.number<low || value.number>high) throw std::runtime_error(std::string("Invalid scenario integer: ")+key);
    return int(value.number);
}
uint64_t counter(const J& node,const char* key) {
    uint64_t value;
    if (!scrp::Json::readUInt64(node[key],value)) throw std::runtime_error(std::string("Invalid scenario counter: ")+key);
    return value;
}
std::string string(const J& node,const char* key) {
    if (node[key].type!=J::Type::String) throw std::runtime_error(std::string("Invalid scenario string: ")+key);
    return node[key].str;
}
bool flag(const J& node,const char* key) {
    if (node[key].type!=J::Type::Bool) throw std::runtime_error(std::string("Invalid scenario flag: ")+key);
    return node[key].boolean;
}
void defaultField(J& node,const char* key,J value) {
    if (!node.contains(key)) field(node,key)=std::move(value);
}
void applySetup(Game& game,const J& setup,std::string& error) {
    fields(setup,{"default_terrain","terrain_rectangles","explored","tiles","huts","units","cities","random_state","money","capital","capital_meridian","government","government_transition","foreign_knowledge","foreign_treasuries","foreign_economies","foreign_research","foreign_exploration","peace_treaties","nuclear_warnings","surprise_attacks","rival_spacecraft","rival_contacts","hostilities","diplomatic_contacts","audience","known_technologies","campaign_turns","turn","year","discovery_origins","power_rankings","peace_turns","future_technologies","spaceship","player_spacecraft","unfitted_ship_parts","space_arrival","spaceship_landing","palace_awards","palace_sections","round_treasury"});
    auto saved=game.snapshot(); const auto& rules=game.rules();
    // A supplied position starts its own history, including any pre-existing cities.
    const bool newTerrain=setup.contains("default_terrain") || setup.contains("terrain_rectangles");
    saved.object.erase(std::remove_if(saved.object.begin(),saved.object.end(),[&](const auto& p) {
        return (setup.contains("spaceship") && !setup.contains("player_spacecraft") && p.first=="player_spacecraft") ||
               ((newTerrain || setup.contains("units") || setup.contains("cities")) && p.first=="land_claims") ||
               (setup.contains("units") && p.first=="military_losses") ||
               (setup.contains("cities") && p.first=="population_census") || p.first=="campaign_history" || p.first=="power_history" || (setup.contains("cities") && p.first=="allocated_city_name_slots") ||
               ((newTerrain || setup.contains("cities") || setup.contains("huts")) && p.first=="reduced_hut_sites") ||
               ((newTerrain || setup.contains("units") || setup.contains("cities") || setup.contains("huts")) && p.first=="pending_tribe") ||
               (newTerrain && (p.first=="land_route_field" || p.first=="tribal_huts" || p.first=="river_bends")) ||
               ((newTerrain || setup.contains("tiles")) && p.first=="replacement_sites");
    }),saved.object.end());
    auto& tiles=field(saved,"tiles");
    if (tiles.size()!=size_t(rules.width)*size_t(rules.height)) throw std::runtime_error("Scenario setup requires a game in progress");
    auto paint=[&](const std::string& terrain,int x,int y,int width,int height) {
        if (rules.terrain(terrain)<0) throw std::runtime_error("Unknown scenario terrain");
        for (int row=y;row<y+height;++row) for (int col=x;col<x+width;++col) {
            auto& cell=tiles.array[size_t(row)*rules.width+col];
            if (cell.size()==9) cell.array.pop_back();
            cell.array[0]=text(terrain);
            for (size_t i=2;i<cell.size();++i) cell.array[i]=number(0);
        }
    };
    if (setup.contains("default_terrain")) paint(string(setup,"default_terrain"),0,0,rules.width,rules.height);
    if (setup.contains("terrain_rectangles")) {
        const auto& rectangles=setup["terrain_rectangles"];
        if (!rectangles.isArray()) throw std::runtime_error("Scenario terrain rectangles must be an array");
        for (const auto& rect:rectangles.array) {
            fields(rect,{"x","y","width","height","terrain"});
            const int x=integer(rect,"x",0,rules.width-1),y=integer(rect,"y",0,rules.height-1);
            paint(string(rect,"terrain"),x,y,integer(rect,"width",1,rules.width-x),integer(rect,"height",1,rules.height-y));
        }
    }
    if (setup.contains("explored")) {
        const bool explored=flag(setup,"explored");
        for (auto& cell:tiles.array) {cell.array[1]=number(explored ? 1 : 0);if (!explored && cell.size()==9) cell.array.pop_back();}
    }
    if (setup.contains("tiles")) {
        if (!setup["tiles"].isArray()) throw std::runtime_error("Scenario tiles must be an array");
        std::set<size_t> patched;
        for (const auto& node:setup["tiles"].array) {
            fields(node,{"x","y","terrain","explored","road","irrigation","mine","pollution","railroad","fortress"});
            const int x=integer(node,"x",0,rules.width-1), y=integer(node,"y",0,rules.height-1);
            const size_t index=size_t(y)*size_t(rules.width)+size_t(x);
            if (!patched.insert(index).second) throw std::runtime_error("Duplicate scenario tile");
            auto& cell=tiles.array[index];
            if (node.contains("terrain")) cell.array[0]=text(string(node,"terrain"));
            size_t i=1;
            for (const auto* key:{"explored","road","irrigation","mine","pollution","railroad","fortress"}) {
                if (node.contains(key)) cell.array[i]=number(flag(node,key) ? 1 : 0);
                ++i;
            }
        }
    }
    if (setup.contains("huts")) {
        if (!setup["huts"].isArray()) throw std::runtime_error("Scenario huts must be an array");
        auto sites=array();
        for (const auto& hut:setup["huts"].array) {
            fields(hut,{"x","y"});
            const int x=integer(hut,"x",0,rules.width-1),y=integer(hut,"y",0,rules.height-1);
            sites.array.push_back(scrp::Json::uint64Value(size_t(y)*rules.width+x));
        }
        field(saved,"tribal_huts")=std::move(sites);
    }
    if (setup.contains("units")) {
        if (!setup["units"].isArray()) throw std::runtime_error("Scenario units must be an array");
        auto units=array();
        for (auto node:setup["units"].array) {
            fields(node,{"id","type","x","y","owner","moves","activity","veteran","fuel","home","transport","land_destination","goto_destination","return_to_base","roster_slot","stack_order","seen_by"});
            const int type=rules.unit(string(node,"type"));
            if (type<0) throw std::runtime_error("Unknown scenario unit type");
            defaultField(node,"owner",number(0));
            defaultField(node,"moves",number(rules.units[size_t(type)].movement));
            defaultField(node,"activity",text("active"));
            defaultField(node,"fuel",number(rules.units[size_t(type)].fuel));
            if (node.contains("veteran")) field(node,"veteran")=number(flag(node,"veteran") ? 1 : 0);
            units.array.push_back(std::move(node));
        }
        field(saved,"units")=std::move(units);
    }
    if (setup.contains("cities")) {
        if (!setup["cities"].isArray()) throw std::runtime_error("Scenario cities must be an array");
        auto cities=array();
        for (auto node:setup["cities"].array) {
            fields(node,{"id","x","y","name","owner","population","food","food_deficit","shields","production","buildings","walls","planning_slot","trade_routes","local_trade","labor","celebrating","disorder_turns","auto_production"});
            defaultField(node,"owner",number(0));
            defaultField(node,"population",scrp::Json::uint64Value(1));
            defaultField(node,"buildings",array());
            if (!node["buildings"].isArray()) throw std::runtime_error("Scenario buildings must be an array");
            bool walls=false;
            for (const auto& id:node["buildings"].array) {
                const int building=rules.building(id.asString());
                if (id.type!=J::Type::String || building<0) throw std::runtime_error("Unknown scenario building");
                walls=walls || rules.buildings[size_t(building)].walls;
            }
            defaultField(node,"walls",boolean(walls));
            cities.array.push_back(std::move(node));
        }
        field(saved,"cities")=std::move(cities);
        if (saved.contains("garrison_requests")) field(saved,"garrison_requests")=array();
        field(saved,"capital")=scrp::Json::uint64Value(0);
    }
    for (const auto* key:{"random_state","money","capital","capital_meridian","turn","peace_turns","future_technologies"}) if (setup.contains(key)) {
        counter(setup,key); field(saved,key)=setup[key];
    }
    if(setup.contains("year")) field(saved,"year")=setup["year"];
    for (const auto* key:{"spaceship","player_spacecraft","unfitted_ship_parts","space_arrival","spaceship_landing","palace_awards","palace_sections","round_treasury"}) if (setup.contains(key)) field(saved,key)=setup[key];
    if(setup.contains("power_rankings"))field(saved,"power_rankings")=setup["power_rankings"];
    for (const auto* key:{"government","government_transition","foreign_knowledge","foreign_treasuries","foreign_economies","foreign_research","foreign_exploration","peace_treaties","nuclear_warnings","surprise_attacks","rival_spacecraft","rival_contacts","hostilities","diplomatic_contacts","audience","discovery_origins"}) if (setup.contains(key)) field(saved,key)=setup[key];
    if (setup.contains("known_technologies")) field(field(saved,"knowledge"),"known")=setup["known_technologies"];
    if (setup.contains("known_technologies") || setup.contains("foreign_knowledge")) {
        for (const auto key:{"starting_knowledge","advance_sources"}) if (saved.contains(key)) {
            auto& entries=field(saved,key).array;
            entries.erase(std::remove_if(entries.begin(),entries.end(),[&](const auto& record) {
                return record["owner"].asInt()==0 ? setup.contains("known_technologies") : setup.contains("foreign_knowledge");
            }),entries.end());
        }
    }
    if (setup.contains("campaign_turns"))
        field(field(saved,"setup"),"campaign_turns")=boolean(flag(setup,"campaign_turns"));
    auto nextId=counter(saved,"next_id");
    for (const auto* key:{"units","cities"}) for (const auto& entity:saved[key].array) {
        const auto id=counter(entity,"id");
        if (id==UINT64_MAX) throw std::runtime_error("Scenario entity ID leaves no next ID");
        nextId=std::max(nextId,id+1);
    }
    field(saved,"next_id")=scrp::Json::uint64Value(nextId);
    if (!game.restore(saved,error)) throw std::runtime_error("Invalid scenario setup: "+error);
}
} // namespace

bool Game::scenario(const scrp::JsonValue& script,std::string& error,bool setupOnly) {
    try {
        if (!script.isObject() || !script["commands"].isArray()) throw std::runtime_error("Invalid scenario");
        Game next=*this;
        if (script.contains("setup")) applySetup(next,script["setup"],error);
        if (setupOnly) {*this=std::move(next);error.clear();return true;}
        for (const auto& node:script["commands"].array) {
            fields(node,{"order","unit","city","dx","dy","x","y","name","item","technology","luxury","tax","index","accepted","expect_battle"});
            Command command{Order::EndTurn}; const auto kind=string(node,"order");
            if (kind=="move" || kind=="embark" || kind=="work_tile") {
                command.order=kind=="move" ? Order::Move : kind=="embark" ? Order::Embark : Order::WorkTile;
                command.dx=integer(node,"dx",INT32_MIN,INT32_MAX);command.dy=integer(node,"dy",INT32_MIN,INT32_MAX);
                if (node.contains("name")) command.name=string(node,"name");
            }
            else if (kind=="goto" || kind=="air_strike") {
                command.order=kind=="goto" ? Order::GoTo : Order::AirStrike;
                command.dx=integer(node,"x",0,rules_.width-1);command.dy=integer(node,"y",0,rules_.height-1);
            }
            else if (kind=="return_to_base") command.order=Order::ReturnToBase;
            else if (kind=="home_city") command.order=Order::HomeCity;
            else if (kind=="disband") command.order=Order::Disband;
            else if (kind=="trade" || kind=="help_wonder" || kind=="embassy" || kind=="investigate" ||
                     kind=="steal_technology" || kind=="sabotage" || kind=="bribe" || kind=="incite") {
                static const std::map<std::string,Order> missions={{"trade",Order::Trade},{"help_wonder",Order::HelpWonder},
                    {"embassy",Order::Embassy},{"investigate",Order::Investigate},{"steal_technology",Order::StealTechnology},
                    {"sabotage",Order::Sabotage},{"bribe",Order::Bribe},{"incite",Order::Incite}};
                command.order=missions.at(kind);command.dx=integer(node,"dx",-1,1);command.dy=integer(node,"dy",-1,1);
                if (node.contains("name")) command.name=string(node,"name");
            }
            else if (kind=="found_city") {command.order=Order::FoundCity;command.name=node.contains("name") ? string(node,"name") : std::string{};}
            else if (kind=="launch") command.order=Order::Launch;
            else if (kind=="ship_part") {command.order=Order::ShipPart;command.dx=integer(node,"index",0,5);}
            else if (kind=="auto_production") command.order=Order::AutoProduction;
            else if (kind=="rename_city") {command.order=Order::RenameCity;command.name=string(node,"name");}
            else if (kind=="audience") {command.order=Order::Audience;command.dx=integer(node,"dx",1,int(rules_.civilizations.size())-1);command.name=string(node,"name");}
            else if (kind=="government") {command.order=Order::Government;command.name=string(node,"name");}
            else if (kind=="retire") command.order=Order::Retire;
            else if (kind=="year_limit_choice") {command.order=Order::YearLimitChoice;command.name=string(node,"name");}
            else if (kind=="peace") {command.order=Order::Peace;command.dx=integer(node,"dx",1,int(rules_.civilizations.size())-1);command.name=string(node,"name");}
            else if (kind=="production") {command.order=Order::Production;command.name=string(node,"item");}
            else if (kind=="buy_production") command.order=Order::BuyProduction;
            else if (kind=="sell_building") {command.order=Order::SellBuilding;command.name=string(node,"item");}
            else if (kind=="research") {command.order=Order::Research;command.name=string(node,"technology");}
            else if (kind=="trade_rates") {command.order=Order::TradeRates;command.dx=integer(node,"luxury",0,10);command.dy=integer(node,"tax",0,10);}
            else if (kind=="wait") command.order=Order::Wait;
            else if (kind=="skip") command.order=Order::Skip;
            else if (kind=="sentry") command.order=Order::Sentry;
            else if (kind=="fortify") command.order=Order::Fortify;
            else if (kind=="activate") command.order=Order::Activate;
            else if (kind=="road") command.order=Order::Road;
            else if (kind=="railroad") command.order=Order::Railroad;
            else if (kind=="fortress") command.order=Order::Fortress;
            else if (kind=="irrigate") command.order=Order::Irrigate;
            else if (kind=="mine") command.order=Order::Mine;
            else if (kind=="clean_pollution") command.order=Order::CleanPollution;
            else if (kind=="pillage") {command.order=Order::Pillage;if (node.contains("name")) command.name=string(node,"name");}
            else if (kind=="auto_workers") command.order=Order::AutoWorkers;
            else if (kind=="unload") command.order=Order::Unload;
            else if (kind=="cycle_specialist") {command.order=Order::CycleSpecialist;command.citizen=counter(node,"index");}
            else if (kind!="end_turn") throw std::runtime_error("Unknown scenario order");
            command.unit=next.units_.empty() ? 0 : next.units_.front().id;
            if (node.contains("unit")) command.unit=counter(node,"unit");
            if (node.contains("city")) command.city=counter(node,"city");
            const bool expected=node.contains("accepted") ? flag(node,"accepted") : true;
            if (node.contains("expect_battle")) next.worldActions_.clear();
            const bool accepted=next.apply(command,error);
            if (accepted!=expected) throw std::runtime_error("Unexpected scenario result: "+error);
            if (node.contains("expect_battle")) {
                const auto& battle=node["expect_battle"];
                fields(battle,{"attacker","x","y","won"});
                const auto attacker=counter(battle,"attacker");
                const int x=integer(battle,"x",0,rules_.width-1),y=integer(battle,"y",0,rules_.height-1);
                const auto won=battle.contains("won") ? std::optional<bool>(flag(battle,"won")) : std::nullopt;
                if (!accepted || std::none_of(next.worldActions().begin(),next.worldActions().end(),[&](const WorldAction& action) {
                    return action.kind==WorldActionKind::Battle && action.actor==attacker && action.x==x && action.y==y &&
                           (!won || action.attackerWon==*won);
                })) throw std::runtime_error("Expected scenario battle at "+std::to_string(x)+","+std::to_string(y));
            }
        }
        if (script.contains("expect")) {
            fields(script["expect"],{"turn","units","unit_positions","absent_units","cities","city_owners","city_history","city_yields","tile_improvements","money","outcome","conquest_score","year_limit_choice","continued_after_year_limit","score","rating"});
            if (script["expect"].contains("city_history")) {
                const auto& rows=script["expect"]["city_history"];
                if (!rows.isArray()) throw std::runtime_error("Scenario city history must be an array");
                for (const auto& row:rows.array) {
                    fields(row,{"kind","turn","nation","name","x","y"});
                    const auto kind=string(row,"kind"),name=string(row,"name"),nation=string(row,"nation");
                    if (kind!="found" && kind!="capture") throw std::runtime_error("Unknown scenario city history kind");
                    const auto type=kind=="found" ? HistoryKind::Found : HistoryKind::Capture;
                    const auto turn=counter(row,"turn");
                    const int x=integer(row,"x",0,rules_.width-1),y=integer(row,"y",0,rules_.height-1);
                    if (std::none_of(next.history().events.begin(),next.history().events.end(),[&](const HistoryEvent& event) {
                        return event.kind==type && event.turn==turn && event.detail==name && event.nation==nation && event.x==x && event.y==y;
                    })) throw std::runtime_error("Missing scenario city history for "+name+" on turn "+std::to_string(turn));
                }
            }
            if (script["expect"].contains("city_yields")) {
                const auto& yields=script["expect"]["city_yields"];
                if (!yields.isArray()) throw std::runtime_error("Scenario city yields must be an array");
                for (const auto& row:yields.array) {
                    fields(row,{"id","food","shields","trade"});const auto id=counter(row,"id");
                    if (std::none_of(next.cities_.begin(),next.cities_.end(),[&](const City& c){return c.id==id;}))
                        throw std::runtime_error("Unknown scenario yield city");
                    const auto out=next.cityOutput(id);
                    if (out.food!=counter(row,"food") || out.grossShields!=counter(row,"shields") || out.trade!=counter(row,"trade"))
                        throw std::runtime_error("Scenario city yields mismatch for city "+std::to_string(id));
                }
            }
            if (script["expect"].contains("absent_units")) {
                const auto& absent=script["expect"]["absent_units"];
                if (!absent.isArray()) throw std::runtime_error("Scenario absent units must be an array");
                for (const auto& value:absent.array) {
                    EntityId id=0;
                    if (!scrp::Json::readUInt64(value,id) || !id) throw std::runtime_error("Invalid scenario absent unit");
                    if (next.unit(id)) throw std::runtime_error("Scenario expected unit to be absent: "+std::to_string(id));
                }
            }
            if (script["expect"].contains("unit_positions")) {
                const auto& positions=script["expect"]["unit_positions"];
                if (!positions.isArray()) throw std::runtime_error("Scenario unit positions must be an array");
                for (const auto& position:positions.array) {
                    fields(position,{"id","x","y","fuel","moves","return_to_base","activity"});
                    const auto id=counter(position,"id");
                    const int x=integer(position,"x",0,rules_.width-1),y=integer(position,"y",0,rules_.height-1);
                    const auto* u=next.unit(id);
                    if (!u || u->x!=x || u->y!=y) throw std::runtime_error("Scenario position mismatch for unit "+std::to_string(id));
                    if (position.contains("activity")) {
                        const char* activity=u->activity==Activity::Active ? "active" : u->activity==Activity::Sentry ? "sentry" :
                            u->activity==Activity::Fortified ? "fortified" : u->activity==Activity::Fortifying ? "fortifying" : "working";
                        if (string(position,"activity")!=activity) throw std::runtime_error("Scenario activity mismatch for unit "+std::to_string(id));
                    }
                    if ((position.contains("fuel") && u->fuel!=integer(position,"fuel",0,INT32_MAX)) ||
                        (position.contains("moves") && u->moves!=integer(position,"moves",0,INT32_MAX)) ||
                        (position.contains("return_to_base") && u->returningToBase!=flag(position,"return_to_base")))
                        throw std::runtime_error("Scenario flight state mismatch for unit "+std::to_string(id));
                }
            }
            if (script["expect"].contains("tile_improvements")) {
                const auto& tiles=script["expect"]["tile_improvements"];
                if (!tiles.isArray()) throw std::runtime_error("Scenario tile improvements must be an array");
                for (const auto& expected:tiles.array) {
                    fields(expected,{"x","y","road","irrigation","mine","pollution","railroad","fortress"});
                    const auto* tile=next.tile(integer(expected,"x",0,rules_.width-1),integer(expected,"y",0,rules_.height-1));
                    for (const auto& item:std::initializer_list<std::pair<const char*,bool>>{
                            {"road",tile->road},{"irrigation",tile->irrigation},{"mine",tile->mine},
                            {"pollution",tile->pollution},{"railroad",tile->railroad},{"fortress",tile->fortress}}) {
                        if (expected.contains(item.first) && flag(expected,item.first)!=item.second)
                            throw std::runtime_error(std::string("Scenario tile mismatch: ")+item.first);
                    }
                }
            }
            if (script["expect"].contains("city_owners")) {
                const auto& owners=script["expect"]["city_owners"];
                if (!owners.isArray()) throw std::runtime_error("Scenario city owners must be an array");
                for (const auto& expected:owners.array) {
                    fields(expected,{"x","y","owner"});
                    const auto* city=next.cityAt(integer(expected,"x",0,rules_.width-1),integer(expected,"y",0,rules_.height-1));
                    const int owner=integer(expected,"owner",0,int(rules_.civilizations.size())-1);
                    if (!city || city->owner!=owner) throw std::runtime_error("Scenario mismatch: city owner");
                }
            }
            if (script["expect"].contains("outcome")) {
                if (string(script["expect"],"outcome")!=next.outcomeName()) throw std::runtime_error("Scenario mismatch: outcome");
            }
            if (script["expect"].contains("year_limit_choice") && flag(script["expect"],"year_limit_choice")!=next.awaitingYearLimitChoice())
                throw std::runtime_error("Scenario mismatch: year-limit choice");
            if (script["expect"].contains("continued_after_year_limit") && flag(script["expect"],"continued_after_year_limit")!=next.continuedAfterYearLimit())
                throw std::runtime_error("Scenario mismatch: continued career");
            if (script["expect"].contains("conquest_score") &&
                (next.outcome()!=GameOutcome::Conquest || next.continuedAfterYearLimit() || counter(script["expect"],"conquest_score")!=next.conquestScore()))
                throw std::runtime_error("Scenario mismatch: conquest score");
            if (script["expect"].contains("score") && next.finalScore()!=counter(script["expect"],"score"))
                throw std::runtime_error("Scenario mismatch: civilization score");
            if (script["expect"].contains("rating")) {
                const auto points=next.finalScore();
                if (!points || !rules_.civilizationScore.enabled ||
                    civilizationRating(*points,next.difficulty_,rules_.civilizationScore)!=counter(script["expect"],"rating"))
                    throw std::runtime_error("Scenario mismatch: civilization rating");
            }
            for (const auto* name:{"turn","units","cities","money"}) if (script["expect"].contains(name)) {
                const uint64_t actual=std::string(name)=="turn" ? next.turn_ : std::string(name)=="units" ? next.units_.size() : std::string(name)=="money" ? next.money_ : next.cities_.size();
                if (counter(script["expect"],name)!=actual) throw std::runtime_error(std::string("Scenario mismatch: ")+name);
            }
        }
        *this=std::move(next);error.clear();return true;
    } catch (const std::exception& e) {error=e.what();return false;}
}
} // namespace firstdawn
