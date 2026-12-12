#include <sstream>
#include "Play.h"
#include "Game.h"
#include "HallOfFame.h"
#include "ReportView.h"
#include "EndgameView.h"
#include "PalaceView.h"
#include "MapArt.h"
#include "MeetingArt.h"
#include "TerrainView.h"
#include "MapView.h"
#include "CityMapView.h"
#include "CitizenRoster.h"
#include "CityScreen.h"
#include "CityDisplay.h"
#include "CityPanorama.h"
#include "ProductionView.h"
#include "UnitMotion.h"
#include "WorldReplay.h"
#include "UnitView.h"
#include "UnitOrders.h"
#include "UnitStack.h"
#include "CombatAudio.h"
#include "TurnFlow.h"
#include "CampaignPreferences.h"
#include "Startup.h"
#include "ChoiceMenu.h"
#include "CreationStory.h"
#include "core/civ1/Resources.h"
#include "core/civ1/DosSave.h"
#include "scrp/Config.h"
#include "scrp/Gfx.h"
#include "scrp/Input.h"
#include "scrp/MicroFont.h"
#include "scrp/Localization.h"
#include "scrp/Utf8.h"
#include "scrp/Window.h"
#include "CampaignDialog.h"
#include "Civilopedia.h"
#include "scrp/Vfs.h"
#include <algorithm>
#include <cmath>
#include <deque>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string_view>

namespace firstdawn {
namespace {
namespace fs = std::filesystem;
using J = scrp::JsonValue;
constexpr char memorialTrigger[] = "george";
constexpr char memorialHeading[] = "In memory of my father";
constexpr char memorialName[] = "George Rudnitskij";
constexpr const char* memorialLines[] = {"13.VII.1946 - 13.VII.2020", "Your love of Civilization", "started this journey.", "Thank you for every adventure."};
constexpr char memorialHint[] = "Enter or Esc to return";
enum class Action { North, South, West, East, NW, NE, SW, SE, Found, End, Skip, Next, Center, Save, Load, New, Quit, Sentry, Fortify, Continue, Road, Irrigate, Mine, Population, CleanPollution, Science, Rates, Tax, Luxury, GameMenu, WorldMenu, GoTo, ReturnToBase, Unload, Disband, CityReport, MilitaryReport, IntelReport, AttitudeReport, TradeReport, Wonders, TopCities, Score, WorldMap, Count };
constexpr std::array<std::pair<int,int>,8> keyDirections{{{0,-1},{0,1},{-1,0},{1,0},{-1,-1},{1,-1},{-1,1},{1,1}}};
const char* actionName(Action value) {
    static const char* names[] = {"north", "south", "west", "east", "northwest", "northeast", "southwest", "southeast",
                                  "found_city", "end_turn", "skip", "next_unit", "center", "save", "load", "new_game", "quit", "sentry", "fortify", "continue_turn", "road", "irrigate", "mine", "population", "clean_pollution", "science", "trade_rates", "tax_rate", "luxury_rate", "game_menu", "world_menu", "goto", "return_to_base", "unload", "disband", "city_status", "military_report", "intelligence_report", "attitude_report", "trade_report", "wonders", "top_cities", "civilization_score", "world_map"};
    return names[size_t(value)];
}
int dimension(const J& value, const char* field, int min, int max) {
    const auto& n = value[field];
    if (n.type != J::Type::Number || std::floor(n.number) != n.number || n.number < min || n.number > max)
        throw std::runtime_error(std::string("Invalid game.json field: ") + field);
    return n.asInt();
}
void require(bool value, const std::string& error) { if (!value) throw std::runtime_error(error); }
std::string upper(std::string text) { for (char& c : text) if (c >= 'a' && c <= 'z') c -= 'a' - 'A'; return text; }
void debugLabel(scrp::Gfx& gfx, int x, int y, const std::string& text, SDL_Color color = {239, 232, 182, 255}, int length = 100) {
    scrp::MicroFont::draw(gfx, x, y, upper(text.substr(0, size_t(std::max(0, length)))).c_str(), color);
}
bool loadScript(const std::string& filename, J& out, std::string& error) {
    std::ifstream file(fs::u8path(filename), std::ios::binary);
    if (!file) { error = "Cannot open scenario: " + filename; return false; }
    return scrp::Json::parse(std::string(std::istreambuf_iterator<char>(file), {}), out, &error);
}
struct Video {
    Video() { require(SDL_InitSubSystem(SDL_INIT_VIDEO) == 0, SDL_GetError()); }
    ~Video() { SDL_QuitSubSystem(SDL_INIT_VIDEO); }
};
struct Display {
    scrp::Window window;
    scrp::Gfx gfx;
    ~Display() { gfx.shutdown(); window.shutdown(); }
};
}

int play(const PlayOptions& options) {
    bool showMap=options.reveal;
    std::string error;
    Rules defaults; Limits limits;
    require(defaults.load(error), error); require(limits.load(error), error);
    scrp::Localization locale;
    require(locale.load("data/localization.json", &error, options.language), error);
    Game game(defaults, limits);
    const auto& rules=game.rules();
    J script;
    if (!options.script.empty()) require(loadScript(options.script,script,error),error);
    std::optional<WorldSettings> requestedWorld;
    if (!options.mapSize.empty()) {
        const auto size=std::find_if(defaults.worldSizes.begin(),defaults.worldSizes.end(),
            [&](const auto& preset){return preset.id==options.mapSize;});
        require(size!=defaults.worldSizes.end(),"Unknown map size preset");
        requestedWorld=defaults.generation.defaults;
        requestedWorld->width=size->width;requestedWorld->height=size->height;
    }
    if (options.earth) {if (!requestedWorld) requestedWorld=defaults.generation.defaults;requestedWorld->earth=true;}
    if (options.dosSlot>=0) {
        require(!requestedWorld,"Choose either a DOS save or a new world");
        std::vector<uint8_t> state,map;
        require(civ1::readDosSlot(options.dosSlot,state,map,error),error);
        require(game.importDosSave(state,map,error),error);
    } else game.newGame(options.seed,options.civilization,options.difficulty,options.leader,requestedWorld,options.competition,{},
                 !script.contains("setup") && (!options.civilization.empty() || options.earth || !options.script.empty()));
    if (!options.script.empty()) {
        require(options.dosSlot<0 || !script.contains("setup"),"A script for a DOS campaign may contain commands and expectations only");
        require(game.scenario(script,error,options.scenarioStart),error);
    }
    if (options.simulate) {
        std::cout << "Simulation passed: turn " << game.turn() << ", " << game.units().size()
                  << " units, " << game.cities().size() << " cities";
        if (game.gameOver()) std::cout << ", " << game.outcomeName();
        if (const auto points=game.finalScore()) {
            std::cout<<" score "<<*points;
            if (rules.civilizationScore.enabled) std::cout<<", rating "<<civilizationRating(*points,game.difficulty(),rules.civilizationScore)<<'%';
        }
        if (game.awaitingYearLimitChoice()) std::cout << ", final year " << game.year() << ", awaiting decision";
        std::cout << '\n';
        return 0;
    }
    J config; require(scrp::loadConfig("data/game.json", config, &error), error);
    require(config.isObject() && config["schema_version"].type == J::Type::Number && config["schema_version"].number == 1, "Unsupported game.json schema");
    int width = dimension(config["window"], "width", 160, 4096), height = dimension(config["window"], "height", 128, 4096);
    int windowScale=dimension(config["window"], "scale", 1, 8);
    require(!config["window"].contains("resize_canvas") || config["window"]["resize_canvas"].type==J::Type::Bool,"Invalid window.resize_canvas");
    const bool resizeCanvas=config["window"]["resize_canvas"].asBool();
    require(config["window"]["art_scale"].type == J::Type::Number && config["window"]["art_scale"].number == 1, "FirstDawn uses art_scale 1");
    const int sidebar = dimension(config["layout"], "sidebar", 48, width - 32);
    const int top = dimension(config["layout"], "top", 8, height - 64), bottom = dimension(config["layout"], "bottom", 0, height - top - 32);
    const int tileSize = dimension(config["layout"], "tile_size", 4, 64);
    int cols = (width - sidebar) / tileSize, rows = (height - top - bottom) / tileSize;
    require(cols > 0 && rows > 0, "No map area in game.json");
    int miniHeight = std::min(50, height - top - 72);
    const unsigned blinkMs = unsigned(dimension(config["selection"], "blink_half_period_ms", 50, 10000));
    const unsigned moveMs = unsigned(dimension(config["animation"], "unit_move_ms", 0, 10000));
    const unsigned battleMs=config["animation"].contains("battle_ms") ? unsigned(dimension(config["animation"],"battle_ms",0,10000)) : 360;
    DosAudio battleAudio;
    DosAudio::Ticket audienceVoice=0,sceneVoice=0;
    std::string soundScene;
    int soundingOwner=-1;
    std::string soundingCue;
    const auto& combatAudio=config["combat_audio"];
    const unsigned productionBlinkMs=config["animation"].contains("production_blink_half_period_ms") ?
        unsigned(dimension(config["animation"],"production_blink_half_period_ms",50,10000)) : 167;
    MapView view{width, height, sidebar, top, bottom, tileSize, miniHeight, rules.width, rules.height, rules.wrapX};
    Visuals visuals; require(visuals.load(rules, error), error);
    require(visuals.selectCivilization(game.civilization()),"Missing selected civilization visuals");
    scrp::KeyBindings<Action> keys; require(keys.load(config["keys"], actionName, &error), error);
    TurnFlow turnFlow; require(turnFlow.configure(config["turn_flow"],error),error);

    const fs::path relativeSave = fs::u8path(options.saveDirectory.empty() ? config["save"]["directory"].asString() : options.saveDirectory);
    require(!relativeSave.empty() && !relativeSave.is_absolute(), "Save directory must be relative to the game");
    for (const auto& component : relativeSave) require(component != "..", "Save directory cannot escape the game");
    const fs::path savePath = fs::weakly_canonical(fs::u8path(options.base) / relativeSave);
    const fs::path sourcePath = fs::weakly_canonical(fs::u8path(options.resources));
    auto ancestor = [](const fs::path& path, const fs::path& parent) {
        auto p = path.begin(); for (auto q = parent.begin(); q != parent.end(); ++q, ++p) if (p == path.end() || *p != *q) return false;
        return true;
    };
    require(!ancestor(savePath, sourcePath), "Save directory must be outside the original resources");
    if (!options.capture.empty()) require(!ancestor(fs::weakly_canonical(fs::u8path(options.capture)), sourcePath), "Capture must be outside the original resources");
    scrp::SaveStore saves(savePath.u8string());
    CampaignPreferences prefs;
    prefs.scale=windowScale;
    prefs.on[CampaignPreferences::EndTurn]=turnFlow.confirmationEnabled();
    if (!prefs.load(saves,error)) std::cerr<<error<<'\n';
    turnFlow.setConfirmation(prefs.on[CampaignPreferences::EndTurn]);
    windowScale=prefs.scale;
    battleAudio.volume(prefs.volume);
    const auto slot = config["save"]["slot"].asString(); require(!saves.path(slot).empty(), "Invalid save slot");
    const FameRules fameRules(config["hall_of_fame"]);
    HallOfFame hall(saves,fameRules);
    enum class FamePage { Closed, History, Table, Error };
    FamePage famePage=FamePage::Closed;
    std::optional<FameEntry> fameResult;
    std::optional<FameTable> famePreview;
    int historyRank=-1;
    std::optional<size_t> fameSlot;
    bool fameAttempted=false,fameRetryClear=false;
    const ReplayStyle replayStyle(config["historical_replay"]);
    ReportPage reportPage=ReportPage::Closed,paintedReport=ReportPage::Closed;
    bool endingGraph=false,worldMenuOpen=false;
    int worldRow=0;EndgameView endgame;bool endingSceneSeen=false,advertSeen=false,leaveAfterAd=false;
    SDL_Rect worldButton{},ordersButton{},advisorButton{},pediaButton{};
    CampaignDialog campaign;
    J campaignBindings;require(scrp::loadConfig("data/campaign.json",campaignBindings,&error),error);
    Civilopedia book(rules,locale,campaignBindings);
    book.setLongText(prefs.on[CampaignPreferences::PediaText]);
    CreationStory story;
    std::string welcomeTemplate;
    civ1::TextSections royalMessages;
    std::string discoveryId;
    bool modernDiscovery=false,modernScholars=false;
    std::vector<uint8_t> storyFile;
    if (scrp::Vfs::read(campaignBindings["story"].asString(),storyFile))
        story.load(civ1::decodeCreationStory(storyFile),campaignBindings);
    if (scrp::Vfs::read(campaignBindings["welcome_file"].asString(),storyFile)) {
        royalMessages=civ1::decodeTextSections(storyFile);
        const auto found=royalMessages.find("INIT");if (found!=royalMessages.end()) welcomeTemplate=found->second;
    }
    for (size_t i=0;i<story.captions.size();++i) {
        const auto key="story.creation."+std::to_string(i);
        const auto caption=locale.text(key);
        if (caption!=key) story.captions[i].text=caption;
    }
    bool creatingWorld=false;
    uint64_t storyTick=0;
    std::deque<TurnEvent> campaignNews;
    std::optional<TurnEvent> currentReport;
    EntityId sceneEventCity=0;
    int constructionMode=0;
    bool constructionRevealed=false;
    bool celebrationProcession=false;
    uint64_t processionStart=0,riotTurn=UINT64_MAX;
    auto newsEvent=[&](const TurnEvent& e) {
        if (std::any_of(e.arguments.begin(),e.arguments.end(),[](const auto& a){return a.first=="error_topic";})) return true;
        if (game.campaignTurns() && (e.key=="notice.civilization_eliminated" || e.key=="notice.civilization_collapsed")) return true;
        if (e.key=="notice.ship_part_ready" || e.key.rfind("world.",0)==0 || e.key=="notice.technology_discovered" || e.key=="notice.wonder_expired") return true;
        if (game.campaignTurns() && e.focus && e.key=="notice.unit_built") {
            for (const auto& [key,id]:e.arguments) if (key=="item") {
                const int type=rules.unit(id);
                if (type>=0) return rules.units[size_t(type)].foundCity || rules.units[size_t(type)].ability=="diplomat" || rules.units[size_t(type)].ability=="caravan";
            }
            return false;
        }
        if (game.campaignTurns() && e.focus && (e.key=="notice.building_built" ||
            e.key=="notice.unsupported_unit" || e.key=="notice.production_population" || e.key=="notice.production_unit_limit" ||
            e.key=="notice.pollution" || e.key=="notice.meltdown" || e.key=="notice.building_sold" || e.key=="notice.city_aqueduct" || e.key=="notice.city_starvation" ||
            e.key=="notice.city_settler_starvation" || e.key=="notice.city_starved" || e.key=="notice.city_disorder" ||
            e.key=="notice.city_disorder_continues" || e.key=="notice.city_government_falls" || e.key=="notice.city_order_restored" ||
            e.key=="notice.city_festival" || e.key=="notice.city_festival_ended")) return true;
        if (e.key!="notice.building_built") return false;
        return std::any_of(e.arguments.begin(),e.arguments.end(),[&](const auto& arg){
            const int index=arg.first=="item" ? rules.building(arg.second) : -1;
            return index>=0 && rules.buildings[size_t(index)].category=="wonder";
        });
    };
    bool ordersMenuOpen=false,pickingGoTo=false;
    int ordersRow=0;
    Order mapOrder=Order::GoTo;
    const std::array<ReportPage,6> advisorReports{{ReportPage::Cities,ReportPage::Military,ReportPage::Intelligence,
        ReportPage::Attitude,ReportPage::Trade,ReportPage::Science}};
    std::vector<ReportPage> worldReports{ReportPage::Wonders,ReportPage::TopCities};
    if (rules.civilizationScore.enabled) worldReports.push_back(ReportPage::Score);
    worldReports.push_back(ReportPage::WorldMap);worldReports.push_back(ReportPage::Demographics);
    if (!rules.rivalShipLayout.empty()) worldReports.push_back(ReportPage::Spaceships);
    if (rules.powerStandings.enabled && rules.generation.native) worldReports.push_back(ReportPage::Power);
    auto canInspectShips=[&](){
        if (std::any_of(game.unfittedParts().begin(),game.unfittedParts().end(),[](auto n){return n!=0;})) return true;
        for (const auto& p:game.participants()) if (game.spacecraft(p.owner)) return true;
        return false;
    };
    int reportSheet=0;
    auto openReport=[&](ReportPage page) {reportPage=page;reportSheet=0;paintedReport=ReportPage::Closed;};

    enum class ReplayPage { Closed, Choose, Quick, Complete, Error };
    ReplayPage replayPage=ReplayPage::Closed;
    std::optional<ReplayMap> historicalMap;
    size_t historyIndex=0;
    uint64_t nextHistoryTick=0;
    int replayChoice=0;
    std::string historyCaption;
    auto openReplay=[&]() {
        replayPage=ReplayPage::Choose;replayChoice=0;historicalMap.reset();
    };
    auto replayRect=[&]() {
        const int w=std::min(228,width-8);
        return SDL_Rect{(width-w)/2,(height-72)/2,w,72};
    };
    auto chooseReplay=[&]() {
        if (!replayChoice) {replayPage=ReplayPage::Closed;return;}
        if (replayChoice==3) {
            replayPage=saves.writeAtomic("replay.txt",replayReport(game,replayStyle,locale)) ? ReplayPage::Closed : ReplayPage::Error;
            return;
        }
        historicalMap.emplace(game.makeReplayMap(replayStyle));historyIndex=0;historyCaption.clear();
        const auto& history=game.history();
        while (historyIndex<history.events.size() && history.events[historyIndex].kind==HistoryKind::Existing)
            historicalMap->apply(history.events[historyIndex++]);
        replayPage=replayChoice==1 ? ReplayPage::Quick : ReplayPage::Complete;
        const bool empty=historyIndex==history.events.size();
        if (history.partial) historyCaption=locale.text("replay.baseline",{{"date",replayStyle.date(history.start,locale)}});
        else if (empty) historyCaption=locale.text("replay.empty");
        nextHistoryTick=SDL_GetTicks64()+(empty || history.partial ? replayStyle.completeMs : 0);
    };
    auto showFame=[&](bool fromMenu,bool clear=false) {
        try {
            fameRetryClear=clear;
            fameSlot.reset();
            if (fromMenu) {hall.load();famePage=FamePage::Table;return;}
            if (!fameResult) {famePage=FamePage::Closed;return;}
            if (options.smoke) {
                hall.load();famePreview=hall.entries();
                fameSlot=insertFame(*famePreview,*fameResult,fameRules);
            } else fameSlot=hall.record(game.fameId(),*fameResult,clear);
            const int palaceRank=int(std::min<uint64_t>(20,game.palaceAwards()/2))-1;
            historyRank=fameRules.historicalRank(fameResult->score,fameResult->rating,palaceRank);
            famePage=!clear && fameSlot && historyRank>=0 ? FamePage::History : FamePage::Table;
            if (!fameSlot && !clear) famePage=FamePage::Closed;
        } catch (const std::exception& e) {
            std::cerr<<"Hall of Fame: "<<e.what()<<'\n';famePage=FamePage::Error;
        }
    };

    Video video; Display display;
    std::unique_ptr<SDL_Cursor,decltype(&SDL_FreeCursor)> goToCursor(nullptr,SDL_FreeCursor),normalCursor(nullptr,SDL_FreeCursor);
    if (options.smoke) {
        auto set = [](J& object, const char* name, J::Type type, bool value) {
            for (auto& field : object.object) if (field.first == name) { field.second.type = type; field.second.boolean = value; return; }
            J field; field.type = type; field.boolean = value; object.object.emplace_back(name, field);
        };
        for (auto& field : config.object) if (field.first == "window") {
            set(field.second, "hidden", J::Type::Bool, true); set(field.second, "software", J::Type::Bool, true);
        }
    }
    require(display.window.open(locale.text("window.title").c_str(), config["window"], 0, !options.smoke), SDL_GetError());
    display.gfx.configure(config["gfx"]); require(display.gfx.init(display.window.renderer(), width, height), SDL_GetError());
    if (resizeCanvas) SDL_SetWindowMinimumSize(display.window.window(),320*windowScale,200*windowScale);
    auto& gfx = display.gfx;
    auto captureFrame=[&]() {
        if (!options.capture.empty()) require(gfx.captureBmp(options.capture,&error),error);
        if (options.onFrame) options.onFrame(gfx);
    };
    std::unique_ptr<SDL_Texture,decltype(&SDL_DestroyTexture)> reportCanvas(nullptr,SDL_DestroyTexture);
    require(gfx.assets().loadRegistry(), "Missing sprite registry");
    MeetingArt meetingArt;
    std::unique_ptr<SDL_Texture,decltype(&SDL_DestroyTexture)> panoramaCanvas(nullptr,SDL_DestroyTexture),processionCanvas(nullptr,SDL_DestroyTexture);
    VgaDissolve cityDissolve,tributeDissolve,palaceDissolve;
    enum class PalaceStage {Notice,Sections,Styles,Reveal};
    PalaceStage palaceStage=PalaceStage::Notice;
    int palaceSection=0;
    uint64_t palaceStart=0,palaceRevision=0,paintedPalace=UINT64_MAX;
    std::unique_ptr<SDL_Texture,decltype(&SDL_DestroyTexture)> palaceCanvas(nullptr,SDL_DestroyTexture);
    PalaceSections priorHeights{},priorStyles{};
    uint64_t tributeStart=0,tributeIndex=UINT64_MAX;
    MapArt art; const bool nativeAtlas = !options.diagnostic;
    if (nativeAtlas) {
        require(art.load(gfx, visuals, error), error);
        book.setArticleMeasure([&](const std::string& s){return art.textWidth(s,"setup");});
    }
    auto label = [&](scrp::Gfx& target, int x, int y, const std::string& text,
                     SDL_Color color = SDL_Color{239, 232, 182, 255}, int length = 100, const std::string& role = "body") {
        if (nativeAtlas) require(art.drawText(target, x, y, text, color, std::min(width - x, length * 4), role), SDL_GetError());
        else debugLabel(target, x, y, text, color, length);
    };
    auto dataName = [&](const std::string& key, const std::string& fallback) {
        if (!game.tribeName().empty() && key=="civilization."+game.civilization()) return game.tribeName();
        const auto translated = locale.text(key); return translated == key ? fallback : translated;
    };
    auto populationText=[&](uint64_t inhabitants) {
        auto text=std::to_string(inhabitants);
        const auto separator=locale.text("population.separator");
        for (int pos=int(text.size())-3;pos>0;pos-=3) text.insert(size_t(pos),separator);
        return text;
    };
    EntityId selected = nextPlayerUnit(game.units(), 0, false);
    std::vector<UnitOrderEntry> mapOrders;
    auto openOrders=[&](){
        const auto* unit=game.unit(selected);
        if (!unit || unit->owner) return;
        mapOrders=unitOrders(game,*unit);ordersRow=0;ordersMenuOpen=true;
    };
    auto ordersLayout=[&](){
        ChoiceMenu menu;
        for (const auto& row:mapOrders) {
            std::string terrain;
            if (row.terrain>=0) {
                const auto& spec=rules.terrains[size_t(row.terrain)];
                terrain=dataName("terrain."+spec.id,spec.name);
            }
            menu.items.push_back(row.order ? locale.text(row.label,{{"terrain",terrain}}) : "");
            menu.disabled.push_back(!row.enabled);
        }
        menu.layout(72,8,8,ordersRow,false,[&](const std::string& s){return nativeAtlas ? art.textWidth(s,"body") : int(s.size())*4;});
        return menu;
    };
    std::string message = locale.text(game.audience().owner>=0 ? "notice.audience_requested" : game.endingNotice()), name;
    int focusX = rules.startX, focusY = rules.startY;
    bool keyboardMap=false;
    constexpr Uint32 keyboardPointer=UINT32_MAX-1;
    auto updateCursor=[&]() {
        SDL_ShowCursor(options.keyboardOnly ? SDL_DISABLE : SDL_ENABLE);
        normalCursor.reset(nativeAtlas ? art.cursor(false,windowScale) : nullptr);
        goToCursor.reset(nativeAtlas ? art.cursor(true,windowScale) : SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_CROSSHAIR));
        auto* cursor=pickingGoTo ? goToCursor.get() : normalCursor.get();
        SDL_SetCursor(cursor ? cursor : SDL_GetDefaultCursor());
    };
    updateCursor();
    auto beginGoTo=[&](Order selectedOrder=Order::GoTo){
        const auto* unit=game.unit(selected);
        if (!unit || !playerCanSelect(*unit) || unit->activity!=Activity::Active || !unit->moves) {
            message=locale.text("notice.no_movement");return;
        }
        pickingGoTo=true;mapOrder=selectedOrder;focusX=unit->x;focusY=unit->y;
        if (goToCursor) SDL_SetCursor(goToCursor.get());
        message=locale.text(mapOrder==Order::AirStrike ? "notice.air_pick" : "notice.goto_pick");
    };
    auto endGoToPick=[&](){pickingGoTo=false;SDL_SetCursor(normalCursor ? normalCursor.get() : SDL_GetDefaultCursor());};
    int& cameraX = view.x; int& cameraY = view.y;
    uint64_t blinkStart = SDL_GetTicks64();
    UnitMotion motion;
    WorldReplay replay;bool pendingTurnUI=false;size_t replayShown=std::numeric_limits<size_t>::max();
    struct QueuedInput { SDL_Event event; uint64_t turn; };
    std::deque<QueuedInput> deferredInput;
    bool bareTerrain=false,awaitingRevealKey=false;
    EntityId heldUnit=0;
    uint64_t heldTurn=0;
    SDL_Scancode heldDirection=SDL_SCANCODE_UNKNOWN;
    std::deque<TurnEvent> civilWarNotices;
    for (const auto& event:game.turnEvents()) if (event.key=="notice.civil_war") civilWarNotices.push_back(event);
    size_t shownEliminations=game.eliminations().size();
    std::vector<EntityId> pickerUnits;
    size_t pickerIndex = 0;
    size_t selectedCity = std::numeric_limits<size_t>::max();
    CityScreen cityScreen(width,height);
    CityMapView cityMap(cityScreen.map.x,cityScreen.map.y,80,80,16,rules.economy.radius);
    CitizenRoster roster{0,cityScreen.citizenSlots()};
    size_t cityBuildingFirst=0,cityUnitFirst=0;int cityTab=0;
    enum class CityCursor { None, Tile, Unit, Building };
    CityCursor cityCursor=CityCursor::None;
    int cityCursorX=0,cityCursorY=0;size_t cityChoice=0;
    bool naming = false, nameEdited = false, cityOpen = false, running = true, memorialOpen = false, unitPickerOpen = false, populationOpen = false;
    std::optional<Command> pendingInspection;
    EntityId renameCity=0;bool findingCity=false;
    size_t nameCursor=0;
    auto beginFind=[&](){findingCity=naming=true;renameCity=0;name.clear();nameCursor=0;nameEdited=true;SDL_StartTextInput();};
    auto openRename=[&]() {
        if (selectedCity>=game.cities().size() || game.cities()[selectedCity].owner) return;
        const auto& city=game.cities()[selectedCity];renameCity=city.id;name=city.name;
        nameEdited=false;nameCursor=0;naming=true;SDL_StartTextInput();
    };
    int audienceChoice=0,greetingVariant=0;
    bool audienceGreeting=false;
    auto courtTime=[&](){return options.courtTimeMs.value_or(SDL_GetTicks64());};
    bool gameMenuOpen=false,revolutionConfirm=false;
    bool retirementWarning=!game.turnEvents().empty() && game.turnEvents().back().key=="retirement.warning" &&
        (!game.gameOver() || game.outcome()==GameOutcome::Conquest);
    int menuIndex=0,confirmIndex=0,yearLimitIndex=0;
    size_t governmentIndex=0;
    const std::array<const char*,10> gameMenuItems={"menu.tax","menu.luxury","menu.find","menu.options","menu.save","menu.revolution","","menu.retire","menu.quit","menu.replay"};
    const int gameMenuRows=replayStyle.menuAccess ? int(gameMenuItems.size()) : int(gameMenuItems.size())-1;
    auto menuEnabled=[&](int row){return row==0 || row==1 || row==2 || row==3 || (row==4 && game.turn()>0) || row==8 || (row==9 && replayStyle.menuAccess) || (row==7 && game.canRetire()) || (row==5 && rules.governmentTransition.enabled && !game.revolutionActive());};
    bool researchOpen=false,ratesOpen=false;size_t technologyIndex=0;std::vector<size_t> technologyChoices;int rateIndex=0,rateSelection=-1;
    bool purchaseOpen=false,purchaseConfirm=true;EntityId purchaseCity=0;PurchaseQuote purchaseQuote;
    std::string purchaseName;
    bool buildingsOpen=false,saleOpen=false,saleConfirm=false;
    bool productionOpen=false;EntityId productionCity=0;size_t productionIndex=0;
    std::vector<std::string> productionOptions;
    std::array<std::string,2> productionAdvice{};
    civ1::TextSections buildMessages;
    if (scrp::Vfs::read(campaignBindings["production_messages"].asString(),storyFile)) buildMessages=civ1::decodeTextSections(storyFile);
    bool splitProduction=false,buildingProducts=false;
    auto productsForPage=[&](const std::vector<std::string>& all) {
        productionOptions.clear();
        for (const auto& id:all) if (!splitProduction || (rules.unit(id)<0)==buildingProducts) productionOptions.push_back(id);
        if (splitProduction) productionOptions.push_back({});
    };
    bool productionHelpOpen=false;size_t productionHelpFirst=0;std::string productionHelpId;
    std::vector<std::string> productionHelpLines;
    auto openProductionHelp=[&](const std::string& id) {
        if (selectedCity>=game.cities().size() || !rules.product(id)) return;
        if (nativeAtlas) {
            const int i=rules.building(id);
            const int section=i<0 ? 2 : rules.buildings[size_t(i)].category=="wonder" ? 6 : 1;
            book.article(campaign,section,id,[](){});return;
        }
        productionHelpLines=productionDetails(game,id,game.cities()[selectedCity].owner,locale);
        productionHelpFirst=0;productionHelpId=id;productionHelpOpen=true;
    };
    auto openProduction=[&](const std::string& requested=std::string{}) {
        if (selectedCity>=game.cities().size() || game.cities()[selectedCity].owner) return;
        const auto& city=game.cities()[selectedCity];productionCity=city.id;
        const auto all=game.productionChoices(city.id);
        splitProduction=all.size()>29;buildingProducts=splitProduction && !requested.empty() && rules.unit(requested)<0;
        productsForPage(all);
        const auto it=std::find(productionOptions.begin(),productionOptions.end(),requested);
        productionIndex=it==productionOptions.end() ? 0 : size_t(it-productionOptions.begin());
        productionAdvice=!game.difficulty() ? game.cityProductionAdvice(city) : std::array<std::string,2>{};
        productionOpen=true;
    };
    size_t buildingIndex=0;EntityId saleCity=0;std::string saleBuilding,saleName;SaleQuote saleQuote;
    auto ownedBuildings=[&]() {
        std::vector<std::string> result;
        if (selectedCity<game.cities().size()) for (const auto& b:rules.buildings)
            if (game.cities()[selectedCity].buildings.count(b.id)) result.push_back(b.id);
        return result;
    };
    auto openBuildings=[&]() {
        if (selectedCity>=game.cities().size() || game.cities()[selectedCity].owner) return;
        buildingIndex=0;buildingsOpen=true;
    };
    auto openSale=[&](const std::string& id) {
        if (selectedCity>=game.cities().size() || game.cities()[selectedCity].owner) return;
        const int index=rules.building(id);if (index<0) return;
        saleCity=game.cities()[selectedCity].id;saleBuilding=id;saleQuote=game.saleQuote(saleCity,id);
        saleName=dataName("building."+id,rules.buildings[size_t(index)].name);
        saleConfirm=false;saleOpen=true;
    };
    auto openPurchase=[&]() {
        if (selectedCity>=game.cities().size() || game.cities()[selectedCity].owner) return;
        const auto& city=game.cities()[selectedCity];purchaseCity=city.id;purchaseQuote=game.purchaseQuote(city.id);
        const auto* product=rules.product(city.production);
        purchaseName=product ? dataName(std::string(rules.unit(city.production)>=0 ? "unit." : "building.")+city.production,product->name) : city.production;
        purchaseOpen=true;purchaseConfirm=true;
    };
    Startup startup;
    if (options.report=="fame") showFame(true);
    else if (options.report=="ranking") {fameResult=campaignFame(game);showFame(false);}
    else if (options.report=="spaceship") endgame.open(EndgameView::Dock);
    else if (options.report=="conquerors") endgame.open(EndgameView::Conquerors);
    else if (options.report=="palace") campaignNews.push_back({"world.palace_award",{{"phase","complete"}},std::nullopt});
    else if (!options.report.empty()) {
        ReportPage page=ReportPage::Closed;
        for (auto p:advisorReports) if (options.report==reportName(p)) page=p;
        for (auto p:worldReports) if (options.report==reportName(p)) page=p;
        if (options.report=="losses") page=ReportPage::Losses;
        require(page!=ReportPage::Closed,"Report unavailable under these rules");openReport(page);
    }
    bool welcomeOpen=false,introOpen=false,tutorialOpen=false;
    std::vector<std::string> credits;
    std::vector<uint8_t> introText;
    if (scrp::Vfs::read(campaignBindings["intro"]["credits"].asString(),introText)) {
        std::istringstream stream(std::string(introText.begin(),introText.end()));std::string line;
        while (std::getline(stream,line)) {
            if (!line.empty() && line.back()=='\r') line.pop_back();
            if (!line.empty() && line.front()!=26) credits.push_back(line);
        }
    }
    const uint64_t introStart=SDL_GetTicks64();
    if ((options.dosSlot<0 && !options.smoke && !options.catalog && !options.budget && !options.purchase && !options.buildings && !options.production && !options.city && options.productionHelp.empty() && options.saleBuilding.empty() && options.script.empty() && options.civilization.empty() && !options.earth && options.report.empty()) || !options.setupScreen.empty())
        startup.begin(game,false);
    introOpen=startup.open() && nativeAtlas && options.setupScreen.empty();
    if (options.setupScreen=="intro") introOpen=true;
    else if (options.setupScreen=="creation") {creatingWorld=true;storyTick=SDL_GetTicks64();}
    else if (options.setupScreen=="welcome") {welcomeOpen=true;startup.step=Startup::Step::Closed;}
    else if (options.setupScreen=="research") startup.step=Startup::Step::Closed;
    else if (options.setupScreen.rfind("discovery:",0)==0) {
        discoveryId=options.setupScreen.substr(10);require(rules.technology(discoveryId)>=0,"Unknown discovery screen");
        modernDiscovery=game.knows(campaignBindings["modern_discovery"].asString());
        modernScholars=game.knows(campaignBindings["scientists"].asString());startup.step=Startup::Step::Closed;
    } else if (options.setupScreen=="hall_of_fame") showFame(true);
    else if (!options.setupScreen.empty()) {
        const std::map<std::string,Startup::Step> steps{{"main",Startup::Step::Main},{"difficulty",Startup::Step::Difficulty},
            {"competition",Startup::Step::Competition},{"civilization",Startup::Step::Civilization},{"leader",Startup::Step::Leader},
            {"size",Startup::Step::Size},{"land_mass",Startup::Step::LandMass},{"temperature",Startup::Step::Temperature},
            {"climate",Startup::Step::Climate},{"age",Startup::Step::Age}};
        const auto found=steps.find(options.setupScreen);require(found!=steps.end(),"Unknown startup screen");
        startup.step=found->second;
        startup.selected=startup.step==Startup::Step::Difficulty ? size_t(startup.difficulty) :
            startup.step==Startup::Step::Competition ? startup.competitionIndex :
            startup.step==Startup::Step::Civilization ? 0 :
            startup.step==Startup::Step::Size ? startup.size :
            startup.step==Startup::Step::LandMass ? size_t(startup.world.landMass) :
            startup.step==Startup::Step::Temperature ? size_t(startup.world.temperature) :
            startup.step==Startup::Step::Climate ? size_t(startup.world.climate) :
            startup.step==Startup::Step::Age ? size_t(startup.world.age) : 0;
        if (startup.step==Startup::Step::Civilization) startup.showCivilizations(rules);
        if (startup.naming() && !options.smoke) SDL_StartTextInput();
    }
    std::string setupMessage;
    auto refreshArt=[&]() { require(visuals.load(rules,error),error);require(visuals.selectCivilization(game.civilization()),"Missing selected civilization visuals");if (nativeAtlas) require(art.load(gfx,visuals,error),error); };
    std::array<int,3> draftRates=game.tradeRates();
    std::optional<BudgetSummary> draftBudget;
    auto refreshBudget=[&]() {
        try {draftBudget=game.budget(0,&draftRates);}
        catch (const std::exception&) {draftBudget.reset();}
    };
    bool firstScienceNote=false;
    auto openResearch=[&]() {
        researchOpen=true;technologyIndex=0;technologyChoices=game.researchChoices();
        for (size_t i=0;i<technologyChoices.size();++i)
            if (rules.technologies[technologyChoices[i]].id==game.researchTarget()) { technologyIndex=i;break; }
    };
    auto queueFirstScienceNote=[&]() {
        firstScienceNote=game.researchPhasePaused() && prefs.advice(game.difficulty()) && game.year()<0 &&
            game.researchAdvanceCount()<=1 && book.hasHelp("FIRSTCIV");
    };
    auto resumeResearchChoice=[&]() {
        queueFirstScienceNote();
        if (!game.gameOver() && !game.awaitingYearLimitChoice() && !game.turnPending() && game.audience().owner<0 && (game.conquestChoice() || game.freeAdvances() || game.needsResearchChoice())) openResearch();
    };
    resumeResearchChoice();if (options.setupScreen=="research") openResearch();
    std::deque<EntityId> productionAttention;
    auto queueProductionAttention=[&]() {
        productionAttention.clear();
        for (const auto& city:game.cities()) if (game.needsProductionChoice(city.id)) productionAttention.push_back(city.id);
    };
    auto showProductionAttention=[&]() {
        if (endgame.page!=EndgameView::Closed || replayPage!=ReplayPage::Closed || famePage!=FamePage::Closed || reportPage!=ReportPage::Closed || worldMenuOpen || ordersMenuOpen || pickingGoTo) return false;
        if (game.gameOver() || game.awaitingYearLimitChoice() || retirementWarning || game.turnPending() || replay.active() || pendingTurnUI || game.audience().owner>=0 || game.governmentChoice() || gameMenuOpen || revolutionConfirm) return false;
        if (campaign.open() || !campaignNews.empty() || welcomeOpen || tutorialOpen || !discoveryId.empty() || cityOpen || researchOpen || ratesOpen || naming || unitPickerOpen || populationOpen || memorialOpen || startup.open() || !civilWarNotices.empty()) return false;
        while (!productionAttention.empty()) {
            const auto id=productionAttention.front();productionAttention.pop_front();
            if (!game.needsProductionChoice(id)) continue;
            const auto city=std::find_if(game.cities().begin(),game.cities().end(),[&](const City& c){return c.id==id;});
            selectedCity=size_t(city-game.cities().begin());focusX=city->x;focusY=city->y;
            cityCursor=CityCursor::None;cityMap.reset();roster.first=0;cityTab=0;cityBuildingFirst=cityUnitFirst=0;
            cityOpen=true;blinkStart=SDL_GetTicks64();return true;
        }
        return false;
    };
    std::string secret;
    auto center = [&]() {
        if (const auto* unit = game.unit(selected)) { focusX = unit->x; focusY = unit->y; }
        view.center(focusX, focusY);
    };
    auto choose = [&](bool cycle) {
        selected = nextPlayerUnit(game.units(), selected, cycle);
        if (const auto* unit = game.unit(selected); unit && (cycle || !view.contains(unit->x, unit->y))) center();
    };
    auto translatedArguments = [&](std::vector<std::pair<std::string,std::string>> arguments) {
        for (auto& argument:arguments) {
            if (argument.first=="job") argument.second=dataName("work."+argument.second,argument.second);
            else if(argument.first=="civilization" || argument.first=="donor" || argument.first=="captor_civilization" || argument.first=="parent_civilization" || argument.first=="rebel_civilization")
                argument.second=dataName("civilization."+argument.second,argument.second);
            else if (argument.first=="nation") argument.second=dataName("civilization_adjective."+argument.second,argument.second);
            else if (argument.first=="role") argument.second=dataName("specialist."+argument.second,argument.second);
            else if (argument.first=="demand") argument.second=argument.second=="lower_taxes" ? locale.text("world.lower_taxes") :
                dataName("building."+argument.second,argument.second);
            else if (argument.first=="item" || argument.first=="attacker" || argument.first=="defender" || argument.first=="winner") {
                if (const auto* product=rules.product(argument.second))
                    argument.second=dataName(std::string(rules.building(argument.second)>=0 ? "building." : "unit.")+argument.second,product->name);
            } else if (argument.first=="government") {
                const int type=rules.government(argument.second);
                if (type>=0) argument.second=dataName("government."+argument.second,rules.governments[size_t(type)].name);
            } else if (argument.first=="goods") {
                argument.second=dataName("goods."+argument.second,argument.second);
            } else if (argument.first=="technology") {
                const int type=rules.technology(argument.second);
                if (type>=0) argument.second=dataName("technology."+argument.second,rules.technologies[size_t(type)].name);
            }
        }
        return arguments;
    };
    auto discoveryArticle=[&](const std::string& id,bool textOnly=false) {
        book.article(campaign,0,id,[&,id](){
            if (id==campaignBindings["monarchy_notice"].asString() && prefs.advice(game.difficulty()) && game.year()<0 && book.hasHelp("MONARCHY"))
                book.note(campaign,"MONARCHY");
        },textOnly);
    };
    auto showCampaignNews=[&]() {
        if (campaign.open() || !discoveryId.empty() || campaignNews.empty()) return;
        const auto event=campaignNews.front();campaignNews.pop_front();currentReport=event;
        for (const auto& [key,value]:event.arguments) if (key=="error_topic") {
            book.note(campaign,campaignBindings["order_errors"][value.c_str()].str,{},true);
            if (campaign.open()) return;
        }
        if (event.key=="help.note" && !event.arguments.empty()) {
            book.note(campaign,event.arguments[0].second,event.arguments.size()>1 ? event.arguments[1].second : game.tribeName());return;
        }
        if (event.focus) {
            focusX=event.focus->first;focusY=event.focus->second;
            view.center(focusX,focusY);
        }
        auto args=translatedArguments(event.arguments);
        if (event.key=="notice.city_festival" || event.key=="notice.city_festival_ended")
            args.emplace_back("title",locale.text("report.title."+game.government()));
        const auto title=locale.text(event.key,args);
        auto reviewCity=[&,focus=event.focus]() {
            if (!focus) return;
            const auto* town=game.cityAt(focus->first,focus->second);
            if (!town || town->owner || town->autoProduction) return;
            selectedCity=size_t(town-game.cities().data());
            cityCursor=CityCursor::None;cityMap.reset();roster.first=0;cityTab=0;cityBuildingFirst=cityUnitFirst=0;cityOpen=true;
        };
        if (event.key=="world.space_arrival") return;
        if (event.key=="world.rival_launch") {
            for (const auto& p:game.participants())
                if (p.owner && std::find(event.arguments.begin(),event.arguments.end(),std::make_pair(std::string("civilization"),p.civilization))!=event.arguments.end()) {
                    endgame.open(EndgameView::Launch,p.owner);break;
                }
            return;
        }
        if (event.key=="world.wonder_lost") {reviewCity();return;}
        if (event.key=="world.rival_wonder") {
            std::string item;
            for (const auto& arg:event.arguments) {
                if (arg.first=="item") item=arg.second;
            }
            campaign.show(title,{},[&,item](){if (!item.empty()) book.article(campaign,6,item,[](){});});
            campaign.messageAt={100,80};
            const auto* city=event.focus ? game.cityAt(event.focus->first,event.focus->second) : nullptr;
            campaign.messageAdvisor=city && game.embassyReport(city->owner) ? "foreign" : "travelers";
            return;
        }
        if (event.key=="world.foreign_government" || event.key=="world.foreign_revolt") {
            campaign.show(title,{});campaign.messageAt={80,64};return;
        }
        if (event.key=="world.disaster_defection") {campaign.show(title,{});campaign.messageAt={80,80};return;}
        if (event.key=="world.revolution" || event.key=="world.new_cabinet" || event.key=="world.nuclear_test" ||
            event.key=="notice.wonder_expired" || event.key=="world.climate_warning" || event.key=="world.global_warming") {
            campaign.show(title,{});campaign.newspaper=true;return;
        }
        if (prefs.on[CampaignPreferences::Animations] && event.focus &&
            (event.key=="notice.city_festival" || (event.key=="notice.city_disorder" && riotTurn!=game.turn()))) {
            if (const auto* city=game.cityAt(event.focus->first,event.focus->second)) {
                sceneEventCity=city->id;constructionMode=0;celebrationProcession=event.key=="notice.city_festival";
                if (!celebrationProcession) riotTurn=game.turn();
                processionStart=SDL_GetTicks64();panoramaCanvas.reset();
            }
        }
        if (event.key=="report.founding_scene" && event.focus) {
            const auto* town=game.cityAt(event.focus->first,event.focus->second);
            if (town && prefs.on[CampaignPreferences::Animations]) {
                sceneEventCity=town->id;constructionMode=-3;processionStart=SDL_GetTicks64();panoramaCanvas.reset();
                campaign.show(title,{});
            }
            return;
        }
        if (event.key=="notice.ship_part_ready") {
            const auto item=std::find_if(event.arguments.begin(),event.arguments.end(),[](const auto& a){return a.first=="item";});
            if (item==event.arguments.end()) return;
            const int kind=item->second=="ss_structural" ? 0 : item->second=="ss_component" ? 1 : 2;
            if (!game.unfittedParts()[kind]) return;
            endgame.fitting(game,kind);return;
        }
        const auto& binding=campaignBindings["turn_messages"][event.key.c_str()];
        if (binding.isArray() && binding.size()==3) {
            auto message=title;
            const auto original=royalMessages.find(binding.at(0).str);
            if (locale.language()=="en" && original!=royalMessages.end()) {
                message=original->second;
                for (const auto& arg:translatedArguments(event.arguments)) {
                    const std::string token=arg.first=="city" ? "$RPLC1" : arg.first=="item" ? "$US" : "";
                    if (token.empty()) continue;
                    size_t pos=0;
                    while ((pos=message.find(token,pos))!=std::string::npos) {
                        message.replace(pos,token.size(),arg.second);pos+=arg.second.size();
                    }
                }
                if (event.key=="world.disaster_famine") message+="^"+locale.text("disaster.demand_granary");
            }
            const bool disaster=event.key.rfind("world.disaster_",0)==0;
            const auto* town=event.focus ? game.cityAt(event.focus->first,event.focus->second) : nullptr;
            const bool foreign=disaster && town && town->owner;
            if (foreign) message=message.substr(0,message.find('^'));
            campaign.show(std::move(message),{});
            campaign.messageAt={binding.at(1).asInt(),foreign ? 64 : binding.at(2).asInt()};
            if (disaster) campaign.messageAdvisor=foreign ? "travelers" : "domestic";
            return;
        }
        if (event.key=="world.palace_award") {
            if (!prefs.on[CampaignPreferences::Palace] && options.report!="palace") return;
            ++palaceRevision;
            auto displaySections=[&]() {
                if (!currentReport) return;
                currentReport->arguments={{"phase","sections"}};
                campaignNews.push_front(*currentReport);
            };
            auto complete=[&](int section,int style) {
                priorHeights=game.palaceHeights();priorStyles=game.palaceStyles();
                if (!game.extendPalace(section,style) || !nativeAtlas) return;
                ++palaceRevision;palaceStage=PalaceStage::Reveal;palaceStart=SDL_GetTicks64();palaceDissolve.reset();
                currentReport->arguments={{"phase","complete"}};
                campaign.show(locale.text("world.palace_award"),{});
            };
            auto displayStyles=[&,displaySections,complete](int section) {
                ++palaceRevision;palaceStage=PalaceStage::Styles;palaceSection=section;
                currentReport->arguments={{"section",std::to_string(section)}};
                std::vector<CampaignDialog::Row> styles;
                for (int style=0;style<3;++style) styles.push_back({locale.text("palace.style",{{"number",std::to_string(style+1)}}),
                    [section,style,complete](){complete(section,style);}});
                campaign.show(locale.text("palace.choose_style"),std::move(styles),displaySections);
            };
            if (nativeAtlas && event.arguments.empty()) {
                palaceStage=PalaceStage::Notice;
                auto notice=locale.text("palace.notice");
                if (notice=="palace.notice") {
                    const auto text=royalMessages.find("PALACE");
                    notice=text!=royalMessages.end() ? text->second : title;
                }
                campaign.show(notice,{},displaySections);return;
            }
            for (const auto& [key,value]:event.arguments) {
                if (key=="phase" && value=="complete") {
                    palaceStage=PalaceStage::Reveal;palaceDissolve.reset();palaceStart=0;
                    campaign.show(title,{});return;
                }
                if (key=="section") {
                    for (int i=1;i<=7;++i) if (game.canExtendPalace(i) && value==std::to_string(i)) {displayStyles(i);return;}
                }
            }
            palaceStage=PalaceStage::Sections;
            std::vector<CampaignDialog::Row> sections;
            for (int i=1;i<12;++i) if (game.canExtendPalace(i)) {
                if (i>=9) sections.push_back({locale.text("palace.grounds",{{"letter",std::string(1,char('A'+i-9))}}),
                    [complete,i](){complete(i,0);}});
                else sections.push_back({locale.text("palace.section",{{"number",std::to_string(i)}}),
                    [i,displayStyles](){displayStyles(i);}});
            }
            if (!sections.empty()) {campaign.show(locale.text("palace.choose_section"),std::move(sections),displaySections);return;}
        }
        if (event.key=="world.historian") {
            std::string author,category;
            std::vector<CampaignDialog::Row> rows;
            for (const auto& arg:event.arguments) {
                if (arg.first=="author") author=locale.text("historian.author."+arg.second);
                else if (arg.first=="category") category=locale.text("historian.category."+arg.second);
                else if (arg.first.rfind("rank.",0)==0) {
                    const auto rank=arg.first.substr(5);
                    rows.push_back({locale.text("historian.row",{{"rank",rank},{"rating",locale.text("historian.rating."+rank)},
                        {"civilization",dataName("civilization."+arg.second,arg.second)}}),{},false});
                }
            }
            rows.push_back({locale.text("peace.continue")});
            campaign.show(locale.text("world.historian",{{"author",author},{"category",category}}),std::move(rows));
            campaign.selected=int(campaign.rows.size())-1;
            return;
        }
        if (event.key=="world.discovery_emissary") {
            const auto reply=locale.text("science.foreign_report",translatedArguments(event.arguments));
            campaign.show(title,{{locale.text("diplomacy.yes"),[&,reply](){campaign.show(reply,{{locale.text("peace.continue")}});}},
                                 {locale.text("diplomacy.no")}});
            return;
        }
        const bool discovery=event.key=="notice.technology_discovered";
        if (discovery || event.key=="notice.building_built") {
            const auto it=std::find_if(event.arguments.begin(),event.arguments.end(),[&](const auto& a){return a.first==(discovery ? "technology" : "item");});
            if (it!=event.arguments.end() && (!discovery || rules.technology(it->second)>=0)) {
                if (discovery) {
                    discoveryId=it->second;
                    const auto flag=[&](const char* key){return std::any_of(event.arguments.begin(),event.arguments.end(),
                        [&](const auto& a){return a.first==key && a.second=="1";});};
                    modernDiscovery=flag("modern");modernScholars=flag("scientists");
                    if (!flag("announcement") && !rules.technologies[size_t(rules.technology(discoveryId))].repeatable) {
                        const auto id=discoveryId;discoveryId.clear();
                        discoveryArticle(id,flag("court_exchange"));
                    }
                    return;
                }
                const int index=rules.building(it->second);
                const auto* town=event.focus ? game.cityAt(event.focus->first,event.focus->second) : nullptr;
                if (town && !town->owner && !town->autoProduction && prefs.on[CampaignPreferences::Animations]) {
                    const int mode=panoramaConstructionMode(visuals.panorama,it->second);
                    if (mode>1 && (mode<=21 || mode>24)) {
                        sceneEventCity=town->id;constructionMode=mode;constructionRevealed=false;
                        processionStart=SDL_GetTicks64();panoramaCanvas.reset();
                        campaign.show(title,{});return;
                    }
                }
                if (index>=0) {
                    campaign.show(title,{});campaign.newspaper=true;return;
                }
                return;
            }
        }
        if (event.key=="notice.civilization_eliminated" || event.key=="notice.civilization_collapsed") {
            campaign.show(title,{});campaign.messageAt={100,80};
            const auto captor=std::find_if(event.arguments.begin(),event.arguments.end(),[](const auto& a){return a.first=="captor_civilization";});
            if (captor!=event.arguments.end() && captor->second==game.civilization()) campaign.messageAdvisor="military";
            return;
        }
        if (event.key=="world.city_taken" || event.key=="world.city_sacked" || event.key=="world.occupation") {
            campaign.show(title,{});
            if (event.key=="world.occupation") {
                const auto* city=event.focus ? game.cityAt(event.focus->first,event.focus->second) : nullptr;
                if (city && prefs.on[CampaignPreferences::Animations]) {
                    sceneEventCity=city->id;constructionMode=-2;processionStart=SDL_GetTicks64();panoramaCanvas.reset();
                } else campaign.newspaper=true;
            }
            else {campaign.messageAt={100,80};campaign.messageAdvisor="military";}
            return;
        }
        if (event.key=="world.stack_destroyed" || event.key=="world.sdi_protects") {
            campaign.show(title,{});campaign.messageAt={80,80};return;
        }
        if (event.focus && event.key.rfind("notice.",0)==0) {
            if (event.key=="notice.unit_built" || event.key=="notice.city_disorder" || event.key=="notice.city_starvation")
                campaign.show(title,{},reviewCity);
            else campaign.show(title,{});
            if (event.key=="notice.meltdown" || event.key=="notice.city_starvation" || event.key=="notice.city_starved" || event.key=="notice.city_settler_starvation" ||
                event.key=="notice.city_festival_ended" || event.key=="notice.city_government_falls" || event.key=="notice.city_festival") {
                campaign.newspaper=true;return;
            }
            const bool military=event.key=="notice.unsupported_unit" || event.key=="notice.unit_built";
            const bool pollution=event.key=="notice.pollution";
            campaign.messageAt={event.key=="notice.unit_built" || pollution ? 80 : 100,pollution ? 64 : 80};
            campaign.messageAdvisor=pollution ? "science" : military ? "military" : "domestic";return;
        }
        campaign.show(title,{{locale.text("peace.continue")}});
    };
    auto closeDiscovery=[&]() {
        const auto id=std::move(discoveryId);discoveryId.clear();
        const int index=rules.technology(id);
        if (index>=0 && !rules.technologies[size_t(index)].repeatable)
            discoveryArticle(id);
    };
    auto writeSession=[&](const std::string& file) {
        std::vector<TurnEvent> reports;
        if (currentReport) reports.push_back(*currentReport);
        reports.insert(reports.end(),campaignNews.begin(),campaignNews.end());
        if (pendingTurnUI && !game.turnPending() && game.audience().owner<0)
            for (const auto& event:game.turnEvents()) if (newsEvent(event)) reports.push_back(event);
        const SavedCourtView court=game.audience().owner<0 ? SavedCourtView{} :
            SavedCourtView{audienceChoice,audienceGreeting ? greetingVariant : -1};
        return game.save(saves,file,error,reports,court);
    };
    auto queueNote=[&](const std::string& topic,const std::string& subject={}) {
        if (game.year()<0 && prefs.advice(game.difficulty()) && book.hasHelp(topic))
            campaignNews.push_back({"help.note",{{"topic",topic},{"subject",subject}},{}});
    };
    auto finishTurnUI=[&]() {
        if(game.turnPending() || game.audience().owner>=0) return;
        retirementWarning=!game.turnEvents().empty() && game.turnEvents().back().key=="retirement.warning";
        if(game.gameOver() || game.awaitingYearLimitChoice()) {
            researchOpen=false;productionAttention.clear();yearLimitIndex=0;message=locale.text(game.endingNotice());return;
        }
        selected=nextPlayerUnit(game.units(),0,false);
        if (const auto* unit=game.unit(selected)) {
            focusX=unit->x;focusY=unit->y;
            if (!view.contains(focusX,focusY)) center();
        }
        if (!game.turnEvents().empty()) {const auto& e=game.turnEvents().back();message=locale.text(e.key,translatedArguments(e.arguments));}
        if (game.needsResearchChoice())
            for (const auto& t:rules.technologies) if (game.canResearch(t.id)) {openResearch();break;}
        for (const auto& e:game.turnEvents()) if (e.key=="notice.technology_discovered") {
            message=locale.text(e.key,translatedArguments(e.arguments));
        }
        for (const auto& event:game.turnEvents()) if (newsEvent(event)) {
            campaignNews.push_back(event);
            if (event.key=="notice.city_disorder") {
                const auto name=std::find_if(event.arguments.begin(),event.arguments.end(),[](const auto& a){return a.first=="city";});
                queueNote("DISORDER",name==event.arguments.end() ? "" : name->second);
            }
        }
        if (game.year()<0 && prefs.advice(game.difficulty())) {
            const auto& advice=campaignBindings["settler_advice"];
            for (const auto& [key,topic]:{std::pair{"first_help_turns","HELP1"},std::pair{"second_help_turns","HELP2"}})
                for (const auto& n:advice[key].array) if (uint64_t(n.asInt())==game.turn()) queueNote(topic);
            if (const auto* u=game.unit(selected)) for (const auto& topic:game.settlerAdvice(*u,advice)) {
                const City* nearest=nullptr;int gap=std::numeric_limits<int>::max();
                for (const auto& c:game.cities()) if (!c.owner) {
                    int dx=std::abs(c.x-u->x);int dist=std::max(std::min(dx,rules.width-dx),std::abs(c.y-u->y));
                    if (dist<gap) {nearest=&c;gap=dist;}
                }
                queueNote(topic,nearest ? nearest->name : "");
            }
        }
        queueFirstScienceNote();showCampaignNews();
        if (retirementWarning) {
            message=locale.text("retirement.warning",game.turnEvents().back().arguments);
        }
        queueProductionAttention();showProductionAttention();
    };
    auto discardTurnConfirmations=[&]() {
        SDL_FilterEvents([](void* context,SDL_Event* event) {
            if(event->type!=SDL_KEYDOWN) return 1;
            const auto& bindings=*static_cast<scrp::KeyBindings<Action>*>(context);
            const auto key=event->key.keysym.scancode;
            return (bindings.isBound(Action::Continue,key) || bindings.isBound(Action::End,key) ||
                    bindings.isBound(Action::Skip,key)) ? 0 : 1;
        },&keys);
    };
    std::function<bool(Command)> order;
    int dossierOwner=-1;
    bool dossierFromOverview=false;
    auto openAdvisors=[&](){
        std::vector<CampaignDialog::Row> rows;
        for (auto page:advisorReports) rows.push_back({locale.text(std::string("menu.report.")+reportName(page)),[&,page](){openReport(page);}});
        campaign.show(locale.text("menu.advisors"),std::move(rows));campaign.choiceAt={112,8};campaign.barMenu=true;
    };
    auto dossier=[&](int owner) {
        if (owner<=0 || !game.embassyReport(owner)) return;
        dossierFromOverview=reportPage==ReportPage::Intelligence;
        dossierOwner=owner;openReport(ReportPage::Dossier);
    };
    bool bypassMission=false;
    bool confirmedStrength=false;
    order = [&](Command command) {
        command.unit = game.pendingTribe() && (command.order==Order::FoundCity || command.order==Order::Skip) ? game.pendingTribe() : selected;
        const auto* previous = game.unit(selected);
        const Unit before = previous ? *previous : Unit{};
        if (previous && previous->moves>0 && previous->activity==Activity::Active && (command.order==Order::Move || command.order==Order::Pillage)) {
            const int owner=game.orderTreatyOpponent(before,command);
            if (owner && game.atPeace(0,owner) && command.name!="war") {
                const auto* nation=game.participant(owner);
                campaign.show(locale.text("encounter.break_treaty",{{"nation",nation ? dataName("civilization."+nation->civilization,nation->civilization) : ""}}),
                    {{locale.text("mission.cancel")},{locale.text("encounter.proceed"),[&,command]() mutable {command.name="war";order(command);}}});
                campaign.choiceAt={80,80};
                return true;
            }
            if (command.order==Order::Move && owner && before.moves<3 && !confirmedStrength &&
                std::any_of(game.units().begin(),game.units().end(),[&](const Unit& u){return u.owner==owner && u.x==view.wrap(int64_t(before.x)+command.dx) && u.y==before.y+command.dy;})) {
                campaign.show(locale.text("encounter.partial",{{"moves",std::to_string(before.moves)}}),
                    {{locale.text("mission.cancel")},{locale.text("encounter.attack"),[&,command](){confirmedStrength=true;order(command);confirmedStrength=false;}}});
                campaign.choiceAt={80,80};
                return true;
            }
        }
        if (!bypassMission && previous && command.order==Order::Move) {
            const int tx=game.wrap(int64_t(before.x)+command.dx),ty=before.y+command.dy;
            const auto optionsHere=game.missionsAt(before,tx,ty);
            if (!optionsHere.empty()) {
                const auto* c=game.cityAt(tx,ty);
                const auto cityName=c ? c->name : locale.text("mission.unit");
                const int owner=c ? c->owner : 0;
                if (optionsHere.front().order==Order::Bribe) {
                    const auto& quote=optionsHere.front();
                    const auto target=std::find_if(game.units().begin(),game.units().end(),[&](const Unit& u){return u.x==tx && u.y==ty;});
                    if (!quote.canQuote || target==game.units().end()) return false;
                    const auto& type=rules.units.at(size_t(target->type));
                    const auto* rival=game.participant(target->owner);
                    auto heading=locale.text("mission.desert_quote",{{"unit",dataName("unit."+type.id,type.name)},
                        {"nation",rival ? dataName("civilization_adjective."+rival->civilization,rival->civilization) : locale.text("mission.foreign")},
                        {"gold",std::to_string(quote.price)},{"treasury",std::to_string(game.money())}});
                    std::vector<CampaignDialog::Row> rows;
                    if (quote.enabled) rows={{locale.text("mission.cancel")},{locale.text("mission.pay"),[&,command]() mutable {command.order=Order::Bribe;order(command);}}};
                    campaign.show(std::move(heading),std::move(rows));campaign.choiceAt={100,80};return true;
                }
                if (c && c->owner && optionsHere.front().order==Order::Trade) {
                    command.order=Order::Trade;
                } else {
                    std::vector<CampaignDialog::Row> rows;
                    if (c && !c->owner) rows.push_back({locale.text("mission.keep_moving"),[&,command](){
                        bypassMission=true;order(command);bypassMission=false;
                    }});
                    for (const auto& choice:optionsHere) {
                        std::string key;
                        switch (choice.order) {
                        case Order::Trade:key="trade";break;case Order::HelpWonder:key="wonder";break;
                        case Order::Embassy:key="embassy";break;case Order::Investigate:key="investigate";break;
                        case Order::StealTechnology:key="steal";break;case Order::Sabotage:key="sabotage";break;
                        case Order::Incite:key="incite";break;case Order::Bribe:key="bribe";break;
                        case Order::Audience:key="meet";break;default:continue;
                        }
                        const auto title=locale.text("mission."+key,{{"gold",std::to_string(choice.price)}});
                        auto perform=[&,choice,command,owner,tx,ty](std::string mode) {
                            Command action=command;action.order=choice.order;action.name=std::move(mode);
                            if (action.order==Order::Audience) action.name="diplomat";
                            if (action.order==Order::Investigate) {
                                const auto* target=game.cityAt(tx,ty);if (!target) return;
                                pendingInspection=action;
                                selectedCity=size_t(target-game.cities().data());cityCursor=CityCursor::None;cityMap.reset();cityTab=0;cityOpen=true;
                                cityUnitFirst=cityBuildingFirst=0;return;
                            }
                            if (!order(action)) return;
                            if (action.order==Order::Embassy) dossier(owner);
                        };
                        rows.push_back({title,[&,choice,perform,owner,cityName](){
                            if (choice.order==Order::Incite) {
                                std::vector<CampaignDialog::Row> confirm;
                                if (choice.enabled) {
                                    confirm={{locale.text("mission.cancel")},{locale.text("mission.incite"),[perform](){perform("war");}}};
                                    if (game.atPeace(0,owner) && choice.price<=game.money()/2)
                                        confirm.push_back({locale.text("mission.subvert",{{"gold",std::to_string(choice.price*2)}}),[perform](){perform("subvert");}});
                                }
                                campaign.show(locale.text("mission.revolt_quote",{{"city",cityName},{"gold",std::to_string(choice.price)}}),std::move(confirm));
                                campaign.choiceAt={100,80};
                            } else if (choice.order==Order::StealTechnology && game.atPeace(0,owner)) {
                                const auto* rival=game.participant(owner);
                                campaign.show(locale.text("encounter.break_treaty",{{"nation",rival ? dataName("civilization."+rival->civilization,rival->civilization) : ""}}),
                                    {{locale.text("mission.cancel")},{locale.text("encounter.proceed"),[perform](){perform("war");}}});
                                campaign.choiceAt={80,80};
                            } else perform({});
                        },choice.enabled || choice.canQuote});
                    }
                    const bool envoy=rules.units.at(size_t(before.type)).ability=="diplomat";
                    campaign.show(locale.text(envoy ? "mission.envoy_arrives" : "mission.caravan_arrives",{{"city",cityName},
                        {"nation",dataName("civilization_adjective."+game.civilization(),game.civilization())}}),std::move(rows));
                    campaign.choiceAt={envoy ? 80 : 100,80};return true;
                }
            }
        }
        const Unit* passenger=nullptr;
        if (command.order==Order::Unload && previous) for (const auto& u:game.units()) {
            if (u.owner==before.owner && u.id!=before.id && u.x==before.x && u.y==before.y &&
                (rules.units[u.type].domain==Domain::Land || (rules.units[before.type].carrier && rules.units[u.type].domain==Domain::Air)) &&
                (u.activity==Activity::Sentry || u.moves>0) && (!passenger || u.rosterSlot<passenger->rosterSlot)) passenger=&u;
        }
        const EntityId landingUnit=passenger ? passenger->id : 0;
        const auto* destination=command.order==Order::Move ? game.cityAt(before.x+command.dx,before.y+command.dy) : nullptr;
        const EntityId occupiedCity=destination && destination->owner!=0 ? destination->id : 0;
        const bool hadReadyUnit=game.hasReadyUnit(),wasSciencePaused=game.researchPhasePaused(),wasPending=game.turnPending(),hadGovernmentChoice=game.governmentChoice();
        const auto beforeTurn=game.turn();const auto beforeAudience=game.audience();
        const auto beforeEvents=game.turnEvents().size();
        const auto beforeWars=game.civilWars().size();
        const auto playerUnits=[&](){return std::count_if(game.units().begin(),game.units().end(),[](const Unit& u){return !u.owner;});};
        const auto previousUnits=playerUnits();
        std::string key;
        const bool accepted = game.apply(command, key);
        if (!accepted && key=="notice.zone_of_control" && nativeAtlas && prefs.on[CampaignPreferences::Sound])
            battleAudio.play(combatAudio["driver"].str,campaignBindings["scene_sounds"]["blocked"].asInt());
        if (!accepted) {
            std::string binding=key;
            if (key=="notice.work_unavailable" && command.order==Order::Irrigate) binding="irrigate";
            if (key=="notice.work_unavailable" && command.order==Order::Mine) binding="mine";
            const auto& topic=campaignBindings["order_errors"][binding.c_str()].str;
            if (!topic.empty()) book.note(campaign,topic,{},true);
        }
        if (!accepted && key=="notice.senate_veto") {campaign.show(locale.text(key),{});campaign.messageAt={100,80};}
        if (accepted && command.order!=Order::EndTurn && !wasSciencePaused && !wasPending && game.turn()==beforeTurn)
            for (size_t i=beforeEvents;i<game.turnEvents().size();++i) {
                const auto& event=game.turnEvents()[i];
                if (newsEvent(event))
                    campaignNews.push_back(event);
            }
        if (accepted && game.turn() && playerUnits()>previousUnits && previousUnits<=1)
            queueNote(previousUnits ? "FIRSTUNIT2" : "FIRSTUNIT1");
        if (accepted && game.civilWars().size()>beforeWars) {
            queueNote("SCHISM");
            size_t remaining=game.civilWars().size()-beforeWars;
            auto first=game.turnEvents().end();
            while (remaining && first!=game.turnEvents().begin()) if ((--first)->key=="notice.civil_war") --remaining;
            for (;first!=game.turnEvents().end();++first) if (first->key=="notice.civil_war") civilWarNotices.push_back(*first);
        }
        // Queued confirmations belong to the displayed turn, including manual
        // boundaries whose replay is too short to consume those events itself.
        if(accepted && (game.turn()!=beforeTurn || (wasPending && !game.turnPending()))) discardTurnConfirmations();
        turnFlow.observe(command.order,accepted,hadReadyUnit,game);
        message = locale.text(key, translatedArguments(game.noticeArguments()));
        if (accepted && (command.order==Order::Trade || command.order==Order::StealTechnology ||
            command.order==Order::Sabotage || command.order==Order::Incite)) {
            campaign.show(message,{});campaign.messageAt={80,80};
        }
        if (key.rfind("terrain.", 0) == 0) {
            const auto id = rules.terrain(key.substr(8));
            if (id >= 0) message = dataName(key, rules.terrains[id].name);
        }
        if (accepted) {
            if (landingUnit) selected=landingUnit;
            const bool airMove=command.order==Order::Move && before.id && game.fliesSorties(before);
            const bool resumedTravel=!wasPending && !game.worldActions().empty() &&
                ((beforeAudience.owner>=0 && game.audience().owner<0) || (hadGovernmentChoice && !game.governmentChoice()));
            if ((airMove || key.rfind("notice.battle_",0)==0 || key=="world.nuclear_strike" || key=="notice.air_fuel_lost" || command.order==Order::GoTo || command.order==Order::AirStrike || command.order==Order::ReturnToBase || resumedTravel) && prefs.on[CampaignPreferences::Animations] && !options.smoke) {
                replay.begin(game,SDL_GetTicks64(),moveMs,battleMs,showMap);
                replayShown=std::numeric_limits<size_t>::max();
            }
            if (key=="notice.audience_requested" || command.order==Order::Audience || command.order==Order::Peace) audienceChoice=0;
            if (!beforeAudience.received && game.audience().received && nativeAtlas && visuals.meeting.enabled) {
                audienceGreeting=true;greetingVariant=game.audience().greetingVariant;
            }
            if (!game.audience().received) audienceGreeting=false;
            bool moving = false;
            if (command.order == Order::Move && !airMove && moveMs && prefs.on[CampaignPreferences::Animations] && !options.smoke) {
                if (const auto* after = game.unit(before.id); after && (before.x != after->x || before.y != after->y)) {
                    motion = {before.id,SDL_GetTicks64(),moveMs,command.dx,command.dy};
                    if (!view.contains(after->x,after->y)) view.center(before.x,before.y);
                    moving = true;
                }
            }
            if (occupiedCity && !game.gameOver()) {
                for (size_t i=0;i<game.cities().size();++i) if (game.cities()[i].id==occupiedCity && game.cities()[i].owner==0) {
                    selectedCity=i;focusX=game.cities()[i].x;focusY=game.cities()[i].y;cityCursor=CityCursor::None;cityMap.reset();roster.first=0;cityOpen=true;break;
                }
            }
            if (command.order == Order::FoundCity && key!="notice.joined_city") {
                selectedCity = game.cities().size() - 1; const auto& city = game.cities().back();
                focusX = city.x; focusY = city.y; cityCursor=CityCursor::None;cityMap.reset();roster.first=0;cityOpen = true;
                if (prefs.advice(game.difficulty()) && game.year()<0 &&
                    std::count_if(game.cities().begin(),game.cities().end(),[](const City& c){return c.owner==0;})==1)
                    book.note(campaign,"FIRSTPRODUCT");
                if (prefs.on[CampaignPreferences::Animations]) {
                    const auto year=game.year();
                    const auto date=locale.text("panel.year",{{"year",std::to_string(year<0 ? -year : year)},{"era",locale.text(year<0 ? "era.bc" : "era.ad")}});
                    campaignNews.push_back({"report.founding_scene",{{"city",city.name},{"date",date}},std::make_pair(city.x,city.y)});
                }
            }
            if (!moving && !landingUnit && command.order!=Order::Production && command.order!=Order::RenameCity && command.order!=Order::Activate && command.order!=Order::Audience && command.order!=Order::Government && command.order!=Order::Peace) choose(false);
            if (const auto* unit = game.unit(selected); unit && !moving && command.order!=Order::Production && command.order!=Order::RenameCity && command.order!=Order::Activate && command.order!=Order::Audience && command.order!=Order::Government && command.order!=Order::Peace) {
                focusX = unit->x; focusY = unit->y;
                if (!view.contains(unit->x, unit->y)) center();
            }
            if (game.conquestChoice()) openResearch();
            blinkStart = SDL_GetTicks64();
            if (command.order==Order::EndTurn || (wasSciencePaused && command.order==Order::Research) || (wasPending && (game.turn()!=beforeTurn || game.audience().owner!=beforeAudience.owner))) {
                if (!options.smoke && prefs.on[CampaignPreferences::Animations] && prefs.on[CampaignPreferences::EnemyMoves])
                    replay.begin(game,SDL_GetTicks64(),moveMs,battleMs,showMap);
                replayShown=std::numeric_limits<size_t>::max();pendingTurnUI=replay.active();
                if (!pendingTurnUI) finishTurnUI();
            } else if (game.gameOver() && game.turn()!=beforeTurn) finishTurnUI();
            if (game.turn()!=beforeTurn && prefs.on[CampaignPreferences::AutoSave]) {
                const int index=CampaignPreferences::autoSlot(game.turn());
                if (index>=0 && !writeSession("autosave-"+std::to_string(index)+".json")) {
                    message=locale.text("notice.save_failed");std::cerr<<error<<'\n';
                }
            }
        }
        return accepted;
    };
    auto advanceIfReady = [&]() {
        if (endgame.page!=EndgameView::Closed || replayPage!=ReplayPage::Closed || famePage!=FamePage::Closed || reportPage!=ReportPage::Closed || worldMenuOpen || ordersMenuOpen || pickingGoTo) return false;
        const bool busy=game.gameOver() || game.awaitingYearLimitChoice() || retirementWarning || !civilWarNotices.empty() || motion.active(SDL_GetTicks64()) || replay.active() || pendingTurnUI || game.audience().owner>=0 || game.governmentChoice() || gameMenuOpen || revolutionConfirm || naming || cityOpen || unitPickerOpen || memorialOpen || populationOpen || researchOpen || ratesOpen || startup.open();
        if (!turnFlow.shouldAdvance(game,busy || welcomeOpen || tutorialOpen || !discoveryId.empty() || campaign.open())) return false;
        order({Order::EndTurn});
        return true;
    };
    center();
    if (!selected) {
        const auto city = std::find_if(game.cities().begin(), game.cities().end(), [](const City& c) { return c.owner == 0; });
        if (city != game.cities().end()) {
            focusX = city->x; focusY = city->y; selectedCity = size_t(city - game.cities().begin());
            center(); message = locale.text("notice.city_founded", {{"city", city->name}});
        }
    }
    const int cityX=8, cityY=top+4;
    int cityWidth=width-16, cityHeight=height-top-bottom-8;
    auto buildingRows=[&]() {return size_t(std::max(1,(std::min(240,height-16)-66)/14));};
    auto productionHelpRows=[&]() {return size_t(std::max(1,(std::min(240,height-16)-64)/12));};
    auto meetingScene=[&]() {
        const auto* player=game.participant(game.audience().owner);
        return game.audience().received && !game.audience().offer.empty() && nativeAtlas && visuals.meeting.enabled && width>=320 && height>=200 && player && visuals.meeting.portraits.count(player->civilization);
    };
    auto audienceRect=[&]() {return meetingScene() ? SDL_Rect{(width-320)/2,(height-200)/2,320,200} : SDL_Rect{(width-std::min(280,width-16))/2,(height-112)/2,std::min(280,width-16),112};};
    auto audiencePeople=[&]() {
        const auto* player=game.participant(game.audience().owner);
        const int civ=player ? rules.civilization(player->civilization) : -1;
        return civ>=0 ? dataName("civilization."+player->civilization,rules.civilizations[size_t(civ)].name) :
            locale.text("diplomacy.people",{{"owner",std::to_string(game.audience().owner)}});
    };
    auto confirmRect=[&]() {const int w=std::min(264,width-16);return SDL_Rect{(width-w)/2,(height-72)/2,w,72};};
    auto pictureHeight=[&]() {return nativeAtlas && !campaign.image.empty() ? std::min(74,height/3) : 0;};
    auto campaignRows=[&]() {return std::max(1,std::min(int(campaign.rows.size()),(height-48-pictureHeight())/12));};
    auto campaignRect=[&]() {const int w=std::min(width-12,312),h=32+pictureHeight()+campaignRows()*12;return SDL_Rect{(width-w)/2,(height-h)/2,w,h};};
    auto endingRect=[&]() {const int w=std::min(360,width-16),h=std::min(132,height-16);return SDL_Rect{(width-w)/2,(height-h)/2,w,h};};
    auto nativeDialog=[&](const SDL_Rect& r) {
        gfx.fillRectScreen(r.x,r.y,r.w,r.h,{153,153,153,255});
        if (nativeAtlas && !visuals.dialogPattern.atlas.empty()) {
            const auto& pattern=visuals.dialogPattern;
            for (int y=0;y<r.h;y+=pattern.source.h) for (int x=0;x<r.w;x+=pattern.source.w) {
                auto part=pattern;part.source.w=std::min(part.source.w,r.w-x);part.source.h=std::min(part.source.h,r.h-y);
                require(art.drawNative(gfx,part,r.x+x,r.y+y),SDL_GetError());
            }
        }
        gfx.drawRectScreen(r.x,r.y,r.w,r.h,{0,0,0,255});gfx.drawRectScreen(r.x+1,r.y+1,r.w-2,r.h-2,{255,255,255,255});
    };
    auto flushConfirmations=[&]() {
        SDL_FilterEvents([](void* context,SDL_Event* queued) {
            if (queued->type!=SDL_KEYDOWN) return 1;
            const auto& bindings=*static_cast<scrp::KeyBindings<Action>*>(context);const auto scan=queued->key.keysym.scancode;
            return (bindings.isBound(Action::Continue,scan) || bindings.isBound(Action::End,scan) || bindings.isBound(Action::Skip,scan)) ? 0 : 1;
        },&keys);
    };
    auto resetSessionView=[&](bool queueProduction=true) {
        openReport(ReportPage::Closed);endingGraph=false;worldMenuOpen=ordersMenuOpen=false;endGoToPick();
        replayPage=ReplayPage::Closed;historicalMap.reset();
        endgame.open(EndgameView::Closed);endingSceneSeen=advertSeen=leaveAfterAd=false;battleAudio.stop();soundScene.clear();
        famePage=FamePage::Closed;fameAttempted=false;fameResult.reset();fameSlot.reset();
        view.worldWidth=rules.width;view.worldHeight=rules.height;
        campaign={};campaignNews.clear();currentReport.reset();discoveryId.clear();introOpen=tutorialOpen=welcomeOpen=false;creatingWorld=false;motion={};replay={};pendingTurnUI=false;deferredInput.clear();bareTerrain=awaitingRevealKey=keyboardMap=false;heldDirection=SDL_SCANCODE_UNKNOWN;civilWarNotices.clear();turnFlow.reset();selected=nextPlayerUnit(game.units(),0,false);
        shownEliminations=game.eliminations().size();
        selectedCity=std::numeric_limits<size_t>::max();focusX=rules.startX;focusY=rules.startY;
        naming=cityOpen=unitPickerOpen=memorialOpen=populationOpen=researchOpen=ratesOpen=purchaseOpen=buildingsOpen=saleOpen=productionOpen=productionHelpOpen=false;
        rateSelection=-1;findingCity=false;renameCity=0;audienceChoice=0;audienceGreeting=false;gameMenuOpen=revolutionConfirm=retirementWarning=false;governmentIndex=0;yearLimitIndex=0;
        startup.step=Startup::Step::Closed;setupMessage.clear();secret.clear();SDL_StopTextInput();
        sceneEventCity=0;constructionMode=0;riotTurn=UINT64_MAX;panoramaCanvas.reset();
        cityCursor=CityCursor::None;cityMap.reset();roster.first=0;cityBuildingFirst=cityUnitFirst=0;cityTab=0;draftRates=game.tradeRates();refreshArt();
        const auto city=std::find_if(game.cities().begin(),game.cities().end(),[](const City& c){return c.owner==0;});
        if (city!=game.cities().end()) {focusX=city->x;focusY=city->y;}
        center();resumeResearchChoice();productionAttention.clear();
        if (queueProduction) queueProductionAttention();
        blinkStart=SDL_GetTicks64();
        // Inputs confirming the old modal must not become first-turn orders.
        SDL_FlushEvent(SDL_KEYDOWN);SDL_FlushEvent(SDL_MOUSEBUTTONDOWN);SDL_FlushEvent(SDL_TEXTINPUT);
    };
    auto loadSlot=[&](const std::string& name) {
        std::vector<TurnEvent> reports;
        SavedCourtView court;
        if (!game.load(saves,name,error,&reports,&court)) {
            message=setupMessage=locale.text("notice.load_failed");std::cerr<<error<<'\n';return false;
        }
        resetSessionView();audienceChoice=court.row;audienceGreeting=court.greeting>=0;
        if (audienceGreeting) greetingVariant=court.greeting;
        campaignNews.assign(reports.begin(),reports.end());message=locale.text("notice.loaded");return true;
    };
    auto saveSession=[&]() {
        const bool saved=writeSession(slot);message=locale.text(saved ? "notice.saved" : "notice.save_failed");
        if (!saved) std::cerr<<error<<'\n';
    };
    int lastManualSlot=std::clamp(options.dosSlot,0,3);
    using FilePage=CampaignDialog::FilePage;
    char driveLetter='C';
    bool fileWriting=false;
    int fileBorder=0;
    std::string writeProblem;
    std::vector<std::string> fileLabels;
    int fileRow=0;
    auto confirmExit=[&](bool retire) {
        campaign.show(locale.text("info.confirm_quit"),{{locale.text("info.keep_playing")},{locale.text("info.yes_quit"),[&,retire](){
            if (retire) order({Order::Retire});else running=false;
            flushConfirmations();
        }}});
        campaign.choiceAt={100,80};
    };
    auto loadDosSlot=[&](int index) {
        std::vector<uint8_t> state,map;
        if (!civ1::readDosSlot(index,state,map,error) || !game.importDosSave(state,map,error)) {
            message=setupMessage=locale.text("notice.load_failed");std::cerr<<error<<'\n';return false;
        }
        // DOS resumes at the map even if an old city order is already complete.
        resetSessionView(false);message=locale.text("notice.loaded");return true;
    };
    auto loadFileChoice=[&](int index,const std::string& file,bool original) {
        if (original ? loadDosSlot(index) : loadSlot(file)) lastManualSlot=std::min(index,3);
        else {campaign.show(locale.text("notice.load_failed"),{});campaign.filePage=FilePage::Error;}
    };
    std::function<void(bool)> fileSlots=[&](bool writing) {
        fileWriting=writing;
        fileLabels.clear();
        std::vector<CampaignDialog::Row> rows;
        auto slotLabel=[&](int difficulty,const std::string& leader,const std::string& tribe,const std::string& year,bool bc) {
            return locale.text("setup.saved_file",{{"rank",locale.text("fame.title."+std::to_string(difficulty))},
                {"leader",leader},{"tribe",tribe},{"year",year},{"era",locale.text(bc ? "era.bc" : "era.ad")}});
        };
        for (int i=0;i<(writing ? 4 : 10);++i) {
            const auto file=i==0 ? slot : (i<4 ? "manual-" : "autosave-")+std::to_string(i)+".json";
            const bool local=driveLetter=='C' && saves.exists(file);
            std::string description=locale.text(local ? "setup.damaged_file" : "setup.empty_file");
            J saved;
            if (local && saves.read(file,saved)) {
                const auto& state=saved.contains("payload") ? saved["payload"] : saved;
                const auto& header=state["setup"];const auto year=Game::savedYear(state["year"]);
                if (!header["leader"].str.empty() && year) {
                    const auto id=state["civilization"].asString();
                    const auto key="civilization."+id;
                    auto tribe=header["tribe"].asString();
                    if (tribe.empty()) {tribe=locale.text(key);if (tribe==key) tribe=id;}
                    description=slotLabel(header["difficulty"].asInt(),header["leader"].str,tribe,std::to_string(std::abs(*year)),*year<0);
                }
            }
            const auto original=civ1::dosSlotFile(i,".SVE");
            const bool dos=driveLetter=='C' && scrp::Vfs::exists(original);
            std::string originalLabel;
            if (dos) {
                originalLabel=locale.text("setup.damaged_file");
                std::vector<uint8_t> bytes;
                if (scrp::Vfs::exists(civ1::dosSlotFile(i,".MAP")) && scrp::Vfs::read(original,bytes)) try {
                    const auto h=civ1::dosSaveHeader(bytes);
                    originalLabel=slotLabel(h.difficulty,h.leader,h.tribe,std::to_string(std::abs(h.year)),h.year<0);
                } catch (const std::exception&) {}
            }
            fileLabels.push_back(!local && dos ? originalLabel : description);
            rows.push_back({fileLabels.back(),[&,file,i,writing,local,dos,description,originalLabel](){
                fileRow=i;
                if (writing) {
                    const bool saved=driveLetter=='C' && writeSession(file);
                    message=locale.text(saved ? "notice.saved" : "notice.save_failed");
                    if (saved) lastManualSlot=i;
                    else {
                        writeProblem=locale.text(driveLetter=='C' ? "setup.save_write_error" : "setup.map_write_error");
                        if (driveLetter=='C') std::cerr<<error<<'\n';
                    }
                    campaign.show(locale.text(saved ? "setup.write_succeeded" : "setup.write_failed"),{});
                    campaign.filePage=saved ? FilePage::Receipt : FilePage::WriteError;
                } else if (local && dos) {
                    campaign.show(locale.text("setup.load_file"),{
                        {locale.text("setup.local_file",{{"name",description}}),[&,file,i](){loadFileChoice(i,file,false);}},
                        {locale.text("setup.dos_file",{{"name",originalLabel}}),[&,file,i](){loadFileChoice(i,file,true);}}},
                        [&,i](){fileSlots(false);campaign.selected=i;});
                    campaign.filePage=FilePage::Sources;
                } else if (local || dos) loadFileChoice(i,file,dos);
            }});
        }
        campaign.show(locale.text(writing ? "setup.save_file" : "setup.load_file"),std::move(rows));
        campaign.selected=writing ? lastManualSlot : 0;
        campaign.filePage=FilePage::Slots;
    };
    auto fileDrive=[&](bool writing) {
        fileWriting=writing;
        if (writing) fileBorder=game.random(2);
        writeProblem.clear();
        fileLabels.clear();
        campaign.show(locale.text(writing ? "setup.drive_save" : "setup.drive_load"),{});
        campaign.filePage=FilePage::Drive;
    };
    auto loadSession=[&]() {
        std::vector<CampaignDialog::Row> rows;
        if (saves.exists(slot)) rows.push_back({locale.text("options.manual_save"),[&](){loadSlot(slot);}});
        for (int i=4;i<=9;++i) {
            const auto file="autosave-"+std::to_string(i)+".json";
            if (saves.exists(file)) rows.push_back({locale.text("options.auto_slot",{{"slot",std::to_string(i)}}),[&,file](){loadSlot(file);}});
        }
        bool original=false;
        for (int i=0;i<10 && !original;++i) original=scrp::Vfs::exists(civ1::dosSlotFile(i,".SVE"));
        if (rows.empty() && original) fileDrive(false);
        else if (rows.empty() || (rows.size()==1 && saves.exists(slot))) loadSlot(slot);
        else campaign.show(locale.text("options.load"),std::move(rows));
    };
    std::function<void()> resize;
    std::function<void(int)> openPreferences=[&](int selection) {
        std::vector<CampaignDialog::Row> rows;
        for (int i=0;i<CampaignPreferences::Count;++i) {
            const auto label=locale.text(std::string("options.")+CampaignPreferences::names[size_t(i)]);
            rows.push_back({label,[&,i]() {
                auto changed=prefs;
                if (i==CampaignPreferences::Advice) {changed.on[size_t(i)]=prefs.advice(game.difficulty());changed.explicitAdvice=true;}
                changed.on[size_t(i)]=!changed.on[size_t(i)];
                if (changed.save(saves)) {
                    prefs=changed;
                    if (!prefs.on[CampaignPreferences::Sound]) battleAudio.stop();
                    turnFlow.setConfirmation(prefs.on[CampaignPreferences::EndTurn]);
                    book.setLongText(prefs.on[CampaignPreferences::PediaText]);
                } else message=locale.text("notice.save_failed");
                openPreferences(i);
            }});
            rows.back().marked=i==CampaignPreferences::Advice ? prefs.advice(game.difficulty()) : prefs.on[size_t(i)];
        }
        if (resizeCanvas) rows.push_back({locale.text("options.scale",{{"scale",std::to_string(windowScale)}}),[&]() {
            std::vector<CampaignDialog::Row> sizes;
            for (int i=1;i<=8;++i) sizes.push_back({std::to_string(i)+"x",[&,i]() {
                auto changed=prefs;changed.scale=i;
                if (changed.save(saves)) {
                    prefs=changed;windowScale=i;updateCursor();
                    SDL_SetWindowMinimumSize(display.window.window(),320*i,200*i);resize();
                } else message=locale.text("notice.save_failed");
                openPreferences(CampaignPreferences::Count);
            }});
            campaign.show(locale.text("options.choose_scale"),std::move(sizes),[&](){openPreferences(CampaignPreferences::Count);});
            campaign.selected=windowScale-1;
        }});
        const int volumeRow=int(rows.size());
        rows.push_back({locale.text("options.volume",{{"percent",std::to_string(prefs.volume)}}),[&,volumeRow]() {
            std::vector<CampaignDialog::Row> levels;
            for (int i=0;i<=100;i+=10) levels.push_back({locale.text("options.percent",{{"percent",std::to_string(i)}}),[&,volumeRow,i]() {
                auto changed=prefs;changed.volume=i;
                if (changed.save(saves)) {prefs=changed;battleAudio.volume(i);}
                else message=locale.text("notice.save_failed");
                openPreferences(volumeRow);
            }});
            campaign.show(locale.text("options.choose_volume"),std::move(levels),[&,volumeRow](){openPreferences(volumeRow);});
            campaign.selected=(prefs.volume+5)/10;
        }});
        campaign.show(locale.text("menu.options"),std::move(rows));campaign.choiceAt={24,16};campaign.selected=selection;
    };
    auto chooseStartup=[&]() {
        const auto previous=startup.step;
        const auto action=startup.choose(rules,limits);
        if (previous==Startup::Step::Main && startup.step==Startup::Step::Difficulty && requestedWorld && !startup.world.earth) {
            startup.world.width=requestedWorld->width;startup.world.height=requestedWorld->height;
        }
        if (startup.step==Startup::Step::Difficulty && previous!=startup.step && !story.captions.empty()) {
            creatingWorld=true;storyTick=SDL_GetTicks64();
        }
        setupMessage.clear();
        if (action==Startup::Action::Quit) running=false;
        else if (action==Startup::Action::HallOfFame) showFame(true);
        else if (action==Startup::Action::Load) fileDrive(false);
        else if (action==Startup::Action::Start) {
            Game next(rules,limits);
            try {
                next.newGame(options.seed,rules.civilizations[startup.civilization].id,startup.difficulty,startup.leader,startup.world,
                    startup.competitionAvailable ? startup.competition : 1,startup.tribe,true);
            } catch (const std::exception& e) {setupMessage=locale.text("setup.failed");std::cerr<<e.what()<<'\n';return;}
            game=std::move(next);resetSessionView();welcomeOpen=true;message=locale.text("notice.new_game");
        } else if (startup.step==Startup::Step::Leader && !validLeaderName(startup.leader,limits))
            setupMessage=locale.text("setup.invalid_name");
        if (startup.naming()) SDL_StartTextInput();else SDL_StopTextInput();
    };
    auto selectTechnology=[&]() {
        if (technologyChoices.empty()) return;
        if (!game.conquestChoice() && !game.researchTarget().empty() && !game.freeAdvances()) { researchOpen=false;return; }
        const auto& t=rules.technologies[technologyChoices[technologyIndex]];
        if (game.conquestChoice() ? game.canTakeTechnology(t.id) : game.canResearch(t.id)) {
            if (!order({Order::Research,0,0,0,t.id})) return;
            researchOpen=!game.gameOver() && (game.conquestChoice() || game.freeAdvances() || game.needsResearchChoice());
            if (game.gameOver()) cityOpen=false;
            if (researchOpen) openResearch();
        }
        else message=locale.text("notice.invalid_research");
    };
    auto adjustRate=[&](int delta) {
        const int value=draftRates[size_t(rateIndex)]+delta;
        if (value>=0 && value<=10-draftRates[size_t(1-rateIndex)]) {
            draftRates[size_t(rateIndex)]=value;draftRates[2]=10-draftRates[0]-draftRates[1];
            refreshBudget();
        }
    };
    constexpr size_t pickerRows=12;
    auto pickerRect=[&](){
        const int rows=int(std::min(pickerRows,pickerUnits.size()));
        return SDL_Rect{(width-320)/2+100,(height-200)/2+96-8*rows,120,16*rows+5};
    };
    resize = [&]() {
        if (!resizeCanvas) return;
        int pixelsW=0,pixelsH=0;
        require(SDL_GetRendererOutputSize(gfx.raw(),&pixelsW,&pixelsH)==0,SDL_GetError());
        const int nextWidth=std::clamp(pixelsW/windowScale,320,4096),nextHeight=std::clamp(pixelsH/windowScale,200,4096);
        if (width==nextWidth && height==nextHeight) return;
        width=nextWidth;height=nextHeight;
        // Reconfigure the existing renderer; SCRP retains the uploaded atlas textures.
        require(gfx.init(display.window.renderer(),width,height),SDL_GetError());
        cols=(width-sidebar)/tileSize;rows=(height-top-bottom)/tileSize;miniHeight=std::min(50,height-top-72);
        view.width=width;view.height=height;view.miniHeight=miniHeight;view.center(focusX,focusY);
        cityWidth=width-16;cityHeight=height-top-bottom-8;cityScreen=CityScreen(width,height);
        cityMap=CityMapView(cityScreen.map.x,cityScreen.map.y,80,80,16,rules.economy.radius);
        roster.slots=cityScreen.citizenSlots();
    };
    resize();
    auto pickerFirst = [&]() { return pickerIndex < pickerRows ? size_t(0) : pickerIndex-pickerRows+1; };
    auto activatePicked = [&]() {
        if (pickerIndex < pickerUnits.size()) {
            if (const auto* unit=game.unit(pickerUnits[pickerIndex]); unit && playerCanSelect(*unit)) {
                selected=unit->id; order({Order::Activate}); blinkStart=SDL_GetTicks64();
            }
        }
        if (pickerUnits.size()==1) unitPickerOpen=false;
    };
    auto unitIcon = [&](const Unit& unit,int x,int y,int size,bool map=false,bool stack=false) {
        if (!map) {++x;++y;}
        const bool working=unit.activity==Activity::Working;
        std::string marker;
        if (unit.activity==Activity::Fortifying) marker=locale.text("work.fortress.marker");
        if (unit.owner==0 && unit.goTo) marker=locale.text("order.goto_marker");
        if (working) marker=locale.text(std::string("work.")+workName(unit.work)+".marker");

        const auto* participant=game.participant(unit.owner);
        if (nativeAtlas) {
            const auto& sprite=visuals.units.at(rules.units[unit.type].id);
            const auto owner=participant ? participant->civilization : unit.owner==game.barbarianOwner() ? "barbarians" : game.civilization();
            if (stack) require(art.draw(gfx,sprite,x+1,y+1,size,{255,255,255,255},owner),SDL_GetError());
            require(art.drawUnit(gfx,sprite,visuals.unitActivity,unit.activity==Activity::Sentry,
                unit.activity==Activity::Fortified,x,y,size,owner,marker,working,participant && participant->slot==1 ? 9 : 15),SDL_GetError());
        }
        else {
            const auto& c=visuals.unitActivity.sentryTint;
            const SDL_Color color=unit.activity==Activity::Sentry ? SDL_Color{Uint8(c[0]),Uint8(c[1]),Uint8(c[2]),255} : SDL_Color{246,246,215,255};
            gfx.fillRectScreen(x+size/4,y+size/8,std::max(1,size/2),std::max(1,size*3/4),color);
            if (unit.activity==Activity::Fortified) {
                const auto& border=visuals.unitActivity.fortifyColor;
                const int thickness=std::max(1,visuals.unitActivity.fortifyThickness*size/16);
                for(int n=0;n<thickness && size-2*n>0;++n) gfx.drawRectScreen(x+n,y+n,size-2*n,size-2*n,{Uint8(border[0]),Uint8(border[1]),Uint8(border[2]),255});
            }
        }
        if (!nativeAtlas && !marker.empty()) {
            const SDL_Color ink{255,255,255,255};
            const int left=x+size*4/16,top=y+size*7/16;
            label(gfx,left,top+1,marker,{0,0,0,255},4,"small");
            label(gfx,left,top,marker,ink,4,"small");
            if (working) gfx.drawRectScreen(x-1,y-1,size,size,nativeAtlas ? art.paletteColor(7) : SDL_Color{140,140,140,255});
        }
    };
    auto drawTerrain = [&](int wx,int wy,int x,int y,int size,SDL_Color tint) {
        const bool reveal=showMap || !game.campaignTurns();
        const auto cell=game.tile(wx,wy)->asSeen(reveal);unsigned connections=0,rails=0;
        const auto& t=rules.terrains[size_t(cell.terrain)];const auto& visual=visuals.terrains.at(t.id);
        if (nativeAtlas) {
            const auto layers=visuals.tileLayers(t.id,terrainNeighbors(game,wx,wy),cell.alternateRiver);
            for (size_t i=0;i<layers.size();++i) {
                require(art.draw(gfx,layers[i],x,y,size,tint),SDL_GetError());
                if (i+1==visual.base.size() && !bareTerrain && cell.irrigation && t.land && !game.cityAt(wx,wy))
                    require(art.draw(gfx,visuals.improvements.irrigation,x,y,size,tint),SDL_GetError());
            }
        } else gfx.fillRectScreen(x,y,size,size,{Uint8(t.color[0]*tint.r/255),Uint8(t.color[1]*tint.g/255),Uint8(t.color[2]*tint.b/255),255});
        if (cell.pollution && !nativeAtlas) for (const auto& layer:visuals.improvements.pollution) {
            const auto& d=layer.destination;
            gfx.fillRectScreen(x+d.x*size/16,y+d.y*size/16,(d.x+d.w)*size/16-d.x*size/16,(d.y+d.h)*size/16-d.y*size/16,{0,0,0,255});
        }
        static const int dx[]={0,1,0,-1,1,1,-1,-1},dy[]={-1,0,1,0,-1,1,1,-1};
        if (cell.road) for (size_t i=0;i<8;++i) if (const auto* adjacent=game.tile(game.wrap(int64_t(wx)+dx[i]),wy+dy[i]))
            if (adjacent->asSeen(reveal).road && (adjacent->explored || showMap)) {
                connections|=1u<<i;
                if ((cell.railroad || game.cityAt(wx,wy)) && (adjacent->asSeen(reveal).railroad || game.cityAt(game.wrap(int64_t(wx)+dx[i]),wy+dy[i]))) rails|=1u<<i;
            }
        if (nativeAtlas) {
            if (visual.shieldMark && t.shieldPattern[2] && t.shieldAt(game.wrap(wx),wy))
                require(art.draw(gfx,*visual.shieldMark,x,y,size,tint),SDL_GetError());
            const auto* deposit=game.tileResource(wx,wy);
            const auto* sprite=deposit && !deposit->id.empty() && visual.resource ? &*visual.resource : nullptr;
            require(art.drawImprovements(gfx,visuals.improvements,cell.road,!bareTerrain && cell.mine,cell.pollution,
                cell.railroad,cell.fortress,game.hasHut(wx,wy),connections,rails,sprite,x,y,size,tint),SDL_GetError());
        }
        else {
            if (game.hasHut(wx,wy)) gfx.fillRectScreen(x+size/4,y+size/2,size/2,size/3,{164,104,48,255});
            if (cell.irrigation) gfx.drawRectScreen(x+1,y+1,size-2,size-2,{67,161,194,255});
            if (cell.fortress) gfx.drawRectScreen(x,y,size-1,size-1,{210,210,210,255});
            if (!bareTerrain && cell.mine) gfx.fillRectScreen(x+size/3,y+size/3,std::max(1,size/3),std::max(1,size/3),{108,83,57,255});
            if (cell.road) {
                const int cx=x+size/2,cy=y+size/2;const SDL_Color color{134,104,63,255};
                if (!connections) gfx.fillRectScreen(cx,cy,2,2,cell.railroad ? SDL_Color{0,0,0,255} : color);
                for (size_t i=0;i<8;++i) if (connections & (1u<<i))
                    gfx.drawLineScreen(cx,cy,cx+dx[i]*(size/2-1),cy+dy[i]*(size/2-1),(rails & (1u<<i)) ? SDL_Color{0,0,0,255} : color);
            }
        }
    };
    const auto& setupConfig=config["startup"];
    const int setupWidth=dimension(setupConfig,"width",160,1024),setupHeight=dimension(setupConfig,"height",128,1024);
    const int setupRowHeight=dimension(setupConfig,"row_height",8,24);
    auto setupRect=[&](const J& node) {
        require(node.isArray() && node.size()==4,"Invalid startup rectangle");
        int v[4]{};
        for (size_t i=0;i<4;++i) {
            const auto& n=node.at(i);
            require(n.type==J::Type::Number && std::isfinite(n.number) && std::floor(n.number)==n.number &&
                    n.number>=0 && n.number<=1024,"Invalid startup coordinate");
            v[i]=n.asInt();
        }
        require(v[2]>0 && v[3]>0 && v[0]+v[2]<=setupWidth && v[1]+v[3]<=setupHeight,"Startup rectangle exceeds canvas");
        return SDL_Rect{v[0],v[1],v[2],v[3]};
    };
    const auto setupMainPanel=setupRect(setupConfig["main_panel"]),setupSelectionPanel=setupRect(setupConfig["selection_panel"]);
    require(setupConfig["world_panels"].isArray() && setupConfig["world_panels"].size()==5,"Missing world setup panels");
    std::array<SDL_Rect,5> setupWorldPanels;
    for (size_t i=0;i<setupWorldPanels.size();++i) {
        setupWorldPanels[i]=setupRect(setupConfig["world_panels"].at(i));
        require(setupWorldPanels[i].w>=32 && setupWorldPanels[i].h>=24+3*setupRowHeight,"World setup panel is too small");
    }
    require(setupMainPanel.w>=32 && setupMainPanel.h>=5*setupRowHeight &&
            setupSelectionPanel.w>=32 && setupSelectionPanel.h>=24+setupRowHeight,"Startup panel is too small");
    require(setupConfig["portraits"].isArray() && setupConfig["portraits"].size()==5,"Missing startup portraits");
    std::array<SDL_Rect,5> setupPortraits{};
    for (size_t i=0;i<5;++i) setupPortraits[i]=setupRect(setupConfig["portraits"].at(i));
    const auto selectedPortrait=setupRect(setupConfig["selected_portrait"]);
    std::map<std::string,scrp::SpriteId> setupArt;
    std::map<std::string,scrp::Palette> setupPalettes;
    auto setupOrigin=[&]() {return SDL_Point{std::max(0,(width-setupWidth)/2),std::max(0,(height-setupHeight)/2)};};
    auto setupPanel=[&](Startup::Step step) {
        const int world=int(step)-int(Startup::Step::Size);
        if (world>=0 && world<int(setupWorldPanels.size())) return setupWorldPanels[size_t(world)];
        return step==Startup::Step::Main ? setupMainPanel : setupSelectionPanel;
    };
    auto textWidth=[&](const std::string& value,const std::string& face) {
        return nativeAtlas ? art.textWidth(value,face) : scrp::MicroFont::textWidth(value.c_str());
    };
    auto screenColor=[&](int index) {return nativeAtlas ? art.paletteColor(index) : diagnosticPalette(index);};
    auto sceneColor=[&](const std::string& scene,int index) {
        const auto palette=setupPalettes.find(scene);
        if (palette==setupPalettes.end()) return screenColor(index);
        const auto& c=palette->second.at(size_t(index));return SDL_Color{c.r,c.g,c.b,c.a};
    };
    auto setupFooter=[&](){return height-setupOrigin().y>=setupHeight+12 ? setupHeight+3 : setupHeight-11;};
    struct ScenePicture {std::string key;scrp::IndexedImage image;scrp::Palette displayed{};};
    std::map<std::string,ScenePicture> scenePictures;
    auto loadPalette=[&](const std::string& name,scrp::Palette& target) {
        std::vector<uint8_t> data;
        return scrp::Vfs::read(name,data) && civ1::decodePalette(data,target,error);
    };
    auto illustration=[&](const std::string& file,const std::string& palette,SDL_Rect source,SDL_Rect dest,
                          std::string spriteName="campaign_picture",const std::string& overlayPalette=std::string{},
                          const CreationStory::Caption* caption=nullptr,int transparent=-1,const scrp::JsonValue* cycles=nullptr,uint64_t cycleTick=0) {
        if (!nativeAtlas || file.empty()) return;
        const auto sprite=gfx.assets().find(spriteName);
        auto& cache=scenePictures[spriteName];
        const std::string key=file+"|"+palette+"|"+overlayPalette+"|"+std::to_string(transparent);
        if (cache.key!=key) {
            civ1::ViewerConfig viewer;civ1::PicImage image;std::string provenance;
            if (!civ1::loadViewerConfig(viewer,error) || !civ1::loadImage(file,viewer,image,provenance,error)) return;
            if (!palette.empty()) {
                const auto saved=setupPalettes.find(palette);
                if (saved!=setupPalettes.end()) image.image.palette=saved->second;
                else if (!loadPalette(palette,image.image.palette)) return;
            }
            if (!overlayPalette.empty()) {
                auto original=image.image.palette;
                if (!loadPalette(overlayPalette,original)) return;
                std::copy_n(original.begin(),85,image.image.palette.begin());
            }
            cache.key=key;cache.image=std::move(image.image);cache.displayed=cache.image.palette;
            require(gfx.assets().setIndexedImage(sprite,cache.image,transparent,&error),error);
        }
        if (cycles) {
            auto palette=cache.image.palette;
            for (const auto& range:cycles->array) {
                const int start=range.size()>3 ? range.at(3).asInt() : 0;
                if (start>=0 && cycleTick>=uint64_t(start))
                    cycleDosPalette(palette,range.at(0).asInt(),range.at(1).asInt(),range.at(2).asInt(),cycleTick-uint64_t(start));
            }
            if (!std::equal(palette.begin(),palette.end(),cache.displayed.begin(),[](const auto& a,const auto& b){return a.r==b.r && a.g==b.g && a.b==b.b && a.a==b.a;})) {
                cache.displayed=palette;cache.image.palette.swap(palette);
                require(gfx.assets().setIndexedImage(sprite,cache.image,transparent,&error),error);
                cache.image.palette.swap(palette);
            }
        }
        if (caption) {
            const auto base=cache.image.palette;
            const auto elapsed=SDL_GetTicks64()-storyTick;
            cache.image.palette=story.palette(base,caption->page,elapsed);
            require(gfx.assets().setIndexedImage(sprite,cache.image,-1,&error),error);cache.image.palette=base;
        }
        if (!gfx.drawRegionScreen(sprite,source,dest)) throw std::runtime_error(file+": "+SDL_GetError());
    };
    auto governmentFace=[&](int x,int y,const std::string& adviser,bool report=false) {
        const auto& spec=campaignBindings["science_face"];
        const auto& files=spec["governments"][game.government().c_str()];
        if (!files.isArray() || files.size()!=2) return;
        const auto& r=adviser=="foreign" ? campaignBindings["turn_advisors"]["foreign_region"] : adviser=="domestic" ? campaignBindings["turn_advisors"]["domestic_region"] : adviser=="military" ? campaignBindings["turn_advisors"]["military_region"] : spec["region"];
        const SDL_Rect source{r.at(0).asInt(),r.at(1).asInt(),r.at(2).asInt(),r.at(3).asInt()};
        const size_t era=game.knows(spec["modern_advance"].asString()) ? 1 : 0;
        auto palette=spec["palette"].asString();
        const auto backdrop=visuals.meeting.backgrounds.find(game.government());
        if (report && backdrop!=visuals.meeting.backgrounds.end()) {
            const auto& scene=backdrop->second[era];
            palette=scene.substr(0,scene.find_last_of('.'))+".PAL";
        }
        if (nativeAtlas) illustration(files.at(era).asString(),palette,source,{x,y,source.w,source.h});
        else gfx.fillRectScreen(x,y,source.w,source.h,diagnosticPalette(7));
    };
    auto drawChoices=[&](const ChoiceMenu& menu,int selected,const std::string& face,bool framed,const std::string& scene={},bool panorama=false,bool absolute=false,int headingInk=-1) {
        const auto o=(panorama || absolute) ? SDL_Point{0,0} : setupOrigin();
        const int x=o.x+menu.x,y=o.y+menu.y;
        const auto viewDialog=visuals.panorama.atlases.find("dialog");
        const bool hillPalette=panorama && nativeAtlas && viewDialog!=visuals.panorama.atlases.end();
        const bool court=scene=="court";
        const bool palace=absolute && !scene.empty() && scene==campaignBindings["endgame"]["palace"]["background"].asString();
        const auto color=[&](int index){return court ? meetingArt.color(index) : hillPalette ? art.paletteColor(index,true) : sceneColor(scene,index);};
        const bool adviser=scene=="foreign" || scene=="science" || scene=="domestic" || scene=="military" || scene=="travelers";
        const int left=adviser ? x-42 : x,topEdge=adviser ? y-8 : y;
        const int panelWidth=menu.w+(adviser ? 42 : 0),panelHeight=adviser ? std::max(62,menu.h+8) : menu.h;
        auto pattern=[&](int px,int py,int w,int h,bool selectedRow) {
            const auto& base=visuals.dialogPattern;const auto& src=base.source;
            if (!nativeAtlas || base.atlas.empty()) return;
            for (int dy=0;dy<h;) {
                const int sy=(py+dy-topEdge-1)%src.h,ph=std::min(h-dy,src.h-sy);
                for (int dx=0;dx<w;) {
                    const int sx=(px+dx-left-1)%src.w,pw=std::min(w-dx,src.w-sx);
                    auto part=base;part.source={src.x+sx,src.y+sy,pw,ph};
                    if (hillPalette) part.atlas=viewDialog->second;
                    else if (selectedRow) part.atlas=campaignBindings["selection_atlas"].asString();
                    if (palace) {
                        const auto sheet=gfx.assets().find(part.atlas);
                        require(sheet.valid(),"Missing palace dialog pattern");
                        illustration(gfx.assets().def(sheet).file,scene,{part.source.x,part.source.y,pw,ph},{px+dx,py+dy,pw,ph});
                    } else require(art.drawNative(gfx,part,px+dx,py+dy),SDL_GetError());
                    dx+=pw;
                }
                dy+=ph;
            }
        };
        if (framed) {
            gfx.fillRectScreen(left,topEdge,panelWidth+2,panelHeight+2,color(0));
            gfx.fillRectScreen(left+1,topEdge+1,panelWidth,panelHeight,color(8));
            gfx.fillRectScreen(left+1,topEdge+2,panelWidth-1,panelHeight-1,color(15));
            gfx.fillRectScreen(left+2,topEdge+2,panelWidth-2,panelHeight-2,color(7));
            if (scene!="main") pattern(left+2,topEdge+2,panelWidth-2,panelHeight-2,false);
        }
        if (adviser) {
            if (scene=="travelers") {
                const auto& face=campaignBindings["turn_advisors"]["travelers"];const auto& r=face["region"];
                if (nativeAtlas) art.drawNative(gfx,{face["atlas"].str,{r.at(0).asInt(),r.at(1).asInt(),r.at(2).asInt(),r.at(3).asInt()},{}},x-40,y-5);
            } else governmentFace(x-40,y-6+std::max(0,menu.h-54),scene);
            const auto title=locale.text(scene=="science" ? "science.advisor" : scene=="domestic" ? "report.domestic_advisor" : scene=="military" ? "report.defense_minister" : "report.travelers");
            label(gfx,x+5,y-4,title,color(15),100,face);
            gfx.fillRectScreen(x+5,y+3,textWidth(title,face)+1,1,color(11));
        }
        auto highlightRow=[&](int rowIndex) {
            const SDL_Rect row{menu.x+3,menu.rowY(rowIndex)-1,menu.w-4,menu.line};
            const int px=o.x+row.x,py=o.y+row.y;
            if (!court || !meetingArt.highlight(gfx,row,px,py))
                gfx.fillRectScreen(px,py,row.w,row.h,color(11));
            if (framed && scene!="main") pattern(px,py,row.w,row.h,true);
        };
        // The VGA highlight remaps the backdrop and preserves ink from the preceding line.
        if (court && selected>=menu.first && selected<menu.first+menu.visible) highlightRow(selected);
        for (size_t i=0;i<menu.heading.size();++i) {
            const int lineY=y+5+int(i)*menu.line;
            if (panorama) label(gfx,x+5,lineY+1,menu.heading[i],color(0),100,face);
            label(gfx,x+5,lineY,menu.heading[i],color(headingInk>=0 ? headingInk : scene=="difficulty" ? 3 : 15),100,face);
        }
        for (int i=menu.first;i<menu.first+menu.visible;++i) {
            const int top=o.y+menu.rowY(i);
            if (!court && i==selected) highlightRow(i);
            label(gfx,x+5,top,(size_t(i)<menu.marked.size() && menu.marked[size_t(i)] ? "^" : " ")+menu.items[size_t(i)],color(!menu.disabled.empty() && menu.disabled[size_t(i)] ? (court ? 3 : 8) : 0),100,face);
        }
        if (menu.help) label(gfx,o.x+menu.x+menu.w-75,
            o.y+menu.y+menu.h-5,menu.helpText,screenColor(10),100,"small");
    };
    auto productionMenu=[&]() {
        ChoiceMenu menu;
        const auto& city=game.cities().at(selectedCity);
        menu.heading={locale.text("production.question",{{"city",city.name}})};
        const auto shields=game.cityOutput(city.id).shields;
        for (const auto& id:productionOptions) {
            if (id.empty()) {menu.items.push_back(locale.text("production.more"));continue;}
            auto line=productionChoiceText(rules,id,city.shields,shields,locale);
            if (game.markedWonder(id)) line.insert(0,"*");
            menu.items.push_back(std::move(line));
        }
        if (menu.items.empty()) menu.heading.push_back(locale.text("production.empty"));
        const bool compact=splitProduction || menu.items.size()>=20;
        menu.helpText=locale.text("science.help");
        menu.layout(80,8,compact ? 6 : 8,int(productionIndex),!menu.items.empty(),
            [&](const auto& line){return textWidth(line,compact ? "small" : "body");});
        return menu;
    };
    auto transactionMenu=[&](bool sale) {
        ChoiceMenu menu;
        if (sale) {
            menu.heading={locale.text("sale.prompt"),locale.text("sale.product_price",{{"item",saleName},{"gold",std::to_string(saleQuote.proceeds)}})};
            if (saleQuote.allowed()) menu.items={locale.text("sale.no"),locale.text("sale.yes")};
            else menu.heading.push_back(locale.text(saleQuote.reason));
        } else {
            menu.heading={locale.text("purchase.prompt"),locale.text("purchase.product_price",{{"item",purchaseName},{"gold",std::to_string(purchaseQuote.cost)}}),
                locale.text("purchase.balance",{{"gold",std::to_string(game.money())}})};
            if (purchaseQuote.allowed()) menu.items={locale.text("purchase.yes"),locale.text("purchase.no")};
            else menu.heading.push_back(locale.text(purchaseQuote.reason));
        }
        menu.layout(sale ? 128 : 100,80,8,0,false,[&](const auto& line){return textWidth(line,"body");});
        return menu;
    };
    auto menuHit=[&](const ChoiceMenu& menu,int x,int y) {const auto o=setupOrigin();return menu.hit(x-o.x,y-o.y);};
    auto menuForStep=[&](Startup::Step step,size_t selected) {
        using Step=Startup::Step;
        ChoiceMenu menu;
        const auto p=setupPanel(step);
        const bool main=step==Step::Main;
        const bool world=step>=Step::Size && step<=Step::Age;
        const std::string face=main || world ? "body" : "setup";
        std::string worldKey;
        if (world) {
            const std::array<const char*,5> keys={"size","land_mass","temperature","climate","age"};
            worldKey=keys[size_t(int(step)-int(Step::Size))];
        }
        if (!main) menu.heading.push_back(locale.text(world ? "setup."+worldKey : step==Step::Difficulty ?
            "setup.difficulty" : step==Step::Competition ? "setup.competition" : "setup.title"));
        const size_t rows=main ? startup.hallRow()+1 : world && step!=Step::Size ? 3 : startup.rows(rules);
        const auto civs=step==Step::Civilization ? startup.civilizationChoices(rules) : std::vector<size_t>{};
        for (size_t i=0;i<rows;++i) {
            if (main) menu.items.push_back(locale.text(i==0 ? "setup.new" : i==1 ? "setup.load" :
                i==startup.hallRow() ? "setup.hall" : i==2 ? "setup.earth" : "setup.customize"));
            else if (step==Step::Size) {
                const auto& preset=rules.worldSizes[i];
                menu.items.push_back(dataName("world_size."+preset.id,preset.name)+" ("+std::to_string(preset.width)+"x"+std::to_string(preset.height)+")");
            } else if (world) menu.items.push_back(locale.text("world."+worldKey+"."+std::to_string(i)));
            else if (step==Step::Difficulty) menu.items.push_back(locale.text("difficulty."+std::to_string(i)));
            else if (step==Step::Competition) menu.items.push_back(locale.text("setup.civilization_count",{{"count",std::to_string(rules.competition.choices[i])}}));
            else {
                const auto& civ=rules.civilizations[civs.at(i)];
                menu.items.push_back(dataName("adjective."+civ.id,civ.name));
            }
        }
        menu.layout(p.x,p.y,setupRowHeight,int(selected),false,[&](const auto& t){return textWidth(t,face);});
        return menu;
    };
    auto startupMenu=[&](){return menuForStep(startup.step,startup.selected);};
    auto audienceFont=[&]() {
        const auto* rival=game.participant(game.audience().owner);
        if (game.audience().received && rival) {
            const auto role=campaignBindings["audience_fonts"][rival->civilization.c_str()].asString();
            if (visuals.fonts.count(role)) return role;
        }
        return std::string("body");
    };
    auto splitSpeech=[](ChoiceMenu& menu,const std::string& text) {
        std::istringstream lines(text);std::string line;
        while (std::getline(lines,line,'^')) {
            const auto first=line.find_first_not_of(" ");
            if (first==std::string::npos) continue;
            line.erase(0,first);
            if (line.front()=='_') menu.items.push_back(line.substr(1));
            else menu.heading.push_back(std::move(line));
        }
    };
    auto governmentMenu=[&](bool confirm) {
        ChoiceMenu menu;
        if (confirm) {
            const auto text=royalMessages.find("REV");
            if (locale.language()=="en" && text!=royalMessages.end()) splitSpeech(menu,text->second);
            else {
                menu.heading={locale.text("government.question")};
                menu.items={locale.text("government.no"),locale.text("government.yes")};
            }
        } else {
            splitSpeech(menu,locale.text("government.select"));
            for (const auto& form:game.governmentChoices())
                menu.items.push_back(dataName("government."+form,rules.governments[size_t(rules.government(form))].name));
        }
        menu.layout(confirm ? 64 : 100,confirm ? 80 : 64,8,confirm ? confirmIndex : int(governmentIndex),false,
            [&](const auto& t){return textWidth(t,"body");});
        return menu;
    };
    auto openRatePicker=[&](int which) {
        draftRates=game.tradeRates();rateIndex=which;rateSelection=draftRates[size_t(which)];ratesOpen=true;
    };
    auto rateMenu=[&]() {
        ChoiceMenu menu;
        const int available=10-draftRates[size_t(1-rateIndex)];
        menu.heading.push_back(locale.text(rateIndex ? "rates.pick_tax" : "rates.pick_luxury"));
        for (int n=0;n<=available;++n)
            menu.items.push_back(locale.text(rateIndex ? "rates.tax_option" : "rates.luxury_option",
                {{"percent",std::to_string(n*10)},{"science",std::to_string((available-n)*10)}}));
        menu.layout(100,80,8,rateSelection,false,[&](const auto& t){return textWidth(t,"body");});
        return menu;
    };
    auto courtOptions=[&]() {
        auto choices=game.treatyChoices();
        if (game.audience().offer=="partners" && !choices.empty()) choices.erase(choices.begin());
        if (game.audience().offer=="terms") {
            const std::array<std::pair<std::string,std::string>,3> rows={{{"leave","peace.continue"},{"hire","peace.hire"},{"levy","peace.levy"}}};
            std::vector<std::pair<std::string,std::string>> visible;
            for (auto row:rows) {
                if (std::none_of(choices.begin(),choices.end(),[&](const auto& option){return option.first==row.first;})) row.first.clear();
                visible.push_back(std::move(row));
            }
            return visible;
        }
        return choices;
    };
    auto exchangeMenu=[&]() {
        ChoiceMenu menu;
        const auto choices=courtOptions();
        const auto face=audienceFont();
        if (game.audience().offer!="advances") {
            if (game.audience().offer=="terms" && locale.language()=="en") {
                const auto lines=royalMessages.find(campaignBindings["audience_sections"]["terms"].str);
                if (lines!=royalMessages.end()) {
                    auto speech=lines->second;
                    const auto token=speech.find("$RPLC1");
                    if (token!=std::string::npos) speech.replace(token,6,audiencePeople());
                    splitSpeech(menu,speech);
                }
            }
            if (menu.items.size()!=choices.size() || menu.heading.empty()) {
                menu.heading={locale.text(game.audience().offer=="terms" ? "peace.further_terms" : "peace.hire_target")};
                menu.items.clear();
                for (const auto& option:choices) menu.items.push_back(locale.text(option.second));
            }
            for (const auto& option:choices) menu.disabled.push_back(option.first.empty());
        } else if (game.audience().paymentNotice()) {
            const auto& id=*game.audience().exchangePayment;
            splitSpeech(menu,locale.text("diplomacy.exchange_payment",{{"nation",audiencePeople()},
                {"technology",dataName("technology."+id,rules.technologies.at(size_t(rules.technology(id))).name)}}));
        } else {
            menu.heading={locale.text("diplomacy.choose_advance")};
            for (int i:game.audienceAdvances()) {
                const auto& tech=rules.technologies[size_t(i)];menu.items.push_back(dataName("technology."+tech.id,tech.name));
            }
        }
        menu.layout(36,139,8,audienceChoice,false,[&](const auto& t){return textWidth(t,face);});
        return menu;
    };
    auto audienceMessage=[&]() {
        const auto& a=game.audience();
        return meetingScene() && !audienceGreeting &&
            (a.offer=="signed" || a.offer=="senate" || a.offer=="refused" || a.offer=="provoked");
    };
    auto audienceMenu=[&]() {
        ChoiceMenu menu;
        const auto& a=game.audience();
        const auto* rival=game.participant(a.owner);
        const auto name=audiencePeople();
        const bool bargain=a.offer=="peace" || a.offer=="tribute" || a.terms() || game.audienceCanNegotiate();
        if (!a.received) {
            menu.heading={locale.text("diplomacy.emissary"),locale.text("diplomacy.source",{{"nation",name}}),
                locale.text("diplomacy.speak_short"),locale.text("diplomacy.receive")};
            menu.items={locale.text("diplomacy.yes"),locale.text("diplomacy.no")};
            if (game.embassies().count(a.owner)) menu.items.push_back(locale.text("diplomacy.intelligence"));
        } else if (audienceGreeting && rival) {
            const auto& gov=game.government(a.owner);
            const auto titleKey=rival->civilization=="english" && (gov=="monarchy" || gov=="despotism") ?
                "diplomacy.female."+gov : "intelligence.title."+gov;
            const auto greeting=locale.text(game.grudge(a.owner,0) ? "diplomacy.untrusted" : "diplomacy.hello");
            splitSpeech(menu,greeting+" "+locale.text("diplomacy.greeting."+std::to_string(greetingVariant),{{"title",locale.text(titleKey)},
                {"leader",rules.civilizations.at(size_t(rules.civilization(rival->civilization))).leader},{"nation",name}}));
            if (std::any_of(game.units().begin(),game.units().end(),[&](const Unit& u){return u.owner==a.owner && rules.units[u.type].ability=="nuclear";}))
                splitSpeech(menu,locale.text("diplomacy.nuclear_warning"));
        } else {
            const int id=game.audienceTechnology();
            const auto tech=id<0 ? std::string{} : dataName("technology."+rules.technologies[id].id,rules.technologies[id].name);
            const auto* other=game.participant(a.target);
            const auto target=other ? dataName("civilization."+other->civilization,other->civilization) : "";
            const auto human=dataName("civilization_adjective."+game.civilization(),game.civilization());
            const auto key=campaignBindings["audience_sections"][a.offer.c_str()].asString();
            const auto script=royalMessages.find(key);
            if (locale.language()=="en" && script!=royalMessages.end()) {
                auto body=script->second;
                std::string replacement=tech;
                if (a.offer=="cancel_pact") replacement=locale.text(a.pactDemand ? "diplomacy.demand" : "diplomacy.request");
                if (a.offer=="crusade") replacement=locale.text(game.atPeace(0,a.owner) ? "diplomacy.extend" : "diplomacy.agree");
                if (a.offer=="hire_quote") replacement=target;
                if (a.offer=="signed" && rival) replacement=dataName("civilization_adjective."+rival->civilization,name);
                for (const auto& [token,value]:std::array<std::pair<std::string,std::string>,4>{{
                    {"$RPLC1",replacement},{"$BUCKS",std::to_string(a.gold)},{"$US",human},{"$THEM",target}}}) {
                    size_t pos=0;
                    while ((pos=body.find(token,pos))!=std::string::npos) {body.replace(pos,token.size(),value);pos+=value.size();}
                }
                splitSpeech(menu,body);
            } else if (a.offer.empty()) {
                menu.heading={name,locale.text(game.atPeace(0,a.owner) ? "diplomacy.peace" : "diplomacy.no_treaty")};
            } else {
                const auto group="peace."+(a.offer=="peace" ? "offer" : a.offer=="settled" ? "signed" : a.offer);
                for (int i=0;i<4;++i) {
                    const auto line=locale.text(group+"."+std::to_string(i),{{"technology",tech},{"target",target},
                        {"gold",std::to_string(a.gold)},{"rival",name},{"human",human}});
                    if (line.find_first_not_of(' ')!=std::string::npos) menu.heading.push_back(line);
                }
            }
            if (menu.items.empty() && !audienceMessage()) {
                if (game.audienceCanNegotiate()) menu.items={locale.text("peace.continue"),locale.text("peace.further_terms")};
                else if (bargain) menu.items={locale.text("peace.reject"),locale.text("peace.accept")};
                else menu.items={locale.text("peace.continue")};
            }
        }
        const auto face=audienceFont();
        menu.layout(a.received ? 36 : 100,a.received ? 139 : 80,8,audienceChoice,false,[&](const auto& text){return textWidth(text,face);});
        return menu;
    };
    auto scienceMenu=[&]() {
        ChoiceMenu menu;
        const bool future=technologyChoices.size()==1 && rules.technologies[technologyChoices.front()].repeatable;
        if (game.conquestChoice()) menu.heading={locale.text("science.capture_title")};
        else {
            menu.heading={locale.text("science.prompt"),
                locale.text(game.knows(campaignBindings["scientists"].asString()) ? "science.prompt_modern" : "science.prompt_wise"),
                locale.text("science.pick")};
        }
        for (const auto index:technologyChoices) {
            const auto& t=rules.technologies[index];
            menu.items.push_back(t.repeatable ? locale.text("science.future",{{"number",std::to_string(game.futureTechnologies()+1)}}) :
                dataName("technology."+t.id,t.name));
        }
        if (menu.items.empty()) menu.heading.push_back(locale.text("science.no_choices"));
        menu.helpText=locale.text("science.help");
        menu.layout(future ? 100 : 80,game.conquestChoice() ? 32 : future ? 80 : 64,8,int(technologyIndex),!game.conquestChoice() && !future && !menu.items.empty(),
            [&](const auto& t){return textWidth(t,"body");});
        return menu;
    };
    auto scienceHelp=[&]() {
        if (technologyIndex<technologyChoices.size()) book.article(campaign,0,rules.technologies[technologyChoices[technologyIndex]].id,[](){});
    };
    auto loadSetupArt=[&](const std::string& role) {
        if (!nativeAtlas) return;
        if (!setupArt.count(role)) {
            const auto& name=setupConfig["art"][role.c_str()];
            require(name.type==J::Type::String,"Missing startup artwork binding");
            const auto id=gfx.assets().find(name.str);require(id.valid(),"Unknown startup artwork sprite");
            civ1::ViewerConfig viewer;civ1::PicImage image;std::string paletteSource;
            require(civ1::loadViewerConfig(viewer,error),error);
            require(civ1::loadImage(gfx.assets().def(id).file,viewer,image,paletteSource,error),error);
            require(image.image.width==setupWidth && image.image.height==setupHeight,"Startup artwork dimensions differ");
            setupPalettes[role]=image.image.palette;
            require(gfx.assets().setIndexedImage(id,image.image,-1,&error),error);setupArt[role]=id;
        }
    };
    auto setupImage=[&](const std::string& role,const SDL_Rect& source,const SDL_Rect& destination) {
        if (!nativeAtlas) return;
        loadSetupArt(role);
        require(gfx.drawRegionScreen(setupArt.at(role),source,destination),SDL_GetError());
    };
    auto drawStartup=[&]() {
        using Step=Startup::Step;
        const auto origin=setupOrigin();
        const bool main=startup.step==Step::Main;
        const bool world=startup.step==Step::Size || startup.step==Step::LandMass || startup.step==Step::Temperature ||
            startup.step==Step::Climate || startup.step==Step::Age;
        gfx.fillRectScreen(0,0,width,height,{0,0,0,255});
        if (main) setupImage("main",{0,64,320,80},{origin.x,origin.y+64,320,80});
        else setupImage(world ? "world" : "difficulty",{0,0,setupWidth,setupHeight},{origin.x,origin.y,setupWidth,setupHeight});
        if (!main && !world && startup.step!=Step::Difficulty) {
            gfx.fillRectScreen(origin.x,origin.y,150,setupHeight,{0,0,0,255});
            const int last=startup.step==Step::Competition ? 0 : std::max(0,startup.competition-1);
            for (int i=last;i>=0;--i) {
                auto dest=selectedPortrait;dest.x+=origin.x+2*i;dest.y+=origin.y+3*i;
                setupImage("difficulty",setupPortraits[size_t(startup.difficulty)],dest);
            }
        }
        if (startup.naming()) {
            gfx.fillRectScreen(origin.x+150,origin.y,170,200,sceneColor("difficulty",0));
            const auto r=SDL_Rect{origin.x+158,origin.y+88,161,33};
            gfx.fillRectScreen(r.x,r.y,r.w,r.h,sceneColor("difficulty",11));
            gfx.fillRectScreen(r.x+1,r.y+1,r.w-2,r.h-2,sceneColor("difficulty",15));
            const bool tribe=startup.step==Step::Tribe;
            label(gfx,r.x+8,r.y+2,locale.text(tribe ? "setup.tribe" : "setup.leader"),sceneColor("difficulty",0),100,"setup");
            const int fieldWidth=(tribe ? 11 : 13)*8+9;
            gfx.fillRectScreen(r.x+8,r.y+15,fieldWidth,14,sceneColor("difficulty",0));
            gfx.fillRectScreen(r.x+9,r.y+16,fieldWidth-2,12,sceneColor("difficulty",15));
            const auto& value=tribe ? startup.tribe : startup.leader;
            if ((SDL_GetTicks64()/167)%2==0) {
                const auto byte=startup.edited ? startup.caretByte(value) : 0;
                size_t end=byte;uint32_t code=0;
                if (end<value.size()) scrp::Utf8::next(value,end,code);
                const int caret=r.x+10+textWidth(value.substr(0,byte),"setup");
                gfx.fillRectScreen(caret,r.y+17,textWidth(end>byte ? value.substr(byte,end-byte) : " ","setup"),10,sceneColor("difficulty",11));
            }
            label(gfx,r.x+10,r.y+18,value,sceneColor("difficulty",0),100,"setup");
            if (!tribe) {
                const auto& nation=startup.tribe.empty() ? rules.civilizations[startup.civilization].name : startup.tribe;
                label(gfx,origin.x+46-textWidth(nation,"setup")/2,origin.y+92,nation,sceneColor("difficulty",15),35,"setup");
            }
        } else {
            if (world && startup.step>Step::LandMass) {
                const std::array<int,3> choices={startup.world.landMass,startup.world.temperature,startup.world.climate};
                for (int i=0;i<int(startup.step)-int(Step::LandMass);++i) {
                    const auto previous=Step(int(Step::LandMass)+i);
                    drawChoices(menuForStep(previous,size_t(choices[size_t(i)])),choices[size_t(i)],"body",false,"world");
                }
            }
            const auto menu=startupMenu();
            drawChoices(menu,int(startup.selected),main || world ? "body" : "setup",!(menu.y&1),
                main ? "main" : world ? "world" : "difficulty");
            if (main) {
                if (startup.resume) label(gfx,origin.x+4,origin.y+setupFooter(),locale.text("setup.resume"),
                    screenColor(startup.selected==startup.hallRow()+1 ? 11 : 15),35,"small");
                const auto quit=locale.text("setup.quit");
                label(gfx,origin.x+316-textWidth(quit,"small"),origin.y+setupFooter(),quit,
                    screenColor(startup.selected==startup.rows(rules)-1 ? 11 : 15),30,"small");
            } else if (startup.step==Step::LandMass && startup.sizesAvailable) {
                label(gfx,origin.x+4,origin.y+setupFooter(),locale.text("setup.size_shortcut"),screenColor(15),45,"small");
            }
        }
        if (!setupMessage.empty()) label(gfx,origin.x+4,origin.y+178,setupMessage,screenColor(15),75,"small");
    };
    auto drawFame=[&]() {
        const auto ink=screenColor(0),paper=screenColor(15),gold=screenColor(14),gray=screenColor(7);
        constexpr int w=320,h=200,x=0;
        gfx.fillRectScreen(0,0,w,h,paper);
        auto centered=[&](int line,const std::string& value,SDL_Color color,const std::string& font="body") {
            label(gfx,(320-textWidth(value,font))/2,line,value,color,80,font);
        };
        if (famePage==FamePage::Error) {
            centered(24,locale.text("fame.title"),ink);
            centered(h/2,locale.text("fame.error"),ink);centered(h-14,locale.text("fame.retry"),ink);return;
        }
        if (famePage==FamePage::History && fameResult) {
            const int rank=historyRank;
            governmentFace(10,10,"domestic");governmentFace(270,10,"foreign");
            gfx.fillRectScreen(80,4,160,27,screenColor(8));gfx.drawRectScreen(80,4,160,27,screenColor(11));
            centered(6,locale.text(fameResult->score ? "fame.score_heading" : "fame.palace_heading"),paper,"setup");
            centered(14,locale.text(fameResult->score ? "fame.score_rating" : "fame.palace_rating",{{"rating",std::to_string(fameResult->rating)}}),paper,"setup");
            centered(22,locale.text("fame.rank."+std::to_string(rank))+"!",paper,"setup");
            gfx.fillRectScreen(80,183-8*rank,160,8,gold);
            for (int i=0;i<=rank;++i) centered(184-8*i,locale.text("fame.rank."+std::to_string(i)),i==rank ? ink : gray,"setup");
            return;
        }
        centered(16,locale.text("fame.civilization"),ink);centered(24,locale.text("fame.title"),ink);
        gfx.drawLineScreen(80,32,240,32,gold);
        const auto& table=famePreview ? *famePreview : hall.entries();const auto visible=visibleFameRows(fameSlot);
        constexpr int step=26;
        for (size_t row=0;row<5;++row) {
            const size_t i=visible[row];
            const int line=40+int(row)*step;
            if (fameSlot==i) gfx.fillRectScreen(4,line-2,296,26,gold);
            if (!table[i] || !table[i]->score) {label(gfx,x+8,line," ---",ink);continue;}
            const auto& e=*table[i];
            const auto year=std::to_string(e.year<0 ? uint64_t(-(e.year+1))+1 : uint64_t(e.year))+" "+locale.text(e.year<0 ? "era.bc" : "era.ad");
            const auto identity=locale.text("fame.entry",{{"place",std::to_string(i+1)},{"leader",e.leader},
                {"title",locale.text("fame.title."+std::to_string(e.difficulty))},{"people",dataName("civilization."+e.people,e.people)}});
            const auto dated=locale.text("fame.dated",{{"identity",identity},{"year",year}});
            const int pixels=nativeAtlas ? art.textWidth(dated) : int(dated.size())*4;
            label(gfx,x+8,line,pixels+8<w ? dated : identity,ink,(w-16)/4);
            label(gfx,x+20,line+8,locale.text("fame.detail",{{"population",e.population ? populationText(*e.population) : "?"},
                {"score",std::to_string(e.score)},{"difficulty",locale.text("fame.level."+std::to_string(e.difficulty))}}),gray,(w-27)/4);
            label(gfx,x+20,line+16,locale.text("fame.rating",{{"rating",std::to_string(e.rating)}}),screenColor(12),(w-27)/4);
        }
        if (fameSlot) {gfx.drawRectScreen(236,187,61,11,screenColor(11));label(gfx,252,189,locale.text("fame.clear"),ink,13);}
    };
    auto drawReplay=[&](uint64_t now) {
        if (historicalMap && now>=nextHistoryTick) {
            const auto& events=game.history().events;
            if (historyIndex==events.size()) openReplay();
            else {
                // Quick playback pauses on city changes. Complete playback also holds each caption.
                do {
                    const auto& e=events[historyIndex++];
                    historicalMap->apply(e);
                    if (e.visible()) historyCaption=replayLine(e,replayStyle,game,locale);
                    if (e.visible() && (replayPage==ReplayPage::Complete || e.changesMap())) break;
                } while (historyIndex<events.size());
                nextHistoryTick=now+(replayPage==ReplayPage::Quick ? replayStyle.quickMs : replayStyle.completeMs);
            }
        }
        if (!historicalMap) {
            const auto r=replayRect();nativeDialog(r);
            if (replayPage==ReplayPage::Error) {
                label(gfx,r.x+6,r.y+12,locale.text("replay.error"),{0,0,0,255},(r.w-12)/4);return;
            }
            label(gfx,r.x+8,r.y+6,locale.text("replay.title"),{255,255,255,255},(r.w-16)/4);
            const char* options[]={"replay.skip","replay.quick","replay.complete","replay.write"};
            for (int i=0;i<4;++i) {
                const int y=r.y+20+i*12;
                if (replayChoice==i) gfx.fillRectScreen(r.x+4,y,r.w-8,12,{0,215,215,255});
                label(gfx,r.x+8,y+1,locale.text(options[i]),{0,0,0,255},(r.w-16)/4);
            }
            return;
        }
        const int w=rules.width,h=rules.height-2,captionH=8;
        const int drawW=std::max(1,int(std::min<int64_t>(width,int64_t(height-captionH)*w/h)));
        const int drawH=std::clamp<int64_t>(int64_t(drawW)*h/w,1,height-captionH);
        const int left=(width-drawW)/2,topY=(height-captionH-drawH)/2+captionH;
        gfx.fillRectScreen(0,0,width,height,{0,0,0,255});
        const auto& pixels=historicalMap->pixels();
        // Scale runs to the viewport, including maps larger than the logical canvas.
        const int rows=std::min(h,drawH),cols=std::min(w,drawW);
        for (int y=0;y<rows;++y) {
            const size_t row=size_t(1+int64_t(y)*h/rows)*w;
            const int topPixel=int(int64_t(y)*drawH/rows);
            for (int x=0;x<cols;) {
                const int first=x;const auto index=pixels[row+size_t(int64_t(x)*w/cols)];
                while (++x<cols && pixels[row+size_t(int64_t(x)*w/cols)]==index) {}
                const int start=int(int64_t(first)*drawW/cols);
                gfx.fillRectScreen(left+start,topY+topPixel,int(int64_t(x)*drawW/cols)-start,int(int64_t(y+1)*drawH/rows)-topPixel,
                    nativeAtlas ? art.paletteColor(index) : diagnosticPalette(index));
            }
        }
        gfx.fillRectScreen(0,0,width,captionH,{255,255,255,255});
        label(gfx,4,1,historyCaption,{0,0,0,255},(width-8)/4);
    };
    auto fileDialog=[&](){return campaign.choiceAt[0]>=0 || campaign.title==locale.text("setup.load_file") || campaign.title==locale.text("setup.save_file");};
    auto fileMenu=[&](){
        ChoiceMenu menu;
        std::istringstream heading(campaign.barMenu ? "" : campaign.title);std::string line;
        while (std::getline(heading,line)) menu.heading.push_back(line);
        for (const auto& row:campaign.rows) {menu.items.push_back(row.text);menu.disabled.push_back(!row.enabled);menu.marked.push_back(row.marked);}
        menu.layout(campaign.choiceAt[0]>=0 ? campaign.choiceAt[0] : 48,campaign.choiceAt[0]>=0 ? campaign.choiceAt[1] : campaign.title==locale.text("setup.save_file") ? 33 : 65,8,campaign.selected,false,
            [&](const auto& t){return textWidth(t,"body");});
        return menu;
    };
    auto barLayout=[&](bool world) {
        ChoiceMenu menu;
        if (world) for (auto page:worldReports) {
            menu.items.push_back(locale.text(std::string("menu.report.")+reportName(page)));
            menu.disabled.push_back(page==ReportPage::Spaceships && !canInspectShips());
        } else for (int i=0;i<gameMenuRows;++i) {
            menu.items.push_back(*gameMenuItems[size_t(i)] ? locale.text(gameMenuItems[size_t(i)]) : "");
            menu.disabled.push_back(!menuEnabled(i));
        }
        menu.layout(world ? 144 : 16,8,8,world ? worldRow : menuIndex,false,[&](const auto& t){return textWidth(t,"body");});
        return menu;
    };
    auto drawNewspaper=[&](SDL_Point o,const std::string& key,std::string title,std::string city) {
        const auto& binding=campaignBindings["newspaper"];
        const bool cabinet=key=="world.new_cabinet";
        if (city.empty() || key=="world.nuclear_test") {
            const City* editionCity=nullptr;
            for (const auto& town:game.cities()) if (!town.owner) {
                if (town.id==game.capital()) {editionCity=&town;break;}
                if (!cabinet && (!editionCity || town.planningSlot<editionCity->planningSlot)) editionCity=&town;
            }
            city=editionCity ? editionCity->name : std::string{};
        }
        uint32_t seed=game.seed()^uint32_t(game.turn());
        for (unsigned char c:key+city) seed=(seed^c)*16777619u;
        auto choose=[&](unsigned amount) {seed=seed*214013u+2531011u;return unsigned((uint64_t((seed>>16)&0x7fff)*amount)>>15);};
        const auto ink=screenColor(0),paper=screenColor(15);
        gfx.fillRectScreen(o.x,o.y,320,100,paper);
        gfx.drawRectScreen(o.x+1,o.y+1,318,35,ink);
        gfx.drawLineScreen(o.x,o.y+35,o.x+319,o.y+35,ink);gfx.drawLineScreen(o.x,o.y+97,o.x+319,o.y+97,ink);
        const auto& region=binding["border"];const SpriteLayer edge{binding["atlas"].str,{region.at(0).asInt(),region.at(1).asInt(),20,9},{}};
        if (!cabinet) for (int i=0;i<16;++i) {const int y=100-int(choose(2));if (nativeAtlas) art.drawNative(gfx,edge,o.x+20*i,o.y+y);}
        auto edition=locale.text("news.edition."+std::to_string(choose(4)),{{"city",city}});
        if (textWidth(edition,"credit")>300) edition=locale.text("news.short",{{"city",city}});
        auto centered=[&](const std::string& text,int y,const std::string& role) {
            label(gfx,o.x+160-textWidth(text,role)/2,o.y+y,text,ink,80,role);
        };
        if (textWidth(edition,"credit")<200) for (int x:{8,268}) label(gfx,o.x+x,o.y+11,",-.",ink,12,"credit");
        centered(edition,11,"credit");
        const auto flash=locale.text(choose(2) ? "news.extra" : "news.flash");
        for (int x:{6,272}) label(gfx,o.x+x,o.y+3,flash,ink,12,"newspaper_flag");
        const auto year=game.year();
        const auto date=locale.text("panel.year",{{"year",std::to_string(year<0 ? -year : year)},{"era",locale.text(year<0 ? "era.bc" : "era.ad")}});
        label(gfx,o.x+8,o.y+28,locale.text("news.date",{{"year",date}}),ink,65);
        label(gfx,o.x+272,o.y+28,locale.text("news.price"),ink,12);
        const auto motto=royalMessages.find(std::string("NEWS")+char('A'+choose(14)));
        if (locale.language()=="en" && motto!=royalMessages.end()) centered(motto->second,3,"small");
        std::replace(title.begin(),title.end(),'^','\n');std::istringstream lines(title);
        std::string line;int y=40;while (std::getline(lines,line)) {label(gfx,o.x+16,o.y+y,line,ink,76,"newspaper_body");y+=16;}
    };
    auto bookBounds=[&]() {
        const int w=std::max(1,std::min(width,height*320/200)),h=std::max(1,w*200/320);
        return SDL_Rect{(width-w)/2,(height-h)/2,w,h};
    };
    auto drawPageBorder=[&](SDL_Point origin,int style) {
        if (!nativeAtlas) return;
        const auto& border=campaignBindings["welcome_border"];
        const auto& base=border["origins"].at(size_t(style));
        auto piece=[&](int column,int row,int x,int y) {
            const SpriteLayer tile{border["atlas"].str,{base.at(0).asInt()+column*8,base.at(1).asInt()+row*8,8,8},{}};
            require(art.drawNative(gfx,tile,origin.x+x,origin.y+y),SDL_GetError());
        };
        piece(0,0,0,0);piece(1,0,312,0);piece(2,0,0,192);piece(3,0,312,192);
        for (int x=8;x<312;x+=8) {piece(0,1,x,0);piece(2,1,x,192);}
        for (int y=8;y<192;y+=8) {piece(3,1,0,y);piece(1,1,312,y);}
    };
    auto drawFileScreen=[&]() {
        if (!reportCanvas) reportCanvas.reset(gfx.createTargetTexture(320,200));
        require(bool(reportCanvas),SDL_GetError());gfx.beginTargetDraw(reportCanvas.get());
        const std::string scene=startup.open() ? "main" : "";
        if (!scene.empty() && nativeAtlas) loadSetupArt(scene);
        const auto color=[&](int n){return sceneColor(scene,n);};
        gfx.fillRectScreen(0,0,320,200,color(15));
        if (fileWriting) drawPageBorder({0,0},fileBorder);
        const auto measure=[&](const std::string& s){return textWidth(s,"body");};
        auto lines=[&](std::string s,int x,int y) {
            std::replace(s.begin(),s.end(),'^','\n');
            std::istringstream input(s);std::string line;
            while (std::getline(input,line)) {label(gfx,x,y,line,color(0),100,"body");y+=8;}
        };
        if (campaign.filePage==FilePage::Drive) {
            lines(campaign.title,80,72);
            lines(std::string(11,' ')+driveLetter+":",80,96);
            lines(locale.text("setup.drive_keys"),80,112);
        } else if (campaign.filePage==FilePage::Slots || campaign.filePage==FilePage::Sources) {
            drawChoices(fileMenu(),campaign.selected,"body",false,scene,false,true,12);
        } else if (campaign.filePage==FilePage::Receipt || campaign.filePage==FilePage::WriteError) {
            ChoiceMenu slots;
            slots.heading={locale.text("setup.save_file")};slots.items=fileLabels;
            slots.layout(48,33,8,fileRow,false,measure);
            drawChoices(slots,fileRow,"body",false,scene,false,true,12);
            const auto tribe=game.tribeName().empty() ? dataName("civilization."+game.civilization(),game.civilization()) : game.tribeName();
            const auto year=std::to_string(game.year()<0 ? -int64_t(game.year()) : int64_t(game.year()));
            const auto date=locale.text("panel.year",{{"year",year},{"era",locale.text(game.year()<0 ? "era.bc" : "era.ad")}});
            ChoiceMenu progress;
            progress.heading={" "+std::string(1,char(driveLetter-'A'+'a'))+":"+civ1::dosSlotFile(fileRow,".SVE"),
                " "+locale.text("fame.title."+std::to_string(game.difficulty()))+" "+game.leader(),
                " "+tribe+"/"+date," "+locale.text("setup.save_progress")};
            progress.layout(64,86,8,0,false,measure);
            drawChoices(progress,-1,"body",true,scene,false,true,0);
            if (!writeProblem.empty()) {
                ChoiceMenu failure;failure.heading={writeProblem};
                failure.layout(4,64,8,0,false,measure);
                drawChoices(failure,-1,"body",true,scene,false,true,15);
            }
            if (campaign.filePage==FilePage::Receipt) {
                if (!writeProblem.empty()) gfx.fillRectScreen(64,127,192,34,color(12));
                lines(campaign.title,75,132);
            }
        } else {
            ChoiceMenu errorMenu;errorMenu.heading={campaign.title};
            errorMenu.layout(100,80,8,0,false,measure);
            drawChoices(errorMenu,-1,"body",true,scene,false,true,15);
        }
        gfx.endTargetDraw();
        const auto dest=bookBounds();
        require(SDL_RenderCopy(display.window.renderer(),reportCanvas.get(),nullptr,&dest)==0,SDL_GetError());
        paintedReport=ReportPage::Closed;
    };
    auto articleRowAt=[&](int y) {
        int i=campaign.first,top=76;
        while (i<int(campaign.rows.size()) && top+campaign.rows[size_t(i)].advance<=y)
            top+=campaign.rows[size_t(i++)].advance;
        return i;
    };
    auto drawBook=[&]() {
        if (!reportCanvas) reportCanvas.reset(gfx.createTargetTexture(320,200));
        require(bool(reportCanvas),SDL_GetError());gfx.beginTargetDraw(reportCanvas.get());
        const bool list=campaign.book==CampaignDialog::Book::Index;
        const bool courtPalette=campaign.textOnly && meetingScene();
        auto color=[&](int index){return courtPalette ? meetingArt.color(index) : screenColor(index);};
        const auto white=color(15),black=color(0),paper=list ? color(14) : campaign.textOnly ? color(255) : SDL_Color{247,247,247,255};
        gfx.fillRectScreen(0,0,320,200,paper);
        auto centered=[&](int x,int y,const std::string& text,SDL_Color ink,const char* font) {
            label(gfx,std::max(0,x-textWidth(text,font)/2),y,text,ink,80,font);
        };
        if (list) {
            gfx.fillRectScreen(60,2,200,9,white);
            centered(161,4,campaign.title,black,"body");centered(160,3,campaign.title,color(10),"body");
            label(gfx,286,4,locale.text("pedia.exit"),color(12));
            if (campaign.more) label(gfx,8,4,locale.text("pedia.more"),color(12));
            gfx.fillRectScreen(2,14,316,184,white);
            for (int i=0;i<int(campaign.rows.size());++i) {
                const int x=10+(i/26)*campaign.column,y=16+(i%26)*7;
                if (i==campaign.selected) gfx.fillRectScreen(x-2,y-1,campaign.column-2,8,color(10));
                const auto name=dosCaption(campaign.rows[size_t(i)].text,campaign.column,nativeAtlas ? &art : nullptr,"body");
                label(gfx,x,y,name,black,campaign.column/4+1,"body");
            }
        } else {
            const auto& crop=campaign.crop;const int kind=campaign.section;
            const int building=kind==1 ? rules.building(campaign.subject) : -1;
            const bool wonder=building>=0 && rules.buildings[size_t(building)].category=="wonder";
            const int titleX=campaign.textOnly || kind==4 || kind==5 || wonder || !nativeAtlas ? 160 : kind==2 ? 224 : 204;
            if (nativeAtlas && !campaign.image.empty() && crop[2]>0) {
                const int cx=kind==0 ? 62 : kind==2 ? 88 : kind==3 ? 76 : 61;
                const int cy=kind==1 ? 41 : kind==3 ? 46 : 42;
                SDL_Rect src{crop[0],crop[1],std::min(crop[2],319-crop[0]),std::min(crop[3],199-crop[1])};
                if (src.w/2>cx) {src.x+=src.w/2-cx;src.w=2*cx;}
                if (src.w>0 && src.h>0)
                    illustration(campaign.image,campaign.palette,src,{cx-src.w/2,cy-src.h/2,src.w,src.h});
            }
            auto title=campaign.title;
            for (char& c:title) if (c>='a' && c<='z') c=char(c-'a'+'A');
            centered(titleX,20,title,black,"discovery");
            const auto* category=kind==0 ? "pedia.advance" : kind==2 ? "pedia.unit" : kind==3 ? "pedia.terrain_type" :
                kind==4 ? "pedia.concept" : kind==5 ? "pedia.help" : "pedia.improvement";
            if (wonder) category="pedia.wonder";
            centered(titleX,36,locale.text(category),color(7),"setup");
            if (kind==0 && campaign.book==CampaignDialog::Book::Facts) {
                const auto source=game.technologySource(0,campaign.subject);
                if (source && game.knows(campaign.subject)) {
                    std::string origin=locale.text("pedia.independent");
                    if (*source==Game::GreatLibrary) origin=locale.text("pedia.great_library");
                    else if (*source>0 && game.participant(*source)) origin=locale.text("pedia.taken",{{"nation",dataName("civilization."+game.participant(*source)->civilization,game.participant(*source)->civilization)}});
                    centered(titleX,48,origin,color(7),"setup");
                }
            }
            if (kind==2 && nativeAtlas) {
                const auto sprite=visuals.units.find(campaign.subject);
                if (sprite!=visuals.units.end()) require(art.draw(gfx,sprite->second,216,48,16,{255,255,255,255},game.civilization()),SDL_GetError());
            }
            const int end=std::min(int(campaign.rows.size()),articleRowAt(184)+1);
            int y=76;
            for (int i=campaign.first;i<end;++i) {
                const auto& row=campaign.rows[size_t(i)];
                if (row.select && i==campaign.selected) gfx.fillRectScreen(11,y-1,296,8,color(10));
                if (nativeAtlas && !row.icon.empty()) {
                    const auto unit=visuals.units.find(row.icon),improvement=visuals.buildingIcons.find(row.icon);
                    if (unit!=visuals.units.end()) require(art.draw(gfx,unit->second,row.x-20,y-4,16,{255,255,255,255},game.civilization()),SDL_GetError());
                    else if (improvement!=visuals.buildingIcons.end()) require(art.drawNative(gfx,improvement->second,row.x-20,y-2),SDL_GetError());
                }
                label(gfx,row.x,y,row.text,color(row.ink),(318-row.x)/4,"setup");
                y+=row.advance;
            }
            if (end<int(campaign.rows.size())) label(gfx,286,190,locale.text("pedia.more"),color(12),10);
        }
        gfx.endTargetDraw();paintedReport=ReportPage::Closed;
        const auto dest=bookBounds();gfx.fillRectScreen(0,0,width,height,color(0));
        require(SDL_RenderCopy(display.window.renderer(),reportCanvas.get(),nullptr,&dest)==0,SDL_GetError());
    };
    auto palaceOpen=[&]() {return nativeAtlas && currentReport && currentReport->key=="world.palace_award" && campaign.open();};
    auto drawPalaceAward=[&]() {
        const auto& spec=campaignBindings["endgame"]["palace"];
        const auto scene=spec["background"].asString();
        if (!setupPalettes.count(scene)) {
            scrp::Palette palette{};require(loadPalette(scene,palette),error);setupPalettes[scene]=palette;
        }
        if (!palaceCanvas) palaceCanvas.reset(gfx.createTargetTexture(320,200));
        require(bool(palaceCanvas),SDL_GetError());
        const auto bounds=bookBounds();
        auto present=[&](){require(SDL_RenderCopy(gfx.raw(),palaceCanvas.get(),nullptr,&bounds)==0,SDL_GetError());};
        if (paintedPalace==palaceRevision) {present();return;}
        gfx.beginTargetDraw(palaceCanvas.get());
        EndgameInk ink{
            [&](SDL_Rect r,int c){gfx.fillRectScreen(r.x,r.y,r.w,r.h,sceneColor(scene,c));},
            {},
            [&](int x,int y,const std::string& text,int c,bool center,const char* face){
                label(gfx,center ? x-textWidth(text,face)/2 : x,y,text,sceneColor(scene,c),100,face);
            },
            [&](const std::string& file,SDL_Rect src,SDL_Rect dst,bool mask){
                illustration(file,scene,src,dst,mask ? "ending_detail" : "campaign_picture","",nullptr,mask ? 0 : -1);
            }};
        auto backdrop=[&](const PalaceSections& heights,const PalaceSections& styles) {
            ink.picture(scene,{0,0,320,200},{0,0,320,200},false);
            drawPalace(heights,styles,spec,ink);
        };
        const auto elapsed=SDL_GetTicks64()-palaceStart;
        if (palaceStage==PalaceStage::Reveal && palaceStart && elapsed<VgaDissolve::durationMs(20)) {
            if (!palaceDissolve.active()) {
                backdrop(priorHeights,priorStyles);palaceDissolve.before(gfx.raw());
                backdrop(game.palaceHeights(),game.palaceStyles());palaceDissolve.after(gfx.raw());
            }
            const auto count=elapsed*64000/VgaDissolve::durationMs(20);
            require(SDL_RenderCopy(gfx.raw(),palaceDissolve.frame(gfx.raw(),size_t(count)),nullptr,nullptr)==0,SDL_GetError());
        } else {
            paintedPalace=palaceRevision;
            backdrop(game.palaceHeights(),game.palaceStyles());
            if (palaceStage==PalaceStage::Styles) drawPalaceStyles(game,palaceSection,campaign.title,spec,ink);
            else if (palaceStage!=PalaceStage::Reveal) {
                const bool notice=palaceStage==PalaceStage::Notice;
                ChoiceMenu menu;splitSpeech(menu,campaign.title);
                menu.layout(notice ? 20 : 40,16,8,0,false,[&](const auto& t){return textWidth(t,"body");});
                drawChoices(menu,-1,"body",true,scene,false,true);
                if (!notice) for (int i=1;i<12;++i) if (game.canExtendPalace(i)) {
                    const bool wing=i<9;
                    const auto mark=wing ? std::to_string(i) : std::string(1,char('A'+i-9));
                    const int x=wing ? 48*i-36 : 120*(i-9)+40,y=wing ? 144 : 160;
                    ink.text(x,y+1,mark,0,false,"body");ink.text(x,y,mark,14,false,"body");
                }
            }
        }
        gfx.endTargetDraw();present();
    };
    auto drawCampaign=[&]() {
        if (campaign.book!=CampaignDialog::Book::Closed) {drawBook();return;}
        if (campaign.newspaper && currentReport) {
            const auto o=setupOrigin();const bool cabinet=currentReport->key=="world.new_cabinet";
            std::string city;
            for (const auto& arg:currentReport->arguments) if (arg.first=="city") city=arg.second;
            drawNewspaper(o,currentReport->key,campaign.title,city);
            if (cabinet) {
                const auto ink=screenColor(0);
                gfx.fillRectScreen(o.x,o.y+100,320,100,screenColor(15));
                const auto heading=locale.text("government.cabinet");
                label(gfx,o.x+160-textWidth(heading,"discovery")/2,o.y+102,heading,ink,80,"discovery");
                const auto& spec=campaignBindings["science_face"];
                const auto& files=spec["governments"][game.government().c_str()];
                for (const auto& adviser:campaignBindings["cabinet"].array) {
                    const auto& r=adviser["source"];const auto& at=adviser["at"];const auto& caption=adviser["caption"];
                    const SDL_Rect source{r.at(0).asInt(),r.at(1).asInt(),r.at(2).asInt(),r.at(3).asInt()};
                    const SDL_Rect dst{o.x+at.at(0).asInt(),o.y+at.at(1).asInt(),source.w,source.h};
                    if (nativeAtlas && files.isArray() && files.size()==2)
                        illustration(files.at(game.knows(spec["modern_advance"].str) ? 1 : 0).str,spec["palette"].str,source,dst);
                    else gfx.fillRectScreen(dst.x,dst.y,dst.w,dst.h,diagnosticPalette(7));
                    const auto role=locale.text(adviser["role"].str);
                    label(gfx,o.x+caption.at(0).asInt()-textWidth(role,"small")/2,o.y+caption.at(1).asInt(),role,ink,40,"small");
                }
                return;
            }
            ChoiceMenu note;note.heading={locale.text("news.continue")};note.layout(80,128,8,0,false,[&](const auto& t){return textWidth(t,"body");});
            drawChoices(note,-1,"body",true);return;
        }
        if (campaign.messageAt[0]>=0) {
            ChoiceMenu menu;
            auto text=campaign.title;
            std::replace(text.begin(),text.end(),'^','\n');
            std::istringstream paragraphs(text);std::string paragraph;
            const int x=campaign.messageAt[0],y=campaign.messageAt[1];
            while (std::getline(paragraphs,paragraph)) {
                std::istringstream words(paragraph);std::string word,line;
                while (words>>word) {
                    const auto joined=line.empty() ? word : line+" "+word;
                    if (!line.empty() && textWidth(joined,"body")>311-x) {menu.heading.push_back(line);line=word;}
                    else line=joined;
                }
                if (!line.empty()) menu.heading.push_back(line);
            }
            menu.layout(x,y,8,0,false,[&](const auto& t){return textWidth(t,"body");});
            if (!campaign.messageAdvisor.empty()) {
                const auto heading=locale.text(campaign.messageAdvisor=="science" ? "science.advisor" : campaign.messageAdvisor=="domestic" ? "report.domestic_advisor" : campaign.messageAdvisor=="military" ? "report.defense_minister" : campaign.messageAdvisor=="foreign" ? "government.foreign_minister" : "report.travelers");
                menu.w=std::max(menu.w,textWidth(heading,"body")+9);
            }
            drawChoices(menu,-1,"body",true,campaign.messageAdvisor);return;
        }
        if (campaign.note) {
            const auto o=setupOrigin();
            const int lines=std::min<int>(int(campaign.rows.size()),28);
            gfx.fillRectScreen(o.x+56,o.y+16,208,10+lines*6,screenColor(campaign.errorNote ? 4 : 2));
            gfx.drawRectScreen(o.x+56,o.y+16,208,10+lines*6,screenColor(campaign.errorNote ? 12 : 10));
            label(gfx,o.x+160-textWidth(campaign.title,"small")/2,o.y+19,campaign.title,screenColor(0),80,"small");
            for (int i=0;i<lines;++i) label(gfx,o.x+64,o.y+25+i*6,campaign.rows[size_t(i)].text,screenColor(15),64,"small");
            return;
        }
        if (fileDialog()) {drawChoices(fileMenu(),campaign.selected,"body",true,{},false,campaign.barMenu);return;}
        const auto r=campaignRect();nativeDialog(r);
        label(gfx,r.x+8,r.y+6,campaign.title,{255,255,255,255},(r.w-16)/4,"small");
        if (pictureHeight()) {
            const auto& crop=campaign.crop;const SDL_Rect src=crop[2] ? SDL_Rect{crop[0],crop[1],crop[2],crop[3]} : SDL_Rect{0,0,320,200};
            const int w=std::min(r.w-12,src.w*pictureHeight()/src.h);
            illustration(campaign.image,campaign.palette,src,{r.x+(r.w-w)/2,r.y+17,w,pictureHeight()});
        }
        campaign.move(0,campaignRows());
        for (int i=0;i<campaignRows() && campaign.first+i<int(campaign.rows.size());++i) {
            const auto& row=campaign.rows[size_t(campaign.first+i)];const int y=r.y+18+pictureHeight()+12*i;
            if (campaign.first+i==campaign.selected) gfx.fillRectScreen(r.x+4,y,r.w-8,12,{0,215,215,255});
            label(gfx,r.x+8,y+1,row.text,row.enabled ? SDL_Color{0,0,0,255} : SDL_Color{95,95,95,255},(r.w-16)/4,"small");
        }
        label(gfx,r.x+8,r.y+r.h-10,locale.text("mission.back"),{32,32,32,255},(r.w-16)/4,"small");
    };
    auto cityRoster=[&](const City& city,bool inside) {
        std::vector<const Unit*> units;
        for (const auto& u:game.units()) if (u.owner==city.owner && (!inside || (u.x==city.x && u.y==city.y))) units.push_back(&u);
        std::sort(units.begin(),units.end(),[](const Unit* a,const Unit* b){return a->rosterSlot<b->rosterSlot;});
        return units;
    };
    auto endingStory=[&]() {
        std::vector<std::string> lines;
        const char* section=endgame.page==EndgameView::Archaeology ? "ARCH" : endgame.owner ? "SPACE2" : "SPACE";
        const auto key=std::string("story.")+section;
        auto tale=locale.text(key);
        if (tale==key) {
            const auto script=royalMessages.find(section);if (script==royalMessages.end()) return lines;
            tale=script->second;
        }
        const auto* p=game.participant(endgame.owner);const auto* ship=game.spacecraft(endgame.owner);
        const auto nation=p ? p->civilization : game.civilization();
        auto title=locale.text("report.title."+game.government())+" "+game.leader();
        std::string advance=locale.text("ending.irrigation");
        if (endgame.page==EndgameView::Archaeology) {
            title=game.leader();for (auto& c:title) if (c>='a' && c<='z') c=char(c-'a'+'A');
            for (const auto& tech:rules.technologies) if (game.knows(tech.id)) advance=dataName("technology."+tech.id,tech.name);
        }
        const std::vector<std::pair<std::string,std::string>> args={{"$US",title},{"$THEM",locale.text("civilization_adjective."+nation)},
            {"$BUCKS",std::to_string(game.shipStatistics(endgame.owner).connected[6])},
            {"$RPLC1",endgame.page==EndgameView::Archaeology ? advance : ship && ship->departure ? std::to_string(*ship->departure) : ""},
            {"$RPLC2",std::to_string(game.year())}};
        for (const auto& [token,value]:args) {
            size_t pos=0;while ((pos=tale.find(token,pos))!=std::string::npos) {tale.replace(pos,token.size(),value);pos+=value.size();}
        }
        std::istringstream stream(tale);std::string line;
        while (std::getline(stream,line,'^')) {auto first=line.find_first_not_of(" ");lines.push_back(first==std::string::npos ? "" : line.substr(first));}
        return lines;
    };
    std::vector<std::string> sceneStory;
    EndgameView::Page storyPage=EndgameView::Closed;
    uint64_t storyStarted=0;
    auto shipMenu=[&](){return endgame.menu(game,locale,[&](const auto& t){return textWidth(t,"body");});};
    auto drawEndgame=[&]() {
        gfx.beginFrame(screenColor(0));
        if (!reportCanvas) reportCanvas.reset(gfx.createTargetTexture(320,200));
        require(bool(reportCanvas),SDL_GetError());gfx.beginTargetDraw(reportCanvas.get());
        const auto& binding=campaignBindings["endgame"];
        const auto elapsed=options.smoke ? EndgameView::milliseconds(options.presentationTick) : SDL_GetTicks64()-endgame.started;
        const char* background=endgame.page==EndgameView::Archaeology ? "defeat" :
            endgame.page==EndgameView::Arrival ? "planet" : endgame.page==EndgameView::Colony ?
            (endgame.owner ? "rival_colony" : "colony") : endgame.page==EndgameView::Conquerors ? "conquest" :
            (endgame.page==EndgameView::Dock || endgame.page==EndgameView::Confirm || endgame.page==EndgameView::Fittings) ? "dock" : nullptr;
        std::string scene;
        if (background && nativeAtlas) {
            scene=binding[background].str;
            if (endgame.page==EndgameView::Conquerors && binding["conquest_palette"].type==J::Type::String) {
                const auto* loss=endgame.tribute(game,elapsed);
                if (!loss) {
                    for (const auto& event:game.history().events)
                        if (event.kind==HistoryKind::Elimination) loss=&event;
                }
                std::string portraitPalette;
                if (loss) {
                    const auto& id=binding["portraits"][loss->nation.c_str()];
                    if (id.type==J::Type::Number) {
                        const auto& ruler=binding["rulers"].at(size_t(id.asInt()));
                        if (ruler.size()>3) portraitPalette=ruler.at(3).str;
                    }
                }
                scene=binding["conquest_palette"].str+"|"+portraitPalette;
                if (!setupPalettes.count(scene)) {
                    scrp::Palette palette{};
                    require(loadPalette(binding["conquest_palette"].str,palette),error);
                    if (!portraitPalette.empty()) {
                        auto ruler=palette;require(loadPalette(portraitPalette,ruler),error);
                        const auto& range=binding["conquest_ruler_colors"];
                        const int first=range.at(0).asInt(),count=range.at(1).asInt();
                        require(first>=0 && first<=255 && count>0 && count<=256-first,"Invalid conquest portrait palette range");
                        std::copy_n(ruler.begin()+first,count,palette.begin()+first);
                    }
                    setupPalettes[scene]=palette;
                }
            } else if (!setupPalettes.count(scene)) {
                civ1::ViewerConfig viewer;civ1::PicImage picture;std::string source;
                if (civ1::loadViewerConfig(viewer,error) && civ1::loadImage(scene,viewer,picture,source,error))
                    setupPalettes[scene]=picture.image.palette;
            }
        }
        EndgameInk ink{
            [&](SDL_Rect r,int c){gfx.fillRectScreen(r.x,r.y,r.w,r.h,sceneColor(scene,c));},
            [&](SDL_Rect r,int c){gfx.drawRectScreen(r.x,r.y,r.w,r.h,sceneColor(scene,c));},
            [&](int x,int y,const std::string& str,int c,bool center,const char* font){
                label(gfx,center ? x-textWidth(str,font)/2 : x,y,str,sceneColor(scene,c),80,font);
            },
            [&](const std::string& file,SDL_Rect from,SDL_Rect to,bool mask){
                if (nativeAtlas) {
                    const auto* cycles=file==binding["dock"].str ? &binding["dock_cycles"] :
                        file==binding["colony"].str ? &binding["colony_cycles"] : nullptr;
                    illustration(file,endgame.page==EndgameView::Conquerors ? scene : "",from,to,mask || file==binding["conquered_heads"].str ? "ending_detail" : "campaign_picture","",nullptr,mask ? 0 : -1,cycles,
                        dosTimerTicks(elapsed));
                }
                else if (file==binding["dock"].str) gfx.fillRectScreen(to.x,to.y,to.w,to.h,screenColor(8+from.x/16%8));
            }};
        endgame.advanceDock(game,endgame.started+elapsed);
        const auto* p=game.participant(endgame.owner);
        const auto color=visuals.civilizationColors.find(p ? p->civilization : game.civilization());
        auto drawPage=[&](bool revealed) {
            endgame.draw(game,locale,binding,ink,color==visuals.civilizationColors.end() ? 15 : color->second[0],replayStyle,sceneStory,elapsed,revealed);
        };
        const auto phase=elapsed%EndgameView::tributeDuration();
        if (phase>=EndgameView::milliseconds(300) && endgame.tribute(game,elapsed)) {
            const auto index=elapsed/EndgameView::tributeDuration();
            if (tributeStart!=endgame.started || tributeIndex!=index) {
                drawPage(false);tributeDissolve.before(gfx.raw());
                drawPage(true);tributeDissolve.after(gfx.raw());
                tributeStart=endgame.started;tributeIndex=index;
            }
            const auto count=(phase-EndgameView::milliseconds(300))*64000/VgaDissolve::durationMs(30);
            require(SDL_RenderCopy(gfx.raw(),tributeDissolve.frame(gfx.raw(),size_t(count)),nullptr,nullptr)==0,SDL_GetError());
        } else drawPage(false);
        if (endgame.page==EndgameView::Confirm || endgame.page==EndgameView::Fittings)
            drawChoices(shipMenu(),endgame.selection,"body",true,{},false,true);
        if (endgame.page==EndgameView::ConquestNews || endgame.page==EndgameView::ArrivalNews || endgame.page==EndgameView::Dynasty) {
            const auto key=endgame.page==EndgameView::ConquestNews ? "ending.conquest_news" :
                           endgame.page==EndgameView::Dynasty ? "ending.dynasty" : "ending.space_news";
            const auto nation=locale.text("civilization_adjective."+(p ? p->civilization : game.civilization()));
            drawNewspaper({0,0},key,locale.text(key,{{"nation",nation},{"leader",game.leader()}}),{});
            ChoiceMenu note;note.heading={locale.text("news.continue")};
            note.layout(80,128,8,0,false,[&](const auto& t){return textWidth(t,"body");});
            drawChoices(note,-1,"body",true,{},false,true);
        }
        gfx.endTargetDraw();paintedReport=ReportPage::Closed;
        const int w=std::min(width,height*320/200),h=w*200/320;SDL_Rect dest{(width-w)/2,(height-h)/2,w,h};
        require(SDL_RenderCopy(display.window.renderer(),reportCanvas.get(),nullptr,&dest)==0,SDL_GetError());
        captureFrame();
        gfx.endFrame();
    };
    auto syncSceneMusic=[&]() {
        const auto& nation=campaignBindings["audience_music"][game.civilization().c_str()];
        const auto& cues=campaignBindings["scene_sounds"];
        std::string scene;
        int command=0;
        if (nativeAtlas && prefs.on[CampaignPreferences::Sound]) {
            if (endgame.scene()) {
                const auto& audio=campaignBindings["endgame"]["sounds"];
                scene="ending"+std::to_string(endgame.page)+"/"+std::to_string(endgame.owner);
                if (endgame.page==EndgameView::Arrival) command=audio["arrival"].asInt();
                if (endgame.page==EndgameView::Colony && !endgame.owner) command=audio["colony"].asInt();
                if (endgame.page==EndgameView::Archaeology) {
                    const auto ticks=EndgameView::ticks(SDL_GetTicks64()-endgame.started);
                    if (!sceneStory.empty() && EndgameView::archaeologyLine(sceneStory,ticks)==sceneStory.size()) {
                        scene+="/motif";command=nation.at(0).asInt();
                    } else command=audio["defeat"].asInt();
                }
                if (endgame.page==EndgameView::Dynasty) command=nation.at(1).asInt();
                if (endgame.page==EndgameView::Conquerors) {
                    const auto elapsed=SDL_GetTicks64()-endgame.started;
                    if (const auto* loss=endgame.tribute(game,elapsed)) {
                        const auto phase=elapsed%EndgameView::tributeDuration();
                        scene+="/"+loss->nation;
                        if (phase<EndgameView::milliseconds(240)) command=campaignBindings["audience_music"][loss->nation.c_str()].at(1).asInt();
                        else if (phase<EndgameView::milliseconds(300)) scene+="/quiet";
                        else {scene+="/victor";command=nation.at(1).asInt();}
                    } else {scene+="/final";command=nation.at(1).asInt();}
                }
            } else if (famePage==FamePage::Table) {scene="hall";command=cues["hall"].asInt();}
            else if (replayPage==ReplayPage::Complete || replayPage==ReplayPage::Quick || (endingGraph && reportPage==ReportPage::Power)) {
                scene="replay"+std::to_string(int(replayPage));command=nation.at(1).asInt();
            } else if (introOpen || (startup.step==Startup::Step::Main && startup.open() && !startup.resume)) {
                scene="title";command=cues["title"].asInt();
            } else if (creatingWorld) {scene="creation";command=cues["creation"].asInt();}
            else if (welcomeOpen) {scene="welcome";command=nation.at(1).asInt();}
            else if (!discoveryId.empty()) {scene="discovery/"+discoveryId;command=nation.at(0).asInt();}
            else if (currentReport && (campaign.open() || sceneEventCity)) {
                scene=currentReport->key+"/"+campaign.title;
                if (currentReport->key=="world.palace_award") {scene="palace";command=nation.at(1).asInt();}
                else if (currentReport->key=="world.occupation") {
                    for (const auto& arg:currentReport->arguments) if (arg.first=="civilization") {
                        const auto& music=campaignBindings["audience_music"][arg.second.c_str()];
                        command=music.isArray() ? music.at(0).asInt() : cues["barbarian_motif"].asInt();
                    }
                } else if (currentReport->key=="world.rival_wonder") {
                    for (const auto& value:currentReport->arguments) if (value.first=="nation")
                        command=campaignBindings["audience_music"][value.second.c_str()].at(0).asInt();
                } else command=campaignBindings["event_sounds"][currentReport->key.c_str()].asInt();
            } else if (game.conquestChoice()) {scene="capture";command=nation.at(0).asInt();}
        }
        if (scene==soundScene) return;
        if (sceneVoice) battleAudio.stop(sceneVoice);
        soundScene=std::move(scene);
        sceneVoice=command ? battleAudio.play(combatAudio["driver"].str,command,int((SDL_GetTicks64()/17)%4)) : 0;
    };
    auto draw = [&]() {
        if (!endingSceneSeen && !startup.open() && famePage==FamePage::Closed && reportPage==ReportPage::Closed && endgame.page==EndgameView::Closed &&
            !replay.active() && !pendingTurnUI && civilWarNotices.empty() && (game.gameOver() || game.awaitingYearLimitChoice())) {
            endingSceneSeen=true;
            if (game.outcome()==GameOutcome::Conquest) endgame.open(EndgameView::ConquestNews);
            else if (game.defeated()) endgame.open(EndgameView::Archaeology);
            else if (const auto& arrival=game.spaceArrival();arrival && arrival->year==game.year()) endgame.open(EndgameView::Arrival,arrival->owner);
            else if (game.awaitingYearLimitChoice() || game.outcome()==GameOutcome::YearLimit) endgame.open(EndgameView::Dynasty);
        }
        if (endgame.page==EndgameView::Closed && fameAttempted && !advertSeen && game.gameOver() && !game.defeated() &&
            !startup.open() && famePage==FamePage::Closed && reportPage==ReportPage::Closed && replayPage==ReplayPage::Closed) {
            advertSeen=true;endgame.open(EndgameView::Advertisement);
        }
        syncSceneMusic();
        if (endgame.page!=EndgameView::Closed && endgame.page!=EndgameView::Nations) {
            const auto elapsed=SDL_GetTicks64()-endgame.started;
            if (endgame.page==EndgameView::Arrival && EndgameView::ticks(elapsed)>=320*8) endgame.open(EndgameView::Colony,endgame.owner);
            if (storyStarted!=endgame.started || storyPage!=endgame.page) {
                storyStarted=endgame.started;storyPage=endgame.page;
                sceneStory.clear();
                if (storyPage==EndgameView::Archaeology || storyPage==EndgameView::Arrival || storyPage==EndgameView::Colony)
                    sceneStory=endingStory();
            }
            if (endgame.page==EndgameView::Archaeology && !sceneStory.empty() && EndgameView::ticks(elapsed)>=300 && EndgameView::archaeologyLine(sceneStory,EndgameView::ticks(elapsed)-300)==sceneStory.size())
                endgame.open(EndgameView::Closed);
            syncSceneMusic();
            if (endgame.page!=EndgameView::Closed) {drawEndgame();return;}
        }
        if (palaceOpen()) {gfx.beginFrame(screenColor(0));drawPalaceAward();captureFrame();gfx.endFrame();return;}
        const auto o=setupOrigin();
        auto finishScene=[&](){captureFrame();gfx.endFrame();};
        if (campaign.filePage!=FilePage::Closed) {
            gfx.beginFrame(screenColor(0));drawFileScreen();finishScene();return;
        }
        const City* scenery=nullptr;
        if (sceneEventCity) {
            const auto town=std::find_if(game.cities().begin(),game.cities().end(),[&](const City& c){return c.id==sceneEventCity;});
            if (town!=game.cities().end()) scenery=&*town;
        } else if (cityOpen && cityTab==3 && selectedCity<game.cities().size()) scenery=&game.cities()[selectedCity];
        if (scenery) {
            const auto* viewArt=nativeAtlas && !visuals.panorama.atlases.empty() ? &art : nullptr;
            gfx.beginFrame(screenColor(0));
            const bool founding=sceneEventCity && constructionMode==-3;
            constexpr auto reveal=EndgameView::milliseconds(60);
            constexpr auto dissolveMs=VgaDissolve::durationMs(10);
            const auto elapsed=options.smoke && sceneEventCity ? uint64_t(founding ? 7000 : reveal+dissolveMs) : SDL_GetTicks64()-processionStart;
            const auto animationFrame=elapsed*60/10000;
            if (!panoramaCanvas || (sceneEventCity && constructionMode>0 && !constructionRevealed && elapsed>=reveal)) {
                const bool hadScenery=bool(panoramaCanvas);
                if (!panoramaCanvas) panoramaCanvas.reset(SDL_CreateTexture(gfx.raw(),SDL_PIXELFORMAT_RGBA8888,SDL_TEXTUREACCESS_TARGET,320,200));
                require(panoramaCanvas!=nullptr && SDL_SetRenderTarget(gfx.raw(),panoramaCanvas.get())==0,SDL_GetError());
                SDL_RenderSetScale(gfx.raw(),1,1);SDL_RenderSetViewport(gfx.raw(),nullptr);
                const bool dissolve=sceneEventCity && constructionMode>0 && hadScenery && elapsed>=reveal && elapsed<reveal+dissolveMs;
                cityDissolve.reset();
                if (dissolve) cityDissolve.before(gfx.raw());
                const auto year=game.year();
                const auto date=locale.text("panel.year",{{"year",std::to_string(year<0 ? -year : year)},{"era",locale.text(year<0 ? "era.bc" : "era.ad")}});
                constructionRevealed=sceneEventCity && constructionMode>0 && elapsed>=reveal;
                drawCityPanorama(gfx,game,*scenery,visuals.panorama,viewArt,date,!sceneEventCity,
                    sceneEventCity && !constructionRevealed ? constructionMode : -1);
                if (dissolve) {
                    if (nativeAtlas && prefs.on[CampaignPreferences::Sound])
                        battleAudio.play(combatAudio["driver"].str,campaignBindings["construction_sound"].asInt());
                    cityDissolve.after(gfx.raw());
                }
                require(SDL_SetRenderTarget(gfx.raw(),nullptr)==0,SDL_GetError());
            }
            SDL_Texture* frame=panoramaCanvas.get();
            if (cityDissolve.active() && elapsed>=reveal && elapsed<reveal+dissolveMs)
                frame=cityDissolve.frame(gfx.raw(),size_t((elapsed-reveal)*64000/dissolveMs));
            if (sceneEventCity) {
                if (!processionCanvas) processionCanvas.reset(SDL_CreateTexture(gfx.raw(),SDL_PIXELFORMAT_RGBA8888,SDL_TEXTUREACCESS_TARGET,320,200));
                require(processionCanvas!=nullptr && SDL_SetRenderTarget(gfx.raw(),processionCanvas.get())==0,SDL_GetError());
                SDL_RenderSetScale(gfx.raw(),1,1);SDL_RenderSetViewport(gfx.raw(),nullptr);
                require(SDL_RenderCopy(gfx.raw(),frame,nullptr,nullptr)==0,SDL_GetError());
                if (founding && animationFrame<40) drawCityFounders(gfx,visuals.panorama,viewArt,campaign.title,int(animationFrame));
                if (constructionMode==-2) drawInvasion(gfx,visuals.panorama,viewArt,game.knows(visuals.panorama.gunpowderTechnology,scenery->owner),
                    game.knows(visuals.panorama.motorTechnology,scenery->owner),int(std::min<uint64_t>(219,animationFrame)));
                if (!constructionMode) drawCityProcession(gfx,visuals.panorama,viewArt,celebrationProcession,
                    game.knows(celebrationProcession ? visuals.panorama.peopleTechnology : visuals.panorama.riotTechnology),int(std::min<uint64_t>(155,animationFrame)));
                if (!founding) {
                    ChoiceMenu note;std::string line=campaign.title;std::replace(line.begin(),line.end(),'^','\n');
                    std::istringstream lines(line);while (std::getline(lines,line)) if (!line.empty()) note.heading.push_back(line);
                    note.layout(80,8,15,-1,false,[&](const auto& t){return textWidth(t,"discovery");});
                    drawChoices(note,-1,"discovery",true,{},true);
                }
                require(SDL_SetRenderTarget(gfx.raw(),nullptr)==0,SDL_GetError());frame=processionCanvas.get();
            }
            const int w=std::min(width,int(int64_t(height)*320/200)),h=w*200/320;
            const SDL_Rect dest{(width-w)/2,(height-h)/2,w,h};
            require(SDL_RenderCopy(gfx.raw(),frame,nullptr,&dest)==0,SDL_GetError());
            finishScene();return;
        }
        if (introOpen) {
            gfx.beginFrame(screenColor(0));
            const auto& intro=campaignBindings["intro"];
            loadSetupArt("main");
            const uint64_t ticks=options.smoke ? options.presentationTick : dosTimerTicks(SDL_GetTicks64()-introStart);
            const int position=int(std::min<uint64_t>(639,ticks*4/21));
            const int scroll=position%320;const auto& pages=intro["panorama"];
            auto strip=[&](int page,int left,int w,int dest) {
                if (w<=0) return;
                illustration(pages.at(size_t(page)).asString(),intro["logo"].str, {left,0,w,176},{o.x+dest,o.y+12,w,176},
                    page ? "discovery_icon" : "campaign_picture","",nullptr,-1,&intro["cycles"],ticks);
            };
            if (position<320) strip(0,0,scroll,320-scroll);
            else {strip(0,scroll,320-scroll,0);strip(1,0,scroll,320-scroll);}
            int credit=-1;
            for (const auto& cue:intro["credit_cues"].array) {
                if (cue.at(0).asInt()>position) break;
                credit=cue.at(1).asInt();
            }
            if (credit>=0 && size_t(credit)<credits.size()) {
                const auto& text=credits[size_t(credit)];const int left=o.x+160-textWidth(text,"credit")/2;
                for (const auto& [y,ink]:{std::pair{84,252},std::pair{82,248},std::pair{83,250}})
                    label(gfx,left,o.y+y,text,sceneColor("main",ink),100,"credit");
            }
            if (ticks>=3463) {
                const int w=int(std::min<uint64_t>(320,(ticks-3463+1)*4));
                if (w) illustration(intro["logo"].str,"",{0,64,w,80},{o.x,o.y+64,w,80},"ending_detail","",nullptr,0,&intro["cycles"],ticks);
                if (ticks>=4043) introOpen=false;
            }
            finishScene();return;
        }
        if (creatingWorld) {
            gfx.beginFrame(screenColor(0));
            if (const auto* caption=story.at(SDL_GetTicks64()-storyTick)) {
                const auto file=campaignBindings["creation"].at(caption->page).asString();
                illustration(file,{}, {0,0,320,200},{o.x,o.y,320,200},"campaign_picture",{},caption);
                label(gfx,o.x+(320-textWidth(caption->text,"setup"))/2,o.y+160,caption->text,screenColor(11),100,"setup");
            }
            finishScene();return;
        }
        if (welcomeOpen) {
            loadSetupArt("difficulty");
            gfx.beginFrame(screenColor(0));gfx.fillRectScreen(o.x,o.y,320,200,sceneColor("difficulty",15));
            drawPageBorder(o,game.openingBorder());
            setupImage("difficulty",setupPortraits[size_t(game.difficulty())],{o.x+134,o.y+20,53,47});
            const auto& civ=rules.civilizations[size_t(rules.civilization(game.civilization()))];
            const auto tribe=dataName("civilization."+civ.id,civ.name);
            ChoiceMenu menu;
            auto body=locale.text("story.INIT");
            if (body=="story.INIT") body=welcomeTemplate;
            auto replace=[&](const std::string& key,const std::string& value) {
                size_t pos=0;while ((pos=body.find(key,pos))!=std::string::npos) {body.replace(pos,key.size(),value);pos+=value.size();}
            };
            replace("$RPLC1",game.leader());replace("$US",tribe);
            std::istringstream lines(body);std::string line;
            while (std::getline(lines,line,'^')) {
                if (!line.empty() && line.front()==' ') line.erase(0,1);
                if (!line.empty()) menu.heading.push_back(line);
            }
            if (menu.heading.empty()) menu.heading={locale.text("setup.welcome",{{"leader",game.leader()},{"tribe",tribe}}),locale.text("setup.knowledge")};
            std::string advances;int count=0;
            for (const int i:rules.research.offerOrder) if (i>=0 && game.knows(rules.technologies[size_t(i)].id)) {
                const auto& t=rules.technologies[size_t(i)];advances+=dataName("technology."+t.id,t.name)+", ";
                if (++count==2) {menu.heading.push_back(advances);advances.clear();}
            }
            menu.heading.push_back(advances+locale.text("setup.roads"));
            for (size_t i=0;i<menu.heading.size();++i)
                label(gfx,o.x+88,o.y+81+int(i)*8,menu.heading[i],sceneColor("difficulty",0),100,"body");
            finishScene();return;
        }
        if (!discoveryId.empty()) {
            gfx.beginFrame(screenColor(0));
            const auto& t=rules.technologies.at(size_t(rules.technology(discoveryId)));
            const bool full=!t.repeatable && prefs.on[CampaignPreferences::Animations];
            const auto background=campaignBindings["discovery"].at(modernDiscovery ? 1 : 0).asString();
            const auto& icon=campaignBindings["pictures"].at(0)[discoveryId.c_str()];
            const auto palette=background.substr(0,background.find_last_of('.'))+".PAL";
            if (full) {
                illustration(background,icon.at(1).asString(),{0,0,320,200},{o.x,o.y,320,200},"campaign_picture",palette);
                if (icon.size()==6) {
                    const int x=icon.at(2).asInt(),y=icon.at(3).asInt();
                    const int w=std::min(icon.at(4).asInt(),319-x),h=std::min(icon.at(5).asInt(),199-y);
                    if (w>0 && h>0) illustration(icon.at(0).asString(),icon.at(1).asString(),{x,y,w,h},
                        {o.x+174-w/2,o.y+(modernDiscovery ? 87 : 96)-h/2,w,h},"discovery_icon",palette);
                }
            }
            const auto face=modernDiscovery || !full ? "body" : "discovery";
            ChoiceMenu menu;
            std::string adjective=dataName("adjective."+game.civilization(),game.civilization());
            if (!game.tribeName().empty()) {
                adjective=game.tribeName();if (adjective.back()=='s') adjective.pop_back();
                while (nameCharacters(adjective)>10) scrp::Utf8::popBack(adjective);
            }
            auto tech=dataName("technology."+t.id,t.name);
            if (t.repeatable) tech=locale.text("science.future",{{"number",std::to_string(game.futureTechnologies())}});
            menu.heading={locale.text(modernScholars ? "science.discover_modern" : "science.discover_wise",{{"tribe",adjective}}),
                locale.text("science.discover_secret"),locale.text("science.discover_of",{{"technology",tech}})};
            menu.layout(full ? 96 : 80,full ? (modernDiscovery ? 25 : 1) : 80,modernDiscovery ? 8 : 10,0,false,
                [&](const auto& text){return textWidth(text,face);});
            drawChoices(menu,-1,face,!full);finishScene();return;
        }
        const uint64_t now=SDL_GetTicks64();
        if (game.audience().owner<0) {
            meetingArt.close();
            if (soundingOwner>=0) {if (audienceVoice) battleAudio.stop(audienceVoice);soundingOwner=-1;soundingCue.clear();}
        }
        replay.advance(now);
        if (const auto* action=replay.current();action && replay.index()!=replayShown) {
            replayShown=replay.index();
            if (nativeAtlas && prefs.on[CampaignPreferences::Sound] && action->battleCue>=0 &&
                size_t(action->battleCue)<combatAudio["commands"].size())
                battleAudio.play(combatAudio["driver"].asString(),combatAudio["commands"].at(size_t(action->battleCue)).asInt());
            if (!view.contains(action->x,action->y)) view.center(action->x,action->y);
            if (!action->event.key.empty()) message=locale.text(action->event.key,translatedArguments(action->event.arguments));
        }
        if (!replay.active() && pendingTurnUI) {
            pendingTurnUI=false;choose(false);finishTurnUI();
        }
        const auto& mapUnits=replay.active() ? replay.units() : game.units();
        const auto& mapCities=replay.active() ? replay.cities() : game.cities();
        auto mapCityAt=[&](int x,int y){return replay.active() ? replay.cityAt(x,y) : game.cityAt(x,y);};
        const auto replayMotion=replay.motion();const auto& paintMotion=replay.active() ? replayMotion : motion;
        if (motion.unit && !motion.active(now)) {
            motion={}; choose(false);
            if (const auto* unit=game.unit(selected)) {
                focusX=unit->x;focusY=unit->y;
                if (!view.contains(unit->x,unit->y)) center();
            }
            blinkStart=now;
        }
        gfx.beginFrame(screenColor(0));
        if (!fameAttempted && !startup.open() && famePage==FamePage::Closed && reportPage==ReportPage::Closed &&
            !motion.active(now) && !replay.active() && !pendingTurnUI && civilWarNotices.empty() &&
            (game.gameOver() || game.awaitingYearLimitChoice())) {
            fameAttempted=true;
            if (!game.continuedAfterYearLimit()) {fameResult=campaignFame(game);showFame(false);}
            if (!game.continuedAfterYearLimit() && !game.defeated()) {
                endingGraph=rules.powerStandings.enabled && rules.generation.native;
                if (endingGraph) openReport(ReportPage::Power);
                else {
                    if (rules.civilizationScore.enabled) openReport(ReportPage::Score);
                    if (game.outcome()!=GameOutcome::Retired) openReplay();
                }
            }
        }
        if (historicalMap) {
            drawReplay(now);
            captureFrame();
            gfx.endFrame();return;
        }
        if (reportPage!=ReportPage::Closed && replayPage==ReplayPage::Closed) {
            if (!reportCanvas) reportCanvas.reset(gfx.createTargetTexture(320,200));
            require(bool(reportCanvas),SDL_GetError());
            if (reportPage!=paintedReport) {
                gfx.beginTargetDraw(reportCanvas.get());
                const auto reportFace=[&](int x,int y,const std::string& role){governmentFace(x,y,role,true);};
                paintCampaignReport(reportPage,game,replayStyle,locale,gfx,nativeAtlas ? &art : nullptr,visuals,reportFace,campaignBindings["information_reports"],reportSheet,dossierOwner);
                gfx.endTargetDraw();paintedReport=reportPage;
            }
            const int w=std::min(width,height*320/200),h=w*200/320;
            SDL_Rect dest{(width-w)/2,(height-h)/2,w,h};
            require(SDL_RenderCopy(display.window.renderer(),reportCanvas.get(),nullptr,&dest)==0,SDL_GetError());
            captureFrame();
            gfx.endFrame();return;
        }
        if (famePage!=FamePage::Closed && replayPage==ReplayPage::Closed) {
            if (!reportCanvas) reportCanvas.reset(gfx.createTargetTexture(320,200));
            require(bool(reportCanvas),SDL_GetError());gfx.beginTargetDraw(reportCanvas.get());drawFame();gfx.endTargetDraw();
            paintedReport=ReportPage::Closed;
            const int w=std::min(width,height*320/200),h=w*200/320;SDL_Rect rect{(width-w)/2,(height-h)/2,w,h};
            require(SDL_RenderCopy(display.window.renderer(),reportCanvas.get(),nullptr,&rect)==0,SDL_GetError());
            captureFrame();
            gfx.endFrame();return;
        }
        if (startup.open()) {
            drawStartup();
            if (campaign.open()) drawCampaign();
            captureFrame();
            gfx.endFrame();return;
        }
        gfx.fillRectScreen(0,0,width,top,screenColor(0));
        static const char* menuKeys[] = {"menu.game", "menu.orders", "menu.advisors", "menu.world", "menu.civilopedia"};
        const auto& menuPositions=campaignBindings["map_menu_x"];
        int menuX=8;
        for (size_t i=0;i<std::size(menuKeys);++i) {
            const auto* key=menuKeys[i];
            if (menuPositions.size()==std::size(menuKeys)) menuX=std::max(menuX,menuPositions.at(i).asInt());
            const auto text=locale.text(key);
            label(gfx,menuX,1,text,screenColor(7),(width-menuX)/4,"menu");
            size_t first=0;uint32_t code=0;
            if (scrp::Utf8::next(text,first,code)) label(gfx,menuX,1,text.substr(0,first),screenColor(15),(width-menuX)/4,"menu");
            const int span=std::max((nativeAtlas ? art.textWidth(text,"menu") : int(text.size())*4)+4,
                i+1<menuPositions.size() ? menuPositions.at(i+1).asInt()-menuX : 0);
            if (std::string_view(key)=="menu.world") worldButton={menuX-4,0,span,top};
            if (std::string_view(key)=="menu.advisors") advisorButton={menuX-4,0,span,top};
            if (std::string_view(key)=="menu.civilopedia") pediaButton={menuX-4,0,span,top};
            if (std::string_view(key)=="menu.orders") ordersButton={menuX-4,0,span,top};
            menuX+=span;
        }
        view.trackingMinimap=game.campaignTurns();view.latitudeKnown=game.knows(campaignBindings["latitude_advance"].str);
        gfx.fillRectScreen(0,top,sidebar,miniHeight,screenColor(0));
        for (int my = 0; my < miniHeight; ++my) for (int mx = 0; mx < sidebar; ++mx) {
            const auto [wx,wy]=view.miniWorld(mx,top+my);
            const auto* tile=game.tile(wx,wy);
            if (tile && (tile->explored || showMap)) {
                const auto& t=rules.terrains[size_t(tile->terrain)];
                const auto& pen=showMap ? campaignBindings["minimap_pens"][t.id.c_str()] : campaignBindings["minimap_pens"][t.land ? "seen_land" : "seen_water"];
                const SDL_Color color=pen.isNull() ? SDL_Color{Uint8(t.color[0]),Uint8(t.color[1]),Uint8(t.color[2]),255} : screenColor(pen.asInt());
                gfx.fillRectScreen(mx,top+my,1,1,color);
            }
        }
        for (const auto& town:mapCities) if (cityKnownOnMap(town,game.tile(town.x,town.y),showMap)) {
            const auto [px,py]=view.miniPixel(town.x,town.y);
            const auto* p=game.participant(town.owner);
            const auto color=visuals.civilizationColors.find(p ? p->civilization : "barbarians");
            if (py>=top && py<top+miniHeight) gfx.fillRectScreen(px,py,1,1,screenColor(color==visuals.civilizationColors.end() ? 12 : color->second[0]));
        }
        // A wrapped view can appear as two rectangles at the minimap seam.
        const int miniY=view.miniPixel(cameraX,cameraY).second-top;
        const int miniH = std::max(1, int(int64_t(std::min(rows, rules.height)) * miniHeight / rules.height));
        int remaining = std::min(cols, rules.width), start = game.wrap(int64_t(cameraX)-view.miniOriginX());
        while (remaining > 0) {
            const int span = std::min(remaining, rules.width - start);
            const int miniX = int(int64_t(start) * sidebar / rules.width);
            const int miniRight = int(int64_t(start + span) * sidebar / rules.width);
            gfx.drawRectScreen(miniX, top + miniY, std::max(1, miniRight - miniX), miniH, {255,255,255,255});
            remaining -= span; start = 0;
        }
        const int info=top+miniHeight;
        gfx.drawLineScreen(0,top,sidebar-1,top,screenColor(8));
        gfx.drawLineScreen(sidebar-1,top,sidebar-1,info-1,screenColor(8));
        gfx.drawLineScreen(0,top+1,0,info-1,screenColor(15));
        gfx.drawLineScreen(0,info-1,sidebar-2,info-1,screenColor(15));
        nativeDialog({0,info,sidebar,39});nativeDialog({0,info+39,sidebar,height-bottom-info-39});
        const auto ink=screenColor(0);
        const int limit=sidebar/4-1;
        gfx.fillRectScreen(3,info+2,sidebar-6,11,screenColor(11));
        if (game.peaceTurns()>1) gfx.fillRectScreen(3,info+2,int(std::min<uint64_t>(game.peaceTurns(),30))*2,2,screenColor(15));
        gfx.drawLineScreen(3,info+13,sidebar-4,info+13,screenColor(2));
        if (nativeAtlas && std::any_of(game.cities().begin(),game.cities().end(),[](const City& c){return !c.owner;})) {
            const auto& atlas=campaignBindings["palace_skyline"];
            const int w=atlas["width"].asInt(),h=atlas["height"].asInt();
            for (int section=1;section<=7;++section) if (auto sprite=game.palaceSprite(section))
                art.drawNative(gfx,{atlas["atlas"].str,{atlas["x"].asInt()+sprite->second*w,atlas["y"].asInt()+sprite->first*atlas["style_stride"].asInt(),w,h},
                    {0,0,w,h}},8+section*w,info-1);
        }
        const auto population=game.population();
        if (population.citizens) label(gfx,2,info+15,populationText(population.inhabitants.value_or(population.citizens)),ink,limit);
        label(gfx,2,info+23,locale.text("panel.year",{{"year",std::to_string(game.year()<0 ? -game.year() : game.year())},
            {"era",locale.text(game.year()<0 ? "era.bc" : "era.ad")}}),ink,limit);
        if (nativeAtlas) {
            const auto& lamp=campaignBindings["research_lamp"];const int side=lamp["size"].asInt();
            const SpriteLayer layer{lamp["atlas"].str,{lamp["x"].asInt()+game.researchLamp()*side,lamp["y"].asInt(),side,side},{0,0,side,side}};
            art.drawNative(gfx,layer,48,info+22);
            if (game.climatePressure()) {
                auto heat=layer;heat.source.x=lamp["x"].asInt()+std::min(3,game.climatePressure()/4)*side;
                heat.source.y+=side;art.drawNative(gfx,heat,56,info+22);
            }
        }
        const auto rates=game.tradeRates();
        label(gfx,2,info+31,locale.text("panel.finance",{{"gold",std::to_string(game.money())},{"luxury",std::to_string(rates[0])},
            {"tax",std::to_string(rates[1])},{"science",std::to_string(rates[2])}}),ink,limit);
        if (!game.gameOver() && !game.turnPending() && game.audience().owner<0) {
            if (!game.hasReadyUnit() && !motion.active(now)) {
                if (selectionVisible(now-blinkStart,blinkMs,!options.smoke)) label(gfx,4,info+66,locale.text("panel.end_of_turn"),ink,limit);
                label(gfx,4,info+78,locale.text("panel.press_enter"),ink,limit);
                label(gfx,4,info+86,locale.text("panel.to_continue"),ink,limit);
            } else if (const auto* unit=game.unit(selected)) {
                int line=info+41;
                auto writeLine=[&](const std::string& t){label(gfx,4,line,t,ink,limit);line+=8;};
                writeLine(game.tribeName().empty() ? dataName("civilization_adjective."+game.civilization(),game.civilization()) : game.tribeName());
                const auto& spec=rules.units[size_t(unit->type)];
                writeLine(dataName("unit."+spec.id,spec.name));
                if (unit->veteran) writeLine(locale.text("panel.veteran"));
                auto moves=std::to_string(unit->moves/3);
                if (unit->moves%3) moves+="."+std::to_string(unit->moves%3);
                if (spec.fuel) moves+="("+std::to_string(int64_t(unit->moves/3)+int64_t(unit->fuel)*spec.movement/3)+")";
                writeLine(locale.text("panel.movement",{{"moves",moves}}));
                const auto home=std::find_if(mapCities.begin(),mapCities.end(),[&](const City& c){return c.id==unit->home;});
                writeLine(home!=mapCities.end() ? home->name : locale.text("panel.no_home"));
                const auto& cell=*game.tile(unit->x,unit->y);const auto& terrain=rules.terrains[size_t(cell.terrain)];
                writeLine("("+dataName("terrain."+terrain.id,terrain.name)+")");
                for (const char* feature:{cell.railroad ? "work.railroad" : cell.road ? "work.road" : "",
                    cell.irrigation ? "panel.irrigation" : cell.mine ? "panel.mining" : "",cell.pollution ? "panel.pollution" : ""})
                    if (*feature) writeLine("("+locale.text(feature)+")");
            }
        }
        const auto foreignSprites=game.foreignMapUnits(mapUnits,mapCities,0,showMap);
        std::map<std::pair<int,int>,size_t> occupied;
        std::map<std::pair<int,int>,EntityId> topUnits;
        std::set<std::pair<int,int>> sleeping;
        for (const auto& unit:mapUnits) {
            if (unit.transport) continue;
            const auto cell=std::make_pair(unit.x,unit.y);
            ++occupied[cell];
            if (unit.owner && !foreignSprites.count(unit.id) && !(replay.active() && replay.participant(unit.id))) continue;
            if (!topUnits.count(cell) || unit.id==selected) {
                topUnits[cell]=unit.id;
                if (unit.activity==Activity::Sentry) sleeping.insert(cell);else sleeping.erase(cell);
            }
        }
        SpriteLayer disorder=visuals.unhappyCitizens.front();
        disorder.destination={5,2,disorder.source.w,disorder.source.h};
        for (int row = 0; row < rows; ++row) for (int col = 0; col < cols; ++col) {
            const int wx = game.wrap(int64_t(cameraX) + col), wy = cameraY + row;
            const auto* tile = game.tile(wx, wy);
            if (!tile || (!tile->explored && !showMap)) continue;
            const int x = sidebar + col * tileSize, y = top + row * tileSize;
            const SDL_Color tint = game.campaignTurns() || tile->visible || showMap ? SDL_Color{255, 255, 255, 255} : SDL_Color{Uint8(visuals.unexploredTint[0]), Uint8(visuals.unexploredTint[1]), Uint8(visuals.unexploredTint[2]), 255};
            art.sentryGround(!bareTerrain && sleeping.count({wx,wy}) && !mapCityAt(wx,wy));
            drawTerrain(wx,wy,x,y,tileSize,tint);
            art.sentryGround(false);
            if (const auto* city = mapCityAt(wx, wy); !bareTerrain && city && cityKnownOnMap(*city,tile,showMap)) {
                const auto size=city->owner && !showMap ? city->lastSeenPopulation.value_or(city->population) : city->population;
                const auto* participant=game.participant(city->owner);
                if (nativeAtlas) require(art.drawCity(gfx, visuals.city, size, city->walls, occupied.count({wx,wy})!=0, x, y, tileSize,
                    participant ? participant->civilization : city->owner==game.barbarianOwner() ? "barbarians" : game.civilization(),false,city->disorderTurns ? &disorder : nullptr), SDL_GetError());
                else gfx.fillRectScreen(x + 3, y + 3, std::max(1, tileSize - 6), std::max(1, tileSize - 6), {225, 220, 153, 255});
                if (!nativeAtlas) label(gfx, x, y + tileSize - 5, std::to_string(size), {255, 255, 255, 255});
            }
        }
        // Draw moving sprites after all terrain, clipped to the world panel.
        const SDL_Rect mapClip{sidebar,top,cols*tileSize,rows*tileSize};
        SDL_RenderSetClipRect(gfx.raw(),&mapClip);
        const auto* active=game.unit(selected);
        for (const auto& unit:mapUnits) {
            if (bareTerrain || unit.transport || topUnits[{unit.x,unit.y}]!=unit.id) continue;
            if (unit.owner && !foreignSprites.count(unit.id) && !(replay.active() && replay.participant(unit.id))) continue;
            if (mapCityAt(unit.x,unit.y) && (unit.id!=selected || unit.activity!=Activity::Active)) continue;
            if (active && active->x==unit.x && active->y==unit.y && active->activity==Activity::Active && unit.id!=selected) continue;
            const bool moving=paintMotion.unit==unit.id && paintMotion.active(now);
            if (replay.battleTick(now)>=0 && replay.battleTick(now)<22 && replay.current()->actor==unit.id) continue;
            if (unit.id==selected && !selectionVisible(now-blinkStart,blinkMs,
                !moving && !options.smoke && !naming && !cityOpen && !unitPickerOpen && !memorialOpen && !populationOpen && unit.activity==Activity::Active && unit.moves>0)) continue;
            const auto offset=moving ? paintMotion.offset(now,tileSize) : scrp::Vec2{};
            int64_t col=view.wrap(int64_t(unit.x)-cameraX);
            // Choose the adjacent wrapped copy when the destination crosses the left edge.
            if (moving && rules.wrapX && paintMotion.dx<0 && col==rules.width-1) col=-1;
            const int64_t px=int64_t(sidebar)+col*tileSize+int(std::lround(offset.x));
            const int64_t py=int64_t(top)+int64_t(unit.y-cameraY)*tileSize+int(std::lround(offset.y));
            if (px+tileSize<=sidebar || px>=sidebar+cols*tileSize || py+tileSize<=top || py>=top+rows*tileSize) continue;
            const int x=int(px),y=int(py);
            unitIcon(unit,x+(moving ? 1 : 0),y+(moving ? 1 : 0),tileSize,true,!moving && occupied.at({unit.x,unit.y})>1);
        }
        if ((pickingGoTo || keyboardMap) && view.contains(focusX,focusY))
            gfx.drawRectScreen(sidebar+view.wrap(int64_t(focusX)-cameraX)*tileSize,top+(focusY-cameraY)*tileSize,
                               tileSize,tileSize,{255,255,0,255});
        SDL_RenderSetClipRect(gfx.raw(),nullptr);
        SDL_RenderSetClipRect(gfx.raw(),&mapClip);
        for (const auto& city : mapCities) {
            if (bareTerrain || !cityKnownOnMap(city,game.tile(city.x,city.y),showMap)) continue;
            int64_t col = int64_t(city.x) - cameraX;
            if (rules.wrapX) col = (col % rules.width + rules.width) % rules.width;
            const int row = city.y - cameraY;
            if (col >= 0 && col < cols && row >= 0 && row < rows - 1) {
                const int textWidth=nativeAtlas ? art.textWidth(city.name,"small") : scrp::MicroFont::textWidth(upper(city.name).c_str());
                label(gfx,sidebar+int(col)*tileSize+tileSize/2-textWidth/2,top+(row+1)*tileSize,city.name,{12,227,235,255},(textWidth+3)/4,"small");
            }
        }
        const int blast=replay.blastFrame(now);
        if (blast>=0) {
            const auto& target=*replay.current();
            const int x=std::clamp(sidebar+int(view.wrap(int64_t(target.x)-cameraX))*tileSize-14,sidebar,std::max(sidebar,width-44));
            const int y=std::clamp(top+(target.y-cameraY)*tileSize-14,top,std::max(top,height-bottom-44));
            if (nativeAtlas && !visuals.nuclearFrames.empty()) require(art.drawNative(gfx,visuals.nuclearFrames[size_t(blast)],x,y),SDL_GetError());
            else gfx.drawRectScreen(x,y,44,44,{255,220,72,255});
        }
        const int fightTick=replay.battleTick(now);
        if (fightTick>=0) {
            const auto& action=*replay.current();
            const auto attacker=std::find_if(action.before.begin(),action.before.end(),[&](const Unit& u){return u.id==action.actor;});
            if (attacker!=action.before.end()) {
                const auto col=view.wrap(int64_t(attacker->x)-cameraX);
                const int row=attacker->y-cameraY;
                const int offset=WorldReplay::battleOffset(fightTick,action.attackerWon);
                const int x=sidebar+int(col)*tileSize+action.dx*offset*tileSize/16;
                const int y=top+row*tileSize+action.dy*offset*tileSize/16;
                if (fightTick<22) unitIcon(*attacker,x,y,tileSize);
                else if (nativeAtlas && !visuals.combatFrames.empty())
                    require(art.draw(gfx,visuals.combatFrames.at(size_t(WorldReplay::explosionFrame(fightTick))),x,y,tileSize),SDL_GetError());
                else gfx.drawRectScreen(x+2,y+2,tileSize-4,tileSize-4,{255,208,64,255});
            }
        }
        SDL_RenderSetClipRect(gfx.raw(),nullptr);
        gfx.fillRectScreen(0, height - bottom, width, bottom, {165, 164, 148, 255});
        label(gfx, 4, height - bottom + 5, message, {20, 20, 20, 255}, (width - 8) / 4);
        if (cityOpen && selectedCity<game.cities().size()) {
            const auto& city=game.cities()[selectedCity];const auto& ui=cityScreen;CityOutput output;bool economyValid=true;
            try {output=game.inspectCityOutput(city.id);} catch (const std::exception&) {economyValid=false;output=game.cityOutput(city.id,false);}
            auto color=[&](const std::string& role,SDL_Color fallback) {return nativeAtlas ? art.paletteColor(visuals.cityColors.at(role)) : fallback;};
            const auto blue=color("background",{121,142,255,255}),white=color("text",{235,235,235,255}),ink=color("border",{48,77,178,255}),edge=color("edge",{138,138,142,255});
            gfx.fillRectScreen(0,0,width,height,{0,0,0,255});
            auto cityPattern=[&](const Rect& area) {
                if (!nativeAtlas || visuals.cityPattern.atlas.empty()) return;
                const auto& pattern=visuals.cityPattern;
                for (int y=0;y<area.h;y+=pattern.source.h) for (int x=0;x<area.w;x+=pattern.source.w) {
                    auto part=pattern;part.source.w=std::min(part.source.w,area.w-x);part.source.h=std::min(part.source.h,area.h-y);
                    require(art.drawNative(gfx,part,area.x+x,area.y+y),SDL_GetError());
                }
            };
            for (const auto& r:{ui.population,ui.resources,ui.supported,ui.buildings,ui.info,ui.mapFrame}) cityPattern(r);
            gfx.fillRectScreen(ui.food.x+1,ui.food.y+1,ui.food.w-2,ui.food.h-2,ink);
            gfx.fillRectScreen(ui.production.x,ui.production.y,ui.production.w,ui.production.h,{0,0,0,255});
            gfx.fillRectScreen(ui.resources.x,ui.resources.y,ui.resources.w-1,9,ink);
            auto frame=[&](const Rect& r) {gfx.drawRectScreen(r.x,r.y,r.w,r.h,ink);};
            for (const auto& r:{ui.population,ui.resources,ui.supported,ui.buildings,ui.food,ui.info}) frame(r);
            frame(ui.mapFrame);
            auto text=[&](int x,int y,const std::string& value,int pixels,SDL_Color color=SDL_Color{235,235,235,255}) {
                if (nativeAtlas) require(art.drawText(gfx,x,y,value,color,pixels,"small"),SDL_GetError());
                else debugLabel(gfx,x,y,value,color,std::max(1,pixels/4));
            };
            auto cityLabel=[&](std::string value,int pixels) {
                return dosCaption(std::move(value),pixels,nativeAtlas ? &art : nullptr,"small");
            };
            auto button=[&](const Rect& r,const std::string& value,bool active=false,bool enabled=true,bool attention=false) {
                gfx.fillRectScreen(r.x,r.y,r.w,r.h,attention ? color("attention",{255,255,85,255}) : active ? white : blue);
                gfx.drawLineScreen(r.x,r.y,r.x+r.w-1,r.y,edge);gfx.drawLineScreen(r.x,r.y,r.x,r.y+r.h-1,edge);
                gfx.drawLineScreen(r.x+1,r.y+r.h-1,r.x+r.w-1,r.y+r.h-1,ink);gfx.drawLineScreen(r.x+r.w-1,r.y,r.x+r.w-1,r.y+r.h-1,ink);
                const int span=nativeAtlas ? art.textWidth(value,"small") : int(value.size())*4;
                text(r.x+(r.w-1)/2+1-span/2,r.y+2,value,r.w-2,ink);
                (void)enabled;
            };
            auto resource=[&](const std::string& id,int x,int y,SDL_Color tint=SDL_Color{255,255,255,255}) {
                const auto icon=visuals.cityResources.find(id);
                if (nativeAtlas && icon!=visuals.cityResources.end()) require(art.drawNative(gfx,icon->second,x,y,tint),SDL_GetError());
                else gfx.drawRectScreen(x,y,6,6,tint);
            };
            const auto inhabitants=cityInhabitants(city.population,rules.economy.populationPerStep);
            const auto population=inhabitants ? populationText(*inhabitants) : locale.text("city.screen.points",{{"size",std::to_string(city.population)}});
            const auto title=locale.text("city.screen.title",{{"city",city.name},{"population",population}});
            const int titleWidth=nativeAtlas ? art.textWidth(title,"small") : int(title.size())*4;
            text(std::max(2,ui.population.x+(ui.population.w-3)/2-titleWidth/2),2,title,ui.population.w-4,white);
            cityPattern({8,8,ui.population.w-7,13});
            roster.clamp(city.population);
            if (roster.first) text(1,12,"<",5);
            if (city.population-roster.first>roster.slots) text(ui.population.w-7,12,">",5);
            for (unsigned slot=0;slot<roster.visible(city.population);++slot) {
                const uint64_t index=roster.first+slot;
                const auto content=output.worked.size()-output.happy-output.unhappy;
                const auto r=ui.citizen(slot,city.population,index,output.happy,content,output.worked.size());
                const bool worker=index<output.worked.size();auto role=Specialist::Entertainer;
                if (!worker) role=city.specialistAt(index-output.worked.size(),game.rules().economy);
                if (nativeAtlas) {
                    auto figure=worker ? (index<output.happy ? visuals.happyCitizens[size_t(index%2)] :
                        index>=output.happy+content ? visuals.unhappyCitizens[size_t((index-output.happy-content)%2)] : visuals.citizens[size_t((index-output.happy)%2)]) : visuals.specialists[size_t(role)];
                    figure.source.h=std::min(13,figure.source.h);figure.destination.h=figure.source.h;
                    require(art.draw(gfx,figure,r.x,r.y,16),SDL_GetError());
                }
                else text(r.x,r.y+4,worker ? "W" : role==Specialist::Entertainer ? "E" : role==Specialist::Taxman ? "T" : "S",8);
            }
            text(8,25,locale.text("city.screen.resources"),ui.resources.w-8,white);
            if (economyValid) {
                auto yieldRow=[&](const std::string& id,uint64_t total,uint64_t used,int y) {
                    const int span=ui.resources.w-8;const uint64_t bounded=std::min<uint64_t>(total,uint64_t(span-6));
                    const auto spacingCount=id=="food" ? std::max(total,used) : total;
                    const int pitchWidth=ui.resources.w-7;
                    const int step=spacingCount>=uint64_t(pitchWidth) ? 1 : std::clamp(pitchWidth/int(spacingCount+1),1,8);
                    for (uint64_t i=0;i<bounded;++i) {
                        const int x=4+int(i)*step+(used && i>=used ? (id=="trade" ? 2 : 4) : 0);
                        if (x+7>ui.resources.x+ui.resources.w-1) break;
                        resource(id,x,y);
                    }
                };
                yieldRow("food",output.food,output.consumption,33);yieldRow("shields",output.grossShields,output.support,41);
                yieldRow("trade",output.trade,output.trade-std::min(output.trade,output.corruption),49);
                const std::pair<std::string,uint64_t> allocations[]={{"luxury",output.luxuries},{"tax",output.taxes},{"science",output.science}};
                const long double count=static_cast<long double>(output.luxuries)+output.taxes+output.science+output.corruption+2;
                const int step=std::clamp(int((ui.resources.w-11)*2/count),1,16);
                int allocationX=8;for (const auto& allocation:allocations) {
                    for (uint64_t i=0;i<allocation.second && allocationX/2+7<ui.resources.x+ui.resources.w-1;++i,allocationX+=step) resource(allocation.first,allocationX/2,57);
                    if (allocation.second) allocationX+=4;
                }
            } else text(3,36,locale.text("city.economy_range"),ui.resources.w-6);
            const auto localUnits=cityRoster(city,false);
            const auto& government=rules.governments[size_t(rules.government(game.government(city.owner)))];
            auto effect=[&](const char* name) {const auto it=government.effects.find(name);return it==government.effects.end() ? 0 : it->second;};
            const auto free=effect("free_support_population") ? city.population : uint64_t(effect("free_support"));
            int supportX=8,supportY=69;uint64_t maintained=0;
            for (const auto* u:localUnits) if (u->home==city.id) {
                const auto& spec=rules.units[size_t(u->type)];
                if (spec.militarySupport && ++maintained>free) resource("shields",supportX+8,supportY+12);
                if (spec.foodSupport) {
                    for (int i=0;i<std::min(4,effect("settler_food"));++i) resource("food",supportX+i*2,supportY+12);
                } else if (spec.militarySupport && (spec.domain==Domain::Air || u->x!=city.x || u->y!=city.y)) {
                    const int unhappy=effect("war_unhappiness")-game.cityEffect(city,"war_unhappiness_reduction");
                    for (int i=0;i<std::min(4,unhappy);++i) resource("unhappy",supportX+i*2,supportY+12);
                }
                auto preview=*u;preview.activity=Activity::Active;unitIcon(preview,supportX-1,supportY-1,16);
                supportX+=16;
                if (supportX>=ui.supported.x+ui.supported.w-13) {
                    supportX=8;supportY+=16;if (supportY>ui.supported.y+ui.supported.h-20) supportY-=24;
                }
            }
            for (int row=0;row<cityMap.rows();++row) for (int column=0;column<cityMap.columns();++column) {
                const auto offset=cityMap.offset(column,row);const bool centerTile=!offset.first && !offset.second;
                if (!centerTile && std::find(rules.economy.radius.begin(),rules.economy.radius.end(),offset)==rules.economy.radius.end()) continue;
                const int wx=game.wrap(int64_t(city.x)+offset.first);const int64_t mapY=int64_t(city.y)+offset.second;
                if (mapY<0 || mapY>=rules.height) continue;
                const int wy=int(mapY),x=ui.map.x+column*16,y=ui.map.y+row*16;const auto* tile=game.tile(wx,wy);if (!tile) continue;
                if (!game.exploredBy(city.owner,wx,wy) && !showMap) continue;
                drawTerrain(wx,wy,x,y,16,{255,255,255,255});
                if (nativeAtlas && !showMap) {
                    constexpr int dx[]={0,1,0,-1},dy[]={-1,0,1,0};
                    for (size_t edge=0;edge<visuals.fogEdges.size();++edge)
                        if (!game.exploredBy(city.owner,game.wrap(int64_t(wx)+dx[edge]),wy+dy[edge]))
                            require(art.draw(gfx,visuals.fogEdges[edge],x,y,16),SDL_GetError());
                }
                if (const auto* town=game.cityAt(wx,wy);town && nativeAtlas && (town->owner==city.owner || town->lastSeenPopulation.value_or(0) || showMap)) {
                    const auto* nation=game.participant(town->owner);
                    const auto size=town->owner==city.owner || showMap ? town->population : *town->lastSeenPopulation;
                    require(art.drawCity(gfx,visuals.city,size,town->walls,!cityRoster(*town,true).empty(),x,y,16,nation ? nation->civilization : std::string{},true),SDL_GetError());
                }
                const bool worked=centerTile || std::find(output.worked.begin(),output.worked.end(),std::make_pair(wx,wy))!=output.worked.end();
                if (worked && economyValid) {
                    const auto yields=game.tileYield(wx,wy,centerTile,city.id);
                    const auto total=std::min<uint64_t>(7,yields[0])+std::min<uint64_t>(7,yields[1])+std::min<uint64_t>(7,yields[2]);
                    const int step=total<=4 ? 8 : total<=6 ? 5 : 3;
                    int dx=0,dy=0;
                    for (int i=0;i<3;++i) for (uint64_t n=0;n<yields[size_t(i)] && dy<16;++n) {
                        resource(i==0 ? "food" : i==1 ? "shields" : "trade",x+1+dx,y+1+dy);
                        if (dx>=8) {dx=0;dy+=8;} else dx+=step;
                    }
                    if (!total) resource("unhappy",x+5,y+5);
                } else if (!worked && std::find(output.available.begin(),output.available.end(),std::make_pair(wx,wy))==output.available.end()) {
                    gfx.drawRectScreen(x,y,16,16,color("exit",{247,85,85,255}));
                }
            }
            const auto buildings=cityBuildingList(game,city);const auto buildingSlots=ui.buildingSlots();
            if (cityBuildingFirst>=buildings.size()) cityBuildingFirst=0;
            for (size_t i=cityBuildingFirst;i<buildings.size() && i<cityBuildingFirst+buildingSlots;++i) {
                const auto& id=buildings[i];const auto& b=rules.buildings[size_t(rules.building(id))];
                const auto area=ui.buildingIcon(i-cityBuildingFirst);const int x=area.x,y=area.y;
                const auto icon=visuals.buildingIcons.find(id);
                if (nativeAtlas && icon!=visuals.buildingIcons.end()) {
                    gfx.fillRectScreen(x,y,18,10,{0,0,0,255});require(art.drawNative(gfx,icon->second,x,y),SDL_GetError());
                }
                const int labelWidth=ui.buildings.w-(b.category=="wonder" ? 44 : 51);
                text(ui.buildings.x+42,y+4,cityLabel(dataName("building."+id,b.name),labelWidth),labelWidth,white);
                if (b.category!="wonder") resource("upkeep",ui.buildings.x+ui.buildings.w-9,y+3);
            }
            gfx.drawLineScreen(ui.buildings.x+20,0,ui.buildings.x+39,0,{0,0,0,255});gfx.drawLineScreen(ui.buildings.x+20,1,ui.buildings.x+39,1,ink);
            if (buildings.size()>buildingSlots) button(ui.buildingMore(),locale.text("city.screen.more"));
            text(ui.food.x+6,ui.food.y+2,locale.text("city.screen.food"),ui.food.w-8,white);
            if (economyValid) {
                const CityFoodStore grid(city.population,output.foodBox);
                const auto store=ui.foodStore(grid.width(),grid.height());
                cityPattern(store.box);
                // The native divider lies behind the stored food icons.
                if (city.buildings.count("granary")) {
                    const int middle=store.box.y+(store.box.h-1)/2;
                    gfx.drawLineScreen(store.box.x+2,middle,store.box.x+store.box.w-3,middle,ink);
                }
                const auto shown=std::min<uint64_t>(std::min(city.food,output.foodBox),grid.visible());
                for (size_t i=0;i<shown;++i) {
                    const auto [x,y]=store.icon(int(i%size_t(grid.columns))*grid.step,int(i/size_t(grid.columns))*grid.rowStep);
                    resource("food",x,y);
                }
            }
            if (cityCursor==CityCursor::Tile && selectionVisible(now-blinkStart,blinkMs,!options.smoke)) {
                const auto origin=cityMap.offset(0,0);
                gfx.drawRectScreen(ui.map.x+(cityCursorX-origin.first)*16,ui.map.y+(cityCursorY-origin.second)*16,16,16,white);
            }
            if (cityCursor==CityCursor::Building && cityChoice>=cityBuildingFirst && cityChoice<cityBuildingFirst+buildingSlots) {
                const auto r=ui.buildingLabel(cityChoice-cityBuildingFirst);gfx.drawRectScreen(r.x-1,r.y-1,r.w,r.h+1,white);
            }
            for (int i=0;i<4;++i) button(ui.tab(i),locale.text(i==0 ? "city.screen.info" : i==1 ? "city.screen.happy" : i==2 ? "city.screen.map" : "city.screen.view"),cityTab==i,true);
            if (cityTab==0) {
                std::vector<const Unit*> present;for (const auto* u:localUnits) if (u->x==city.x && u->y==city.y) present.push_back(u);
                const int columns=ui.unitColumns(),rows=ui.unitRows();const size_t slots=size_t(columns)*size_t(rows);
                cityUnitFirst=CityScreen::pageFirst(cityUnitFirst,present.size(),slots);
                for (size_t i=cityUnitFirst;i<present.size() && i<cityUnitFirst+slots;++i) {
                    const int x=ui.info.x+5+int((i-cityUnitFirst)%size_t(columns))*18,y=ui.info.y+10+int((i-cityUnitFirst)/size_t(columns))*16;
                    auto preview=*present[i];preview.activity=Activity::Active;unitIcon(preview,x,y,16);
                    const auto home=std::find_if(game.cities().begin(),game.cities().end(),[&](const City& c){return c.id==present[i]->home;});
                    std::string homeLabel=locale.text("city.screen.no_home");
                    if (home!=game.cities().end()) {
                        size_t end=0;uint32_t code=0;
                        for (int n=0;n<3 && scrp::Utf8::next(home->name,end,code);++n) {}
                        homeLabel=home->name.substr(0,end)+".";
                    }
                    text(x,y+15,homeLabel,20,{0,0,0,255});
                    if (cityCursor==CityCursor::Unit && cityChoice==i && selectionVisible(now-blinkStart,blinkMs,!options.smoke))
                        gfx.drawRectScreen(x,y,16,16,white);
                }
                for (size_t i=0;i<city.tradeRoutes.size() && i<3;++i) {
                    const auto destination=std::find_if(game.cities().begin(),game.cities().end(),[&](const City& c){return c.id==city.tradeRoutes[i];});
                    if (destination!=game.cities().end() && i<output.displayRouteIncome.size()) {
                        const auto line=destination->name+":+"+std::to_string(output.displayRouteIncome[i])+"}";
                        text(ui.info.x+3,height-21+int(i)*6,line,ui.info.w-8,nativeAtlas ? art.paletteColor(10) : diagnosticPalette(10));
                    }
                }
                if (output.pollutionChance>0) {
                    const int step=std::clamp(100/output.pollutionChance,1,8);
                    for (int i=0;i<std::min(100,output.pollutionChance);++i) resource("pollution",ui.info.x+3+i*step,ui.info.y+ui.info.h-37+(i&1));
                }
            } else if (cityTab==1) {
                const int left=ui.info.x+5,right=ui.info.x+ui.info.w-20,span=ui.info.w-41;
                const int pitch=int(std::min<uint64_t>(7,std::max<uint64_t>(1,uint64_t(span)/city.population)));
                int y=ui.info.y+10;
                const SDL_Rect clip{ui.info.x,ui.info.y+9,ui.info.w,ui.info.h-9};SDL_RenderSetClipRect(gfx.raw(),&clip);
                for (size_t stage=0;stage<output.happiness.size();++stage) {
                    const auto& step=output.happiness[stage];if (!step.visible) continue;
                    const auto kind=HappinessStage(stage);
                    // Causes are painted before citizens, matching the native overlap.
                    if (kind==HappinessStage::Luxury) resource("luxury",right,y+4);
                    else if (kind==HappinessStage::Buildings) {
                        int x=right;
                        for (const auto& id:output.happinessBuildings) {
                            if (const auto icon=visuals.buildingIcons.find(id);nativeAtlas && icon!=visuals.buildingIcons.end()) {
                                gfx.fillRectScreen(x,y,icon->second.source.w,icon->second.source.h,{0,0,0,255});
                                require(art.drawNative(gfx,icon->second,x,y),SDL_GetError());
                            }
                            else text(x,y+4,id.substr(0,1),16);
                            x-=16;
                        }
                    } else if (kind==HappinessStage::Military) {
                        const auto slots=size_t(std::max(1,(ui.info.w-22)/2));
                        for (size_t i=0;i<std::min(slots,output.happinessGarrison.size());++i) if (const auto* unit=game.unit(output.happinessGarrison[i])) {
                            auto preview=*unit;preview.activity=Activity::Active;const int x=right-1-int(i)*2;
                            unitIcon(preview,x,y-2,16);
                        }
                        for (size_t i=0;i<std::min<uint64_t>(slots,output.militaryUnhappiness);++i) resource("unhappy",right-int(i)*2,y+4);
                    } else if (kind==HappinessStage::Wonders) text(right-18,y+5,locale.text("city.screen.wonders"),38,white);
                    const uint64_t groups[]={step.mood.happy,output.worked.size()-step.mood.happy-step.mood.unhappy,
                        step.mood.unhappy,city.population-output.worked.size()};
                    uint64_t first=0;int x=left;
                    for (size_t group=0;group<4;++group) {
                        const auto skip=std::min(groups[group],roster.first>first ? roster.first-first : 0);
                        for (uint64_t i=skip;i<groups[group] && x<left+span+8;++i,x+=pitch) {
                            auto role=Specialist::Entertainer;
                            if (group==3) role=city.specialistAt(i,game.rules().economy);
                            if (nativeAtlas) {
                                const auto& figure=group==0 ? visuals.happyCitizens[size_t(i%2)] : group==1 ? visuals.citizens[size_t(i%2)] :
                                    group==2 ? visuals.unhappyCitizens[size_t(i%2)] : visuals.specialists[size_t(role)];
                                require(art.draw(gfx,figure,x,y,16),SDL_GetError());
                            } else text(x,y+3,group==0 ? "+" : group==1 ? "=" : group==2 ? "-" : "S",8);
                        }
                        if (group==0) x+=2;
                        else if (group==1 && groups[group]>skip) x+=2;
                        else if (group==2) x+=4;
                        first+=groups[group];
                    }
                    y+=16;gfx.drawLineScreen(left,y-2,ui.info.x+ui.info.w-6,y-2,ink);
                }
                SDL_RenderSetClipRect(gfx.raw(),nullptr);
            } else {
                drawCityOverview(gfx,game,city,ui.info,nativeAtlas ? &art : nullptr,showMap);
            }
            const auto* product=rules.product(city.production);
            const int type=rules.unit(city.production);
            const CityShieldStore stock(product ? product->cost : 0,city.shields);
            const auto store=ui.shieldStore(stock.width(),stock.rows*8+1);
            gfx.fillRectScreen(ui.production.x,ui.production.y,store.box.w+2,store.box.y+store.box.h+1-ui.production.y,ink);
            cityPattern(store.box);
            const auto shown=std::min<uint64_t>(city.shields,stock.visible());
            for (size_t i=0;i<shown;++i) {
                const auto [x,y]=store.icon(stock.x(i%size_t(stock.columns)),int(i/size_t(stock.columns))*8);
                resource("shields",x,y);
            }
            if (type<0) {
                const auto name=cityLabel(dataName("building."+city.production,product ? product->name : city.production),ui.production.w-3);
                const int span=nativeAtlas ? art.textWidth(name,"small") : int(name.size())*4;
                text(std::max(ui.production.x+1,ui.production.x+(ui.production.w-1)/2-span/2),ui.production.y+1,name,ui.production.w-3);
            }
            button(ui.change,locale.text(city.autoProduction ? "city.screen.auto_build" : "city.screen.change"),false,true,
                game.needsProductionChoice(city.id) && selectionVisible(now-blinkStart,productionBlinkMs,!options.smoke));
            button(ui.buy,locale.text("city.screen.buy"));
            if (visuals.cityRenameButton || width>320) button(ui.rename,locale.text("city.screen.rename"));
            if (type>=0) {Unit preview;preview.type=type;preview.owner=city.owner;unitIcon(preview,ui.production.x+(ui.production.w-23)/2,ui.production.y,16);}
            gfx.fillRectScreen(ui.exit.x,ui.exit.y,ui.exit.w,ui.exit.h,color("exit",{247,85,85,255}));
            gfx.drawLineScreen(ui.exit.x,ui.exit.y,ui.exit.x+32,ui.exit.y,edge);gfx.drawLineScreen(ui.exit.x,ui.exit.y,ui.exit.x,ui.exit.y+8,edge);
            const auto exitInk=color("exit_text",{130,32,20,255});
            gfx.drawLineScreen(ui.exit.x+1,ui.exit.y+8,ui.exit.x+32,ui.exit.y+8,exitInk);gfx.drawLineScreen(ui.exit.x+32,ui.exit.y,ui.exit.x+32,ui.exit.y+8,exitInk);
            const auto exitText=locale.text("city.screen.exit");const int exitWidth=nativeAtlas ? art.textWidth(exitText,"small") : int(exitText.size())*4;
            text(ui.exit.x+17-exitWidth/2,ui.exit.y+2,exitText,31,exitInk);
        }
        if (naming) {
            const int x=width/2-(findingCity ? 96 : 80),y=height/2-20;
            auto color=[&](const char* role,SDL_Color fallback){return nativeAtlas ? art.paletteColor(visuals.cityColors.at(role)) : fallback;};
            const auto paper=color("edit_background",{255,255,255,255}),edge=color("edit_border",{85,255,255,255}),ink=color("edit_text",{0,0,0,255});
            gfx.fillRectScreen(x,y,findingCity ? 224 : 160,32,paper);gfx.drawRectScreen(x,y,findingCity ? 224 : 160,32,edge);
            label(gfx,x+8,y+2,locale.text(findingCity ? "info.find" : "dialog.rename"),ink,53);
            gfx.drawRectScreen(x+8,y+15,104,13,ink);
            const size_t cursor=std::min(nameCursor,name.size());size_t left=cursor;
            auto span=[&](std::string_view value) {return nativeAtlas ? art.textWidth(std::string(value),"body") : int(value.size())*4;};
            while (left) {
                size_t previous=left-1;
                while (previous && (static_cast<unsigned char>(name[previous])&0xc0)==0x80) --previous;
                if (span(std::string_view(name).substr(previous,cursor-previous))>85) break;
                left=previous;
            }
            size_t right=cursor;
            while (right<name.size()) {
                size_t next=right;uint32_t point;
                if (!scrp::Utf8::next(name,next,point) || span(std::string_view(name).substr(left,next-left))>96) break;
                right=next;
            }
            const int caret=x+9+span(std::string_view(name).substr(left,cursor-left));
            if (!nameEdited) gfx.fillRectScreen(x+9,y+16,std::max(1,span(std::string_view(name).substr(left,right-left))),11,edge);
            else if (selectionVisible(now-blinkStart,blinkMs,!options.smoke)) gfx.fillRectScreen(caret,y+16,4,11,edge);
            label(gfx,x+9,y+16,name.substr(left,right-left),ink,25);
        }
        if (productionOpen) {
            for (size_t adviser=0;adviser<productionAdvice.size();++adviser) {
                const auto* spec=rules.product(productionAdvice[adviser]);if (!spec) continue;
                ChoiceMenu note;note.heading={locale.text(adviser ? "report.domestic_advisor" : "production.military_advisor")};
                const auto entry=buildMessages.find(spec->name);
                if (locale.language()=="en" && entry!=buildMessages.end()) {
                    std::string content=entry->second;size_t pos=0;
                    while ((pos=content.find("$RPLC1",pos))!=std::string::npos) {content.replace(pos,6,spec->name);pos+=spec->name.size();}
                    std::replace(content.begin(),content.end(),'^','\n');std::istringstream lines(content);std::string line;
                    while (std::getline(lines,line)) if (!line.empty()) note.heading.push_back(line);
                } else note.heading.push_back(locale.text("production.advice",{{"item",dataName(std::string(rules.unit(spec->id)>=0 ? "unit." : "building.")+spec->id,spec->name)}}));
                note.layout(adviser ? 164 : 8,160,6,-1,false,[&](const auto& t){return textWidth(t,"small");});
                drawChoices(note,-1,"small",true);
            }
            const auto menu=productionMenu();drawChoices(menu,int(productionIndex),menu.line==6 ? "small" : "body",true);
        }
        if (productionHelpOpen) {
            const int w=std::min(300,width-16),h=std::min(240,height-16),x=(width-w)/2,y=(height-h)/2;
            gfx.fillRectScreen(x,y,w,h,{49,48,40,255});gfx.drawRectScreen(x,y,w,h,{239,232,182,255});
            label(gfx,x+8,y+10,locale.text("production.help_title"),{239,232,182,255},(w-44)/4,"small");
            const int type=rules.unit(productionHelpId);
            if (type>=0) {Unit preview;preview.type=type;preview.owner=game.cities()[selectedCity].owner;unitIcon(preview,x+w-24,y+5,16);}
            const auto rows=productionHelpRows();
            productionHelpFirst=std::min(productionHelpFirst,productionHelpLines.size()>rows ? productionHelpLines.size()-rows : 0);
            for (size_t i=productionHelpFirst;i<productionHelpLines.size() && i<productionHelpFirst+rows;++i)
                label(gfx,x+8,y+30+int(i-productionHelpFirst)*12,productionHelpLines[i],{239,232,182,255},(w-16)/4,"small");
            gfx.fillRectScreen(x+8,y+h-28,w-16,20,{77,76,60,255});
            label(gfx,x+12,y+h-22,locale.text("production.help_keys"),{255,255,255,255},(w-24)/4,"small");
        }
        if (buildingsOpen) {
            const int w=std::min(300,width-16),h=std::min(240,height-16),x=(width-w)/2,y=(height-h)/2;
            gfx.fillRectScreen(x,y,w,h,{49,48,40,255});gfx.drawRectScreen(x,y,w,h,{239,232,182,255});
            label(gfx,x+8,y+10,locale.text("sale.list_title"),{239,232,182,255},(w-16)/4,"small");
            const auto items=ownedBuildings();buildingIndex=items.empty() ? 0 : std::min(buildingIndex,items.size()-1);
            const auto rows=buildingRows(),first=buildingIndex/rows*rows;
            if (items.empty()) label(gfx,x+8,y+32,locale.text("sale.empty"),{239,232,182,255},(w-16)/4,"small");
            for (size_t i=first;i<items.size() && i<first+rows;++i) {
                const auto& b=rules.buildings[size_t(rules.building(items[i]))];const int rowY=y+30+int(i-first)*14;
                gfx.fillRectScreen(x+8,rowY,w-16,12,i==buildingIndex ? SDL_Color{93,93,69,255} : SDL_Color{35,35,30,255});
                label(gfx,x+10,rowY+3,dataName("building."+b.id,b.name),{255,255,255,255},(w-22)/4,"small");
            }
            label(gfx,x+8,y+h-28,locale.text("sale.list_keys"),{239,232,182,255},(w-16)/4,"small");
            label(gfx,x+8,y+h-14,locale.text("sale.list_page",{{"first",std::to_string(items.empty() ? 0 : first+1)},
                {"last",std::to_string(std::min(items.size(),first+rows))},{"total",std::to_string(items.size())}}),{239,232,182,255},(w-16)/4,"small");
        }
        if (saleOpen) drawChoices(transactionMenu(true),saleConfirm ? 1 : 0,"body",true);
        if (purchaseOpen) drawChoices(transactionMenu(false),purchaseConfirm ? 0 : 1,"body",true);
        if (unitPickerOpen) {
            const auto bounds=pickerRect();nativeDialog(bounds);
            const auto first=pickerFirst();
            for (size_t row=0;row<pickerRows && row+first<pickerUnits.size();++row) {
                const auto* unit=game.unit(pickerUnits[first+row]);
                if (!unit) continue;
                const int y=bounds.y+5+16*int(row);
                if (row+first==pickerIndex) gfx.fillRectScreen(bounds.x+5,y-1,112,16,screenColor(11));
                unitIcon(*unit,bounds.x+6,y,16);
                const auto& spec=rules.units[unit->type];
                const auto name=dataName("unit."+spec.id,spec.name)+(unit->veteran ? locale.text("unit_picker.veteran") : "");
                label(gfx,bounds.x+28,y,name,screenColor(15),22,"body");
                auto home=std::find_if(game.cities().begin(),game.cities().end(),[&](const City& c){return c.id==unit->home;});
                label(gfx,bounds.x+28,y+8,home==game.cities().end() ? locale.text("unit_picker.no_home") : home->name,screenColor(14),22,"body");
            }
        }
        if (populationOpen) {
            gfx.fillRectScreen(cityX,cityY,cityWidth,cityHeight,{49,48,40,255});gfx.drawRectScreen(cityX,cityY,cityWidth,cityHeight,{239,232,182,255});
            label(gfx,cityX+8,cityY+8,locale.text("population.title"));
            label(gfx,cityX+8,cityY+18,locale.text("panel.leader",{{"leader",game.leader()},
                {"difficulty",locale.text("difficulty."+std::to_string(game.difficulty()))}}),{239,232,182,255},(cityWidth-16)/4,"small");
            label(gfx,cityX+8,cityY+26,locale.text("population.citizens",{{"total",std::to_string(population.citizens)}}),{239,232,182,255},(cityWidth-16)/4,"small");
            label(gfx,cityX+8,cityY+38,population.inhabitants ? locale.text("population.inhabitants",{{"total",std::to_string(*population.inhabitants)}}) : locale.text("population.large"),{239,232,182,255},(cityWidth-16)/4,"small");
            label(gfx,cityX+8,cityY+50,locale.text("population.workers",{{"total",std::to_string(population.workers)}}),{239,232,182,255},(cityWidth-16)/4,"small");
            for (size_t role=0;role<3;++role) label(gfx,cityX+8,cityY+62+int(role)*12,locale.text("population.role",{{"role",dataName(std::string("specialist.")+specialistName(Specialist(role)),specialistName(Specialist(role)))},{"total",std::to_string(population.specialists[role])}}),{239,232,182,255},(cityWidth-16)/4,"small");
            label(gfx,cityX+8,cityY+102,locale.text("population.treasury",{{"total",std::to_string(game.money())}}),{239,232,182,255},(cityWidth-16)/4,"small");
            label(gfx,cityX+8,cityY+114,locale.text("population.research",{{"total",std::to_string(game.research())}}),{239,232,182,255},(cityWidth-16)/4,"small");
            label(gfx,cityX+8,cityY+cityHeight-12,locale.text("dialog.return"),{239,232,182,255},(cityWidth-16)/4,"small");
        }
        if (tutorialOpen) {
            const auto* settler=game.unit(selected);
            if (settler) {
                for (const auto& p:campaignBindings["start_labels"].array) {
                    const int dx=p.at(0).asInt(),dy=p.at(1).asInt();
                    const auto* tile=game.tile(game.wrap(settler->x+dx),settler->y+dy);
                    if (!tile) continue;
                    const auto& terrain=rules.terrains[size_t(tile->terrain)];
                    const auto* deposit=game.tileResource(settler->x+dx,settler->y+dy);
                    const auto text=game.hasHut(settler->x+dx,settler->y+dy) ? locale.text("setup.village") :
                        deposit && !deposit->id.empty() ? dataName("resource."+deposit->id,deposit->id) : dataName("terrain."+terrain.id,terrain.name);
                    const int tx=sidebar+(cols/2+dx)*tileSize+tileSize/2,ty=top+(rows/2+dy)*tileSize+tileSize/2;
                    const int x=std::clamp(tx+dx*38,0,width-76),y=std::clamp(ty+dy*30,top,height-14);
                    gfx.drawLineScreen(tx,ty,x,y+5,screenColor(15));nativeDialog({x,y,textWidth(text,"small")+8,13});
                    label(gfx,x+4,y+3,text,screenColor(0),36,"small");
                }
            }
            const std::array<std::pair<SDL_Point,const char*>,3> areas={{{{width/2,1},"setup.menu_bar"},{{sidebar+5,top+3},"setup.map_window"},{{5,top+miniHeight+32},"setup.active_unit"}}};
            for (const auto& item:areas) {
                const auto t=locale.text(item.second);const auto p=item.first;
                nativeDialog({p.x,p.y,textWidth(t,"small")+8,13});label(gfx,p.x+4,p.y+3,t,screenColor(0),40,"small");
            }
        }
        if (researchOpen) {
            const auto& suggested=game.scienceRecommendation();
            if (!suggested.empty()) {
                ChoiceMenu advice;advice.heading={locale.text("science.advisor"),locale.text("science.suggest"),locale.text("science.develop",
                    {{"technology",dataName("technology."+suggested,rules.technologies[size_t(rules.technology(suggested))].name)}})};
                std::vector<std::string> products;
                auto unlocks=[&](const auto& group,const std::string& prefix){
                    for (const auto& p:group) if (std::find(p.required.begin(),p.required.end(),suggested)!=p.required.end())
                        products.push_back("-"+dataName(prefix+p.id,p.name));
                };
                unlocks(rules.units,"unit.");
                for (const auto& p:rules.buildings) if ((p.category=="building" || std::any_of(
                    campaignBindings["advisor_space_parts"].array.begin(),campaignBindings["advisor_space_parts"].array.end(),
                    [&](const J& id){return id.str==p.id;})) &&
                    std::find(p.required.begin(),p.required.end(),suggested)!=p.required.end())
                    products.push_back("-"+dataName("building."+p.id,p.name));
                if (!products.empty()) {
                    advice.heading.push_back(locale.text("science.unlocks"));
                    advice.heading.insert(advice.heading.end(),products.begin(),products.end());
                }
                advice.layout(8,std::max(0,168-int(products.size())*8),8,0,false,[&](const auto& x){return textWidth(x,"small");});
                drawChoices(advice,-1,"small",true);
            }
            const auto menu=scienceMenu();
            drawChoices(menu,int(technologyIndex),"body",true,menu.help && !game.conquestChoice() ? "science" : "");
        }
        if (ratesOpen && rateSelection>=0) drawChoices(rateMenu(),rateSelection,"body",true);
        else if (ratesOpen) {
            gfx.fillRectScreen(cityX,cityY,cityWidth,cityHeight,{49,48,40,255});gfx.drawRectScreen(cityX,cityY,cityWidth,cityHeight,{239,232,182,255});
            label(gfx,cityX+8,cityY+8,locale.text("rates.title"));
            label(gfx,cityX+8,cityY+24,locale.text("rates.treasury",{{"amount",std::to_string(game.money())}}),{239,232,182,255},(cityWidth-16)/4,"small");
            for (int i=0;i<3;++i) {
                const int y=cityY+40+i*18;
                if (i==rateIndex) gfx.fillRectScreen(cityX+4,y-4,cityWidth-8,16,{77,76,60,255});
                label(gfx,cityX+8,y,locale.text(i==0 ? "rates.luxury" : i==1 ? "rates.tax" : "rates.science",{{"percent",std::to_string(draftRates[size_t(i)]*10)}}),{239,232,182,255},(cityWidth-80)/4,"small");
                if (i<2) { label(gfx,cityX+cityWidth-48,y,"-",{255,255,255,255});label(gfx,cityX+cityWidth-24,y,"+",{255,255,255,255}); }
            }
            auto budgetLine=[&](int row,const std::string& text) {label(gfx,cityX+8,cityY+96+row*12,text,{170,220,140,255},(cityWidth-16)/4,"small");};
            if (draftBudget) {
                const auto& b=*draftBudget;const bool surplus=b.taxes>=b.upkeep;
                budgetLine(0,locale.text("rates.income",{{"taxes",std::to_string(b.taxes)},{"upkeep",std::to_string(b.upkeep)}}));
                budgetLine(1,locale.text("rates.balance",{{"amount",std::string(surplus ? "+" : "-")+std::to_string(surplus ? b.taxes-b.upkeep : b.upkeep-b.taxes)}}));
                budgetLine(2,locale.text("rates.outputs",{{"science",std::to_string(b.science)},{"luxury",std::to_string(b.luxuries)}}));
                const auto turns=game.discoveryForecast(b.science);
                budgetLine(3,turns ? locale.text("rates.discovery_turns",{{"turns",std::to_string(*turns)}}) : locale.text("rates.estimate"));
            } else budgetLine(0,locale.text("notice.economy_overflow"));
            label(gfx,cityX+8,cityY+cityHeight-12,locale.text("rates.hint"),{239,232,182,255},(cityWidth-76)/4,"small");
            gfx.drawRectScreen(cityX+cityWidth-60,cityY+cityHeight-18,52,14,{239,232,182,255});
            label(gfx,cityX+cityWidth-56,cityY+cityHeight-14,locale.text("rates.apply"),{239,232,182,255},11,"small");
        }
        if (options.catalog) {
            gfx.fillRectScreen(0, 0, width, height, {0, 0, 0, 255});
            label(gfx, 4, 4, locale.text("catalog.title"));
            const int cellW = width / 4, cellH = (height - 20) / 4;
            for (size_t i = 0; i < rules.terrains.size(); ++i) {
                const auto& t = rules.terrains[i]; const int x = int(i % 4) * cellW, y = 20 + int(i / 4) * cellH;
                label(gfx, x + 2, y, dataName("terrain."+t.id,t.name), {239,232,182,255}, cellW/4-1, "small");
                for (int joined = 0; joined < 2; ++joined) {
                    std::array<std::string, 8> neighbors;
                    if (joined) neighbors.fill(t.land ? t.id : "grassland");
                    const int tx = x + joined * 36 + 2, ty = y + 8;
                    if (nativeAtlas) for (const auto& l : visuals.tileLayers(t.id, neighbors)) require(art.draw(gfx, l, tx, ty, 32), SDL_GetError());
                    else gfx.fillRectScreen(tx, ty, 32, 32, {Uint8(t.color[0]), Uint8(t.color[1]), Uint8(t.color[2]), 255});
                }
            }
            const int y = 20 + 3 * cellH;
            label(gfx, 4, y, dataName("unit."+rules.units.front().id,rules.units.front().name), {239,232,182,255}, 18, "small");
            if (nativeAtlas) {
                for (const auto& l : visuals.terrains.at("grassland").base) require(art.draw(gfx, l, 4, y + 8, 32), SDL_GetError());
                require(art.draw(gfx, visuals.units.at(rules.units.front().id), 4, y + 8, 32), SDL_GetError());
                for (int state = 0; state < 4; ++state) {
                    const int cx = cellW + state * 50;
                    label(gfx, cx, y, locale.text(state == 0 ? "catalog.city" : state == 1 ? "catalog.garrison" : state == 2 ? "catalog.walls" : "catalog.both"), {239,232,182,255}, 12, "small");
                    for (const auto& l : visuals.terrains.at("grassland").base) require(art.draw(gfx, l, cx, y + 8, 32), SDL_GetError());
                    require(art.drawCity(gfx, visuals.city, 1, state >= 2, state % 2, cx, y + 8, 32), SDL_GetError());
                }
            }
        }
        if (memorialOpen) {
            const int panelWidth = std::min(240, width - 16), panelHeight = 100;
            const int x = (width - panelWidth) / 2, y = (height - panelHeight) / 2;
            gfx.fillRectScreen(x, y, panelWidth, panelHeight, {21, 22, 24, 255});
            gfx.drawRectScreen(x, y, panelWidth, panelHeight, {239, 232, 182, 255});
            auto centered = [&](int dy, const std::string& text, SDL_Color color) {
                const int textWidth = std::min(nativeAtlas ? art.textWidth(text) : int(text.size())*4, panelWidth-16);
                label(gfx, x + (panelWidth-textWidth)/2, y+dy, text, color, (panelWidth-16)/4);
            };
            centered(12, memorialHeading, {239, 232, 182, 255});
            centered(28, memorialName, {255, 255, 255, 255});
            for (size_t i = 0; i < 3; ++i) centered(44 + int(i) * 12, memorialLines[i], {209, 207, 188, 255});
            centered(panelHeight - 12, memorialHint, {165, 164, 148, 255});
        }
        if (game.audience().owner>=0 && !replay.active()) {
            const auto panel=audienceRect();const int x=panel.x,y=panel.y;
            const auto& audience=game.audience();const bool scene=meetingScene();
            const bool nativeCourt=scene && !visuals.meeting.courts.empty();
            const auto* player=game.participant(audience.owner);
            const auto cue=!audience.received ? "emissary" : audienceGreeting ? "greeting" : audience.offer;
            if (player && nativeAtlas && prefs.on[CampaignPreferences::Sound] && (soundingOwner!=audience.owner || soundingCue!=cue)) {
                const auto& music=campaignBindings["audience_music"][player->civilization.c_str()];
                if (music.isArray() && music.size()==2) {
                    if (!audience.received || audienceGreeting || (soundingOwner!=audience.owner && audience.received)) audienceVoice=battleAudio.play(combatAudio["driver"].str,music.at(audience.received ? 1 : 0).asInt());
                    else if (cue=="provoked" || cue=="refused" || cue=="demand_advance" || cue=="tribute" || (cue=="cancel_pact" && audience.pactDemand))
                        audienceVoice=battleAudio.play(combatAudio["driver"].str,campaignBindings["audience_threat"].asInt(),int((SDL_GetTicks64()/17)%4));
                }
                soundingOwner=audience.owner;soundingCue=cue;
            }
            if(scene) {
                const bool threatening=audience.offer=="refused" || audience.offer=="tribute" || audience.offer=="demand_advance" ||
                    (audience.offer=="cancel_pact" && audience.pactDemand);
                const int tone=threatening ? 2 : audience.offer=="peace" || audience.offer=="signed" ? 0 : 1;
                require(meetingArt.draw(gfx,visuals.meeting,player->civilization,game.government(audience.owner),
                    game.knows(visuals.meeting.modernTechnology,audience.owner),x,y,error,
                    {player->slot,game.powerRanking(audience.owner),tone,
                     audience.offer=="refused" || audience.offer=="provoked",courtTime(),audienceGreeting ? "greeting" : audience.offer}),error);
                if (!nativeCourt) nativeDialog({x,y+128,320,72});
            }
            if (!audienceGreeting && (audience.offer=="advances" || audience.offer=="terms" || audience.offer=="partners")) {
                drawChoices(exchangeMenu(),audience.paymentNotice() ? -1 : audienceChoice,audienceFont(),!nativeCourt,nativeCourt ? "court" : "");
            } else drawChoices(audienceMenu(),audienceGreeting ? -1 : audienceChoice,audienceFont(),!nativeCourt,nativeCourt ? "court" : "");
        }
        if (gameMenuOpen) drawChoices(barLayout(false),menuIndex,"body",true,{},false,true);
        if (endgame.page==EndgameView::Nations) drawChoices(shipMenu(),endgame.selection,"body",true);
        if (ordersMenuOpen) drawChoices(ordersLayout(),ordersRow,"body",true,{},false,true);
        if (worldMenuOpen) drawChoices(barLayout(true),worldRow,"body",true,{},false,true);
        if (revolutionConfirm) drawChoices(governmentMenu(true),confirmIndex,"body",true);
        if (game.governmentChoice()) drawChoices(governmentMenu(false),int(governmentIndex),"body",true);
        auto drawFinalScore=[&](const SDL_Rect& r,int y) {
            const auto points=game.finalScore();
            if (!points) {
                if (game.continuedAfterYearLimit())
                    label(gfx,r.x+8,y,locale.text("retirement.unrecorded"),{0,0,0,255},(r.w-16)/4,"small");
                return;
            }
            const auto& p=rules.civilizationScore;
            const auto key=game.continuedAfterYearLimit() ? "score.recorded" : "score.result";
            const auto summary=p.enabled ? locale.text(key,{{"points",std::to_string(*points)},
                {"rating",std::to_string(civilizationRating(*points,game.difficulty(),p))}}) :
                locale.text("conquest.score",{{"score",std::to_string(*points)}});
            label(gfx,r.x+8,y,summary,{0,0,0,255},(r.w-16)/4,"body");
            if (const auto& s=game.recordedScore()) {
                label(gfx,r.x+8,y+12,locale.text("score.cities",{{"citizens",std::to_string(s->citizens)},
                    {"wonders",std::to_string(s->wonders*p.wonderPoints)},{"peace",std::to_string(s->peaceBonus(p))}}),
                    {0,0,0,255},(r.w-16)/4,"small");
                label(gfx,r.x+8,y+24,locale.text("score.world",{{"pollution",std::to_string(s->pollution*p.pollutionPenalty)},
                    {"future",std::to_string(s->future*p.futurePoints)},{"ship",std::to_string(s->shipBonus(p))}}),
                    {0,0,0,255},(r.w-16)/4,"small");
            }
        };
        if (retirementWarning && !replay.active() && !motion.active(now) && !pendingTurnUI) {
            const auto r=confirmRect();nativeDialog(r);
            label(gfx,r.x+8,r.y+10,locale.text("retirement.warning",{{"years",std::to_string(rules.retirement.noticeYears)}}),{0,0,0,255},(r.w-16)/4,"small");
            gfx.fillRectScreen(r.x+4,r.y+42,r.w-8,12,{0,215,215,255});
            label(gfx,r.x+8,r.y+43,locale.text("peace.continue"),{0,0,0,255},(r.w-16)/4,"small");
        } else if(game.awaitingYearLimitChoice() && !startup.open() && !replay.active() && !pendingTurnUI) {
            const auto r=endingRect();nativeDialog(r);
            label(gfx,r.x+8,r.y+8,locale.text("retirement.final_year",{{"year",std::to_string(game.year())}}),{0,0,0,255},(r.w-16)/4,"small");
            drawFinalScore(r,r.y+22);
            label(gfx,r.x+8,r.y+61,locale.text(game.spaceArrival() && game.spaceArrival()->pending ? "ending.space_choice" : "retirement.question"),{0,0,0,255},(r.w-16)/4,"small");
            label(gfx,r.x+8,r.y+73,locale.text("retirement.no_score"),{0,0,0,255},(r.w-16)/4,"small");
            for (int i=0;i<2;++i) {
                const int y=r.y+r.h-32+i*12;
                if (yearLimitIndex==i) gfx.fillRectScreen(r.x+4,y,r.w-8,12,{0,215,215,255});
                label(gfx,r.x+8,y+1,locale.text(i ? "retirement.keep_playing" : "retirement.finish"),{0,0,0,255},(r.w-16)/4,"small");
            }
        } else if(game.gameOver() && !startup.open() && !motion.active(now) && !replay.active() && !pendingTurnUI) {
            const bool won=game.outcome()==GameOutcome::Conquest || game.outcome()==GameOutcome::SpaceVictory;
            const auto r=endingRect();nativeDialog(r);
            label(gfx,r.x+8,r.y+8,locale.text(game.outcome()==GameOutcome::SpaceVictory || game.outcome()==GameOutcome::SpaceLoss ? "ship.menu" : won ? "conquest.title" : game.defeated() ? "defeat.title" : "retirement.title"),{0,0,0,255},(r.w-16)/4,"small");
            label(gfx,r.x+8,r.y+28,locale.text(game.defeated() ? "defeat.description" : game.endingNotice()),{0,0,0,255},(r.w-16)/4,"small");
            if (won && !game.continuedAfterYearLimit() && rules.retirement.yearLimit && game.year()==rules.retirement.finalYear(game.difficulty()))
                label(gfx,r.x+8,r.y+60,locale.text("retirement.final_year",{{"year",std::to_string(game.year())}}),{0,0,0,255},(r.w-16)/4,"small");
            drawFinalScore(r,r.y+42);
            const char* actions[]={"new_game","load","quit"};
            const char* labels[]={"defeat.new_game","defeat.load","defeat.quit"};
            for(int i=0;i<3;++i) label(gfx,r.x+8,r.y+r.h-42+i*12,locale.text(labels[i],{{"key",config["keys"][actions[i]].at(0).asString()}}),{0,0,0,255},(r.w-16)/4,"small");
        }
        if (!civilWarNotices.empty() && !replay.active() && !motion.active(now)) {
            const int w=std::min(300,width-16), h=64;
            const SDL_Rect r{(width-w)/2,(height-h)/2,w,h};nativeDialog(r);
            const auto args=translatedArguments(civilWarNotices.front().arguments);
            label(gfx,r.x+8,r.y+8,locale.text("civil_war.title",args),{255,255,255,255},(w-16)/4,"small");
            label(gfx,r.x+8,r.y+24,locale.text("civil_war.successor",args),{0,0,0,255},(w-16)/4,"small");
            gfx.fillRectScreen(r.x+4,r.y+44,w-8,12,{0,215,215,255});
            label(gfx,r.x+8,r.y+45,locale.text("peace.continue"),{0,0,0,255},(w-16)/4,"small");
        }
        if (replayPage!=ReplayPage::Closed) drawReplay(now);
        if (campaign.open()) drawCampaign();
        captureFrame();
        gfx.endFrame();
    };
    if (options.budget && !startup.open()) {researchOpen=false;ratesOpen=true;refreshBudget();}
    if ((options.city || options.production || !options.productionHelp.empty()) && !startup.open()) {
        const auto city=std::find_if(game.cities().begin(),game.cities().end(),[](const City& c){return !c.owner;});
        require(city!=game.cities().end(),"Production preview requires a player city");
        selectedCity=size_t(city-game.cities().begin());researchOpen=ratesOpen=purchaseOpen=buildingsOpen=saleOpen=false;
        cityOpen=true;cityTab=options.cityTab;if (options.production || !options.productionHelp.empty()) openProduction();
        if (!options.productionHelp.empty()) {
            require(rules.product(options.productionHelp)!=nullptr,"Unknown production help product");openProductionHelp(options.productionHelp);
        }
    }
    if (options.report=="palace") showCampaignNews();
    if (options.purchase && !startup.open()) {
        const auto city=std::find_if(game.cities().begin(),game.cities().end(),[](const City& c){return !c.owner;});
        require(city!=game.cities().end(),"Purchase preview requires a player city");
        selectedCity=size_t(city-game.cities().begin());researchOpen=ratesOpen=false;cityOpen=true;openPurchase();
    }
    if ((options.buildings || !options.saleBuilding.empty()) && !startup.open()) {
        const auto city=std::find_if(game.cities().begin(),game.cities().end(),[](const City& c){return !c.owner;});
        require(city!=game.cities().end(),"Building preview requires a player city");
        selectedCity=size_t(city-game.cities().begin());researchOpen=ratesOpen=purchaseOpen=false;cityOpen=true;if (options.buildings) openBuildings();
        if (!options.saleBuilding.empty()) {require(rules.building(options.saleBuilding)>=0,"Unknown sale preview building");openSale(options.saleBuilding);}
    }
    if (!options.cityEvent.empty()) {
        const auto& events=game.turnEvents();
        const auto item=std::find_if(events.begin(),events.end(),[&](const TurnEvent& e){return e.key==options.cityEvent;});
        require(item!=events.end(),"Scenario did not produce the requested event");
        researchOpen=false;campaignNews.push_back(*item);showCampaignNews();
    } else if (!cityOpen && options.dosSlot<0) {queueProductionAttention();showProductionAttention();}
    draw();
    if (options.smoke) { std::cout << "Game render smoke test passed\n"; return 0; }
    while (running) {
        if (creatingWorld && !story.at(SDL_GetTicks64()-storyTick)) creatingWorld=false;
        if (sceneEventCity && (constructionMode==0 || constructionMode==-2) && (SDL_GetTicks64()-processionStart)*60>=uint64_t(constructionMode==-2 ? 220 : 156)*10000) {
            sceneEventCity=0;panoramaCanvas.reset();campaign.close();
        }
        if (!campaign.open() && discoveryId.empty()) currentReport.reset();
        if (endgame.page==EndgameView::Closed && !cityOpen && !campaign.open() && !campaignNews.empty() && !replay.active()) showCampaignNews();
        if (firstScienceNote && researchOpen && discoveryId.empty() && !campaign.open() && campaignNews.empty() && !replay.active()) {
            firstScienceNote=false;book.note(campaign,"FIRSTCIV");
        }
        if (game.pendingTribe() && !naming && !campaign.open() && campaignNews.empty() && !replay.active()) {
            selected=game.pendingTribe();renameCity=0;name=game.suggestedCityName();
            nameEdited=false;nameCursor=0;naming=true;SDL_StartTextInput();
        }
        if(!replay.active() && !motion.active(SDL_GetTicks64()) && game.eliminations().size()!=shownEliminations) {
            shownEliminations=game.eliminations().size();
            const auto& events=game.turnEvents();
            const auto loss=std::find_if(events.rbegin(),events.rend(),[](const auto& e){
                return e.key=="notice.civilization_eliminated" || e.key=="notice.civilization_collapsed";
            });
            if(loss!=events.rend()) message=locale.text(loss->key,translatedArguments(loss->arguments));
        }
        SDL_Event event;
        if (showProductionAttention()) draw();
        if (replay.active() || (motion.unit && !motion.active(SDL_GetTicks64()))) draw();
        if (advanceIfReady()) draw();
        if (!replay.active() && !motion.active(SDL_GetTicks64()) && !deferredInput.empty()) {
            const auto queued=deferredInput.front();deferredInput.pop_front();event=queued.event;
            // A confirmation queued during the last move belongs to that turn.
            // Do not apply it again after an automatic boundary has already passed.
            if (queued.turn!=game.turn() && event.type==SDL_KEYDOWN &&
                (keys.isBound(Action::Continue,event.key.keysym.scancode) ||
                 keys.isBound(Action::End,event.key.keysym.scancode) ||
                 keys.isBound(Action::Skip,event.key.keysym.scancode))) continue;
        } else if (!SDL_WaitEventTimeout(&event, (motion.active(SDL_GetTicks64()) || replay.active()) ? 16 : int(std::min(blinkMs,50u)))) { draw(); continue; }
        if (event.type == SDL_QUIT) break;
        if (options.keyboardOnly && (event.type==SDL_MOUSEMOTION || event.type==SDL_MOUSEWHEEL ||
            ((event.type==SDL_MOUSEBUTTONDOWN || event.type==SDL_MOUSEBUTTONUP) && event.button.which!=keyboardPointer))) continue;
        if (event.type==SDL_KEYUP && event.key.keysym.scancode==heldDirection) heldDirection=SDL_SCANCODE_UNKNOWN;
        if (event.type==SDL_WINDOWEVENT && event.window.event==SDL_WINDOWEVENT_FOCUS_LOST) heldDirection=SDL_SCANCODE_UNKNOWN;
        if (event.type==SDL_WINDOWEVENT && event.window.event==SDL_WINDOWEVENT_SIZE_CHANGED) {resize();draw();continue;}
        if (bareTerrain) {
            if ((event.type==SDL_KEYDOWN && !event.key.repeat) || event.type==SDL_MOUSEBUTTONDOWN) bareTerrain=false;
            draw();continue;
        }
        if (endgame.page!=EndgameView::Closed) {
            if (event.type==SDL_KEYDOWN && !event.key.repeat && keys.isBound(Action::Save,event.key.keysym.scancode)) saveSession();
            else if (event.type==SDL_KEYDOWN && !event.key.repeat && keys.isBound(Action::Load,event.key.keysym.scancode)) loadSession();
            else if ((event.type==SDL_KEYDOWN && !event.key.repeat) || (event.type==SDL_MOUSEBUTTONDOWN && event.button.button==SDL_BUTTON_LEFT)) {
                const bool click=event.type==SDL_MOUSEBUTTONDOWN;const int w=std::min(width,height*320/200),h=w*200/320;
                const int x=click && w ? (event.button.x-(width-w)/2)*320/w : -1,y=click && h ? (event.button.y-(height-h)/2)*200/h : -1;
                const bool advert=endgame.page==EndgameView::Advertisement;
                const auto menu=shipMenu();const auto origin=setupOrigin();
                const bool onMap=click && endgame.page==EndgameView::Nations;
                endgame.input(game,click ? SDLK_UNKNOWN : event.key.keysym.sym,click,
                              onMap ? event.button.x-origin.x : x,onMap ? event.button.y-origin.y : y,&menu);
                if (advert && leaveAfterAd) running=false;
                flushConfirmations();
            }
            draw();continue;
        }
        if (sceneEventCity && (event.type==SDL_MOUSEBUTTONDOWN || (event.type==SDL_KEYDOWN && !event.key.repeat &&
            !keys.isBound(Action::Save,event.key.keysym.scancode) && !keys.isBound(Action::Load,event.key.keysym.scancode)))) {
            sceneEventCity=0;panoramaCanvas.reset();campaign.close();draw();continue;
        }
        if (cityOpen && cityTab==3 && (event.type==SDL_MOUSEBUTTONDOWN || (event.type==SDL_KEYDOWN && !event.key.repeat))) {
            cityTab=0;panoramaCanvas.reset();draw();continue;
        }
        if ((motion.active(SDL_GetTicks64()) || replay.active()) && (event.type==SDL_KEYDOWN || event.type==SDL_MOUSEBUTTONDOWN)) {
            if (replay.active() && event.type==SDL_KEYDOWN && (keys.isBound(Action::End,event.key.keysym.scancode) ||
                keys.isBound(Action::Continue,event.key.keysym.scancode) || keys.isBound(Action::Skip,event.key.keysym.scancode))) continue;
            if (event.type!=SDL_KEYDOWN || !event.key.repeat) deferredInput.push_back({event,game.turn()});
            draw();continue;
        }
        const bool helpKey=event.type==SDL_KEYDOWN && !event.key.repeat &&
            (event.key.keysym.sym==SDLK_QUESTION || (event.key.keysym.sym==SDLK_SLASH && (event.key.keysym.mod&KMOD_SHIFT)));
        if (helpKey && productionOpen && !campaign.open() && !productionOptions.empty()) {openProductionHelp(productionOptions[productionIndex]);draw();continue;}
        if (helpKey && researchOpen && !campaign.open() && discoveryId.empty() && !welcomeOpen && !tutorialOpen) {scienceHelp();draw();continue;}
        if (helpKey && (cityOpen || startup.open()) && !campaign.open() && !creatingWorld && !introOpen && !tutorialOpen && discoveryId.empty() && !welcomeOpen && !naming && replayPage==ReplayPage::Closed &&
            famePage==FamePage::Closed && reportPage==ReportPage::Closed) {
            std::string topic;
            switch (startup.step) {
            case Startup::Step::LandMass:topic="LAND";break;
            case Startup::Step::Temperature:topic="TEMPERATURE";break;
            case Startup::Step::Climate:topic="CLIMATE";break;
            case Startup::Step::Age:topic="AGE";break;
            default:if (cityOpen) topic="FIRSTPRODUCT";else if (!startup.open()) topic="HELP1";break;
            }
            book.help(campaign,topic);draw();continue;
        }
        if (currentReport && event.type==SDL_KEYDOWN && !event.key.repeat) {
            if (keys.isBound(Action::Save,event.key.keysym.scancode)) {saveSession();draw();continue;}
            if (keys.isBound(Action::Load,event.key.keysym.scancode)) {loadSession();draw();continue;}
        }
        if (introOpen) {
            if ((event.type==SDL_KEYDOWN && !event.key.repeat) || event.type==SDL_MOUSEBUTTONDOWN) {
                introOpen=false;
                const auto k=event.type==SDL_KEYDOWN ? event.key.keysym.sym : SDLK_UNKNOWN;
                if (k==SDLK_n || k==SDLK_l || k==SDLK_e || k==SDLK_c) {
                    startup.selected=k==SDLK_n ? 0 : k==SDLK_l ? 1 : k==SDLK_e ? 2 : 3;chooseStartup();
                }
            }
        } else if (creatingWorld) {
            if ((event.type==SDL_KEYDOWN && !event.key.repeat) || event.type==SDL_MOUSEBUTTONDOWN) creatingWorld=false;
        } else if (welcomeOpen || !discoveryId.empty()) {
            if ((event.type==SDL_KEYDOWN && !event.key.repeat) || event.type==SDL_MOUSEBUTTONDOWN) {
                if (welcomeOpen) {welcomeOpen=false;tutorialOpen=game.difficulty()==0;} else closeDiscovery();
            }
        } else if (tutorialOpen) {
            if ((event.type==SDL_KEYDOWN && !event.key.repeat) || event.type==SDL_MOUSEBUTTONDOWN) {
                tutorialOpen=false;
                if (game.year()<0 && prefs.advice(game.difficulty())) book.note(campaign,"FIRSTMOVE",dataName("civilization."+game.civilization(),game.civilization()));
            }
        } else if (campaign.filePage!=FilePage::Closed) {
            const bool key=event.type==SDL_KEYDOWN && !event.key.repeat,click=event.type==SDL_MOUSEBUTTONDOWN;
            const auto sym=key ? event.key.keysym.sym : SDLK_UNKNOWN;
            if (campaign.filePage==FilePage::WriteError && (key || click)) campaign.filePage=FilePage::Receipt;
            else if (sym==SDLK_ESCAPE || (click && event.button.button==SDL_BUTTON_RIGHT)) {
                if (campaign.filePage==FilePage::Drive) driveLetter='C';
                campaign.close();
            }
            else if (campaign.filePage==FilePage::Drive) {
                if (sym>=SDLK_a && sym<=SDLK_f) driveLetter=char('A'+sym-SDLK_a);
                else if (sym==SDLK_RETURN || sym==SDLK_KP_ENTER || (click && event.button.button==SDL_BUTTON_LEFT)) {
                    if (driveLetter>='C') fileSlots(fileWriting);
                    else {
                        campaign.show(locale.text("setup.no_disk",{{"drive",std::string(1,driveLetter)}}),{});
                        campaign.filePage=FilePage::Error;
                    }
                }
            } else if (campaign.filePage==FilePage::Slots || campaign.filePage==FilePage::Sources) {
                if (sym==SDLK_UP || sym==SDLK_DOWN || event.type==SDL_MOUSEWHEEL)
                    campaign.move(event.type==SDL_MOUSEWHEEL ? -event.wheel.y : sym==SDLK_DOWN ? 1 : -1,10);
                else if (sym==SDLK_HOME || sym==SDLK_PAGEUP) campaign.move(-10,10);
                else if (sym==SDLK_END || sym==SDLK_PAGEDOWN) campaign.move(10,10);
                else if (sym==SDLK_RETURN || sym==SDLK_KP_ENTER || sym==SDLK_SPACE) campaign.activate();
                else if (click && event.button.button==SDL_BUTTON_LEFT) {
                    const auto dst=bookBounds();
                    if (event.button.x>=dst.x && event.button.x<dst.x+dst.w && event.button.y>=dst.y && event.button.y<dst.y+dst.h) {
                        const int row=fileMenu().hit((event.button.x-dst.x)*320/dst.w,(event.button.y-dst.y)*200/dst.h);
                        if (row>=0) {campaign.selected=row;campaign.activate();}
                    }
                }
            } else if (key || click) campaign.close();
        } else if (campaign.newspaper || campaign.note || campaign.messageAt[0]>=0) {
            if ((event.type==SDL_KEYDOWN && !event.key.repeat) || event.type==SDL_MOUSEBUTTONDOWN) campaign.close();
        } else if (campaign.book!=CampaignDialog::Book::Closed) {
            const auto sym=event.type==SDL_KEYDOWN && !event.key.repeat ? event.key.keysym.sym : SDLK_UNKNOWN;
            const bool click=event.type==SDL_MOUSEBUTTONDOWN, list=campaign.book==CampaignDialog::Book::Index;
            const bool right=click && event.button.button==SDL_BUTTON_RIGHT;
            const auto dest=bookBounds();
            const int px=click ? (event.button.x-dest.x)*320/dest.w : -1,py=click ? (event.button.y-dest.y)*200/dest.h : -1;
            const int articleRows=std::max(1,articleRowAt(184)+1-campaign.first);
            auto next=[&](){auto action=campaign.more;if (action) action();else campaign.close();};
            if (sym==SDLK_ESCAPE || sym==SDLK_x || right) campaign.close();
            else if (list) {
                const int size=int(campaign.rows.size());
                if (sym==SDLK_m || (click && py>=0 && py<14 && px>=0 && px<55)) {if (campaign.more) next();}
                else if (click && py>=0 && py<14 && px>=260 && px<320) campaign.close();
                else if (click && px>=8 && px<318 && py>=15 && py<197) {
                    const int row=(py-15)/7,col=(px-8)/campaign.column,i=26*col+row;
                    if (row<26 && i<size) {campaign.selected=i;campaign.activate();}
                } else if (sym==SDLK_RETURN || sym==SDLK_SPACE) campaign.activate();
                else {
                    int delta=sym==SDLK_LEFT ? -26 : sym==SDLK_RIGHT ? 26 : sym==SDLK_UP ? -1 : sym==SDLK_DOWN ? 1 : 0;
                    if (event.type==SDL_MOUSEWHEEL) delta=-event.wheel.y;
                    if (campaign.selected+delta>=0 && campaign.selected+delta<size) campaign.selected+=delta;
                }
            } else if (sym==SDLK_UP || sym==SDLK_DOWN || sym==SDLK_PAGEUP || sym==SDLK_PAGEDOWN || event.type==SDL_MOUSEWHEEL) {
                const int delta=event.type==SDL_MOUSEWHEEL ? -event.wheel.y : sym==SDLK_DOWN ? 1 : sym==SDLK_UP ? -1 : sym==SDLK_PAGEUP ? -articleRows : articleRows;
                campaign.move(delta,articleRows);
            } else if (click || sym==SDLK_RETURN || sym==SDLK_SPACE) {
                int i=campaign.selected;
                if (click) i=px>=12 && px<310 && py>=76 && py<192 ? articleRowAt(py) : -1;
                if (i>=0 && i<int(campaign.rows.size()) && campaign.rows[size_t(i)].select) {campaign.selected=i;campaign.activate();}
                else if (campaign.first+articleRows<int(campaign.rows.size())) {
                    campaign.first+=articleRows;campaign.selected=campaign.first;
                } else next();
            }
        } else if (palaceOpen()) {
            const bool click=event.type==SDL_MOUSEBUTTONDOWN && event.button.button==SDL_BUTTON_LEFT;
            const bool key=event.type==SDL_KEYDOWN && !event.key.repeat;
            if (key || click) {
                const auto bounds=bookBounds();
                const SDL_Point point{click ? event.button.x : 0,click ? event.button.y : 0};
                if (click && !SDL_PointInRect(&point,&bounds)) continue;
                const int x=(point.x-bounds.x)*320/bounds.w,y=(point.y-bounds.y)*200/bounds.h;
                const auto symbol=key ? event.key.keysym.sym : SDLK_UNKNOWN;
                if (palaceStage==PalaceStage::Notice || palaceStage==PalaceStage::Reveal) campaign.close();
                else if (symbol==SDLK_ESCAPE) campaign.close();
                else if (symbol==SDLK_RETURN || symbol==SDLK_KP_ENTER) campaign.activate();
                else if (symbol==SDLK_UP || symbol==SDLK_LEFT) campaign.move(-1,12);
                else if (symbol==SDLK_DOWN || symbol==SDLK_RIGHT) campaign.move(1,12);
                else if (palaceStage==PalaceStage::Styles) {
                    const int style=click ? x/107 : int(symbol)-SDLK_1;
                    if (style>=0 && style<3) {campaign.selected=style;campaign.activate();}
                } else {
                    int target=click ? (y<154 ? (x+12)/48+1 : x/107+9) :
                        symbol>=SDLK_a && symbol<=SDLK_c ? int(symbol)-SDLK_a+9 : int(symbol)-SDLK_0;
                    if (target>=1 && target<=7) {
                        const auto& h=game.palaceHeights();
                        while (target<4 && h[target]<0 && h[target+1]<=0) ++target;
                        while (target>4 && h[target]<0 && h[target-1]<=0) --target;
                    }
                    int row=0;
                    for (int i=1;i<12;++i) if (game.canExtendPalace(i)) {
                        if (i==target) {campaign.selected=row;campaign.activate();break;}++row;
                    }
                }
            }
        } else if (campaign.open()) {
            const auto r=campaignRect();
            if (campaign.note && ((event.type==SDL_KEYDOWN && !event.key.repeat) || event.type==SDL_MOUSEBUTTONDOWN)) {campaign.close();draw();continue;}
            if (event.type==SDL_KEYDOWN && !event.key.repeat) {
                switch (event.key.keysym.sym) {
                case SDLK_UP:campaign.move(-1,campaignRows());break;
                case SDLK_DOWN:campaign.move(1,campaignRows());break;
                case SDLK_PAGEUP:campaign.move(-campaignRows(),campaignRows());break;
                case SDLK_PAGEDOWN:campaign.move(campaignRows(),campaignRows());break;
                case SDLK_RETURN:case SDLK_SPACE:campaign.activate();break;
                case SDLK_ESCAPE:campaign.close();break;
                default:break;
                }
            } else if (event.type==SDL_MOUSEWHEEL) campaign.move(-event.wheel.y,campaignRows());
            else if (event.type==SDL_MOUSEBUTTONDOWN) {
                if (event.button.button==SDL_BUTTON_RIGHT) campaign.close();
                else if (event.button.button==SDL_BUTTON_LEFT && fileDialog()) {
                    const auto o=campaign.barMenu ? SDL_Point{0,0} : setupOrigin();const int index=fileMenu().hit(event.button.x-o.x,event.button.y-o.y);
                    if (index>=0) {campaign.selected=index;campaign.activate();}
                }
                else if (event.button.button==SDL_BUTTON_LEFT && event.button.x>=r.x+4 && event.button.x<r.x+r.w-4) {
                    const int y=event.button.y-r.y;
                    if (y>=18+pictureHeight() && y<18+pictureHeight()+campaignRows()*12) {
                        const int index=campaign.first+(y-18-pictureHeight())/12;
                        if (index<int(campaign.rows.size())) {campaign.selected=index;campaign.activate();}
                    } else if (y>=r.h-12 && y<r.h) campaign.close();
                }
            }
        } else if (replayPage!=ReplayPage::Closed) {
            const bool key=event.type==SDL_KEYDOWN && !event.key.repeat;
            const bool click=event.type==SDL_MOUSEBUTTONDOWN && event.button.button==SDL_BUTTON_LEFT;
            const auto sym=key ? event.key.keysym.sym : SDLK_UNKNOWN;
            if (key && keys.isBound(Action::Save,event.key.keysym.scancode)) saveSession();
            else if (key && keys.isBound(Action::Load,event.key.keysym.scancode)) loadSession();
            else if (replayPage==ReplayPage::Choose) {
                if (sym==SDLK_UP || sym==SDLK_DOWN) replayChoice=(replayChoice+(sym==SDLK_UP ? 3 : 1))%4;
                else if (sym==SDLK_ESCAPE) {replayPage=ReplayPage::Closed;flushConfirmations();}
                else if (sym==SDLK_RETURN || sym==SDLK_SPACE) {chooseReplay();flushConfirmations();}
                else if (click) {
                    const auto r=replayRect();const int x=event.button.x-r.x,y=event.button.y-r.y-20;
                    if (x>=4 && x<r.w-4 && y>=0 && y<48) {replayChoice=y/12;chooseReplay();flushConfirmations();}
                }
            } else if (replayPage==ReplayPage::Error) {if (key || click) openReplay();}
            else if (sym==SDLK_ESCAPE) {openReplay();flushConfirmations();}
        } else if (reportPage!=ReportPage::Closed) {
            const bool key=event.type==SDL_KEYDOWN && !event.key.repeat;
            const bool click=event.type==SDL_MOUSEBUTTONDOWN && event.button.button==SDL_BUTTON_LEFT;
            const auto sym=key ? event.key.keysym.sym : SDLK_UNKNOWN;
            if (key && keys.isBound(Action::Save,event.key.keysym.scancode)) saveSession();
            else if (key && keys.isBound(Action::Load,event.key.keysym.scancode)) loadSession();
            else if (reportPage==ReportPage::Intelligence && (key || click)) {
                int index=sym>=SDLK_1 && sym<=SDLK_7 ? int(sym-SDLK_1) : -1;
                if (click) {
                    const int w=std::min(width,height*320/200),h=w*200/320;
                    const int x=event.button.x-(width-w)/2,y=event.button.y-(height-h)/2;
                    if (x>=0 && x<w && h>0 && y>=0 && y<h && x*320/w>281 && y*200/h>=28)
                        index=(y*200/h-28)/24;
                }
                const auto owners=intelligenceOwners(game);
                if (index>=0 && size_t(index)<owners.size() && owners[index] && game.embassies().count(owners[index])) dossier(owners[index]);
                else openReport(ReportPage::Closed);
                flushConfirmations();
            } else if (reportPage==ReportPage::Dossier && (key || click)) {
                openReport(dossierFromOverview ? ReportPage::Intelligence : ReportPage::Closed);flushConfirmations();
            }
            else if (key || click) {
                if (sym!=SDLK_ESCAPE && reportSheet+1<reportPageCount(reportPage,game)) {
                    ++reportSheet;paintedReport=ReportPage::Closed;draw();continue;
                }
                if (reportPage==ReportPage::Military) {openReport(ReportPage::Losses);draw();continue;}
                const bool afterGraph=endingGraph;
                endingGraph=false;
                openReport(afterGraph && rules.civilizationScore.enabled ? ReportPage::Score : ReportPage::Closed);
                if (afterGraph && game.outcome()!=GameOutcome::Retired) openReplay();
                flushConfirmations();
            }
        } else if (famePage!=FamePage::Closed) {
            const bool key=event.type==SDL_KEYDOWN && !event.key.repeat;
            const bool click=event.type==SDL_MOUSEBUTTONDOWN && event.button.button==SDL_BUTTON_LEFT;
            if (key && keys.isBound(Action::Save,event.key.keysym.scancode) && !startup.open()) saveSession();
            else if (key && keys.isBound(Action::Load,event.key.keysym.scancode) && !startup.open()) loadSession();
            else if (key || click) {
                if (famePage==FamePage::Error && key && event.key.keysym.sym==SDLK_r) showFame(startup.open(),fameRetryClear);
                else if (famePage==FamePage::History) famePage=FamePage::Table;
                else {
                    const int w=std::min(width,height*320/200),h=w*200/320;
                    const int mx=click ? (event.button.x-(width-w)/2)*320/w : -1,my=click ? (event.button.y-(height-h)/2)*200/h : -1;
                    const bool hitClear=click && mx>=236 && mx<=296 && my>=187 && my<=197;
                    if (famePage==FamePage::Table && fameSlot && ((key && event.key.keysym.sym==SDLK_c) || hitClear))
                        showFame(false,true);
                    else {famePage=FamePage::Closed;flushConfirmations();}
                }
            }
        } else if (!civilWarNotices.empty()) {
            if ((event.type==SDL_KEYDOWN && !event.key.repeat && (event.key.keysym.sym==SDLK_RETURN ||
                 event.key.keysym.sym==SDLK_ESCAPE || event.key.keysym.sym==SDLK_SPACE)) ||
                (event.type==SDL_MOUSEBUTTONDOWN && event.button.button==SDL_BUTTON_LEFT)) civilWarNotices.pop_front();
        } else if (startup.open()) {
            using Step=Startup::Step;
            if (event.type==SDL_TEXTINPUT) {startup.input(event.text.text,limits);setupMessage.clear();}
            else if (event.type==SDL_KEYDOWN && !event.key.repeat) {
                const auto key=event.key.keysym.sym;
                if (key==SDLK_RETURN || key==SDLK_KP_ENTER || (key==SDLK_SPACE && !startup.naming())) chooseStartup();
                else if (key==SDLK_ESCAPE) {
                    if (startup.step==Step::Difficulty) {startup.selected=0;chooseStartup();}
                    else if (startup.step==Step::Civilization && startup.competitionAvailable) {
                        try {
                            startup.customIdentity(rules,game.customIdentity(options.seed,startup.world,startup.competition));
                            SDL_StartTextInput();
                        } catch (const std::exception& ex) {setupMessage=locale.text("setup.failed");std::cerr<<ex.what()<<'\n';}
                    } else if (startup.naming()) chooseStartup();
                    else if (startup.step==Step::Main || startup.step==Step::Size) startup.back();
                } else if (startup.naming() && (key==SDLK_LEFT || key==SDLK_RIGHT || key==SDLK_HOME || key==SDLK_END)) {
                    startup.moveCaret(key==SDLK_LEFT ? -1 : key==SDLK_RIGHT ? 1 : key==SDLK_HOME ? -100 : 100);
                } else if (startup.naming() && key==SDLK_INSERT) startup.insertBlank(limits);
                else if (startup.naming() && key==SDLK_DELETE) startup.eraseCharacter(false);
                else if (key==SDLK_BACKSPACE) {
                    if (startup.naming()) startup.backspace();else startup.back();
                } else if (key==SDLK_TAB && startup.step==Step::LandMass && startup.sizesAvailable) startup.openSize();
                else if (key==SDLK_UP || key==SDLK_DOWN) startup.move(key==SDLK_DOWN ? 1 : -1,rules);
                else if (startup.step==Step::Main && rules.generation.native &&
                    (key==SDLK_n || key==SDLK_l || key==SDLK_e || key==SDLK_c)) {
                    startup.selected=key==SDLK_n ? 0 : key==SDLK_l ? 1 : key==SDLK_e ? 2 : 3;chooseStartup();
                } else if (!startup.naming() && key>=SDLK_a && key<=SDLK_z) {
                    const auto menu=startupMenu();
                    for (size_t n=1;n<=menu.items.size();++n) {
                        const size_t i=(startup.selected+n)%menu.items.size();
                        if (!menu.items[i].empty() && SDL_tolower(static_cast<unsigned char>(menu.items[i][0]))==key) {startup.selected=i;break;}
                    }
                }
            } else if (event.type==SDL_MOUSEWHEEL) startup.move(event.wheel.y<0 ? 1 : event.wheel.y>0 ? -1 : 0,rules);
            else if (event.type==SDL_MOUSEBUTTONDOWN && event.button.button==SDL_BUTTON_LEFT) {
                const auto o=setupOrigin();const int x=event.button.x-o.x,y=event.button.y-o.y;
                if (x>=0 && x<setupWidth && y>=0 && y<std::max(setupHeight,setupFooter()+8)) {
                    if (startup.naming()) chooseStartup();
                    else if (startup.step==Step::Difficulty && x<135 && y<setupHeight) {
                        startup.selected=size_t(std::clamp((y-12)/35,0,4));chooseStartup();
                    } else if (startup.step==Step::LandMass && startup.sizesAvailable && y>=setupFooter()-2 && y<setupFooter()+8 && x<100) startup.openSize();
                    else if (startup.step==Step::Main && y>=setupFooter()-2 && y<setupFooter()+8 && (x>=285 || (startup.resume && x<70))) {
                        startup.selected=x>=285 ? startup.rows(rules)-1 : startup.hallRow()+1;chooseStartup();
                    } else if (const int row=startupMenu().hit(x,y);row>=0) {startup.selected=size_t(row);chooseStartup();}
                }
            }
        } else if(retirementWarning) {
            if (event.type==SDL_KEYDOWN && !event.key.repeat && keys.isBound(Action::Save,event.key.keysym.scancode)) saveSession();
            else if (event.type==SDL_KEYDOWN && !event.key.repeat && keys.isBound(Action::Load,event.key.keysym.scancode)) loadSession();
            else if ((event.type==SDL_KEYDOWN && !event.key.repeat && (keys.isBound(Action::Continue,event.key.keysym.scancode) || event.key.keysym.sym==SDLK_ESCAPE)) ||
                     (event.type==SDL_MOUSEBUTTONDOWN && event.button.button==SDL_BUTTON_LEFT)) {
                retirementWarning=false;flushConfirmations();
            }
        } else if(game.awaitingYearLimitChoice()) {
            auto decide=[&](int row) {
                if (!order({Order::YearLimitChoice,0,0,0,row ? "continue" : "finish"})) return;
                turnFlow.reset();flushConfirmations();
                if (row) {endingSceneSeen=advertSeen=false;fameAttempted=false;resumeResearchChoice();queueProductionAttention();showProductionAttention();}
            };
            if (event.type==SDL_KEYDOWN && !event.key.repeat) {
                const auto key=event.key.keysym.scancode;
                if (keys.isBound(Action::Save,key)) saveSession();
                else if (keys.isBound(Action::Load,key)) loadSession();
                else if (key==SDL_SCANCODE_UP || key==SDL_SCANCODE_DOWN) yearLimitIndex=1-yearLimitIndex;
                else if (key==SDL_SCANCODE_ESCAPE) decide(0);
                else if (keys.isBound(Action::Continue,key)) decide(yearLimitIndex);
            } else if (event.type==SDL_MOUSEBUTTONDOWN && event.button.button==SDL_BUTTON_LEFT) {
                const auto r=endingRect();const int y=event.button.y-(r.y+r.h-32);
                if (event.button.x>=r.x+4 && event.button.x<r.x+r.w-4 && y>=0 && y<24) decide(y/12);
            }
        } else if(game.gameOver()) {
            auto endingAction=[&](int action) {
                if(action==0) {startup.begin(game,true);setupMessage.clear();}
                else if(action==1) loadSession();
                else {leaveAfterAd=true;endgame.open(EndgameView::Advertisement);}
            };
            if(event.type==SDL_KEYDOWN && !event.key.repeat) {
                const auto key=event.key.keysym.scancode;
                if(keys.isBound(Action::Save,key)) saveSession();
                else if(keys.isBound(Action::Load,key)) endingAction(1);
                else if(keys.isBound(Action::New,key)) endingAction(0);
                else if(keys.isBound(Action::Quit,key)) endingAction(2);
            } else if(event.type==SDL_MOUSEBUTTONDOWN && event.button.button==SDL_BUTTON_LEFT) {
                const auto r=endingRect();const int row=(event.button.y-(r.y+r.h-42))/12;
                if(event.button.x>=r.x+4 && event.button.x<r.x+r.w-4 && event.button.y>=r.y+r.h-42 && row>=0 && row<3) endingAction(row);
            }
        } else if (ordersMenuOpen) {
            const bool key=event.type==SDL_KEYDOWN && !event.key.repeat;
            const auto menu=ordersLayout();
            const bool up=key && event.key.keysym.sym==SDLK_UP,down=key && event.key.keysym.sym==SDLK_DOWN;
            if (up || down) {
                const int n=int(mapOrders.size());
                do {ordersRow=(ordersRow+n+(up ? -1 : 1))%n;} while (!mapOrders[size_t(ordersRow)].enabled);
            } else if (key && event.key.keysym.sym==SDLK_ESCAPE) ordersMenuOpen=false;
            else if ((key && event.key.keysym.sym==SDLK_RETURN) || event.type==SDL_MOUSEBUTTONDOWN) {
                const int row=key ? ordersRow : event.button.button==SDL_BUTTON_LEFT ? menu.hit(event.button.x,event.button.y) : -1;
                if (row<0) ordersMenuOpen=false;
                else if (mapOrders[size_t(row)].enabled) {
                    ordersMenuOpen=false;
                    const auto choice=*mapOrders[size_t(row)].order;
                    if (choice==Order::GoTo) beginGoTo();
                    else if (choice==Order::Wait) choose(true);
                    else if (choice==Order::FoundCity && game.unit(selected) && !game.cityAt(game.unit(selected)->x,game.unit(selected)->y)) {
                        name=game.suggestedCityName();nameEdited=false;nameCursor=0;renameCity=0;naming=true;SDL_StartTextInput();
                    } else order({choice});
                }
            }
        } else if (pickingGoTo) {
            if (event.type==SDL_KEYDOWN && !event.key.repeat) {
                const auto key=event.key.keysym.scancode;
                if (event.key.keysym.sym==SDLK_ESCAPE) {endGoToPick();message=locale.text("notice.goto_cancelled");}
                else if (event.key.keysym.sym==SDLK_RETURN) {endGoToPick();order({mapOrder,0,focusX,focusY});}
                else if (keys.isBound(Action::Load,key)) {endGoToPick();loadSession();}
                else if (keys.isBound(Action::Save,key)) saveSession();
                else for (int i=0;i<8;++i) if (keys.isBound(Action(i),key)) {
                    const auto [dx,dy]=keyDirections[size_t(i)];
                    focusX=std::clamp(view.wrap(int64_t(focusX)+dx),0,rules.width-1);
                    focusY=std::clamp(focusY+dy,0,rules.height-1);
                    if (!view.contains(focusX,focusY)) view.center(focusX,focusY);
                    break;
                }
            } else if (event.type==SDL_MOUSEBUTTONDOWN) {
                const auto area=view.area(event.button.x,event.button.y);
                if (event.button.button==SDL_BUTTON_RIGHT) {endGoToPick();message=locale.text("notice.goto_cancelled");}
                else if (event.button.button==SDL_BUTTON_LEFT && area==MapArea::Minimap) {
                    std::tie(focusX,focusY)=view.minimapPoint(event.button.x,event.button.y);view.center(focusX,focusY);
                } else if (event.button.button==SDL_BUTTON_LEFT && area==MapArea::World) {
                    const auto point=view.worldPoint(event.button.x,event.button.y);
                    if (game.tile(point.first,point.second)) {endGoToPick();order({mapOrder,0,point.first,point.second});}
                }
            }
        } else if (worldMenuOpen) {
            const bool key=event.type==SDL_KEYDOWN && !event.key.repeat;
            const auto sym=key ? event.key.keysym.sym : SDLK_UNKNOWN;
            const bool click=event.type==SDL_MOUSEBUTTONDOWN && event.button.button==SDL_BUTTON_LEFT;
            const auto menu=barLayout(true);
            if (key && keys.isBound(Action::Save,event.key.keysym.scancode)) saveSession();
            else if (key && keys.isBound(Action::Load,event.key.keysym.scancode)) loadSession();
            else if (sym==SDLK_UP || sym==SDLK_DOWN) {
                do {worldRow=(worldRow+int(worldReports.size())+(sym==SDLK_UP ? -1 : 1))%int(worldReports.size());} while (menu.disabled[size_t(worldRow)]);
            } else if (sym==SDLK_RETURN || click) {
                const int row=click ? menu.hit(event.button.x,event.button.y) : worldRow;
                if (row>=0 && !menu.disabled[size_t(row)]) {
                    const auto page=worldReports[size_t(row)];
                    if (page==ReportPage::Spaceships) endgame.inspect(game);else openReport(page);
                }
                worldMenuOpen=false;flushConfirmations();
            } else if (sym==SDLK_ESCAPE || (key && keys.isBound(Action::WorldMenu,event.key.keysym.scancode))) worldMenuOpen=false;
        } else if (game.governmentChoice() || revolutionConfirm || gameMenuOpen) {
            auto selectGovernment=[&]() {
                const auto choices=game.governmentChoices();
                if (governmentIndex<choices.size() && order({Order::Government,0,0,0,choices[governmentIndex]})) {governmentIndex=0;flushConfirmations();}
            };
            auto confirmRevolution=[&]() {
                if (confirmIndex) order({Order::Government,0,0,0,"revolution"});
                revolutionConfirm=false;governmentIndex=0;flushConfirmations();
            };
            auto selectMenu=[&]() {
                if (!menuEnabled(menuIndex)) return;
                gameMenuOpen=false;
                if (menuIndex==0 || menuIndex==1) openRatePicker(menuIndex==0 ? 1 : 0);
                else if (menuIndex==2) beginFind();
                else if (menuIndex==3) openPreferences(0);
                else if (menuIndex==4) fileDrive(true);
                else if (menuIndex==5) {revolutionConfirm=true;confirmIndex=0;}
                else if (menuIndex==7 || menuIndex==8) confirmExit(menuIndex==7);
                else if (menuIndex==9) {openReplay();flushConfirmations();}
            };
            if (event.type==SDL_KEYDOWN && !event.key.repeat) {
                const auto key=event.key.keysym.sym;
                if (keys.isBound(Action::Save,event.key.keysym.scancode)) saveSession();
                else if (keys.isBound(Action::Load,event.key.keysym.scancode)) loadSession();
                else if (game.governmentChoice()) {
                    const auto count=game.governmentChoices().size();
                    if (key==SDLK_RETURN) selectGovernment();
                    else if (key==SDLK_UP && governmentIndex) --governmentIndex;
                    else if (key==SDLK_DOWN && governmentIndex+1<count) ++governmentIndex;
                } else if (revolutionConfirm) {
                    if (key==SDLK_ESCAPE) {revolutionConfirm=false;flushConfirmations();}
                    else if (key==SDLK_UP || key==SDLK_DOWN) confirmIndex=1-confirmIndex;
                    else if (key==SDLK_RETURN) confirmRevolution();
                } else if (key==SDLK_ESCAPE || keys.isBound(Action::GameMenu,event.key.keysym.scancode)) {gameMenuOpen=false;flushConfirmations();}
                else if (key==SDLK_RETURN) selectMenu();
                else if (key==SDLK_UP || key==SDLK_DOWN) {
                    do {menuIndex=(menuIndex+(key==SDLK_DOWN ? 1 : gameMenuRows-1))%gameMenuRows;} while (!menuEnabled(menuIndex));
                }
            } else if (event.type==SDL_MOUSEBUTTONDOWN && event.button.button==SDL_BUTTON_LEFT) {
                const int x=event.button.x,y=event.button.y;
                if (game.governmentChoice()) {
                    const auto o=setupOrigin();const int row=governmentMenu(false).hit(x-o.x,y-o.y);
                    if (row>=0) {governmentIndex=size_t(row);selectGovernment();}
                } else if (revolutionConfirm) {
                    const auto o=setupOrigin();const int row=governmentMenu(true).hit(x-o.x,y-o.y);
                    if (row>=0) {confirmIndex=row;confirmRevolution();}
                } else if (const int row=barLayout(false).hit(x,y);row>=0) {menuIndex=row;selectMenu();}
                else gameMenuOpen=false;
            }
        } else if (game.audience().owner>=0) {
            const auto key=event.type==SDL_KEYDOWN ? event.key.keysym.sym : SDLK_UNKNOWN;
            auto answer=[&](bool receive) {
                const auto old=game.audience();const bool proposal=old.received && (old.offer=="peace" || old.offer=="tribute");
                const bool accepted=order({proposal ? Order::Peace : Order::Audience,0,old.owner,0,
                    proposal ? (receive ? "accept" : "reject") : game.audienceCanNegotiate() && receive ? "terms" : old.terms() && old.received && receive ? (old.offer=="exchange" ? "trade" : "accept") : old.received ? "leave" : receive ? "receive" : "decline"});
                if(accepted && (game.audience().owner!=old.owner || game.audience().offer!=old.offer || game.audience().received!=old.received)) {
                    flushConfirmations();
                    SDL_FilterEvents([](void*,SDL_Event* queued) {
                        if(queued->type==SDL_MOUSEBUTTONDOWN && queued->button.button==SDL_BUTTON_LEFT) return 0;
                        return queued->type==SDL_KEYDOWN && (queued->key.keysym.sym==SDLK_y || queued->key.keysym.sym==SDLK_n) ? 0 : 1;
                    },nullptr);
                }
            };
            if (game.audience().paymentNotice() && !audienceGreeting) {
                const bool click=event.type==SDL_MOUSEBUTTONDOWN && event.button.button==SDL_BUTTON_LEFT;
                if (click || (event.type==SDL_KEYDOWN && !event.key.repeat && (key==SDLK_RETURN || key==SDLK_SPACE || key==SDLK_ESCAPE))) {
                    order({Order::Audience,0,game.audience().owner,0,"acknowledge"});flushConfirmations();draw();continue;
                }
                if (event.type==SDL_KEYDOWN && !keys.isBound(Action::Save,event.key.keysym.scancode) &&
                    !keys.isBound(Action::Load,event.key.keysym.scancode) && !keys.isBound(Action::Quit,event.key.keysym.scancode)) continue;
            }
            if (audienceMessage()) {
                const bool click=event.type==SDL_MOUSEBUTTONDOWN && event.button.button==SDL_BUTTON_LEFT;
                if (click || key==SDLK_RETURN || key==SDLK_SPACE || key==SDLK_ESCAPE) {
                    answer(key!=SDLK_ESCAPE && game.audienceCanNegotiate());draw();continue;
                }
            }
            auto selectMeeting=[&](int index) {
                if (!game.audience().received && index==2) {audienceChoice=0;dossier(game.audience().owner);}
                else if (!game.audience().received) answer(index==0);
                else answer(index==1);
            };
            if (audienceGreeting && ((event.type==SDL_KEYDOWN && !event.key.repeat &&
                (key==SDLK_RETURN || key==SDLK_SPACE || key==SDLK_ESCAPE)) ||
                (event.type==SDL_MOUSEBUTTONDOWN && event.button.button==SDL_BUTTON_LEFT))) {
                audienceGreeting=false;flushConfirmations();draw();continue;
            }
            if (audienceGreeting && event.type==SDL_KEYDOWN && !keys.isBound(Action::Save,event.key.keysym.scancode) &&
                !keys.isBound(Action::Load,event.key.keysym.scancode) && !keys.isBound(Action::Quit,event.key.keysym.scancode)) {draw();continue;}
            const bool proposal=game.audience().received && (game.audience().offer=="peace" || game.audience().offer=="tribute" || game.audience().terms() || game.audienceCanNegotiate());
            if (event.type==SDL_KEYDOWN && !event.key.repeat) {
                if (keys.isBound(Action::Save,event.key.keysym.scancode)) {
                    const bool saved=writeSession(slot);message=locale.text(saved ? "notice.saved" : "notice.save_failed");
                    if (!saved) std::cerr<<error<<'\n';
                } else if (keys.isBound(Action::Load,event.key.keysym.scancode)) loadSession();
                else if (!game.treatyChoices().empty()) {
                    const auto choices=courtOptions();
                    if (key==SDLK_ESCAPE) {
                        if (game.audience().offer=="partners") order({Order::Audience,0,game.audience().owner,0,"back"});
                        else answer(false);
                    } else if (key==SDLK_UP || key==SDLK_DOWN) {
                        const int step=key==SDLK_UP ? -1 : 1;
                        for (int n=audienceChoice+step;n>=0 && n<int(choices.size());n+=step)
                            if (!choices[size_t(n)].first.empty()) {audienceChoice=n;break;}
                    } else if ((key==SDLK_RETURN || key==SDLK_SPACE) && audienceChoice<int(choices.size()) && !choices[size_t(audienceChoice)].first.empty())
                        order({Order::Audience,0,game.audience().owner,0,choices[size_t(audienceChoice)].first});
                } else if (game.audience().offer=="advances") {
                    const auto options=game.audienceAdvances();
                    if (key==SDLK_UP || key==SDLK_DOWN) audienceChoice=std::clamp(audienceChoice+(key==SDLK_UP ? -1 : 1),0,int(options.size())-1);
                    else if (key==SDLK_RETURN || key==SDLK_SPACE) order({Order::Audience,0,game.audience().owner,0,rules.technologies[size_t(options.at(size_t(audienceChoice)))].id});
                } else if (key==SDLK_ESCAPE) answer(false);
                else if (key==SDLK_RETURN || key==SDLK_SPACE) selectMeeting(audienceChoice);
                else if ((!game.audience().received || proposal) && (key==SDLK_UP || key==SDLK_DOWN)) {
                    const int count=int(audienceMenu().items.size());
                    if (count) audienceChoice=(audienceChoice+count+(key==SDLK_UP ? -1 : 1))%count;
                }
                else if (!game.audience().received && (key==SDLK_y || key==SDLK_n)) answer(key==SDLK_y);
                else if (keys.isBound(Action::Quit,event.key.keysym.scancode)) running=false;
            } else if (event.type==SDL_MOUSEBUTTONDOWN && event.button.button==SDL_BUTTON_LEFT) {
                if (!game.treatyChoices().empty()) {
                    const auto origin=setupOrigin();const int hit=exchangeMenu().hit(event.button.x-origin.x,event.button.y-origin.y);
                    const auto choices=courtOptions();
                    if (hit>=0 && hit<int(choices.size()) && !choices[size_t(hit)].first.empty())
                        order({Order::Audience,0,game.audience().owner,0,choices[size_t(hit)].first});
                    draw();continue;
                } else if (game.audience().offer=="advances") {
                    const auto o=setupOrigin();const int n=exchangeMenu().hit(event.button.x-o.x,event.button.y-o.y);
                    if (n>=0) order({Order::Audience,0,game.audience().owner,0,rules.technologies[size_t(game.audienceAdvances().at(size_t(n)))].id});
                    draw();continue;
                }
                const auto origin=setupOrigin();
                const int row=audienceMenu().hit(event.button.x-origin.x,event.button.y-origin.y);
                if (row>=0) selectMeeting(row);
            }
        } else if (memorialOpen) {
            if (event.type == SDL_KEYDOWN && !event.key.repeat &&
                (event.key.keysym.sym == SDLK_ESCAPE || event.key.keysym.sym == SDLK_RETURN)) memorialOpen = false;
        } else if (populationOpen) {
            if (event.type==SDL_KEYDOWN && (event.key.keysym.sym==SDLK_RETURN || event.key.keysym.sym==SDLK_ESCAPE)) populationOpen=false;
        } else if (researchOpen) {
            if (event.type==SDL_KEYDOWN && !event.key.repeat) {
                const auto key=event.key.keysym.sym;
                if (keys.isBound(Action::Save,event.key.keysym.scancode)) {
                    const bool saved=writeSession(slot);message=locale.text(saved ? "notice.saved" : "notice.save_failed");
                } else if (keys.isBound(Action::Load,event.key.keysym.scancode)) loadSession();
                else if (key==SDLK_ESCAPE) {
                    if (!technologyChoices.empty() && (game.needsResearchChoice() || game.conquestChoice() || game.freeAdvances())) {
                        technologyIndex=0;selectTechnology();
                    } else researchOpen=false;
                }
                else if (key==SDLK_F1 || (key==SDLK_h && (event.key.keysym.mod&KMOD_ALT))) scienceHelp();
                else if (key==SDLK_RETURN || key==SDLK_KP_ENTER || key==SDLK_SPACE) selectTechnology();
                else if (!technologyChoices.empty() && (key==SDLK_UP || key==SDLK_DOWN || key==SDLK_PAGEUP || key==SDLK_PAGEDOWN)) {
                    const int64_t delta=(key==SDLK_UP || key==SDLK_PAGEUP ? -1 : 1)*int64_t(key==SDLK_PAGEUP || key==SDLK_PAGEDOWN ? scienceMenu().visible : 1);
                    technologyIndex=size_t(std::clamp<int64_t>(int64_t(technologyIndex)+delta,0,int64_t(technologyChoices.size())-1));
                }
            } else if (event.type==SDL_MOUSEWHEEL && !technologyChoices.empty()) {
                technologyIndex=size_t(std::clamp<int64_t>(int64_t(technologyIndex)-event.wheel.y,0,int64_t(technologyChoices.size())-1));
            } else if (event.type==SDL_MOUSEBUTTONDOWN) {
                const auto o=setupOrigin();const auto menu=scienceMenu();
                const int row=menu.hit(event.button.x-o.x,event.button.y-o.y);
                if (row>=0) technologyIndex=size_t(row);
                if (event.button.button==SDL_BUTTON_RIGHT) scienceHelp();
                else if (row>=0 && event.button.button==SDL_BUTTON_LEFT) selectTechnology();
            }
        } else if (ratesOpen && rateSelection>=0) {
            const auto menu=rateMenu();
            auto acceptRate=[&]() {
                draftRates[size_t(rateIndex)]=rateSelection;
                order({Order::TradeRates,0,draftRates[0],draftRates[1]});rateSelection=-1;ratesOpen=false;
            };
            if (event.type==SDL_KEYDOWN && !event.key.repeat) {
                const auto key=event.key.keysym.sym;
                if (key==SDLK_ESCAPE) {rateSelection=-1;ratesOpen=false;}
                else if (key==SDLK_UP && rateSelection>0) --rateSelection;
                else if (key==SDLK_DOWN && rateSelection+1<int(menu.items.size())) ++rateSelection;
                else if (key==SDLK_RETURN) acceptRate();
            } else if (event.type==SDL_MOUSEMOTION || (event.type==SDL_MOUSEBUTTONDOWN && event.button.button==SDL_BUTTON_LEFT)) {
                const bool click=event.type==SDL_MOUSEBUTTONDOWN;const auto o=setupOrigin();
                const int row=menu.hit((click ? event.button.x : event.motion.x)-o.x,(click ? event.button.y : event.motion.y)-o.y);
                if (row>=0) {rateSelection=row;if (click) acceptRate();}
            }
        } else if (ratesOpen) {
            if (event.type==SDL_KEYDOWN && !event.key.repeat) {
                const auto key=event.key.keysym.sym;
                if (key==SDLK_ESCAPE) ratesOpen=false;
                else if (key==SDLK_RETURN) { order({Order::TradeRates,0,draftRates[0],draftRates[1]});ratesOpen=false; }
                else if (key==SDLK_UP || key==SDLK_DOWN) rateIndex=1-rateIndex;
                else if (key==SDLK_LEFT || key==SDLK_RIGHT) adjustRate(key==SDLK_LEFT ? -1 : 1);
            } else if (event.type==SDL_MOUSEBUTTONDOWN && event.button.button==SDL_BUTTON_LEFT) {
                const int x=event.button.x,y=event.button.y;
                if (x>=cityX+cityWidth-60 && x<cityX+cityWidth-8 && y>=cityY+cityHeight-18 && y<cityY+cityHeight-4) {
                    order({Order::TradeRates,0,draftRates[0],draftRates[1]});ratesOpen=false;
                }
                for (int i=0;i<2;++i) if (y>=cityY+36+i*18 && y<cityY+52+i*18) {
                    rateIndex=i;
                    if (x>=cityX+cityWidth-56 && x<cityX+cityWidth-32) adjustRate(-1);
                    else if (x>=cityX+cityWidth-32 && x<cityX+cityWidth-8) adjustRate(1);
                }
            }
        } else if (naming) {
            if (game.pendingTribe() && event.type==SDL_KEYDOWN && keys.isBound(Action::Save,event.key.keysym.scancode)) saveSession();
            auto nextLetter=[&](size_t at) {
                uint32_t code=0;if (at<name.size()) scrp::Utf8::next(name,at,code);return at;
            };
            auto previousLetter=[&](size_t at) {
                if (at) --at;
                while (at && (static_cast<unsigned char>(name[at])&0xc0)==0x80) --at;
                return at;
            };
            const auto inputLimit=findingCity ? std::optional<uint64_t>(16) : limits.cityNameBytes;
            if (event.type==SDL_TEXTINPUT) {
                const std::string input=event.text.text;
                for (size_t pos=0;pos<input.size();) {
                    const auto start=pos;uint32_t code=0;
                    if (!scrp::Utf8::next(input,pos,code)) break;
                    if (code<32 || code==127) continue;
                    const auto end=nextLetter(nameCursor);
                    const auto length=nameEdited ? name.size()-(end-nameCursor) : 0;
                    if (!Limits::allows(inputLimit,length+pos-start)) continue;
                    if (!nameEdited) {name.clear();nameCursor=0;nameEdited=true;}
                    name.replace(nameCursor,nextLetter(nameCursor)-nameCursor,input,start,pos-start);nameCursor+=pos-start;
                }
            }
            if (event.type==SDL_KEYDOWN && !event.key.repeat) {
                switch (event.key.keysym.sym) {
                    case SDLK_LEFT:nameCursor=previousLetter(nameCursor);nameEdited=true;break;
                    case SDLK_RIGHT:nameCursor=nextLetter(nameCursor);nameEdited=true;break;
                    case SDLK_HOME:nameCursor=0;nameEdited=true;break;
                    case SDLK_END:nameCursor=name.size();nameEdited=true;break;
                    case SDLK_INSERT:
                        if (Limits::allows(inputLimit,name.size()+1)) name.insert(nameCursor,1,' ');
                        nameEdited=true;break;
                    case SDLK_DELETE:
                        if (nameCursor<name.size()) {name.erase(nameCursor,nextLetter(nameCursor)-nameCursor);
                            if (nameCursor<name.size()) name.replace(nameCursor,nextLetter(nameCursor)-nameCursor," ");}
                        nameEdited=true;break;
                    case SDLK_BACKSPACE: {
                        const auto previous=previousLetter(nameCursor);name.erase(previous,nameCursor-previous);nameCursor=previous;nameEdited=true;break;
                    }
                    default:break;
                }
                if (event.key.keysym.sym == SDLK_ESCAPE) {
                    if (!findingCity && !renameCity) game.cancelCityNaming();
                    findingCity=false;
                    if (game.pendingTribe()) order({Order::Skip});
                    naming = false;renameCity=0;SDL_StopTextInput();
                }
            }
            const bool accepted=(event.type==SDL_KEYDOWN && !event.key.repeat && event.key.keysym.sym==SDLK_RETURN) ||
                (event.type==SDL_MOUSEBUTTONDOWN && event.button.button==SDL_BUTTON_LEFT &&
                 CityScreen::contains({width/2-80,height/2-20,160,32},event.button.x,event.button.y));
            if (accepted && findingCity) {
                findingCity=naming=false;SDL_StopTextInput();
                if (const auto* found=findKnownCity(game,name)) {focusX=found->x;focusY=found->y;view.center(focusX,focusY);}
                else {campaign.show(locale.text("info.unknown_city"),{});campaign.messageAt={82,80};}
            } else if (accepted && !name.empty() && order({renameCity ? Order::RenameCity : Order::FoundCity,0,0,0,name,renameCity})) {
                naming=false;renameCity=0;SDL_StopTextInput();
            }
        } else if (unitPickerOpen) {
            if (event.type==SDL_KEYDOWN && !event.key.repeat) {
                if (event.key.keysym.sym==SDLK_ESCAPE) unitPickerOpen=false;
                else if (event.key.keysym.sym==SDLK_RETURN || event.key.keysym.sym==SDLK_SPACE) activatePicked();
                else if (event.key.keysym.sym==SDLK_UP && pickerIndex) --pickerIndex;
                else if (event.key.keysym.sym==SDLK_DOWN && pickerIndex+1<pickerUnits.size()) ++pickerIndex;
            } else if (event.type==SDL_MOUSEWHEEL) {
                if (event.wheel.y>0 && pickerIndex) --pickerIndex;
                else if (event.wheel.y<0 && pickerIndex+1<pickerUnits.size()) ++pickerIndex;
            } else if (event.type==SDL_MOUSEBUTTONDOWN) {
                const int x=event.button.x,y=event.button.y;
                const auto bounds=pickerRect();
                if (event.button.button==SDL_BUTTON_LEFT && x>bounds.x && x<bounds.x+bounds.w && y>=bounds.y+5 && y<bounds.y+bounds.h) {
                    pickerIndex=pickerFirst()+size_t((y-bounds.y-5)/16);
                    activatePicked();
                } else unitPickerOpen=false;
            }
        } else if (productionHelpOpen) {
            const auto rows=productionHelpRows(),last=productionHelpLines.size()>rows ? productionHelpLines.size()-rows : 0;
            auto move=[&](int64_t delta) {productionHelpFirst=size_t(std::clamp<int64_t>(int64_t(productionHelpFirst)+delta,0,int64_t(last)));};
            if (event.type==SDL_KEYDOWN && !event.key.repeat) {
                const auto key=event.key.keysym.sym;
                if (key==SDLK_ESCAPE || key==SDLK_RETURN || key==SDLK_h || key==SDLK_F1) productionHelpOpen=false;
                else if (key==SDLK_UP) move(-1);
                else if (key==SDLK_DOWN) move(1);
                else if (key==SDLK_PAGEUP) move(-int64_t(rows));
                else if (key==SDLK_PAGEDOWN) move(int64_t(rows));
                else if (key==SDLK_HOME) productionHelpFirst=0;
                else if (key==SDLK_END) productionHelpFirst=last;
            } else if (event.type==SDL_MOUSEWHEEL) move(-int64_t(event.wheel.y));
            else if (event.type==SDL_MOUSEBUTTONDOWN && event.button.button==SDL_BUTTON_LEFT) {
                const int w=std::min(300,width-16),h=std::min(240,height-16),x=(width-w)/2,y=(height-h)/2;
                if (event.button.x>=x+8 && event.button.x<x+w-8 && event.button.y>=y+h-28 && event.button.y<y+h-8) productionHelpOpen=false;
            }
        } else if (productionOpen) {
            bool confirm=false;
            auto move=[&](int64_t delta) {
                if (!productionOptions.empty()) productionIndex=size_t(std::clamp<int64_t>(int64_t(productionIndex)+delta,0,int64_t(productionOptions.size()-1)));
            };
            if (event.type==SDL_KEYDOWN && !event.key.repeat) {
                const auto key=event.key.keysym.sym;
                if (key==SDLK_ESCAPE) productionOpen=false;
                else if (key==SDLK_UP) move(-1);
                else if (key==SDLK_DOWN) move(1);
                else if (key==SDLK_PAGEUP) move(-int64_t(productionMenu().visible));
                else if (key==SDLK_PAGEDOWN) move(int64_t(productionMenu().visible));
                else if (key==SDLK_HOME) productionIndex=0;
                else if (key==SDLK_END && !productionOptions.empty()) productionIndex=productionOptions.size()-1;
                else if (key==SDLK_RETURN) confirm=true;
                else if ((key==SDLK_h || key==SDLK_F1) && !productionOptions.empty()) openProductionHelp(productionOptions[productionIndex]);
            } else if (event.type==SDL_MOUSEWHEEL) move(-int64_t(event.wheel.y));
            else if (event.type==SDL_MOUSEBUTTONDOWN && event.button.button==SDL_BUTTON_LEFT) {
                const auto menu=productionMenu();const auto o=setupOrigin();
                const int px=event.button.x-o.x,py=event.button.y-o.y;
                const int row=menu.hit(px,py);
                if (row>=0) {productionIndex=size_t(row);confirm=true;}
                else if (menu.help && px>=menu.x+menu.w-75 && px<menu.x+menu.w &&
                         py>=menu.y+menu.h-5 && py<menu.y+menu.h+2) openProductionHelp(productionOptions[productionIndex]);
            }
            if (confirm && !productionOptions.empty()) {
                if (productionOptions[productionIndex].empty()) {
                    buildingProducts=!buildingProducts;productsForPage(game.productionChoices(productionCity));productionIndex=0;
                } else {
                    order({Order::Production,0,0,0,productionOptions[productionIndex],productionCity});productionOpen=false;
                }
            }
        } else if (saleOpen) {
            bool confirm=false,cancel=false;
            if (event.type==SDL_KEYDOWN && !event.key.repeat) {
                const auto key=event.key.keysym.sym;
                if (key==SDLK_LEFT || key==SDLK_RIGHT || key==SDLK_UP || key==SDLK_DOWN || key==SDLK_TAB) saleConfirm=!saleConfirm;
                confirm=key==SDLK_y || (key==SDLK_RETURN && saleConfirm);
                cancel=key==SDLK_ESCAPE || key==SDLK_n || (key==SDLK_RETURN && (!saleConfirm || !saleQuote.allowed()));
            } else if (event.type==SDL_MOUSEBUTTONDOWN && event.button.button==SDL_BUTTON_LEFT) {
                const int row=menuHit(transactionMenu(true),event.button.x,event.button.y);
                confirm=row==1;cancel=row==0 || !saleQuote.allowed();
            }
            if (cancel) saleOpen=false;
            else if (confirm && saleQuote.allowed()) {order({Order::SellBuilding,0,0,0,saleBuilding,saleCity});saleOpen=false;}
        } else if (buildingsOpen) {
            const auto items=ownedBuildings();
            buildingIndex=items.empty() ? 0 : std::min(buildingIndex,items.size()-1);
            auto move=[&](int64_t delta) {if (!items.empty()) buildingIndex=size_t(std::clamp<int64_t>(int64_t(buildingIndex)+delta,0,int64_t(items.size()-1)));};
            if (event.type==SDL_KEYDOWN && !event.key.repeat) {
                const auto key=event.key.keysym.sym;
                if (key==SDLK_ESCAPE) buildingsOpen=false;
                else if (key==SDLK_UP) move(-1);
                else if (key==SDLK_DOWN) move(1);
                else if (key==SDLK_PAGEUP) move(-int64_t(buildingRows()));
                else if (key==SDLK_PAGEDOWN) move(int64_t(buildingRows()));
                else if (key==SDLK_HOME) buildingIndex=0;
                else if (key==SDLK_END && !items.empty()) buildingIndex=items.size()-1;
                else if ((key==SDLK_RETURN || key==SDLK_s) && !items.empty()) openSale(items[buildingIndex]);
            } else if (event.type==SDL_MOUSEWHEEL) move(-int64_t(event.wheel.y));
            else if (event.type==SDL_MOUSEBUTTONDOWN && event.button.button==SDL_BUTTON_LEFT) {
                const int w=std::min(300,width-16),h=std::min(240,height-16),x=(width-w)/2,y=(height-h)/2;
                if (event.button.x>=x+8 && event.button.x<x+w-8 && event.button.y>=y+30 && event.button.y<y+30+int(buildingRows())*14) {
                    const size_t index=buildingIndex/buildingRows()*buildingRows()+size_t((event.button.y-y-30)/14);
                    if (index<items.size() && (event.button.y-y-30)%14<12) {buildingIndex=index;openSale(items[index]);}
                } else if (event.button.x>=x && event.button.x<x+w && event.button.y>=y+h-30 && event.button.y<y+h) buildingsOpen=false;
            }
        } else if (purchaseOpen) {
            bool confirm=false,cancel=false;
            if (event.type==SDL_KEYDOWN && !event.key.repeat) {
                const auto key=event.key.keysym.sym;
                if (key==SDLK_UP || key==SDLK_DOWN || key==SDLK_TAB || key==SDLK_RIGHT || key==SDLK_LEFT) purchaseConfirm=!purchaseConfirm;
                confirm=key==SDLK_y || (key==SDLK_RETURN && purchaseConfirm && purchaseQuote.allowed());
                cancel=key==SDLK_ESCAPE || key==SDLK_n || (key==SDLK_RETURN && (!purchaseConfirm || !purchaseQuote.allowed()));
            } else if (event.type==SDL_MOUSEBUTTONDOWN && event.button.button==SDL_BUTTON_LEFT) {
                const int row=menuHit(transactionMenu(false),event.button.x,event.button.y);
                confirm=row==0;cancel=row==1 || !purchaseQuote.allowed();
            }
            if (cancel) purchaseOpen=false;
            else if (confirm && purchaseQuote.allowed()) {order({Order::BuyProduction,0,0,0,{},purchaseCity});purchaseOpen=false;}
        } else if (cityOpen) {
            if (selectedCity>=game.cities().size()) {cityOpen=false;draw();continue;}
            const auto& openCity=game.cities()[selectedCity];
            auto nextBuildings=[&]() {
                const auto count=cityBuildingList(game,openCity).size(),slots=cityScreen.buildingSlots();
                cityBuildingFirst=count-cityBuildingFirst>slots ? cityBuildingFirst+slots : 0;
            };
            if (event.type==SDL_KEYDOWN && !event.key.repeat) {
                const auto key=event.key.keysym.sym;const auto shift=(event.key.keysym.mod & (KMOD_SHIFT|KMOD_CAPS))!=0;
                if (cityCursor!=CityCursor::None) {
                    if (key==SDLK_ESCAPE) cityCursor=CityCursor::None;
                    else if (cityCursor==CityCursor::Tile) {
                        int dx=(key==SDLK_RIGHT || key==SDLK_KP_6 || key==SDLK_PAGEUP || key==SDLK_KP_9 || key==SDLK_PAGEDOWN || key==SDLK_KP_3)-
                               (key==SDLK_LEFT || key==SDLK_KP_4 || key==SDLK_HOME || key==SDLK_KP_7 || key==SDLK_END || key==SDLK_KP_1);
                        int dy=(key==SDLK_DOWN || key==SDLK_KP_2 || key==SDLK_PAGEDOWN || key==SDLK_KP_3 || key==SDLK_END || key==SDLK_KP_1)-
                               (key==SDLK_UP || key==SDLK_KP_8 || key==SDLK_PAGEUP || key==SDLK_KP_9 || key==SDLK_HOME || key==SDLK_KP_7);
                        const auto target=std::make_pair(cityCursorX+dx,cityCursorY+dy);
                        if ((dx || dy) && (target==std::make_pair(0,0) || std::find(rules.economy.radius.begin(),rules.economy.radius.end(),target)!=rules.economy.radius.end()) &&
                            game.exploredBy(openCity.owner,game.wrap(int64_t(openCity.x)+target.first),openCity.y+target.second)) {
                            cityCursorX=target.first;cityCursorY=target.second;
                        } else if (key==SDLK_RETURN || key==SDLK_SPACE) order({Order::WorkTile,0,cityCursorX,cityCursorY,{},openCity.id});
                    } else if (cityCursor==CityCursor::Unit) {
                        const auto present=cityRoster(openCity,true);
                        if (!present.empty()) {
                            const int step=key==SDLK_LEFT ? -1 : key==SDLK_RIGHT ? 1 : key==SDLK_UP ? -cityScreen.unitColumns() : key==SDLK_DOWN ? cityScreen.unitColumns() : 0;
                            cityChoice=size_t(std::clamp<int64_t>(int64_t(cityChoice)+step,0,int64_t(present.size()-1)));
                            if (key==SDLK_RETURN || key==SDLK_SPACE) {selected=present[cityChoice]->id;order({Order::Activate,0,0,0,{},openCity.id});}
                            const size_t capacity=size_t(cityScreen.unitColumns())*cityScreen.unitRows();
                            if (cityChoice<cityUnitFirst || cityChoice>=cityUnitFirst+capacity) cityUnitFirst=(cityChoice/capacity)*capacity;
                        }
                    } else {
                        const auto list=cityBuildingList(game,openCity);
                        const size_t last=std::min(list.size(),cityBuildingFirst+cityScreen.buildingSlots());
                        if (key==SDLK_DOWN && cityChoice+1<last) ++cityChoice;
                        else if (key==SDLK_UP && cityChoice>cityBuildingFirst && rules.buildings[size_t(rules.building(list[cityChoice-1]))].category=="building") --cityChoice;
                        else if ((key==SDLK_RETURN || key==SDLK_SPACE) && cityChoice<last) {openSale(list[cityChoice]);cityCursor=CityCursor::None;}
                    }
                    draw();continue;
                }
                if (!openCity.owner) {
                    if (key==SDLK_p) {cityCursor=CityCursor::Tile;cityCursorX=cityCursorY=0;draw();continue;}
                    if (key==SDLK_a && !shift && !(event.key.keysym.mod & KMOD_CTRL)) {
                        const auto present=cityRoster(openCity,true);
                        if (!present.empty()) {
                            const auto asleep=std::find_if(present.begin(),present.end(),[](const Unit* u){return u->activity!=Activity::Active;});
                            cityChoice=asleep==present.end() ? 0 : size_t(asleep-present.begin());cityCursor=CityCursor::Unit;cityTab=0;
                        }
                        draw();continue;
                    }
                    if (key==SDLK_s) {
                        const auto list=cityBuildingList(game,openCity);
                        const size_t end=std::min(list.size(),cityBuildingFirst+cityScreen.buildingSlots());
                        for (size_t i=cityBuildingFirst;i<end;++i) if (game.saleQuote(openCity.id,list[i]).allowed()) {
                            cityChoice=i;cityCursor=CityCursor::Building;break;
                        }
                        draw();continue;
                    }
                    if (key>=SDLK_1 && key<=SDLK_9) {order({Order::CycleSpecialist,0,0,0,{},openCity.id,uint64_t(key-SDLK_1)});draw();continue;}
                }
                if (key==SDLK_m && shift) {nextBuildings();draw();continue;}
            }
            if (event.type==SDL_KEYDOWN && !event.key.repeat) {
                const std::array<SDL_Keycode,4> tabKeys{SDLK_i,SDLK_h,SDLK_m,SDLK_v};
                const auto key=std::find(tabKeys.begin(),tabKeys.end(),event.key.keysym.sym);
                if (key!=tabKeys.end()) {cityTab=int(key-tabKeys.begin());draw();continue;}
            }
            if (game.cities()[selectedCity].owner!=0) {
                if (event.type==SDL_KEYDOWN && !event.key.repeat && (event.key.keysym.sym==SDLK_ESCAPE || event.key.keysym.sym==SDLK_RETURN)) cityOpen=false;
                if (event.type==SDL_MOUSEBUTTONDOWN && event.button.button==SDL_BUTTON_LEFT) {
                    if (CityScreen::contains(cityScreen.exit,event.button.x,event.button.y)) cityOpen=false;
                    for (int i=0;i<4;++i) if (CityScreen::contains(cityScreen.tab(i),event.button.x,event.button.y)) cityTab=i;
                }
                if (!cityOpen && pendingInspection) {
                    const auto action=*pendingInspection;pendingInspection.reset();
                    selected=action.unit;order(action);
                }
                draw();continue;
            }
            if (event.type==SDL_KEYDOWN && !event.key.repeat) {
                if (event.key.keysym.sym==SDLK_ESCAPE || event.key.keysym.sym==SDLK_RETURN) cityOpen=false;
                else if (event.key.keysym.sym==SDLK_b) openPurchase();
                else if (event.key.keysym.sym==SDLK_c) openProduction();
                else if (event.key.keysym.sym==SDLK_r) openRename();
                else if (event.key.keysym.sym==SDLK_a) order({(event.key.keysym.mod & KMOD_CTRL) ? Order::AutoWorkers : Order::AutoProduction,0,0,0,{},game.cities()[selectedCity].id});
                else if ((event.key.keysym.sym==SDLK_UP || event.key.keysym.sym==SDLK_DOWN) && selectedCity<game.cities().size()) {
                    openProduction();
                    if (!productionOptions.empty()) productionIndex=size_t(std::clamp<int64_t>(int64_t(productionIndex)+(event.key.keysym.sym==SDLK_DOWN ? 1 : -1),0,int64_t(productionOptions.size()-1)));
                }
            } else if (event.type==SDL_MOUSEBUTTONDOWN && event.button.button==SDL_BUTTON_RIGHT &&
                       CityScreen::contains(cityScreen.change,event.button.x,event.button.y)) {
                order({Order::AutoProduction,0,0,0,{},game.cities()[selectedCity].id});
            } else if (event.type==SDL_MOUSEBUTTONDOWN && event.button.button==SDL_BUTTON_LEFT && selectedCity<game.cities().size()) {
                const int x=event.button.x,y=event.button.y;const auto& city=game.cities()[selectedCity];const auto& ui=cityScreen;
                auto hit=[&](const Rect& r){return CityScreen::contains(r,x,y);};
                if (hit(ui.exit)) cityOpen=false;
                else if (((visuals.cityRenameButton || width>320) && hit(ui.rename)) || (hit(ui.population) && y<8)) openRename();
                else if (hit(ui.change)) openProduction();
                else if (hit(ui.buy)) openPurchase();
                else if (hit(ui.population) && y>=7) {
                    if (x<8) roster.page(-1,city.population);
                    else if (x>=ui.population.w-8) roster.page(1,city.population);
                    else {
                        const auto output=game.cityOutput(city.id,false);roster.clamp(city.population);
                        const uint64_t workers=output.worked.size();
                        const uint64_t content=workers-output.happy-output.unhappy;
                        for (unsigned n=roster.visible(city.population);n>0;--n) {
                            const auto index=roster.first+n-1;
                            if (index<workers) break;
                            if (hit(ui.citizen(n-1,city.population,index,output.happy,content,workers))) {
                                order({Order::CycleSpecialist,0,0,0,{},city.id,index-workers});break;
                            }
                        }
                    }
                } else if (const auto offset=cityMap.point(x,y)) order({Order::WorkTile,0,offset->first,offset->second,{},city.id});
                else if (hit(ui.buildings)) {
                    const auto buildings=cityBuildingList(game,city);
                    const auto slots=ui.buildingSlots();
                    if (buildings.size()>slots && hit(ui.buildingMore())) nextBuildings();
                    else {
                        for (size_t i=cityBuildingFirst;i<buildings.size() && i<cityBuildingFirst+slots;++i) {
                            if (hit(ui.buildingIcon(i-cityBuildingFirst)) || hit(ui.buildingLabel(i-cityBuildingFirst))) {openSale(buildings[i]);break;}
                        }
                    }
                } else if (hit(ui.info)) {
                    bool tab=false;for (int i=0;i<4;++i) if (hit(ui.tab(i))) {cityTab=i;tab=true;}
                    const int visibleRows=ui.unitRows();
                    if (!tab && cityTab==0 && y>=ui.info.y+10 && y<ui.info.y+10+visibleRows*16) {
                        const int columns=ui.unitColumns(),column=(x-ui.info.x-5)/18;
                        if (x>=ui.info.x+5 && column<columns && (x-ui.info.x-5)%18<16) {
                            const size_t index=cityUnitFirst+size_t((y-ui.info.y-10)/16)*size_t(columns)+size_t(column);
                            const auto present=cityRoster(city,true);
                            if (index<present.size() && playerCanSelect(*present[index])) {selected=present[index]->id;order({Order::Activate,0,0,0,{},city.id});}
                        }
                    }
                }
            } else if (event.type==SDL_MOUSEWHEEL) {
                int x=0,y=0;SDL_GetMouseState(&x,&y);float logicalX=0,logicalY=0;
                SDL_RenderWindowToLogical(gfx.raw(),x,y,&logicalX,&logicalY);
                x=int(logicalX);y=int(logicalY);
                if (CityScreen::contains(cityScreen.buildings,x,y)) {
                    const auto count=cityBuildingList(game,game.cities()[selectedCity]).size();
                    const auto slots=cityScreen.buildingSlots();
                    cityBuildingFirst=size_t(std::clamp<int64_t>(int64_t(cityBuildingFirst)-event.wheel.y,0,int64_t(count>slots ? count-slots : 0)));
                } else if (CityScreen::contains(cityScreen.info,x,y) && cityTab==0) {
                    const auto& city=game.cities()[selectedCity];const size_t count=size_t(std::count_if(game.units().begin(),game.units().end(),[&](const Unit& u){return playerCanSelect(u) && u.x==city.x && u.y==city.y;}));
                    cityUnitFirst=size_t(std::clamp<int64_t>(int64_t(cityUnitFirst)-event.wheel.y,0,int64_t(count ? count-1 : 0)));
                } else if (CityScreen::contains(cityScreen.map,x,y)) {
                    if (SDL_GetModState() & KMOD_SHIFT) cityMap.scroll(-event.wheel.y,-event.wheel.x);
                    else cityMap.scroll(-event.wheel.x,-event.wheel.y);
                }
            }
        } else if (event.type==SDL_KEYDOWN) {
            if (!keyboardMap && event.key.repeat && (event.key.keysym.scancode!=heldDirection || heldDirection==SDL_SCANCODE_UNKNOWN ||
                selected!=heldUnit || game.turn()!=heldTurn)) continue;
            if (!event.key.repeat) heldDirection=SDL_SCANCODE_UNKNOWN;
            const auto letter = event.key.keysym.sym;
            if (event.key.keysym.mod&KMOD_ALT) {
                switch (letter) {
                case SDLK_g:gameMenuOpen=true;menuIndex=0;break;
                case SDLK_o:openOrders();break;
                case SDLK_a:openAdvisors();break;
                case SDLK_w:worldMenuOpen=true;worldRow=0;break;
                case SDLK_c:book.index(campaign);break;
                case SDLK_q:confirmExit(false);break;
                case SDLK_h:book.commandHelp(campaign);break;
                case SDLK_m:updateCursor();break;
                case SDLK_r:game.randomizeLeaders();campaign.show(locale.text("notice.leaders_randomized"),{});break;
                case SDLK_v:{
                    auto changed=prefs;changed.on[CampaignPreferences::Sound]=!changed.on[CampaignPreferences::Sound];
                    if (changed.save(saves)) {
                        prefs=changed;if (!prefs.on[CampaignPreferences::Sound]) battleAudio.stop();
                        campaign.show(locale.text(prefs.on[CampaignPreferences::Sound] ? "options.sound_on" : "options.sound_off"),{});
                    } else message=locale.text("notice.save_failed");
                    break;
                }
                default:break;
                }
                draw();continue;
            }
            if (awaitingRevealKey) {
                awaitingRevealKey=false;
                if (letter==SDLK_CARET || (letter==SDLK_6 && (event.key.keysym.mod&KMOD_SHIFT))) showMap=!showMap;
                draw();continue;
            }
            if (letter==SDLK_PERCENT || (letter==SDLK_5 && (event.key.keysym.mod&KMOD_SHIFT))) {
                awaitingRevealKey=true;continue;
            }
            if (event.key.keysym.mod&KMOD_NUM) {
                const std::array<SDL_Keycode,8> pan={SDLK_KP_8,SDLK_KP_2,SDLK_KP_4,SDLK_KP_6,SDLK_KP_7,SDLK_KP_9,SDLK_KP_1,SDLK_KP_3};
                const auto direction=std::find(pan.begin(),pan.end(),letter);
                if (direction!=pan.end()) {
                    const auto delta=keyDirections[size_t(direction-pan.begin())];
                    focusX=view.wrap(view.x+view.columns()/2+delta.first*4);
                    focusY=std::clamp(view.y+view.rows()/2+delta.second*4,0,rules.height-1);
                    view.center(focusX,focusY);draw();continue;
                }
            }
            if (options.keyboardOnly && (letter==SDLK_TAB || (keyboardMap && letter==SDLK_ESCAPE))) {
                if (!event.key.repeat) {
                    if (!keyboardMap) {
                        const auto* active=game.unit(selected);
                        focusX=active && view.contains(active->x,active->y) ? active->x : view.wrap(view.x+view.columns()/2);
                        focusY=active && view.contains(active->x,active->y) ? active->y : std::min(rules.height-1,view.y+view.rows()/2);
                    }
                    keyboardMap=!keyboardMap;
                }
                draw();continue;
            }
            if (keyboardMap) {
                if ((letter==SDLK_RETURN || letter==SDLK_KP_ENTER) && !event.key.repeat) {
                    SDL_Event click{};click.type=SDL_MOUSEBUTTONDOWN;click.button.button=SDL_BUTTON_LEFT;
                    click.button.which=keyboardPointer;click.button.clicks=1;
                    click.button.x=sidebar+view.wrap(int64_t(focusX)-view.x)*tileSize+tileSize/2;
                    click.button.y=top+(focusY-view.y)*tileSize+tileSize/2;
                    deferredInput.push_back({click,game.turn()});
                } else for (size_t i=0;i<keyDirections.size();++i) if (keys.isBound(Action(i),event.key.keysym.scancode)) {
                    focusX=view.wrap(int64_t(focusX)+keyDirections[i].first);
                    focusY=std::clamp(focusY+keyDirections[i].second,0,rules.height-1);
                    if (!view.contains(focusX,focusY)) view.center(focusX,focusY);
                    break;
                }
                draw();continue;
            }
            if (letter==SDLK_t) {bareTerrain=true;draw();continue;}
            if (letter==SDLK_s && (event.key.keysym.mod&KMOD_SHIFT)) {if (game.turn()>0) fileDrive(true);draw();continue;}
            if (letter==SDLK_SLASH || letter==SDLK_QUESTION) {beginFind();draw();continue;}

            if (letter >= SDLK_a && letter <= SDLK_z) {
                secret += char(letter);
                while (!secret.empty() && std::string(memorialTrigger).compare(0, secret.size(), secret) != 0) secret.erase(0, 1);
                if (secret == memorialTrigger) { memorialOpen = true; secret.clear(); draw(); continue; }
            } else secret.clear();
            const auto key = event.key.keysym.scancode;
            if (!game.hasReadyUnit() && keys.isBound(Action::Continue,key)) {
                order({Order::EndTurn});draw();continue;
            }
            for (size_t i = 0; i < size_t(Action::Count); ++i) {
                const auto action = Action(i); if (!keys.isBound(action, key)) continue;
                if (i < 8) {
                    heldUnit=selected;heldTurn=game.turn();heldDirection=key;
                    const auto [dx,dy]=keyDirections[i];
                    order({Order::Move,0,dx,dy});
                } else if (action == Action::Found) {
                    const auto* unit = game.unit(selected);
                    if (unit && playerCanSelect(*unit) && unit->moves > 0 && rules.units[unit->type].foundCity && !game.cityAt(unit->x, unit->y)) {
                        name = game.suggestedCityName();nameEdited=false;nameCursor=0;renameCity=0;naming=true;SDL_StartTextInput();
                    } else if (unit && playerCanSelect(*unit) && unit->moves>0 && rules.units[unit->type].foundCity) order({Order::FoundCity});
                    else message = locale.text("notice.select_settler");
                } else if (action == Action::End) order({Order::EndTurn, 0, 0, 0, {}});
                else if (action == Action::Skip) order({Order::Skip, 0, 0, 0, {}});
                else if (action == Action::Sentry) order({Order::Sentry});
                else if (action == Action::Fortify) {const auto* u=game.unit(selected);order({u && rules.units[size_t(u->type)].workPerTurn ? Order::Fortress : Order::Fortify});}
                else if (action == Action::Road) {const auto* u=game.unit(selected);order({u && game.tile(u->x,u->y)->road ? Order::Railroad : Order::Road});}
                else if (action == Action::Irrigate) order({Order::Irrigate});
                else if (action == Action::Mine) order({Order::Mine});
                else if (action == Action::CleanPollution) order({event.key.keysym.mod & KMOD_SHIFT ? Order::Pillage : Order::CleanPollution});
                else if (action == Action::Population) populationOpen=true;
                else if (action>=Action::CityReport && action<=Action::TradeReport) openReport(advisorReports[size_t(action)-size_t(Action::CityReport)]);
                else if (action==Action::Wonders) openReport(ReportPage::Wonders);
                else if (action==Action::TopCities) openReport(ReportPage::TopCities);
                else if (action==Action::Score && rules.civilizationScore.enabled) openReport(ReportPage::Score);
                else if (action==Action::WorldMap) openReport(ReportPage::WorldMap);
                else if (action == Action::Science) openReport(ReportPage::Science);
                else if (action == Action::GoTo) beginGoTo();
                else if (action == Action::ReturnToBase) {
                    const auto* u=game.unit(selected);
                    order({u && game.fliesSorties(*u) && !game.cityAt(u->x,u->y) ? Order::ReturnToBase : Order::HomeCity});
                }
                else if (action == Action::Disband && (event.key.keysym.mod & KMOD_SHIFT)) order({Order::Disband});
                else if (action == Action::Unload) order({Order::Unload});
                else if (action == Action::GameMenu) {gameMenuOpen=true;menuIndex=0;}
                else if (action == Action::WorldMenu && !worldReports.empty()) {worldMenuOpen=true;worldRow=0;}
                else if (action==Action::Luxury || action==Action::Tax) openRatePicker(action==Action::Tax ? 1 : 0);
                else if (action == Action::Rates) { rateSelection=-1;draftRates=game.tradeRates();refreshBudget();rateIndex=0;ratesOpen=true; }
                else if (action == Action::Next) choose(true);
                else if (action == Action::Center) center();
                else if (action == Action::Save) {
                    const bool saved = writeSession(slot); message = locale.text(saved ? "notice.saved" : "notice.save_failed");
                    if (!saved) std::cerr << error << '\n';
                }
                else if (action == Action::Load) {
                    loadSession();
                } else if (action == Action::New) {
                    startup.begin(game,true);setupMessage.clear();
                } else if (action == Action::Quit) confirmExit(false);
                break;
            }
        } else if (event.type == SDL_MOUSEBUTTONDOWN) {
            const int lx = event.button.x, ly = event.button.y;
            if (event.button.button==SDL_BUTTON_LEFT && ly>=0 && ly<top && lx>=worldButton.x && lx<worldButton.x+worldButton.w &&
                !worldReports.empty()) {worldMenuOpen=true;worldRow=0;}
            else if (event.button.button==SDL_BUTTON_LEFT && ly>=0 && ly<top && lx>=ordersButton.x && lx<ordersButton.x+ordersButton.w) openOrders();
            else if (event.button.button==SDL_BUTTON_LEFT && ly>=0 && ly<top && lx>=advisorButton.x && lx<advisorButton.x+advisorButton.w) openAdvisors();
            else if (event.button.button==SDL_BUTTON_LEFT && ly>=0 && ly<top && lx>=pediaButton.x && lx<pediaButton.x+pediaButton.w) book.index(campaign);
            else if (event.button.button==SDL_BUTTON_LEFT && lx>=0 && lx<64 && ly>=0 && ly<top) {gameMenuOpen=true;menuIndex=0;}
            else if (view.area(lx, ly) == MapArea::Minimap && event.button.button == SDL_BUTTON_LEFT) {
                const auto point = view.minimapPoint(lx, ly);
                focusX = point.first; focusY = point.second;
                view.center(focusX, focusY);
            } else if (view.area(lx, ly) == MapArea::World) {
                const auto point = view.worldPoint(lx, ly); const int wx = point.first, wy = point.second;
                const auto* clicked = game.tile(wx, wy);
                if (!clicked) continue;
                if (event.button.button == SDL_BUTTON_RIGHT) {
                    if (!clicked->explored && !showMap) continue;
                    if (const auto* unit = game.unit(selected)) {
                        int dx = wx - unit->x; if (rules.wrapX && dx > rules.width / 2) dx -= rules.width; if (rules.wrapX && dx < -rules.width / 2) dx += rules.width;
                        order({Order::Move, 0, dx, wy - unit->y, {}});
                    }
                } else if (event.button.button == SDL_BUTTON_LEFT) {
                    if (const auto* city=game.cityAt(wx,wy); city && cityKnownOnMap(*city,clicked,showMap)) {
                        if (city->owner==0) {
                            for (size_t i=0;i<game.cities().size();++i) if (game.cities()[i].id==city->id) { selectedCity=i;cityCursor=CityCursor::None;cityMap.reset();roster.first=0;cityOpen=true;break; }
                        } else if (event.button.clicks>=2) order({Order::Audience,0,city->owner,0,"request"});
                        else message=locale.text("notice.foreign_city",{{"city",city->name}});
                        draw(); continue;
                    }
                    pickerUnits.clear();std::vector<const Unit*> stack;
                    const Unit* foreign=nullptr;
                    const auto foreignSprites=game.foreignMapUnits(game.units(),game.cities(),0,showMap);
                    for (const auto& unit:game.units()) if (unit.x==wx && unit.y==wy) {
                        if (playerCanSelect(unit)) stack.push_back(&unit);
                        else if (foreignSprites.count(unit.id)) foreign=&unit;
                    }
                    orderUnitStack(stack);
                    for (const auto* u:stack) pickerUnits.push_back(u->id);
                    if (!pickerUnits.empty()) { pickerIndex=0;unitPickerOpen=true; }
                    else if (foreign) {
                        if (event.button.clicks>=2) order({Order::Audience,0,foreign->owner,0,"request"});
                        else message=locale.text("notice.foreign_unit",{{"unit",dataName("unit."+rules.units[foreign->type].id,rules.units[foreign->type].name)}});
                    }
                    else { focusX=wx;focusY=wy;view.center(wx,wy); }
                }
            }
        }
        if (running) { advanceIfReady();draw(); }
    }
    SDL_StopTextInput(); return 0;
}
} // namespace firstdawn
