#include "core/civ1/Speaker.h"
#include "core/civ1/DosSave.h"
#include "game/Game.h"
#define SDL_MAIN_HANDLED
#include "Version.h"
#include "core/civ1/Resources.h"
#include "core/civ1/FontDecoder.h"
#include "scrp/PixelWindow.h"
#include "scrp/Vfs.h"
#include "scrp/Localization.h"
#include "game/Play.h"
#include <charconv>
#include <algorithm>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <iostream>
#include <set>

namespace fs = std::filesystem;
namespace civ = firstdawn::civ1;

int run(int argc, char** argv) {
    SDL_SetMainReady();
    fs::path base = fs::current_path();
    if (char* path = SDL_GetBasePath()) {
        const auto exe = fs::u8path(path); SDL_free(path);
        if (fs::exists(exe/"assets/data/viewer.json")) base = exe;
        else if (fs::exists(exe.parent_path()/"assets/data/viewer.json")) base = exe.parent_path();
    }
    std::string resourceDir = (base/"Source_Resources").u8string();
    if (const char* env = std::getenv("FIRSTDAWN_RESOURCES")) resourceDir = env;
    std::string assetsDir = (base/"assets").u8string(), imageName, exportPath;
    std::vector<std::string> mods;
    bool verify = false, list = false, smoke = false, gallery = false;
    firstdawn::PlayOptions play;
    bool explicitSeed=false;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--version") {
            std::cout << "FirstDawn " FIRSTDAWN_VERSION "\n";
            return 0;
        }
        if (arg == "--help") {
            std::cout << "FirstDawn " FIRSTDAWN_VERSION " - Civilization for DOS on SCRP\n"
                      << "  --version         Print the game version and exit\n"
                      << "  --game / --gallery  Play (default) or browse original images\n"
                      << "  --seed NUMBER     World seed\n"
                      << "  --language TAG    Select a configured language (default from JSON)\n"
                      << "  --civilization ID Select a JSON civilization and skip its selection screen\n"
                      << "  --difficulty 0..4 Set a new game's difficulty\n"
                      << "  --civilizations N Set the total civilization count (1 for solo)\n"
                      << "  --leader NAME     Set a new game's leader name\n"
                      << "  --earth           Start on the licensed historical Earth map\n"
                      << "  --map-size ID     Select a JSON map size preset (original/large/huge)\n"
                      << "  --frame-tick N    Select a DOS timer tick for a title or endgame smoke capture\n"
                      << "  --setup-screen ID Inspect a startup or world configuration screen\n"
                      << "  --report ID       Open a campaign report for the current position\n"
                      << "  --script FILE     Execute a JSON command scenario\n"
                      << "  --scenario-start FILE  Play a scenario before its first command\n"
                      << "  --simulate FILE   Verify a scenario without SDL or original assets\n"
                      << "  --diagnostic      Use placeholder graphics for independent testing\n"
                      << "  --keyboard-only   Use the DOS keyboard map cursor (Tab, arrows, Enter)\n"
                      << "  --reveal-map      Development map preview\n"
                      << "  --tile-catalog    Inspect original terrain layers and map sprites\n"
                      << "  --budget          Open the trade rates and budget preview\n"
                      << "  --purchase        Preview buying production in the first player city\n"
                      << "  --buildings       Browse buildings in the first player city\n"
                      << "  --production      Preview the city production chooser\n"
                      << "  --city            Preview the first player city\n"
                      << "  --city-event KEY  Show a city report produced by the scenario\n"
                      << "  --city-tab TAB    Preview info, happy, map or view in the first city\n"
                      << "  --production-help ID Preview catalog facts for a product\n"
                      << "  --sale ID         Preview selling a building in the first player city\n"
                      << "  --capture FILE.bmp Capture a local rendered frame\n"
                      << "  --save-dir DIR    Relative save directory (default from JSON)\n"
                      << "  --resources DIR   Original DOS game files (read-only)\n"
                      << "  --assets DIR      FirstDawn assets directory\n  --mod DIR         Resource/data overlay (repeatable)\n"
                      << "  --image NAME      Initial PIC/MAP\n  --list            List images\n"
                      << "  --dos-slot 0..9   Resume an installed CIVIL?.SVE and CIVIL?.MAP pair\n"
                      << "  --verify          Decode all PIC/MAP/PAL, no window\n"
                      << "  --export FILE.bmp Export selected image, no window\n"
                      << "  --smoke-test      Render once and exit\n"
                      << "Play: arrows/keypad move, B found city, R road, I agriculture, M mining/forest,\n"
                      << "      G GoTo or air strike, H return aircraft to base, P clean pollution,\n"
                      << "      F1 city status, F2 military, F6 research,\n"
                      << "      Space skip/continue, Enter end turn, [/] quick save/load.\n"
                      << "Gallery: Left/Right, Home/End, Escape to exit.\n";
            return 0;
        }
        if (arg == "--verify") { verify = true; gallery = true; }
        else if (arg == "--list") { list = true; gallery = true; }
        else if (arg == "--gallery") gallery = true;
        else if (arg == "--game") gallery = false;
        else if (arg == "--earth") play.earth = true;
        else if (arg == "--diagnostic") play.diagnostic = true;
        else if (arg == "--keyboard-only") play.keyboardOnly = true;
        else if (arg == "--reveal-map") play.reveal = true;
        else if (arg == "--tile-catalog") play.catalog = true;
        else if (arg == "--budget") play.budget = true;
        else if (arg == "--purchase") play.purchase = true;
        else if (arg == "--buildings") play.buildings = true;
        else if (arg == "--production") play.production = true;
        else if (arg == "--city") play.city = true;
        else if (arg == "--smoke-test") smoke = true;
        else if (arg == "--dos-slot" || arg == "--resources" || arg == "--assets" || arg == "--mod" || arg == "--image" || arg == "--export" ||
                 arg == "--city-event" || arg == "--city-tab" || arg == "--production-help" || arg == "--sale" || arg == "--script" || arg == "--simulate" || arg == "--scenario-start" || arg == "--capture" || arg == "--seed" || arg == "--save-dir" || arg == "--language" || arg=="--civilization" ||
                  arg=="--difficulty" || arg=="--civilizations" || arg=="--leader" || arg=="--frame-tick" || arg=="--setup-screen" || arg=="--map-size" || arg=="--report") {
            if (++i == argc) { std::cerr << "Missing value for " << arg << '\n'; return 2; }
            if (arg == "--resources") resourceDir = argv[i];
            if (arg=="--dos-slot") {
                std::string value=argv[i];
                if (value.size()!=1 || value[0]<'0' || value[0]>'9') {std::cerr<<"Invalid DOS slot\n";return 2;}
                play.dosSlot=value[0]-'0';
            }
            if (arg == "--assets") assetsDir = argv[i];
            if (arg == "--mod") mods.emplace_back(argv[i]);
            if (arg == "--image") { imageName = argv[i]; gallery = true; }
            if (arg == "--export") { exportPath = argv[i]; gallery = true; }
            if (arg=="--script" || arg=="--simulate" || arg=="--scenario-start") {
                if (!play.script.empty()) {std::cerr<<"Select one scenario mode\n";return 2;}
                play.script=argv[i];play.simulate=arg=="--simulate";play.scenarioStart=arg=="--scenario-start";
            }
            if (arg == "--city-event") play.cityEvent=argv[i];
            if (arg == "--city-tab") {
                const std::string tab=argv[i];
                if (tab!="info" && tab!="happy" && tab!="map" && tab!="view") {std::cerr<<"Unknown city tab\n";return 2;}
                play.city=true;play.cityTab=tab=="happy" ? 1 : tab=="map" ? 2 : tab=="view" ? 3 : 0;
            }
            if (arg == "--capture") play.capture = argv[i];
            if (arg == "--save-dir") play.saveDirectory = argv[i];
            if (arg == "--sale") play.saleBuilding = argv[i];
            if (arg == "--production-help") play.productionHelp = argv[i];
            if (arg == "--language") play.language = argv[i];
            if (arg == "--civilization") play.civilization = argv[i];
            if (arg == "--leader") play.leader = argv[i];
            if (arg == "--setup-screen") play.setupScreen = argv[i];
            if (arg == "--map-size") play.mapSize = argv[i];
            if (arg == "--report") {
                play.report=argv[i];
                if (play.report.empty()) {std::cerr<<"Missing campaign report name\n";return 2;}
            }
            if (arg=="--civilizations") {
                const std::string value=argv[i];
                const auto parsed=std::from_chars(value.data(),value.data()+value.size(),play.competition);
                if (parsed.ec!=std::errc{} || parsed.ptr!=value.data()+value.size() || play.competition<1) {
                    std::cerr<<"Invalid civilization count\n";return 2;
                }
            }
            if (arg == "--difficulty") {
                const std::string value=argv[i];
                const auto parsed=std::from_chars(value.data(),value.data()+value.size(),play.difficulty);
                if (parsed.ec!=std::errc{} || parsed.ptr!=value.data()+value.size() || play.difficulty<0 || play.difficulty>4) {
                    std::cerr<<"Invalid difficulty\n";return 2;
                }
            }
            if (arg=="--frame-tick") {
                const std::string value=argv[i];
                const auto result=std::from_chars(value.data(),value.data()+value.size(),play.presentationTick);
                if (result.ec!=std::errc{} || result.ptr!=value.data()+value.size()) {std::cerr<<"Invalid frame tick\n";return 2;}
            }
            if (arg == "--seed") {
                explicitSeed=true;
                const std::string value = argv[i];
                const auto parsed = std::from_chars(value.data(), value.data() + value.size(), play.seed);
                if (parsed.ec != std::errc{} || parsed.ptr != value.data() + value.size()) { std::cerr << "Invalid seed\n"; return 2; }
            }
        } else { std::cerr << "Unknown argument: " << arg << '\n'; return 2; }
    }
    if (!scrp::Vfs::mountDir(resourceDir) && (gallery || (!play.diagnostic && !play.simulate))) {
        std::cerr << "Original resources not found: " << resourceDir << "\nUse --resources DIR or FIRSTDAWN_RESOURCES.\n";
        return 1;
    }
    if (!scrp::Vfs::mountDir(assetsDir)) { std::cerr << "Assets directory not found: " << assetsDir << '\n'; return 1; }
    for (const auto& mod : mods)
        if (!scrp::Vfs::mountDir(mod)) { std::cerr << "Mod directory not found: " << mod << '\n'; return 1; }
    if (play.simulate || !gallery) {
        play.base = base.u8string(); play.resources = resourceDir; play.smoke = smoke;
        if (!explicitSeed && play.script.empty() && !play.smoke && play.setupScreen.empty())
            play.seed=uint32_t(std::time(nullptr))&0x7fffu;
        return firstdawn::play(play);
    }
    civ::ViewerConfig config;
    std::string error;
    if (!civ::loadViewerConfig(config, error)) { std::cerr << error << '\n'; return 1; }
    const auto names = civ::imageNames();
    if (names.empty()) { std::cerr << "No PIC/MAP images in resources\n"; return 1; }
    if (list) { for (const auto& name : names) std::cout << name << '\n'; return 0; }
    if (verify) {
        int good = 0, bad = 0, palettes = 0, fallback = 0, fonts = 0, saveMaps = 0;
        for (const auto& name : names) {
            civ::PicImage image; std::string source;
            if (civ::loadImage(name, config, image, source, error)) {
                ++good;
                if (civ::saveMapPage(name)) {
                    ++saveMaps;
                    if (image.image.width!=320 || image.image.height!=200) {++bad;std::cerr<<name<<": invalid DOS save page dimensions\n";}
                }
                if (source.find("fallback") != std::string::npos || source == "diagnostic") ++fallback;
            } else { ++bad; std::cerr << error << '\n'; }
        }
        for (const auto& name : scrp::Vfs::list()) {
            auto ext=fs::u8path(name).extension().u8string();
            std::transform(ext.begin(),ext.end(),ext.begin(),[](unsigned char c){return char(std::toupper(c));});
            if (ext!=".PAL") continue;
            std::vector<uint8_t> bytes; auto palette = scrp::diagnosticPalette();
            if (scrp::Vfs::read(name, bytes) && civ::decodePalette(bytes, palette, error)) ++palettes;
            else { ++bad; std::cerr << name << ": " << error << '\n'; }
        }
        std::vector<uint8_t> fontBytes;
        if (scrp::Vfs::read("FONTS.CV",fontBytes) && fontBytes.size()>=2 && (fontBytes[0] || fontBytes[1])) {
            const size_t count = fontBytes.size() < 2 ? 1 : size_t(fontBytes[0]) | size_t(fontBytes[1]) << 8;
            for (size_t i = 0; i < count; ++i) { civ::FontImage font;
                if (civ::decodeFont(fontBytes,i,font,error)) ++fonts; else { ++bad; std::cerr << "FONTS.CV: " << error << '\n'; }
            }
        } else {++bad;std::cerr<<"Missing or empty FONTS.CV\n";}
        std::vector<std::string> bindingErrors;
        const auto bound=civ::verifyResourceBindings(bindingErrors);
        for (const auto& issue:bindingErrors) {++bad;std::cerr<<issue<<'\n';}
        std::cout<<"Bound DOS resources: "<<bound<<".\n";
        int campaigns=0;
        firstdawn::Rules rules;firstdawn::Limits limits;
        if (!rules.load(error) || !limits.load(error)) {std::cerr<<error<<'\n';return 1;}
        for (int slot=0;slot<10;++slot) {
            const auto file=civ::dosSlotFile(slot,".SVE");
            if (!scrp::Vfs::exists(file) && !scrp::Vfs::exists(civ::dosSlotFile(slot,".MAP"))) continue;
            std::vector<uint8_t> state,map;
            firstdawn::Game imported(rules,limits);
            if (civ::readDosSlot(slot,state,map,error) && imported.importDosSave(state,map,error)) ++campaigns;
            else {++bad;std::cerr<<file<<": "<<error<<'\n';}
        }
        std::cout<<"Playable DOS campaigns: "<<campaigns<<".\n";
        int sounds=0,meetingSounds=0,eventSounds=0,programs=0;
        scrp::JsonValue gameConfig;
        if (!scrp::Json::parseAsset("data/game.json",gameConfig,&error)) {std::cerr<<error<<'\n';return 1;}
        const auto& audio=gameConfig["combat_audio"];
        std::vector<uint8_t> driver;
        if (scrp::Vfs::read(audio["driver"].asString(),driver)) {
            try {
                for (int cue=3;cue<=44;++cue) {
                    const int variants=(cue==33 || cue==36) ? 4 : 1;
                    for (int variation=0;variation<variants;++variation) {
                        const auto periods=civ::speakerPeriods(driver,cue,variation);
                        if (periods.empty()!=(cue==4)) throw std::runtime_error("Unexpected empty or sounding IBM program");
                        ++programs;
                    }
                }
                for (const auto& cmd:audio["commands"].array)
                    if (!civ::speakerPeriods(driver,cmd.asInt()).empty()) ++sounds;
                scrp::JsonValue campaign;
                if (!scrp::Json::parseAsset("data/campaign.json",campaign,&error)) throw std::runtime_error(error);
                for (const auto& entry:campaign["audience_music"].object)
                    for (const auto& cue:entry.second.array) if (!civ::speakerPeriods(driver,cue.asInt()).empty()) ++meetingSounds;
                if (!civ::speakerPeriods(driver,campaign["audience_threat"].asInt()).empty()) ++meetingSounds;
                std::set<int> eventCommands{campaign["construction_sound"].asInt()};
                for (const auto& entry:campaign["event_sounds"].object) eventCommands.insert(entry.second.asInt());
                for (int cue:eventCommands) if (!civ::speakerPeriods(driver,cue).empty()) ++eventSounds;
            } catch (const std::exception& e) {++bad;std::cerr<<e.what()<<'\n';}
        } else {++bad;std::cerr<<"Missing DOS sound driver\n";}
        std::cout<<"Verified IBM driver programs and variants: "<<programs<<".\n";
        std::cout<<"Decoded city and global event cues: "<<eventSounds<<".\n";
        std::cout<<"Decoded diplomatic cues: "<<meetingSounds<<".\n";
        std::cout<<"Decoded combat cues: "<<sounds<<".\n";
        std::cout << "Decoded " << good << '/' << names.size() << " images; " << palettes
                  << " palettes; " << bad << " errors.\n"
                  << "Save map data pages: " << saveMaps << ".\n"
                  << "Decoded font sets: " << fonts << ".\n"
                  << "Images with unverified inherited palette: " << fallback << ".\n";
        return bad ? 1 : 0;
    }
    if (imageName.empty()) imageName = config.initialImage;
    auto it = std::find(names.begin(), names.end(), imageName);
    if (it == names.end()) { std::cerr << "Unknown image: " << imageName << '\n'; return 1; }
    size_t index = size_t(it-names.begin());
    civ::PicImage image; std::string source;
    if (!civ::loadImage(names[index], config, image, source, error)) { std::cerr << error << '\n'; return 1; }
    if (!exportPath.empty()) {
        if (!image.image.writeBmp(exportPath, error)) { std::cerr << error << '\n'; return 1; }
        std::cout << "Exported " << names[index] << " -> " << exportPath << "; palette: " << source << '\n';
        return 0;
    }
    scrp::PixelWindow window;
    scrp::Localization locale;
    if (!locale.load("data/localization.json", &error, play.language)) { std::cerr << error << '\n'; return 1; }
    if (!window.open(locale.text("gallery.title"), config.width, config.height, config.scale, error)) {
        std::cerr << error << '\n'; return 1;
    }
    auto display = [&]() {
        if (!civ::loadImage(names[index], config, image, source, error) || !window.upload(image.image, error)) return false;
        window.setTitle(locale.text("gallery.title") + " | " +
            locale.text("gallery.image", {{"name",names[index]},{"index",std::to_string(index+1)},{"count",std::to_string(names.size())}}) +
            " | " + source + " | " + locale.text("gallery.controls"));
        return window.present(error);
    };
    if (!display()) { std::cerr << error << '\n'; return 1; }
    if (smoke) { std::cout << "SDL render smoke test passed\n"; return 0; }
    bool running = true;
    while (running) {
        SDL_Event event;
        if (!SDL_WaitEvent(&event)) { std::cerr << SDL_GetError() << '\n'; return 1; }
        if (event.type == SDL_QUIT) running = false;
        if (event.type == SDL_KEYDOWN) {
            switch (event.key.keysym.sym) {
                case SDLK_ESCAPE: running = false; break;
                case SDLK_RIGHT: index = (index+1)%names.size(); break;
                case SDLK_LEFT: index = (index+names.size()-1)%names.size(); break;
                case SDLK_HOME: index = 0; break;
                case SDLK_END: index = names.size()-1; break;
                default: break;
            }
            if (running && !display()) { std::cerr << error << '\n'; return 1; }
        }
        if (event.type == SDL_WINDOWEVENT && !window.present(error)) { std::cerr << error << '\n'; return 1; }
    }
    return 0;
}
int main(int argc, char** argv) {
    try { return run(argc, argv); }
    catch (const std::exception& e) { std::cerr << "FirstDawn: " << e.what() << '\n'; return 1; }
}
