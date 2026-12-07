#include "renderer.hpp"
#include "audio.hpp"
#include "scene.hpp"
#include "ui.hpp"
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>
#include <chrono>
#include <bit>
#include <charconv>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <random>
#include <queue>
#include <set>
#include <stdexcept>
#include <sstream>
#include <thread>

namespace wd {
struct UiVerification {
    static void holdInBooth(Game& game,Tick minutes) {game.isolationUntil_=game.tick_+minutes*game.minuteSteps();}
};
namespace {
using namespace std::chrono;
struct Options {
    bool validation{}, headless{}, smoke{}, registrationSmoke{}, x11{}, customData{};
    std::filesystem::path screenshot, assets, data;
    std::optional<unsigned> seed;
};
constexpr int startingWidth=1440,startingHeight=900;
std::filesystem::path appAssets(const char* command) {
#ifdef __linux__
    std::error_code error;
    const auto native=std::filesystem::read_symlink("/proc/self/exe",error);
    if(!error) return native.parent_path()/"assets";
#endif
    return std::filesystem::absolute(command).parent_path()/"assets";
}
std::filesystem::path appData() {
#ifdef _WIN32
    if(const char* local=std::getenv("LOCALAPPDATA")) return std::filesystem::path(local)/"Window Diary";
#else
    if(const char* data=std::getenv("XDG_DATA_HOME")) return std::filesystem::path(data)/"window-diary";
    if(const char* home=std::getenv("HOME")) return std::filesystem::path(home)/".local/share/window-diary";
#endif
    return std::filesystem::current_path()/"window-diary-data";
}
Options options(int argc,char** argv) {
    Options o;
    o.assets=appAssets(argv[0]); o.data=appData();
    for(int i=1;i<argc;++i) {
        const std::string_view arg=argv[i];
        const auto value=[&]() -> const char* {
            if(i+1>=argc) throw std::runtime_error("Missing value for "+std::string(arg));
            return argv[++i];
        };
        if(arg=="--validation") o.validation=true;
        else if(arg=="--headless-surface") o.headless=true;
        else if(arg=="--x11") o.x11=true;
        else if(arg=="--smoke" || arg=="--smoke-registration") {
            o.smoke=true;o.registrationSmoke=arg=="--smoke-registration";o.screenshot=value();
        }
        else if(arg=="--assets") o.assets=value();
        else if(arg=="--data-dir") { o.data=value(); o.customData=true; }
        else if(arg=="--seed") o.seed=static_cast<unsigned>(std::stoul(value()));
        else if(arg=="--help") {
            std::cout<<"Window Diary\n"
                "  window_diary [--seed NUMBER] [--validation] [--assets DIRECTORY] [--data-dir DIRECTORY]\n"
                "  window_diary --smoke FRAME.ppm [--headless-surface] [--x11] [--validation]\n"
                "  window_diary --smoke-registration FRAME.ppm [--headless-surface] [--x11] [--validation]\n";
            std::exit(0);
        } else throw std::runtime_error("Unknown option: "+std::string(arg));
    }
    if(o.smoke && !o.customData) o.data=std::filesystem::temp_directory_path()/
        ("window-diary-smoke-"+std::to_string(std::random_device{}()));
    if(o.headless && !o.smoke) throw std::runtime_error("The headless surface is for rendering verification. Pass --smoke FRAME.ppm.");
    return o;
}
bool ended(const Game& game) { return isTerminal(game.phase()); }

int readAdmissionLevel(const std::filesystem::path& path) {
    std::ifstream input(path);
    std::string version;
    int level=0;
    return input>>version>>level && version=="WD-PROGRESS-1" ? std::clamp(level,0,4) : 0;
}
struct Session {
    explicit Session(const Options& o) : writing(std::make_shared<Writing>(o.assets/"dialogue.txt")),
        fixedSeed(o.seed), game(writing,seed(),1), interface(o.assets), scene(o.assets), data(o.data), admissionLevel(readAdmissionLevel(data/"admission.wd")) {
        game=Game(writing,game.seed(),1,false,true,true,true,admissionLevel,true,true,true,true,true,true,true);
        autoEnabled=!o.smoke;
        std::ifstream musicPref(data/"music.cfg");int off=0;
        if(musicPref>>off) screen.musicMuted=off==1;
        refreshSaves();
    }
    std::shared_ptr<Writing> writing;
    std::optional<unsigned> fixedSeed;
    Game game;
    Interface interface;
    Scene scene;
    Frame frame;
    Screen screen;
    Audio* playback{};
    void sound(Sound cue) {if(playback && !screen.muted) playback->cue(cue);}
    TapePlayback tape() const {return {screen.panel==Panel::Tutorial,screen.tutorialPaused,screen.tutorialScrubbing,screen.tutorialRate,screen.tutorialTime,screen.tutorialSeek};}
    Camera camera;
    std::filesystem::path data, nextScreenshot;
    float cursorX{},cursorY{},story{},endTime{};
    double remainder{};
    std::array<bool,10> galleryHeld{};
    bool stopGalleryAfterLoad{};
    Tick nextGalleryStepSound{};
    void clearGalleryKeys() {
        galleryHeld.fill(false);
        game.encounter(encounterCode(EncounterAction::Steer,0));
        if(game.prisonMap().outside) game.mapAction(mapCode(MapMove::Steer));
    }
    bool galleryKey(int key,int mode) {
        const bool atlas=game.prisonMap().outside;
        if(!atlas && (!game.field().clock.motion.enabled || !game.encounters().maze)) return false;
        static constexpr std::array keys{GLFW_KEY_W,GLFW_KEY_D,GLFW_KEY_S,GLFW_KEY_A,
            GLFW_KEY_UP,GLFW_KEY_RIGHT,GLFW_KEY_DOWN,GLFW_KEY_LEFT,GLFW_KEY_LEFT_SHIFT,GLFW_KEY_RIGHT_SHIFT};
        const auto it=std::find(keys.begin(),keys.end(),key);
        if(it==keys.end()) return false;
        const auto pos=it-keys.begin();
        if(mode==GLFW_RELEASE) galleryHeld[pos]=false;
        if(mode==GLFW_PRESS && screen.panel==Panel::None && game.encounters().duel<0)
            galleryHeld[pos]=true;
        if(screen.panel==Panel::None && game.encounters().duel<0) {
            int held=0;
            for(int i=0;i<4;++i) if(galleryHeld[i] || galleryHeld[i+4]) held|=1<<i;
            if(galleryHeld[8] || galleryHeld[9]) held|=gallerySprint;
            stopGalleryAfterLoad=false;
            if(atlas) game.mapAction(mapCode(MapMove::Steer,held));
            else game.encounter(encounterCode(EncounterAction::Steer,held));
        }
        return true;
    }
    steady_clock::time_point uiClock=steady_clock::now();
    bool drag{}, useRenovations=true, useEnterprise=true, useCommunal=true, useCommunity=true, useOperations=true, autoEnabled=true;
    Tick autoSavedAt{};
    int admissionLevel{}, attemptedLevel{};
    Tick postedWeek{}, readPlan{}, lastMenuTurn=-1, shownRegistration=-1;
    bool useRefinedServices=true, useRegistrationRounds=true, useStorage=true, usePrisonMap=true, useOperationBoard=true;
    int operationDrag=-1;
    void retainUnlocks() {
        if(!game.progressive() || game.progressLevel()<=admissionLevel || game.progressLevel()==attemptedLevel) return;
        attemptedLevel=game.progressLevel();
        try {
            std::filesystem::create_directories(data);
            const auto path=data/"admission.wd";
            const auto staging=data/"admission.tmp";
            std::ofstream level(staging,std::ios::trunc);
            level<<"WD-PROGRESS-1 "<<attemptedLevel<<'\n';
            level.close();
            if(!level) throw std::runtime_error("Could not write intake progress.");
            std::filesystem::rename(staging,path);
            admissionLevel=attemptedLevel;
            notice(std::string(progressName(admissionLevel))+" unlocked.");
        } catch(const std::exception& e) {notice(e.what());}
    }
    unsigned seed() const { return fixedSeed ? *fixedSeed : std::random_device{}(); }
    std::filesystem::path savePath(int slot=0) const {
        if(slot==7) return data/"sentence.wd";
        return data/"saves"/(slot==0 ? "autosave.wd" : "slot-"+std::to_string(slot)+".wd");
    }
    bool slotExists(int slot) const {
        std::error_code error;
        return std::filesystem::is_regular_file(savePath(slot),error);
    }
    void refreshSaves() {
        for(int slot=0;slot<int(screen.saveSlots.size());++slot) {
            screen.saveSlots[slot].clear();
            if(!slotExists(slot)) continue;
            try {
                const auto saved=Game::inspectSave(savePath(slot));
                const auto time=std::to_string(saved.hour)+":"+(saved.minute<10 ? "0" : "")+std::to_string(saved.minute);
                std::string state;
                if(saved.phase==int(Phase::Released)) state=" / Released";
                else if(saved.phase==int(Phase::Escaped)) state=" / Escaped";
                else if(saved.phase==int(Phase::Executed)) state=" / Executed";
                else if(saved.phase==int(Phase::Dead)) state=" / Died";
                screen.saveSlots[slot]="Day "+std::to_string(saved.day)+" / "+time+state;
            } catch(const std::exception&) {
                screen.saveSlots[slot]="Unreadable save";
            }
        }
    }
    void saveTo(int slot) {
        if(game.phase()==Phase::Ready) return;
        std::filesystem::create_directories(data/"saves");
        game.save(savePath(slot));
        if(slot==0) autoSavedAt=game.tick();
        refreshSaves();
    }
    void autosave(bool closing=false) {
        if(!autoEnabled || game.phase()==Phase::Ready || (!closing && game.tick()-autoSavedAt<game.minuteSteps()*180)) return;
        try { saveTo(0); }
        catch(const std::exception& error) {
            autoSavedAt=game.tick();
            notice(error.what());
            if(closing) std::cerr<<"Window Diary autosave: "<<error.what()<<'\n';
        }
    }
    void loadFrom(int slot) {
        if(!slotExists(slot)) {notice("That slot is empty.");return;}
        auto restored=Game::load(writing,savePath(slot));
        game=std::move(restored);
        if(useRefinedServices && !screen.legacyControls) game.enableRefinedServices();
        if(useRegistrationRounds && !screen.legacyControls) game.enableRegistrationRounds();
        if(!screen.legacyControls) {game.encounter(encounterCode(EncounterAction::Enable));game.planAction(planCode(PlanAction::Enable));game.fieldAction(fieldCode(FieldAction::Enable));game.exchangeDeal(-1);game.exchangeDeal(-2);game.socialAction(-2);game.fieldAction(fieldCode(FieldAction::LiveClock));game.fieldAction(fieldCode(FieldAction::FreeMotion));if(useStorage) game.storageAction(storageCommand(StorageAction::Enable));}
        if(usePrisonMap && !screen.legacyControls) {
            game.mapAction(mapCode(MapMove::EnableRevised));
            if(useOperationBoard) game.operationAction(operationCode(OperationMove::Enable));
        }
        galleryHeld.fill(false);stopGalleryAfterLoad=true;nextGalleryStepSound=0;screen.galleryCrewOffset=0;
        lastMenuTurn=-1;shownRegistration=-1;screen.formDay=-1;
        screen.dayChoice=game.days();screen.daysText=std::to_string(screen.dayChoice);screen.packed=game.property();
        screen.deathSentence=game.deathSentence();screen.panel=Panel::None;screen.scroll=0;
        screen.paused=false;screen.noticePause=false;screen.inmate=-1;screen.focus=-1;
        remainder=0;story=game.tick()*fixedStep;endTime=ended(game) ? 5.f : 0.f;
        postedWeek=game.calendarDay()/7;readPlan=game.planPosted();autoSavedAt=game.tick();
        camera.reset();camera.reducedMotion=screen.reduced;screen.cameraClose=false;
        notice("Sentence loaded.");retainUnlocks();
    }
    int estimate() const {
        int total=0;
        for(char c:screen.estimateText) total=total*10+(c-'0');
        return total;
    }
    void contact(CommunityAction action,int mode) {
        const auto pre=game.input().size();
        int actor=screen.inmate, argument=0;
        switch(action) {
            case CommunityAction::AskInfo: argument=screen.topic*16+(mode==1 ? 0 : screen.offerPrice);break;
            case CommunityAction::AskInfoForItem: argument=screen.topic*16+screen.good;break;
            case CommunityAction::Buy: case CommunityAction::Offer:
                argument=(mode==2 ? screen.wanted : screen.good)*16+(mode==1 ? 0 : screen.offerPrice);break;
            case CommunityAction::TakeFrom: {
                argument=mode==2 ? screen.wanted : screen.good;
                if(mode==3) {
                    auto items=game.exchangeOptions(actor,false);argument=screen.dealWant;
                    if((argument==Game::exchangeEmpty || std::ranges::find(items,argument)==items.end()) && items.size()>1) argument=items[1];
                }
                break;
            }
            case CommunityAction::Invite: argument=mode;break;
            case CommunityAction::Accept: case CommunityAction::Decline: actor=game.invitation().actor;break;
            case CommunityAction::Answer:
                actor=game.question().actor;
                argument=estimate()*32+(mode==1 ? 16+screen.good : screen.offerPrice);break;
            case CommunityAction::DeclineQuestion: actor=game.question().actor;break;
            case CommunityAction::SellCell: case CommunityAction::SellFitting:
                argument=screen.saleItem*16+screen.offerPrice;break;
            default: break;
        }
        if(const auto reason=game.communityBarrier(action,actor,argument);!reason.empty()) {notice(reason);return;}
        game.interact(action,actor,argument);
        if(game.input().size()==pre) return;
        if(action==CommunityAction::Leave ||
           (!screen.legacyControls && game.inCorner() && (action==CommunityAction::Invite || action==CommunityAction::Accept))) {
            screen.panel=Panel::None;screen.inmate=-1;remainder=0;
        }
        else if(game.inCorner()) screen.inmate=game.cornerGuest();
        notice({});
    }
    void useMap(int code) {
        const bool outside=game.prisonMap().outside;
        const int floor=game.prisonMap().floor;
        const auto move=MapMove(code/65536);
        const auto reply=game.mapAction(code);
        if(outside!=game.prisonMap().outside || floor!=game.prisonMap().floor) {
            galleryHeld.fill(false);screen.panel=Panel::None;screen.mapFloor=-1;remainder=0;
        }
        if(!reply.empty()) notice(game.prisonMap().outside && reply==game.prisonMap().line ? std::string{} : reply);
        if(move==MapMove::SellNote && game.encounters().duel>=0) screen.panel=Panel::None;
    }
    void submitConsole() {
        const std::string command=std::move(screen.consoleInput);
        screen.consoleInput.clear();
        screen.consoleLines={"> "+command};
        screen.scroll=0;
        std::istringstream args(command);
        std::string op,value;
        args>>op;
        const auto show=[&](std::string_view scope) {
            auto lines=game.developerStatus(scope);
            screen.consoleLines.insert(screen.consoleLines.end(),lines.begin(),lines.end());
        };
        const auto message=[&](std::string_view message) {screen.consoleLines.emplace_back(message);};
        if(op=="/help" || op.empty()) {
            for(const auto line:{"/state   /people   /needs   /items   /upgrades",
                "/specs on|off                  Toggle debug readings on the HUD",
                "/credits AMOUNT                Add or subtract personal credits",
                "/food ID AMOUNT                Add or remove a pantry dish",
                "/item ID AMOUNT                Add or remove property",
                "/supply ID AMOUNT              Add or remove consumables",
                "/upgrade ID on|off             Install or remove a fitting",
                "/need ID VALUE                  Set a need on the 0 to 10000 scale",
                "/health VALUE   /mood VALUE   /distress VALUE",
                "/kill ID|all                    Remove an actor or the entire roster",
                "/release ID   /hire ID         Release or bring in an actor",
                "/trust ID VALUE                 Set individual trust from -100 to 100",
                "/actor-health ID VALUE          Set resident health or warden energy",
                "/lockdown on|off                Control public movements",
                "/stock FOOD_ID VALUE           Set a prison food reserve",
                "/fund AMOUNT                    Add or subtract prison funds",
                "/token ID AMOUNT                 Add or remove a work or trade item",
                "/permit ID on|off               Set a specialist permit (0 to 5)",
                "/shift-slots NUMBER             Set tomorrow's 1 to 3 booking slots",
                "/advance MINUTES                Advance up to one game day",
                "IDs are listed by /people, /needs, /items and /upgrades."}) message(line);
            return;
        }
        if(op=="/state" || op=="/needs" || op=="/items" || op=="/people" || op=="/upgrades") {
            show(op.substr(1));return;
        }
        if(op=="/specs") {
            if(!(args>>value) || (value!="on" && value!="off")) {message("Usage: /specs on|off");return;}
            screen.devSpecs=value=="on";message(screen.devSpecs ? "Debug readings visible." : "Debug readings hidden.");return;
        }
        if(op=="/advance") {
            int minutes{};
            if(!(args>>minutes) || minutes<1 || minutes>1440 || game.phase()!=Phase::Playing) {
                message("Usage: /advance MINUTES (1 to 1440, during a session)");return;
            }
            game.advance(game.minuteSteps()*minutes);
            show("state");return;
        }
        struct Entry {std::string_view name;DevAction action;int arguments;};
        constexpr std::array commands{
            Entry{"/credits",DevAction::Credits,1},Entry{"/food",DevAction::Food,2},Entry{"/item",DevAction::Item,2},
            Entry{"/supply",DevAction::Supply,2},Entry{"/upgrade",DevAction::Upgrade,2},Entry{"/need",DevAction::Need,2},
            Entry{"/health",DevAction::Health,1},Entry{"/mood",DevAction::Mood,1},Entry{"/distress",DevAction::Distress,1},
            Entry{"/kill",DevAction::Kill,3},Entry{"/release",DevAction::Release,3},Entry{"/hire",DevAction::Hire,3},
            Entry{"/trust",DevAction::Trust,2},Entry{"/actor-health",DevAction::ActorHealth,2},Entry{"/lockdown",DevAction::Lockdown,1},
            Entry{"/stock",DevAction::Stock,2},Entry{"/fund",DevAction::Fund,1},Entry{"/token",DevAction::Token,2},
            Entry{"/permit",DevAction::Permit,2},Entry{"/shift-slots",DevAction::ShiftSlots,1}};
        const auto entry=std::find_if(commands.begin(),commands.end(),[&](auto e){return e.name==op;});
        if(entry==commands.end()) {message("Unknown command. Type /help.");return;}
        const auto read=[&](int& number) {
            if(!(args>>value)) return false;
            if(value=="on" || value=="off" || (value=="all" && entry->action==DevAction::Kill)) {
                number=value=="on" ? 1 : value=="all" ? 63 : 0;return true;
            }
            const auto parsed=std::from_chars(value.data(),value.data()+value.size(),number);
            return parsed.ec==std::errc{} && parsed.ptr==value.data()+value.size();
        };
        int subject=0, amount=0;
        if((entry->arguments!=1 && !read(subject)) || (entry->arguments!=3 && !read(amount)) || args>>value) {
            message("Check the arguments with /help.");return;
        }
        const auto before=game.input().size();
        game.developer(entry->action,subject,amount);
        if(game.input().size()==before) message("This command needs a started session and a valid ID or value.");
        else {message("Applied.");show("state");}
    }

    void notice(std::string words) { screen.notice=std::move(words); }
    void newGame(int days) {
        const bool motion=screen.reduced, musicMuted=screen.musicMuted, muted=screen.muted, audioAvailable=screen.audioAvailable, specs=screen.devSpecs, legacyControls=screen.legacyControls;
        screen={};screen.musicMuted=musicMuted;screen.devSpecs=specs;screen.legacyControls=legacyControls;interface.dismissWorldMenu(); if(useEnterprise && !useCommunity) screen.panel=useCommunal ? Panel::Daily : Panel::Schedule; screen.dayChoice=days; screen.daysText=std::to_string(days); screen.reduced=motion; screen.muted=muted; screen.audioAvailable=audioAvailable;
        camera.reset(); camera.reducedMotion=motion;
        game=Game(writing,seed(),days,false,true,true,true,admissionLevel,useRenovations,useRenovations,useEnterprise,useCommunal,useCommunity,useOperations,!screen.legacyControls);
        galleryHeld.fill(false);stopGalleryAfterLoad=false;nextGalleryStepSound=0;
        story=0; endTime=0; remainder=0; postedWeek=0; readPlan=0;lastMenuTurn=-1;shownRegistration=-1;autoSavedAt=0;refreshSaves();
    }
    void open(Panel p) {
        screen.noticePause=false;
        if(p==Panel::People) {
            screen.dealOffer=screen.dealWant=Game::exchangeEmpty;screen.dealDraft={};
            screen.dealCounter.reset();screen.incomingBid=false;screen.dealPages={};screen.tradeScroll={};screen.draggedDeal=-1;screen.dealReply.clear();startInformation(0);
        }
        screen.panel=screen.panel==p ? Panel::None : p;
        screen.scroll=0;screen.focus=-1;
    }
    void openLocker(int tab) {
        screen.lockerTab=tab;screen.lockerItem=-1;screen.lockerPage=0;
        open(Panel::Locker);
    }
    void moveTradeRow(int encoded,int quantity) {
        if(screen.panel!=Panel::People || screen.peopleTab!=2 || screen.dealCounter || !game.tradeWilling(screen.inmate)) return;
        constexpr int stride=Game::exchangeEmpty+1;
        const int lane=encoded/stride,item=encoded%stride;
        if(encoded<0 || lane>=4) return;
        const bool mine=lane%2==0,returning=lane>=2;
        auto& terms=screen.dealDraft;
        int& amount=item==Game::exchangeEmpty ? (mine ? terms.pay : terms.charge) :
            (mine ? terms.give[item] : terms.want[item]);
        const int held=item==Game::exchangeEmpty ? game.tradeMoney(screen.inmate,mine) : game.exchangeStock(screen.inmate,item,mine);
        const int available=returning ? amount : std::max(0,held-amount);
        const int units=quantity<0 ? available : std::min(available,quantity);
        amount+=returning ? -units : units;
        screen.dealReply.clear();
    }
    void startInformation(int mode) {
        screen.infoMode=std::clamp(mode,0,2);
        screen.infoSelection=mode==1 && game.question().actor==screen.inmate ? game.question().topic : -1;
        screen.infoItem=-1;screen.infoCredits=0;screen.infoScroll={};screen.draggedInfo=-1;
        screen.infoFinished=false;screen.infoReply.clear();screen.estimateText.clear();screen.editEstimate=false;
    }
    bool infoTableOpen() const {
        return screen.panel==Panel::People && screen.peopleTab==1 && game.operations() && !screen.legacyControls;
    }
    bool infoSubjectAvailable(int subject) const {
        if(screen.inmate<0 || screen.inmate>=actorCount) return false;
        if(screen.infoMode==1) return game.question().actor==screen.inmate;
        if(screen.infoMode==2) return game.prisonMap().enabled && subject>=0 && subject<actorCount &&
            subject!=screen.inmate && game.prisonMap().notes[subject].topic>=0;
        if(subject>=0 && subject<int(infoNames.size())) return true;
        if(subject==infoClinic) return game.operations();
        if(subject==infoSketch) return game.prisonMap().enabled;
        if(subject>=infoDistrict && subject<infoDistrict+3) return !game.prisonMap().enabled && game.field().clock.enabled;
        const int job=subject-infoWorkBase;
        return job>=0 && job<game.workListingCount() && game.applicationsPosted() &&
            game.dailyPlan(game.calendarDay()+1).work[job].start>=0;
    }
    void moveInfoRow(int encoded,int quantity) {
        if(!infoTableOpen() || screen.infoFinished || screen.infoMode==2 || !infoSubjectAvailable(screen.infoSelection) ||
            encoded<0 || encoded>=2*infoRowStride) return;
        const int item=encoded%infoRowStride;
        const bool returning=encoded>=infoRowStride;
        const bool answer=screen.infoMode==1;
        if(item==infoCurrency) {
            const bool fixed=!answer && screen.infoSelection>=infoDistrict && screen.infoSelection<infoDistrict+3;
            const int maximum=std::min(fixed ? 3 : 15,game.tradeMoney(screen.inmate,!answer));
            if(fixed && maximum<3) return;
            const int available=returning ? screen.infoCredits : std::max(0,maximum-screen.infoCredits);
            const int units=quantity<0 || fixed ? available : std::min(available,quantity);
            if(units<=0) return;
            screen.infoCredits+=returning ? -units : units;
            if(!returning) screen.infoItem=-1;
        } else {
            if(returning) {if(screen.infoItem!=item) return;screen.infoItem=-1;}
            else {
                if(!answer && screen.infoSelection>=int(infoNames.size())) return;
                const int count=answer ? game.exchangeStock(screen.inmate,item,false) : game.personalStock(Goods(item));
                if(count<=0) return;
                screen.infoItem=item;screen.infoCredits=0;
            }
        }
        screen.infoReply.clear();
    }
    void sendInformation(bool pass=false) {
        if(!infoTableOpen() || screen.infoFinished || screen.inmate<0 || screen.inmate>=actorCount) return;
        const int actor=screen.inmate,s=screen.infoSelection,m=screen.infoMode;
        auto fail=[&](std::string reason){screen.infoReply=std::move(reason);};
        if(!infoSubjectAvailable(s)) {fail("The information is no longer available.");return;}
        if(pass && m!=1) return;
        if(!pass && m==1 && screen.estimateText.empty()) {fail("Enter an estimate first.");return;}
        const int payment=screen.infoCredits,item=screen.infoItem;
        if(!pass && (payment<0 || payment>15 || (payment && item>=0) || item>=infoCurrency ||
            (payment>0 && game.tradeMoney(actor,m==0)<payment))) {
            fail("Check the payment on the table.");return;
        }
        if(!pass && item>=0 && (m==2 || (m==0 && s>=int(infoNames.size())) ||
            (m==1 ? game.exchangeStock(actor,item,false) : game.personalStock(Goods(item)))==0)) {
            fail("That item is no longer available for this exchange.");return;
        }
        std::string response;
        if(m==1 || (m==0 && s<int(infoNames.size()))) {
            const auto action=pass ? CommunityAction::DeclineQuestion : m==1 ? CommunityAction::Answer :
                item>=0 ? CommunityAction::AskInfoForItem : CommunityAction::AskInfo;
            const int value=pass ? 0 : m==1 ? estimate()*32+(item>=0 ? 16+item : payment) : s*16+(item>=0 ? item : payment);
            if(auto reason=game.communityBarrier(action,actor,value);!reason.empty()) {fail(reason);return;}
            game.interact(action,actor,value);response=game.contactLine();
        } else if(m==2) {
            response=game.mapAction(mapCode(MapMove::SellNote,actor*64+s));
            if(game.encounters().duel>=0) {screen.panel=Panel::None;notice(response);return;}
        } else if(s==infoClinic || s>=infoWorkBase) {
            const auto action=s==infoClinic ? HomeAction::AskNote : HomeAction::AskWork;
            const int value=s==infoClinic ? actor*16+payment : actor*512+(s-infoWorkBase)*16+payment;
            if(auto reason=game.homeBarrier(action,value);!reason.empty()) {fail(reason);return;}
            game.homeAction(action,value);
            response=game.subtitle().words;
        } else if(s==infoSketch) {
            response=game.mapAction(mapCode(MapMove::AskRoute,actor*32+payment));
        } else if(s>=infoDistrict && s<infoDistrict+3) {
            game.fieldAction(fieldCode(FieldAction::Sketch,actor,s-infoDistrict+(payment>0 ? 3 : 0)));
            response=game.field().said;
        } else {fail("Choose information first.");return;}
        screen.infoFinished=true;screen.draggedInfo=-1;screen.editEstimate=false;
        screen.infoReply=game.personName(actor)+": "+(response.empty() ? "There is no new information to share." : response);
        notice({});
    }
    void digit(unsigned code) {
        if(screen.panel==Panel::Console) {
            if(code>=32 && code<=126 && code!='~' && code!='`' && screen.consoleInput.size()<160)
                screen.consoleInput.push_back(static_cast<char>(code));
            return;
        }
        if(screen.editEstimate) {
            if(code>='0' && code<='9' && screen.estimateText.size()<3) screen.estimateText.push_back(static_cast<char>(code));
            return;
        }
        if(!screen.editDays || code<'0' || code>'9') return;
        if(screen.replaceDays) screen.daysText.clear();
        screen.replaceDays=false;
        if(screen.daysText.size()<4) screen.daysText.push_back(static_cast<char>(code));
    }
    bool manageActivities() const {return game.operations() && !screen.legacyControls;}
    void showWorkForm() {
        if(!game.registrationRounds() || !game.applicationsPosted()) return;
        const auto day=game.calendarDay()+1;
        if(screen.formDay!=day) {
            screen.formDay=day;screen.formTab=0;screen.formPage=0;screen.formJob=-1;
            screen.formChoices.fill(-1);
            const auto plan=game.dailyPlan(day);
            for(int job=0;job<game.workListingCount();++job) if(plan.work[job].start>=0 &&
                (screen.formJob<0 || plan.work[job].start<plan.work[screen.formJob].start))
                screen.formJob=job;
        }
        screen.panel=Panel::WorkForm;screen.focus=-1;screen.noticePause=false;
        screen.scroll=0;notice({});
        interface.dismissWorldMenu();
    }
    void fileWorkForm() {
        if(screen.panel!=Panel::WorkForm || screen.formDay!=game.calendarDay()+1) return;
        const auto picked=std::ranges::count_if(screen.formChoices,[](int entry){return entry>=0;});
        if(picked==0) return;
        if(!game.registrationIsOpen() || picked>game.formAllowance()-game.filedForms()) {
            notice("Check the registration window and the number of applications left.");return;
        }
        for(int job=0;job<game.workListingCount();++job) if(screen.formChoices[job]>=0) {
            if(auto reason=game.workApplicationBarrier(job,ApplyMode(screen.formChoices[job]));!reason.empty()) {
                screen.formTab=0;screen.formJob=job;notice(std::move(reason));return;
            }
        }
        for(int job=0;job<game.workListingCount();++job) if(screen.formChoices[job]>=0)
            game.applyForWork(job,ApplyMode(screen.formChoices[job]));
        game.finishRegistrationVisit(true);
        screen.formChoices.fill(-1);screen.panel=Panel::None;notice({});
    }
    void showDiningMenu(bool extras) {
        if(!game.refinedServices() || game.publicPlace()!=PublicPlace::Dining) return;
        screen.extrasMenu=extras;screen.dishes={-1,-1,-1};screen.scroll=0;screen.focus=-1;
        screen.panel=Panel::CanteenMenu;
        if(!extras) lastMenuTurn=game.diningTray().ready;
    }
    bool diningMenuDue() const {
        return game.awaitingDiningTray() && game.diningTray().ready!=lastMenuTurn && game.workCall().job<0;
    }
    void submit(ActivityOrder order) {
        if(screen.noticePause) return;
        auto reason=game.submitActivity(order,screen.paused);
        if(reason.empty() && (screen.panel==Panel::Locker || screen.panel==Panel::Pantry)) screen.panel=Panel::None;
        notice(std::move(reason));
    }
    void handle(Control c) {
        if(game.storageEnabled() && !screen.legacyControls &&
            (screen.panel==Panel::ShopCounter || screen.panel==Panel::CanteenMenu ||
                (screen.panel==Panel::Locker && screen.lockerTab==4))) {
            int retail=-1;
            switch(c.command) {
                case Command::Buy: retail=storageId(StorageKind::Property,c.argument);break;
                case Command::BuySupply: retail=storageId(StorageKind::Supply,c.argument);break;
                case Command::Trade: retail=storageId(StorageKind::Trade,c.argument);break;
                case Command::Food:
                    if(c.argument/64==2 || c.argument/64==4) retail=storageId(StorageKind::Food,c.argument%64);
                    break;
                case Command::HomeAction:
                    if(c.argument/65536==int(HomeAction::BuyWash)) retail=storageId(StorageKind::Wash,c.argument%65536);
                    if(c.argument/65536==int(HomeAction::BuyGarment)) retail=storageId(StorageKind::Garment,c.argument%65536);
                    break;
                default: break;
            }
            if(retail>=0) {
                sound(Sound::Click);
                notice(game.storageAction(storageCommand(StorageAction::Purchase,retail,int(screen.delivery))));
                return;
            }
        }
        if(c.command!=Command::None && c.command!=Command::Encounter && c.command!=Command::TutorialShuttle && c.command!=Command::TutorialSkip)
            sound(Sound::Click);
        if(game.field().ledgerOpen && ((screen.panel==Panel::PlanBoard && screen.planTab==2) || screen.panel==Panel::TeamLocker ||
                screen.panel==Panel::Field || (screen.panel==Panel::Storage && screen.storageSite==StorageSite::Team)) &&
            (c.command==Command::ClosePanel || (c.command==Command::PlanTab && c.argument!=2) || c.command==Command::SessionMenu || c.command==Command::Save || c.command==Command::Load))
            game.fieldAction(fieldCode(FieldAction::Ledger));
        if(game.field().meeting && screen.panel==Panel::Field && (c.command==Command::ClosePanel || c.command==Command::SessionMenu))
            game.fieldAction(fieldCode(FieldAction::CloseMeeting));
        if(game.operations() && !screen.legacyControls && c.command!=Command::WorldObject &&
            c.command!=Command::MenuScroll && c.command!=Command::Switch && c.command!=Command::WorkInput &&
            c.command!=Command::RemoveQueuedActivity && c.command!=Command::Stop)
            interface.dismissWorldMenu();
        if(screen.panel==Panel::People && (c.command==Command::ClosePanel || c.command==Command::PeopleTab || c.command==Command::SessionMenu)) {
            screen.dealCatalog=-1;screen.draggedInfo=-1;
            if(screen.incomingBid) {
                game.socialAction(Game::socialCode(screen.inmate,Game::SocialMove::PassOffer));
                screen.incomingBid=false;screen.dealCounter.reset();screen.dealDraft={};
            }
            if(screen.peopleTab==7 && game.socialLife().chatActor==screen.inmate)
                game.socialAction(Game::socialCode(screen.inmate,Game::SocialMove::Leave));
        }
        if(c.command!=Command::ChooseDays) screen.editDays=false;
        if(c.command!=Command::EditEstimate) screen.editEstimate=false;
        switch(c.command) {
            case Command::ChooseDays:
                if(game.phase()==Phase::Ready) screen.editDays=screen.replaceDays=true;
                break;
            case Command::SentenceType:
                if(game.phase()==Phase::Ready) screen.deathSentence=!screen.deathSentence;
                break;
            case Command::Pack: {
                const unsigned bit=1u<<c.argument;
                if(!game.canPack(c.argument)) {notice("This item is still locked.");break;}
                if((screen.packed&bit) || std::popcount(screen.packed)<game.packLimit()) {
                    screen.packed^=bit;
                    notice(properties[c.argument].use);
                } else notice("Your intake allowance is full. Remove one to make space.");
                break;
            }
            case Command::Begin:
                if(game.phase()==Phase::Ready && screen.panel!=Panel::Tutorial) {
                    int days=0;
                    auto end=screen.daysText.data()+screen.daysText.size();
                    auto parsed=std::from_chars(screen.daysText.data(),end,days);
                    if(parsed.ec!=std::errc{} || parsed.ptr!=end || days<1 || days>9999) {
                        notice("Enter a sentence between 1 and 9999 days."); break;
                    }
                    game=Game(writing,game.seed(),days,false,true,true,true,admissionLevel,useRenovations,useRenovations,useEnterprise,useCommunal,useCommunity,useOperations,!screen.legacyControls); game.setProperty(screen.packed); game.setDeathSentence(screen.deathSentence);
                    screen.dayChoice=days; game.begin();
                    if(!screen.legacyControls) {game.encounter(encounterCode(EncounterAction::Enable));game.planAction(planCode(PlanAction::Enable));game.fieldAction(fieldCode(FieldAction::Enable));game.exchangeDeal(-1);game.exchangeDeal(-2);game.socialAction(-2);game.fieldAction(fieldCode(FieldAction::LiveClock));game.fieldAction(fieldCode(FieldAction::FreeMotion));if(useStorage) game.storageAction(storageCommand(StorageAction::Enable));}
                    if(useRefinedServices && !screen.legacyControls) game.enableRefinedServices();
                    if(useRegistrationRounds && !screen.legacyControls) game.enableRegistrationRounds();
                    if(usePrisonMap && !screen.legacyControls) {
            game.mapAction(mapCode(MapMove::EnableRevised));
            if(useOperationBoard) game.operationAction(operationCode(OperationMove::Enable));
        }
                    screen.paused=false;
                    screen.panel=Panel::None; screen.notice.clear(); remainder=0;
                }
                break;
            case Command::Decision:
                if(!screen.paused) {game.decideEscape(c.argument); screen.notice.clear();}
                break;
            case Command::WorkInput: if(!screen.paused && game.atWork()) {game.workChoice(c.argument);sound(Sound::Tool);} break;
            case Command::Switch: if(!screen.paused) {game.switchRoom(c.argument);sound(c.argument==0 ? Sound::Latch : c.argument==3 || c.argument==4 ? Sound::Fabric : Sound::Switch);} break;
            case Command::Tutorial:
                if(game.phase()==Phase::Ready) {
                    sound(Sound::Television);screen.panel=Panel::Tutorial;
                    screen.tutorialTime=0;screen.tutorialRate=1;screen.tutorialPaused=false;
                    screen.tutorialScrubbing=false;screen.editDays=false;screen.focus=-1;drag=false;
                }
                break;
            case Command::TutorialPlay:
                if(screen.panel==Panel::Tutorial) {
                    if(screen.tutorialTime>=tutorialBeats.back()) {
                        screen.tutorialTime=0;screen.tutorialPaused=false;
                    } else screen.tutorialPaused=!screen.tutorialPaused;
                    screen.tutorialRate=1;
                }
                break;
            case Command::TutorialShuttle:
                if(screen.panel==Panel::Tutorial) {
                    const int direction=c.argument<0 ? -1 : 1;
                    sound(direction<0 ? Sound::Rewind : Sound::Forward);
                    const int rate=screen.tutorialRate*direction;
                    screen.tutorialRate=direction*(rate==2 ? 4 : rate==4 ? 8 : 2);
                    screen.tutorialPaused=false;
                }
                break;
            case Command::TutorialSkip:
                ++screen.tutorialSeek;
                sound(c.argument<0 ? Sound::Rewind : Sound::Forward);
                if(screen.panel==Panel::Tutorial)
                    screen.tutorialTime=std::clamp(screen.tutorialTime+c.argument,0.f,tutorialBeats.back());
                break;
            case Command::WorkForm: showWorkForm();break;
            case Command::FormTab: screen.formTab=std::clamp(c.argument,0,1);screen.focus=-1;break;
            case Command::FormPage:
                screen.formPage=std::clamp(screen.formPage+c.argument,0,serviceJobs-1);
                screen.focus=-1;break;
            case Command::FormJob:
                if(c.argument>=0 && c.argument<game.workListingCount()) screen.formJob=c.argument;
                break;
            case Command::FormChoice:
                if(screen.panel==Panel::WorkForm && c.argument>=0 && c.argument<game.workListingCount()) {
                    auto& choice=screen.formChoices[c.argument];
                    screen.formJob=c.argument;
                    if(choice>=0) {choice=-1;notice({});}
                    else if(auto reason=game.workApplicationBarrier(c.argument,ApplyMode::Standard);!reason.empty()) notice(std::move(reason));
                    else if(std::ranges::count_if(screen.formChoices,[](int entry){return entry>=0;})<
                            game.formAllowance()-game.filedForms()) {choice=0;notice({});}
                    else notice("Remove a selection to make room on the form.");
                }
                break;
            case Command::FormMethod:
                if(screen.panel==Panel::WorkForm && screen.formJob>=0 && c.argument>=0 &&
                    c.argument<int(ApplyMode::Count) && screen.formChoices[screen.formJob]>=0) {
                    auto reason=game.workApplicationBarrier(screen.formJob,ApplyMode(c.argument));
                    if(reason.empty()) screen.formChoices[screen.formJob]=c.argument;
                    notice(std::move(reason));
                }
                break;
            case Command::FileWorkForm: fileWorkForm();break;
            case Command::RefuseWork:
                game.refuseWorkCall();break;
            case Command::CanteenMenu:
                showDiningMenu(c.argument!=0);break;
            case Command::SelectDish:
                if(screen.panel==Panel::CanteenMenu && !screen.extrasMenu && c.argument>=0 && c.argument<3*64) {
                    auto& item=screen.dishes[c.argument/64];
                    const int dish=c.argument%64;
                    item=item==dish ? -1 : dish;
                    notice({});
                }
                break;
            case Command::CollectTray:
                if(screen.panel==Panel::CanteenMenu && !screen.extrasMenu) {
                    if(auto reason=game.trayBarrier(screen.dishes);!reason.empty()) notice(std::move(reason));
                    else {game.collectTray(screen.dishes);screen.panel=Panel::None;notice({});}
                }
                break;
            case Command::SitAtTable:
                if(!screen.paused) game.chooseDiningTable(c.argument);
                break;
            case Command::Stop:
                if(screen.panel==Panel::CanteenMenu) screen.panel=Panel::None;
                if((!screen.paused || manageActivities()) && !screen.noticePause) {game.stopActivity();notice({});}
                break;
            case Command::RemoveQueuedActivity:
                if(manageActivities() && c.argument>0 && game.removeQueuedActivity(unsigned(c.argument))) notice({});
                break;
            case Command::Page: {
                int total=0;
                for(int n=0;n<int(Action::Count);++n) {
                    auto a=Action(n);
                    if(int(info(a).group)!=screen.group || a==Action::Medical || (a>=Action::WindowOpen && a<=Action::LampOff)) continue;
                    if(game.catalogueShows(a)) ++total;
                }
                screen.activityPage=std::clamp(screen.activityPage+c.argument,0,std::max(0,(total-1)/5)); break;
            }
            case Command::Market:
                if(game.communal()) {screen.reviewDay=game.calendarDay();open(Panel::Daily);}
                else open(game.enterprise() ? Panel::Schedule : Panel::Market);
                break;
            case Command::Daily:
                screen.reviewDay=game.operations() && game.applicationsPosted() ? game.calendarDay()+1 : game.planPosted();screen.bookingPage=0;screen.paperJob=-1;
                open(Panel::Daily);break;
            case Command::DayReview:
                screen.reviewDay=game.calendarDay()+c.argument;screen.bookingPage=0;screen.paperJob=-1;break;
            case Command::DailyPage: screen.bookingPage=std::clamp(screen.bookingPage+c.argument,0,game.operations() ? 12 : 3);break;
            case Command::RotaSelect: screen.paperJob=c.argument;screen.applicationMode=0;break;
            case Command::ApplicationMode: screen.applicationMode=c.argument;break;
            case Command::AskWork:
                if(game.operations() && screen.inmate>=0 && screen.paperJob>=0) {
                    const int data=screen.inmate*512+screen.paperJob*16+screen.offerPrice;
                    const auto reason=game.homeBarrier(HomeAction::AskWork,data);
                    if(reason.empty()) game.homeAction(HomeAction::AskWork,data);
                    else notice(reason);
                } else notice("Choose an assignment on the wall timetable first.");
                break;
            case Command::RotaFilter: screen.onlyWork=!screen.onlyWork;screen.bookingPage=0;screen.paperJob=-1;break;
            case Command::WorkApply:
                if(const auto reason=game.workApplicationBarrier(c.argument/4,ApplyMode(c.argument%4));!reason.empty()) notice(reason);
                else {game.applyForWork(c.argument/4,ApplyMode(c.argument%4));notice("Form submitted. Check the paper after the duty desk has reviewed it.");}
                break;
            case Command::Locker: openLocker(c.argument);break;
            case Command::LockerTab: screen.lockerTab=c.argument;screen.lockerItem=-1;screen.lockerPage=0;screen.scroll=0;break;
            case Command::LockerPage: screen.lockerPage=std::clamp(screen.lockerPage+c.argument,0,20000);break;
            case Command::LockerSelect: screen.lockerItem=c.argument;screen.scroll=0;break;
            case Command::SessionMenu: clearGalleryKeys();open(Panel::Session);break;
            case Command::GalleryCrewOffset:
                screen.galleryCrewOffset=std::max(0,c.argument);break;
            case Command::Inventory: {
                if(c.argument<0 || c.argument>int(StorageSite::Team) || !game.canAccessStorage(StorageSite::Carry)) break;
                const auto site=StorageSite(c.argument);
                screen.storageSite=game.canAccessStorage(site) ? site : StorageSite::Carry;
                screen.storageScroll={};screen.selectedStorage=screen.draggedStorage=-1;
                notice({});open(Panel::Storage);
                break;
            }
            case Command::StorageItem:
                screen.selectedStorage=c.argument;break;
            case Command::StorageScroll:
                if(c.argument>=0 && c.argument/4096<2) screen.storageScroll[c.argument/4096]=c.argument%4096;
                break;
            case Command::StorageAction:
                notice(game.storageAction(c.argument));break;
            case Command::StorageOrder:
                notice(game.storageAction(storageCommand(StorageAction::OrderCapacity,0,c.argument)));break;
            case Command::DeliveryChoice:
                if(c.argument==int(StorageSite::Cell) || c.argument==int(StorageSite::Carry))
                    {screen.delivery=StorageSite(c.argument);notice({});}
                break;
            case Command::GalleryInventory:
                if(game.fieldPackingAvailable(c.argument)) {
                    clearGalleryKeys();
                    screen.packActor=c.argument;screen.packTab=0;screen.packPage=0;open(Panel::GalleryPack);
                }
                break;
            case Command::PackTab:
                screen.packTab=std::clamp(c.argument,0,2);screen.packPage=0;break;
            case Command::PackPage:
                screen.packPage=std::max(0,c.argument);break;
            case Command::GalleryHelp:
                clearGalleryKeys();
                if(game.encounters().maze || game.prisonMap().outside) open(Panel::GalleryHelp);
                break;
            case Command::ShopCounter:
                if(game.shopping()) {screen.shopPage=0;open(Panel::ShopCounter);}
                break;
            case Command::PlanBoard:
                if(screen.panel==Panel::Locker && screen.lockerTab!=4 && game.publicPlace()==PublicPlace::Cell && !game.confined() && !game.atWork() &&
                    (!game.prisonMap().board.enabled || game.operationBoardAccessReason().empty())) {
                    screen.planTab=0;screen.planPerson=0;open(Panel::PlanBoard);
                }
                break;
            case Command::TeamLocker:
                if(game.plan().enabled && game.publicPlace()==PublicPlace::Common && !game.confined()) {
                    screen.planTab=2;screen.planPerson=0;open(Panel::TeamLocker);
                }
                break;
            case Command::PlanTab: screen.planTab=c.argument;screen.operationPage=0;break;
            case Command::OperationMember: screen.operationMember=c.argument;break;
            case Command::OperationPage: screen.operationPage=c.argument;break;
            case Command::OperationSupply: screen.operationSupply=c.argument;break;
            case Command::OperationShare:
                game.operationAction(operationCode(OperationMove::Share,c.argument*128+
                    (game.prisonMap().board.shares[c.argument]==100 ? 0 : std::min(100,game.prisonMap().board.shares[c.argument]+5))));
                break;
            case Command::OperationDo: {
                const auto message=game.operationAction(c.argument);
                if(!message.empty()) notice(message);
                break;
            }
            case Command::PrisonMap: useMap(c.argument);break;
            case Command::MapFloor: screen.mapFloor=c.argument;break;
            case Command::ProfileActor: screen.profileActor=c.argument;break;
            case Command::ProfilePage: screen.profilePage=c.argument;break;
            case Command::PlanKit: screen.planKit=c.argument;break;
            case Command::PlanPerson: screen.planPerson=c.argument;break;
            case Command::PlanOrder:
                game.planAction(c.argument);
                if(game.encounters().duel>=0) screen.panel=Panel::None;
                break;
            case Command::FieldOpen:
                if(game.prisonMap().board.enabled && c.argument/64==4) {
                    screen.planTab=0;screen.operationPage=0;open(Panel::PlanBoard);break;
                }
                if(c.argument/64==3) screen.haulDeferred=false;
                screen.fieldReply.clear();screen.fieldPage=c.argument/64;screen.fieldActor=c.argument%64;screen.fieldIndex=0;screen.fieldRecipient=0;
                screen.panel=Panel::Field;break;
            case Command::MapDistrict: screen.mapDistrict=c.argument;break;
            case Command::FieldZoom: screen.mapWide=!screen.mapWide;break;
            case Command::FieldIndex: screen.fieldIndex=std::max(0,c.argument);break;
            case Command::FieldRecipient: screen.fieldRecipient=std::max(0,c.argument);break;
            case Command::FieldDo: {
                auto action=FieldAction(c.argument/4096);
                if(game.prisonMap().enabled && action==FieldAction::Survey) {useMap(mapCode(MapMove::Sneak));break;}
                if(action==FieldAction::Survey) screen.galleryCrewOffset=0;
                game.fieldAction(c.argument);screen.fieldReply=game.field().said;
                if(screen.panel==Panel::GalleryPack || screen.panel==Panel::Storage) {
                    if(screen.panel==Panel::Storage) notice(screen.fieldReply);
                    break;
                }
                if(game.encounters().maze || game.encounters().duel>=0) {screen.panel=Panel::None;screen.paused=false;}
                else if(game.field().payout && (!screen.haulDeferred || screen.fieldPage==3 || action==FieldAction::ComeHome)) {screen.haulDeferred=false;screen.fieldPage=3;screen.panel=Panel::Field;}
                else if(action==FieldAction::Call && game.field().meeting) {screen.panel=Panel::Field;screen.fieldPage=0;screen.fieldIndex=0;}
                else if(screen.panel==Panel::Field && (screen.fieldPage==3 || (action==FieldAction::Dismiss && !game.field().meeting))) screen.panel=Panel::None;
                break;
            }
            case Command::PlanLaunch:
                if(game.prisonMap().enabled) {useMap(mapCode(MapMove::Launch,game.plan().kind));break;}
                if(game.escapeBarrier().empty() && game.planBarrier().empty()) {
                    screen.galleryCrewOffset=0;
                    game.attemptEscape(game.plan().method);
                    game.encounter(encounterCode(EncounterAction::StartMaze));
                    if(game.encounters().maze) {screen.panel=Panel::None;screen.paused=false;}
                }
                break;
            case Command::InfoMode:
                if(infoTableOpen() && c.argument!=screen.infoMode &&
                    (c.argument==0 || (c.argument==1 && game.question().actor==screen.inmate) ||
                    (c.argument==2 && game.prisonMap().enabled))) startInformation(c.argument);
                break;
            case Command::InfoPick:
                if(infoTableOpen() && !screen.infoFinished && screen.infoMode!=1 && infoSubjectAvailable(c.argument)) {
                    screen.infoSelection=c.argument;screen.infoItem=-1;screen.infoCredits=0;
                    screen.infoReply.clear();screen.infoScroll[0]=0;
                }
                break;
            case Command::InfoRow: moveInfoRow(c.argument,1);break;
            case Command::InfoCash: moveInfoRow((c.argument>0 ? 0 : infoRowStride)+infoCurrency,5);break;
            case Command::InfoScroll:
                if(infoTableOpen() && c.argument>=0 && c.argument/4096<3)
                    screen.infoScroll[c.argument/4096]=std::clamp(c.argument%4096,0,interface.infoMaxOffset(c.argument/4096));
                break;
            case Command::InfoClear:
                if(infoTableOpen() && !screen.infoFinished) {screen.infoItem=-1;screen.infoCredits=0;screen.infoReply.clear();}
                break;
            case Command::InfoSend: sendInformation();break;
            case Command::InfoPass: sendInformation(true);break;
            case Command::DealCatalog:
                if(c.argument<0) screen.dealCatalog=-1;
                else {screen.dealCatalog=c.argument%2;screen.dealCatalogPage=c.argument/2;}
                break;
            case Command::DealOffer: screen.dealOffer=c.argument;screen.dealCatalog=-1;break;
            case Command::DealWant: screen.dealWant=c.argument;screen.dealCatalog=-1;break;
            case Command::DealCash:
                moveTradeRow(c.argument*(Game::exchangeEmpty+1)+Game::exchangeEmpty,5);break;
            case Command::DealRow:
                moveTradeRow(c.argument,1);break;
            case Command::DealScroll:
                if(c.argument>=0 && c.argument/4096<4)
                    screen.tradeScroll[c.argument/4096]=std::clamp(c.argument%4096,0,interface.tradeMaxOffset(c.argument/4096));
                break;
            case Command::DealClear:
                if(!screen.dealCounter) {screen.dealDraft={};screen.tradeScroll={};screen.dealReply.clear();}
                break;
            case Command::SocialChoice:
                game.socialAction(c.argument);screen.peopleTab=7;screen.focus=-1;notice({});
                if(game.encounters().duel>=0) {screen.panel=Panel::None;sound(Sound::Swish);}
                else if(game.socialLife().stage==Game::ChatStage::Closed) screen.peopleTab=4;
                break;
            case Command::BidReply:
                if(c.argument==1 && screen.dealCounter) {
                    screen.dealDraft=*screen.dealCounter;screen.dealCounter.reset();screen.tradeScroll={};
                    // The caller asks without knowing Eli's inventory; his editable slip contains only goods he can deliver.
                    for(int id=0;id<Game::exchangeEmpty;++id) {
                        screen.dealDraft.give[id]=std::min(screen.dealDraft.give[id],game.exchangeStock(screen.inmate,id,true));
                        screen.dealDraft.want[id]=std::min(screen.dealDraft.want[id],game.exchangeStock(screen.inmate,id,false));
                    }
                    screen.dealDraft.pay=std::min(screen.dealDraft.pay,game.tradeMoney(screen.inmate,true));
                    screen.dealDraft.charge=std::min(screen.dealDraft.charge,game.tradeMoney(screen.inmate,false));
                    screen.dealReply="Offer different terms, then send them for consideration.";
                } else if(c.argument==0) {
                    game.socialAction(Game::socialCode(screen.inmate,Game::SocialMove::PassOffer));
                    screen.incomingBid=false;screen.dealDraft={};screen.dealCounter.reset();screen.panel=Panel::None;
                }
                break;
            case Command::DealDecline: screen.dealCounter.reset();screen.dealReply="Back to your original terms.";break;
            case Command::DealSubmit: {
                if(!game.tradeWilling(screen.inmate)) {screen.dealReply="Trading is unavailable right now.";break;}
                const auto terms=screen.dealCounter.value_or(screen.dealDraft);
                if(screen.incomingBid && screen.dealCounter) {
                    bool missing=false;
                    for(int id=0;id<Game::exchangeEmpty;++id) if(terms.give[id]>game.exchangeStock(screen.inmate,id,true)) {
                        screen.dealReply="You don't have enough "+game.exchangeLabel(id)+" available. You can offer something else.";
                        missing=true;break;
                    }
                    if(missing) break;
                }
                auto reply=game.proposeTrade(screen.inmate,terms);
                screen.dealReply=reply.words;screen.dealCounter=reply.counter;screen.tradeScroll={};
                if(screen.incomingBid && !reply.accepted && !reply.counter && screen.dealDraft.encode()==game.socialLife().bid.encode())
                    screen.dealCounter=game.socialLife().bid;
                if(reply.accepted) screen.incomingBid=false;
                if(reply.accepted) screen.dealDraft={};
                break;
            }
            case Command::SetWanted: screen.wanted=(c.argument+int(Goods::Count))%int(Goods::Count);break;
            case Command::Encounter: {
                const auto action=EncounterAction(c.argument/16384);const int value=c.argument%16384;
                int before=game.encounters().cell,round=game.encounters().round,duel=game.encounters().duel;
                game.encounter(c.argument);
                if(action==EncounterAction::Round && duel>=0 && (round!=game.encounters().round || duel!=game.encounters().duel))
                    sound(value==3 ? Sound::Scuff : value==1 || value==10 ? Sound::Block : value>=4 && value<=8 ? Sound::Clack : Sound::Hit);
                else if(action==EncounterAction::Move && before!=game.encounters().cell) sound(Sound::Step);
                else if(action==EncounterAction::Fight && game.encounters().duel>=0) sound(Sound::Swish);
                else if(action!=EncounterAction::Move) sound(Sound::Click);
                if(game.encounters().duel>=0 || ended(game)) {
                    galleryHeld.fill(false);screen.panel=Panel::None;
                }
                screen.focus=-1;
                break;
            }
            case Command::PersonMenu: {
                if(screen.paused || screen.noticePause) {notice("Resume to speak with this person.");break;}
                const auto people=game.scenePeople();
                if(std::ranges::find(people,c.argument)!=people.end()) {
                    game.mapAction(mapCode(MapMove::RecordPerson,c.argument));clearGalleryKeys();
                    screen.inmate=c.argument;screen.peopleTab=4;open(Panel::People);
                }
                break;
            }
            case Command::MenuScroll: interface.stepWorldMenu(c.argument);screen.focus=-1;break;
            case Command::WorldObject:
                if(game.operations() && !screen.legacyControls) {interface.toggleWorldMenu(c.argument);break;}
                switch(c.argument/128) {
                    case 0: openLocker(c.argument%128);break;
                    case 1: screen.reviewDay=game.calendarDay();screen.bookingPage=0;screen.paperJob=-1;open(Panel::Daily);break;
                    case 2: open(Panel::Bin);break;
                    case 3: screen.objectItem=c.argument%128;open(Panel::Object);break;
                    case 4: screen.inmate=c.argument%128;screen.peopleTab=0;open(Panel::People);break;
                    default: break;
                }
                break;
            case Command::HomeAction: {
                const auto action=HomeAction(c.argument/65536);
                const auto value=c.argument%65536;
                if(const auto order=activityOrder(action,value);manageActivities() && order) {
                    submit(*order);
                    break;
                }
                if(!screen.paused && !screen.noticePause) {
                    if(const auto reason=game.homeBarrier(action,value);!reason.empty()) notice(reason);
                    else {
                        game.homeAction(action,value);
                        if(action==HomeAction::Wear || action==HomeAction::CleanSpill || action==HomeAction::Transfer) screen.panel=Panel::None;
                        if(action==HomeAction::DiscardNote) {screen.lockerItem=-1;screen.scroll=0;}
                        if(action==HomeAction::Transfer) {screen.inmate=-1;screen.shopPage=0;}
                        notice({});
                    }
                }
                break;
            }
            case Command::Book:
                if(const auto reason=game.bookingBarrier(c.argument);!reason.empty()) notice(reason);
                else {game.bookWork(c.argument);notice("Shift reserved. This booking is final.");}
                break;
            case Command::Facility:
                if(!screen.paused && !screen.noticePause) {
                    const auto place=PublicPlace(c.argument);
                    if(place==PublicPlace::Cell || game.facilityBarrier(place).empty()) {
                        game.visitPublic(place);screen.panel=Panel::None;
                        screen.publicTab=0;screen.inmate=-1;notice({});
                    } else notice(game.facilityBarrier(place));
                }
                break;
            case Command::PublicTab: screen.publicTab=c.argument;break;
            case Command::SelectInmate: screen.inmate=c.argument;break;
            case Command::Pantry: screen.foodPage=0;open(Panel::Pantry);break;
            case Command::Food:
                if(manageActivities() && !game.confined()) {
                    const auto mode=c.argument/64;
                    if(mode<2 || mode==3) {
                        submit({mode==3 ? ActivityType::PackedMeal : ActivityType::CounterMeal,
                            mode==3 ? c.argument%64 : c.argument});
                        break;
                    }
                }
                if(!screen.paused && !screen.noticePause) {
                    if(c.argument/64==5) game.choosePublicFood(0,5);
                    else if(const auto reason=game.foodBarrier(c.argument%64,c.argument/64);!reason.empty()) notice(reason);
                    else {
                        game.choosePublicFood(c.argument%64,c.argument/64);
                        if(c.argument/64==3) screen.panel=Panel::None;
                        notice({});
                    }
                }
                break;
            case Command::Social:
                if(!screen.paused && !screen.noticePause) {
                    if(const auto reason=game.socialBarrier(c.argument%64,c.argument/64);!reason.empty()) notice(reason);
                    else {game.interactPublic(c.argument%64,c.argument/64);notice({});}
                }
                break;
            case Command::FileIncident: if(!screen.paused && !screen.noticePause) game.reportIncident();break;
            case Command::Schedule: open(Panel::Schedule); break;
            case Command::ShopEnter:
                if(screen.paused) notice("Resume to visit the canteen.");
                else if(const auto reason=game.shopBarrier();!reason.empty()) notice(reason);
                else {game.visitShop(true); screen.panel=Panel::None; screen.shopShelf=0; screen.shopPage=0; notice({});}
                break;
            case Command::ShopLeave:
                if(!screen.paused) {game.visitShop(false); screen.panel=Panel::None; notice({});}
                break;
            case Command::ShopShelf: screen.shopShelf=c.argument;screen.shopPage=0;break;
            case Command::ShopPage:
                if(screen.panel==Panel::Pantry) screen.foodPage=std::max(0,screen.foodPage+c.argument);
                else screen.shopPage=std::max(0,screen.shopPage+c.argument);
                break;
            case Command::Trade:
                if(screen.paused) notice("Resume to trade.");
                else if(const auto reason=game.tradeBarrier();!reason.empty()) notice(reason);
                else if(tradeItems[c.argument].price<0) notice("This item is found through workshop activity.");
                else if(game.credits()<tradeItems[c.argument].price) notice("You need more credits.");
                else {
                    const auto previous=game.tradeStock(c.argument);
                    game.buyTradeItem(c.argument);
                    notice(game.tradeStock(c.argument)>previous ? "Added to property." : "You already hold the maximum.");
                }
                break;
            case Command::Permit:
                if(screen.paused) notice("Resume to buy a permit.");
                else if(const auto reason=game.licenceBarrier(premiumJobs[c.argument]);!reason.empty()) notice(reason);
                else {game.buyLicence(c.argument);notice("Training permit issued.");}
                break;
            case Command::Quota:
                if(screen.paused) notice("Resume to exchange for a quota.");
                else if(const auto reason=game.quotaBarrier(c.argument);!reason.empty()) notice(reason);
                else {game.acquireQuota(c.argument);notice("An extra shift is available today.");}
                break;
            case Command::TheftStart:
                if(!screen.paused) {game.beginTheft(c.argument);screen.panel=Panel::None;}
                break;
            case Command::TheftChoice:
                if(!screen.paused) game.chooseTheft(c.argument);
                break;
            case Command::Supplies: open(Panel::Supplies); break;
            case Command::Upgrades: open(Panel::Upgrades); break;
            case Command::Install:
                if(screen.paused) notice("Resume to install a cell upgrade.");
                else if(const auto barrier=game.upgradeBarrier(c.argument);!barrier.empty()) notice(barrier);
                else {
                    game.installUpgrade(c.argument);
                    notice(game.storageEnabled() ? "Order placed. A crew will deliver and install it." :
                        std::string("Installed ")+cellUpgrades[c.argument].name+".");
                }
                break;
            case Command::Progress: open(Panel::Progress); break;
            case Command::BuySupply:
                if(screen.paused) notice("Resume to use the canteen.");
                else if(game.escapeRoute()>=0 || game.shift().job!=Action::Count) notice("Use the canteen after returning to the cell.");
                else if(const auto reason=game.tradeBarrier();!reason.empty()) notice(reason);
                else if(game.credits()<supplies[c.argument].price) notice("You need more credits for this restock.");
                else {game.buySupply(c.argument);notice("Two units added to your supplies.");}
                break;
            case Command::Buy:
                if(screen.paused) notice("Resume to use the canteen.");
                else if(game.escapeRoute()>=0 || (game.expanded() && game.shift().job!=Action::Count)) notice("Use the canteen after returning to the cell.");
                else if(const auto reason=game.tradeBarrier();!reason.empty()) notice(reason);
                else if(!game.canBuyProperty(c.argument)) notice("This item is still locked.");
                else if(game.stock(c.argument) && !properties[c.argument].consumed) notice("Eli already owns this item.");
                else if(game.credits()<properties[c.argument].price) notice("Complete a paid shift to earn more credits.");
                else {game.buy(c.argument); notice(std::string("Purchased ")+properties[c.argument].name+".");}
                break;
            case Command::Escape: open(Panel::Escape); screen.route=-1; break;
            case Command::Route: screen.route=c.argument; break;
            case Command::Commit:
                if(screen.paused) notice("Resume to begin the attempt.");
                else if(game.escapeBarrier().empty() && screen.route>=0) {
                    game.attemptEscape(screen.route); if(!screen.legacyControls) game.encounter(encounterCode(EncounterAction::StartMaze)); screen.panel=Panel::None; screen.route=-1; notice("The attempt is underway.");
                }
                break;
            case Command::Action:
                if(manageActivities() && !game.confined() && c.argument!=int(Action::Medical) &&
                    !isSwitchAction(Action(c.argument)) && !isJob(Action(c.argument))) {
                    submit({ActivityType::Routine,c.argument});
                    break;
                }
                if(screen.paused) notice("Resume to arrange care.");
                else if(game.phase()==Phase::Playing) {
                    const auto action=static_cast<Action>(c.argument);
                    const auto unavailable=game.unavailable(action);
                    const auto before=game.input().size();
                    game.request(action);
                    if(!screen.legacyControls && game.input().size()!=before && screen.panel==Panel::Locker)
                        screen.panel=Panel::None;
                    notice(unavailable);
                }
                break;
            case Command::Speed:
                screen.speed=c.argument;
                break;
            case Command::Pause:
                if(game.phase()==Phase::Playing && !screen.popupOpen()) screen.paused=!screen.paused;
                break;
            case Command::Tab: screen.group=c.argument; screen.activityPage=0; screen.focus=-1; break;
            case Command::Log: open(Panel::Log); break;
            case Command::HealthReport:
                if(game.canReadMedicalReport()) open(Panel::Health);
                break;
            case Command::Report: if(!ended(game)) break; screen.panel=Panel::Report; screen.scroll=0; break;
            case Command::ClosePanel:
                if(screen.panel==Panel::Field && screen.fieldPage==3 && game.field().payout) screen.haulDeferred=true;
                if(screen.panel==Panel::WorkForm) game.finishRegistrationVisit(false);
                screen.panel=Panel::None;screen.noticePause=false;screen.tutorialScrubbing=false;break;
            case Command::Help: open(Panel::Help); break;
            case Command::Restart: autosave(true);newGame(std::clamp(screen.dayChoice,1,9999)); break;
            case Command::OrbitHome: camera.reset(); screen.cameraClose=false; break;
            case Command::CloseCamera:
                camera.close=!camera.close; camera.manual=true; screen.cameraClose=camera.close; break;
            case Command::Motion:
                screen.reduced=!screen.reduced; camera.reducedMotion=screen.reduced;
                break;
            case Command::Music: {
                screen.musicMuted=!screen.musicMuted;
                std::error_code error;std::filesystem::create_directories(data,error);
                if(!error) {std::ofstream out(data/"music.cfg");out<<int(screen.musicMuted)<<'\n';}
                break;
            }
            case Command::Sound: screen.muted=!screen.muted; break;
            case Command::Save:
                if(game.phase()==Phase::Ready) notice("Begin a sentence before saving.");
                else {refreshSaves();screen.confirmSave=-1;open(Panel::SaveMenu);}
                break;
            case Command::Load: refreshSaves();open(Panel::LoadMenu);break;
            case Command::SaveSlot:
                if(c.argument>0 && c.argument<7) try {
                    if(slotExists(c.argument) && screen.confirmSave!=c.argument) {
                        screen.confirmSave=c.argument;break;
                    }
                    saveTo(c.argument);screen.panel=Panel::None;notice("Saved in slot "+std::to_string(c.argument)+".");
                } catch(const std::exception& error) {notice(error.what());}
                break;
            case Command::LoadSlot:
                if(c.argument>=0 && c.argument<8) try {loadFrom(c.argument);}
                catch(const std::exception& error) {notice(error.what());}
                break;
            case Command::People:
                if(game.hasCompany()) {if(game.inCorner()) screen.inmate=game.cornerGuest();open(Panel::People);}
                break;
            case Command::PeopleTab:
                if(game.tradeTable() && (c.argument==2 || c.argument==6) && !game.tradeWilling(screen.inmate)) break;
                if(screen.peopleTab==4 && c.argument==0 && !screen.legacyControls &&
                    game.question().actor!=screen.inmate && game.invitation().actor!=screen.inmate) contact(CommunityAction::Talk,0);
                if(c.argument==1 && screen.peopleTab!=1 && game.operations() && !screen.legacyControls)
                    startInformation(game.question().actor==screen.inmate ? 1 : 0);
                screen.peopleTab=std::clamp(c.argument,0,7);screen.focus=-1;screen.draggedDeal=-1;screen.draggedInfo=-1;break;
            case Command::ChooseTopic: screen.topic=std::clamp(c.argument,0,int(infoNames.size())-1);break;
            case Command::ChooseGood: screen.good=std::clamp(c.argument,0,int(Goods::Count)-1);break;
            case Command::OfferPrice: screen.offerPrice=std::clamp(screen.offerPrice+c.argument,0,15);break;
            case Command::Contact:
                if((!screen.paused || screen.panel==Panel::People) && !screen.noticePause)
                    contact(CommunityAction(c.argument/8),c.argument%8);
                break;
            case Command::EditEstimate: screen.editEstimate=true;screen.estimateText.clear();break;
            case Command::GoodsPage: screen.goodsPage=std::max(0,screen.goodsPage+c.argument);break;
            case Command::SellProperty: screen.goodsPage=0;screen.saleItem=-1;open(Panel::Sell);break;
            case Command::SellTab: screen.saleKind=c.argument;screen.goodsPage=0;screen.saleItem=-1;break;
            case Command::SaleItem: screen.saleItem=c.argument;break;
            case Command::Console:
                open(Panel::Console);screen.consoleInput.clear();screen.consoleLines={"Type /help to list commands."};break;
            case Command::ConsoleRun: submitConsole();break;
            case Command::Export:
                try {
                    std::filesystem::create_directories(data);
                    std::ofstream report(data/"closing-report.txt");
                    report<<game.report()<<"\nChronological log\n";
                    for(const auto& event:game.events()) report<<timestamp(event.tick,game.minuteSteps())<<"  -  "<<game.eventText(event)<<'\n';
                    report.close();
                    if(!report) throw std::runtime_error("Could not write the closing report.");
                    notice("Report saved to closing-report.txt.");
                } catch(const std::exception& e) { notice(e.what()); }
                break;
            default: break;
        }
    }
    bool showRegistrationIfDue() {
        const auto& round=game.registrationRound();
        if(screen.legacyControls || game.prisonMap().outside || game.prisonMap().room>=0 || round.stage!=RegistrationStage::Waiting) return false;
        if(shownRegistration!=round.stageSince || screen.panel==Panel::None) {
            shownRegistration=round.stageSince;
            showWorkForm();
        }
        return true;
    }
    void clock(double elapsed) {
        if(screen.panel==Panel::Tutorial) {
            if(!screen.tutorialPaused && !screen.tutorialScrubbing && elapsed>0) {
                screen.tutorialTime=std::clamp(screen.tutorialTime+float(elapsed)*screen.tutorialRate,0.f,tutorialBeats.back());
                if(screen.tutorialTime==0 || screen.tutorialTime==tutorialBeats.back()) {
                    screen.tutorialRate=1;
                    screen.tutorialPaused=true;
                }
            }
            return;
        }
        if(ended(game)) { if(autoSavedAt!=game.tick()) autosave(true);endTime+=static_cast<float>(elapsed); return; }
        if(game.phase()!=Phase::Playing) { story+=static_cast<float>(elapsed); return; }
        if(!game.field().payout) screen.haulDeferred=false;
        if(game.field().payout && !screen.haulDeferred && game.encounters().duel<0 && screen.panel==Panel::None) {
            screen.fieldPage=3;screen.panel=Panel::Field;screen.fieldIndex=screen.fieldRecipient=0;
        }
        if(!game.encounters().maze && game.encounters().duel<0 && (!game.field().payout || screen.haulDeferred) && showRegistrationIfDue()) {
            remainder=0;story+=static_cast<float>(elapsed);return;
        }
        if(!game.encounters().maze && game.encounters().duel<0 && screen.panel==Panel::None && diningMenuDue()) showDiningMenu(false);
        if(screen.paused || screen.popupOpen() || (game.encounters().duel>=0 && !(game.field().clock.enabled && game.encounters().maze))) return;
        if(game.field().ledgerOpen) game.fieldAction(fieldCode(FieldAction::Ledger));
        if(game.field().meeting) game.fieldAction(fieldCode(FieldAction::CloseMeeting));
        if(!screen.legacyControls && game.field().enabled && !game.trading()) game.exchangeDeal(-1);
        if(!screen.legacyControls && game.trading() && !game.tradeTable()) game.exchangeDeal(-2);
        if(!screen.legacyControls && game.plan().enabled && !game.field().enabled && !game.plan().live)
            game.fieldAction(fieldCode(FieldAction::Enable));
        if(!screen.legacyControls && game.trading() && !game.socialLife().occasionalBids) game.socialAction(-2);
        if(!screen.legacyControls && game.socialLife().enabled && !game.field().clock.enabled && !game.plan().live)
            game.fieldAction(fieldCode(FieldAction::LiveClock));
        if(!screen.legacyControls && game.field().clock.enabled && !game.field().clock.motion.enabled && !game.plan().live)
            game.fieldAction(fieldCode(FieldAction::FreeMotion));
        if(useStorage && !screen.legacyControls && game.field().clock.motion.enabled && !game.storageEnabled() && !game.plan().live)
            game.storageAction(storageCommand(StorageAction::Enable));
        if(usePrisonMap && !screen.legacyControls && !game.prisonMap().scheduledClinic && !game.encounters().maze && !game.plan().live)
            game.mapAction(mapCode(MapMove::EnableRevised));
        if(usePrisonMap && useOperationBoard && !screen.legacyControls && game.prisonMap().enabled &&
           !game.prisonMap().board.enabled && !game.prisonMap().outside && game.prisonMap().room<0)
            game.operationAction(operationCode(OperationMove::Enable));
        if(stopGalleryAfterLoad) {clearGalleryKeys();stopGalleryAfterLoad=false;}
        const auto stage=game.shift().stage;
        const bool walking=stage==ShiftStage::Departing || stage==ShiftStage::Returning;
        const bool directCare=game.choreography() && stationFor(game.current().request.action).fixture!=Fixture::None;
        const auto& task=game.current();
        const Motion motion=routine(task.request.action).motion;
        const bool settling=task.elapsed<=task.duration/7 || task.elapsed>=task.duration*9/10;
        const bool routineMotion=game.progressive() && motion!=Motion::None && motion!=Motion::Walk &&
            (settling || task.duration<=game.minuteSteps()*44);
        const bool movingWorkProp=game.progressive() && game.atWork() && game.tick()-game.shift().gestureAt<24;
        const auto& incident=game.caughtCue();
        const bool sceneTransition=game.operations() && (game.exitSceneProgress()<1.f ||
            (incident.officer>=0 && game.tick()-incident.since<126) ||
            (game.inCorner() ? game.cornerArrival()<1.f : game.publicPlace()!=PublicPlace::Cell && game.publicArrival()<1.f));
        const bool diningWalk=game.refinedServices() &&
            ((game.mealQueued() && game.mealLineProgress()<1.f) || game.diningTray().seatedAt>game.tick());
        const bool escorted=walking && game.shiftEscort()>=0;
        const auto registrationStage=game.registrationRound().stage;
        const bool officerWalking=registrationStage==RegistrationStage::Approaching || registrationStage==RegistrationStage::Leaving;
        const int speed=game.prisonMap().outside || game.encounters().maze || game.theft().item>=0 || game.workCall().job>=0 || game.needsDiningTable() ? 1 :
            directCare || movingWorkProp || sceneTransition || diningWalk || game.socialLife().caller>=0 || escorted || officerWalking ? std::min(screen.speed,2) :
            walking || routineMotion ? std::min(screen.speed,4) : screen.speed;
        remainder+=elapsed*speed*stepsPerSecond;
        auto steps=static_cast<Tick>(remainder);
        const auto noticeAt=game.nextNoticeTick();
        if(noticeAt>game.tick()) steps=std::min(steps,noticeAt-game.tick());
        const auto registrationAt=game.registrationBoundary();
        if(registrationAt>game.tick()) steps=std::min(steps,registrationAt-game.tick());
        const bool wasOutside=game.prisonMap().outside;
        const int previousFloor=game.prisonMap().floor;
        if(game.refinedServices() && game.mealQueued()) {
            const auto target=game.tick()+steps;
            // Stop on the step that reaches the counter, even when the clock is accelerated.
            while(game.tick()<target && game.mealQueued() && game.phase()==Phase::Playing) game.step();
            if(!diningMenuDue()) game.advance(target-game.tick());
        } else game.advance(steps);
        if(wasOutside!=game.prisonMap().outside || previousFloor!=game.prisonMap().floor) {
            galleryHeld.fill(false);
        }
        if(const auto& map=game.prisonMap();map.outside && steps>0 && game.tick()>=nextGalleryStepSound &&
           (map.position.x!=map.previous.x || map.position.y!=map.previous.y)) {
            sound(Sound::Step);nextGalleryStepSound=game.tick()+((map.keys&gallerySprint) && map.breath>1100 ? 8 : 12);
        }
        if(game.encounters().maze && game.field().clock.motion.enabled) {
            const auto& body=game.field().clock.motion.eli;
            if(game.encounters().duel>=0) galleryHeld.fill(false);
            else if(steps>0 && game.tick()>=nextGalleryStepSound && (body.x!=body.previousX || body.y!=body.previousY)) {
                sound(Sound::Step);nextGalleryStepSound=game.tick()+(body.running ? 8 : 12);
            }
        }
        if(!game.field().payout) screen.haulDeferred=false;
        if(game.field().payout && !screen.haulDeferred && game.encounters().duel<0 && screen.panel==Panel::None) {
            screen.fieldPage=3;screen.panel=Panel::Field;screen.fieldIndex=screen.fieldRecipient=0;
        }
        if(!game.encounters().maze && game.encounters().duel<0 && (!game.field().payout || screen.haulDeferred) && showRegistrationIfDue()) {
            remainder=0;story+=static_cast<float>(elapsed);autosave();return;
        }
        if(!game.prisonMap().outside && !game.encounters().maze && game.communal() && game.planPosted()>readPlan) {
            readPlan=game.planPosted();screen.reviewDay=readPlan;screen.panel=Panel::Daily;
            screen.noticePause=true;screen.bookingPage=0;screen.paperJob=-1;screen.scroll=0;screen.focus=-1;
        } else if(diningMenuDue()) showDiningMenu(false);
        showBidIfReady();
        retainUnlocks();
        autosave();
        if(game.enterprise() && !game.communal() && game.calendarDay()/7!=postedWeek) {
            postedWeek=game.calendarDay()/7;
            notice("Canteen hours posted for week "+std::to_string(postedWeek+1)+".");
        }
        remainder=screen.popupOpen() ? 0 : remainder-steps;
        story+=static_cast<float>(elapsed);
    }
    bool paint(Renderer& renderer,const std::filesystem::path& capture={}) {
        screen.galleryAlpha=static_cast<float>(std::clamp(remainder,0.0,1.0));
        interface.compose(frame,game,screen,renderer.width(),renderer.height(),cursorX,cursorY,endTime,
            std::any_of(screen.saveSlots.begin(),screen.saveSlots.end(),[](const auto& slot){return !slot.empty();}));
        if(screen.panel==Panel::Tutorial || game.prisonMap().outside) {
            frame.world.clear();
            frame.interactions.clear();
            frame.nonShadowVertices=0;frame.transition=0;
            return renderer.draw(frame,capture);
        }
        camera.wideInterface=game.operations() && !screen.legacyControls;
        const float animation=ended(game) ? story+std::min(endTime,5.f) : story;
        scene.compose(frame,game,camera,static_cast<float>(remainder),animation,endTime);
        const auto now=duration<float>(steady_clock::now()-uiClock).count();
        interface.sceneMarkers(frame,game,screen,cursorX,cursorY,now);
        return renderer.draw(frame,capture);
    }
    void showBidIfReady() {
        const auto& life=game.socialLife();
        if(screen.panel!=Panel::None || screen.legacyControls || !game.offerNearby() || game.tick()-life.approached<132 || game.visit().stage!=Stage::Idle) return;
        open(Panel::People);screen.inmate=life.caller;screen.peopleTab=2;screen.incomingBid=true;
        screen.dealDraft=life.bid;screen.dealCounter=life.bid;screen.dealReply=life.opening;
        sound(Sound::Paper);
    }
    void movePointer(float x,float y) {
        if(operationDrag>=0 && screen.panel==Panel::PlanBoard) {
            const int percentage=interface.operationShareAt(x);
            if(percentage!=game.prisonMap().board.shares[operationDrag])
                game.operationAction(operationCode(OperationMove::Share,operationDrag*128+percentage));
        }
        if(drag) camera.orbit(x-cursorX,y-cursorY);
        cursorX=x;cursorY=y;
        interface.dragWorldScroll(y);
        if(screen.tutorialScrubbing) {
            float next=interface.tutorialSeekTime(x);
            if(int(next/3)!=int(screen.tutorialTime/3)) sound(next<screen.tutorialTime ? Sound::Rewind : Sound::Forward);
            screen.tutorialTime=next;
        }
    }
    void nextFocus(bool backwards) {
        if(screen.panel==Panel::None) interface.holdWorldScroll();
        const auto& controls=interface.controls();
        int first=0,last=int(controls.size());
        if(screen.panel!=Panel::None)
            for(int i=0;i<last;++i) if(controls[i].command==Command::None) first=i+1;
        int pos=screen.focus;
        if(pos<first || pos>=last) pos=backwards ? last : first-1;
        screen.focus=-1;
        for(int n=first;n<last;++n) {
            pos=first+(pos-first+(backwards ? -1 : 1)+(last-first))%(last-first);
            if(controls[pos].command!=Command::None) {screen.focus=pos;break;}
        }
    }
    void primaryPointer(bool pressed,bool stack=false) {
        if(!pressed) {
            operationDrag=-1;
            if(screen.draggedInfo>=0) {
                const int encoded=screen.draggedInfo;screen.draggedInfo=-1;
                const int from=encoded/infoRowStride,target=interface.infoLaneAt(cursorX,cursorY);
                const bool click=std::hypot(cursorX-screen.grabbedX,cursorY-screen.grabbedY)<5.f;
                if((click && target==from) || target==(from^1)) {
                    sound(Sound::Click);moveInfoRow(encoded,screen.dragStack ? -1 : 1);
                }
            }
            if(screen.draggedDeal>=0) {
                const int encoded=screen.draggedDeal;
                screen.draggedDeal=-1;
                const int from=encoded/(Game::exchangeEmpty+1),target=interface.tradeLaneAt(cursorX,cursorY);
                const bool click=std::hypot(cursorX-screen.grabbedX,cursorY-screen.grabbedY)<5.f;
                if((click && target==from) || target==(from^2)) {
                    sound(Sound::Click);
                    moveTradeRow(encoded,screen.dragStack ? -1 : 1);
                }
            }
            interface.endWorldScroll();
            if(screen.draggedStorage>=0) {
                const int encoded=screen.draggedStorage;
                screen.draggedStorage=-1;
                if(auto target=interface.storageDrop(cursorX,cursorY);target && int(*target)!=encoded/1048576) {
                    const int route=(encoded/1048576)*3+int(*target);
                    handle({{},Command::StorageAction,storageCommand(screen.dragStack ? StorageAction::MoveStack :
                        StorageAction::Move,encoded%1048576,route)});
                }
            }
            screen.tutorialScrubbing=false;
            return;
        }
        screen.focus=-1;
        if(screen.panel==Panel::None && interface.beginWorldScroll(cursorX,cursorY)) return;
        const auto control=interface.hit(cursorX,cursorY);
        if(infoTableOpen() && control.command==Command::InfoRow) {
            screen.draggedInfo=control.argument;screen.grabbedX=cursorX;screen.grabbedY=cursorY;screen.dragStack=stack;return;
        }
        if(screen.panel==Panel::People && screen.peopleTab==2 && control.command==Command::DealRow) {
            screen.draggedDeal=control.argument;screen.grabbedX=cursorX;screen.grabbedY=cursorY;screen.dragStack=stack;
            return;
        }
        if(screen.panel==Panel::Storage && control.command==Command::StorageItem) {
            screen.draggedStorage=control.argument;screen.grabbedX=cursorX;screen.grabbedY=cursorY;screen.dragStack=stack;
        }
        if(control.command==Command::OperationShare) {
            operationDrag=control.argument;
            game.operationAction(operationCode(OperationMove::Share,operationDrag*128+interface.operationShareAt(cursorX)));
            return;
        }
        if(screen.panel==Panel::Tutorial && control.command==Command::TutorialTimeline) {
            sound(Sound::Seek);screen.tutorialScrubbing=true;
            screen.tutorialTime=interface.tutorialSeekTime(cursorX);
        } else handle(control);
    }
};

void key(GLFWwindow* w,int key,int,int mode,int mods) {
    auto& s=*static_cast<Session*>(glfwGetWindowUserPointer(w));
    if(s.galleryKey(key,mode)) return;
    if(mode==GLFW_RELEASE && s.game.field().clock.enabled && s.game.encounters().maze) {
        const std::array keys{GLFW_KEY_W,GLFW_KEY_D,GLFW_KEY_S,GLFW_KEY_A};
        const std::array arrows{GLFW_KEY_UP,GLFW_KEY_RIGHT,GLFW_KEY_DOWN,GLFW_KEY_LEFT};
        int d=s.game.field().clock.direction;
        if(d<4 && (keys[d]==key || arrows[d]==key)) s.handle({{},Command::Encounter,encounterCode(EncounterAction::Move,4)});
    }
    if(mode!=GLFW_PRESS && mode!=GLFW_REPEAT) return;
    if(key==GLFW_KEY_F8 && mode==GLFW_PRESS) {s.handle({{},Command::Music});return;}
    const auto& encounter=s.game.encounters();
    if(s.game.phase()==Phase::Playing && s.screen.panel==Panel::None && encounter.maze && encounter.duel<0) {
        int direction=-1;
        if(key==GLFW_KEY_W || key==GLFW_KEY_UP) direction=0;
        if(key==GLFW_KEY_D || key==GLFW_KEY_RIGHT) direction=1;
        if(key==GLFW_KEY_S || key==GLFW_KEY_DOWN) direction=2;
        if(key==GLFW_KEY_A || key==GLFW_KEY_LEFT) direction=3;
        if(key==GLFW_KEY_SPACE) direction=4;
        if(direction>=0) {s.handle({{},Command::Encounter,encounterCode(EncounterAction::Move,direction)});return;}
    }
    if(s.screen.panel==Panel::Tutorial && key!=GLFW_KEY_TAB && key!=GLFW_KEY_ENTER &&
        key!=GLFW_KEY_KP_ENTER && key!=GLFW_KEY_F12) {
        if(key==GLFW_KEY_LEFT || key==GLFW_KEY_RIGHT)
            s.handle({{},Command::TutorialSkip,key==GLFW_KEY_LEFT ? -10 : 10});
        else if(key==GLFW_KEY_HOME || key==GLFW_KEY_END)
            s.handle({{},Command::TutorialSkip,key==GLFW_KEY_HOME ? -int(tutorialBeats.back()) : int(tutorialBeats.back())});
        else if(mode==GLFW_PRESS) {
            if(key==GLFW_KEY_SPACE || key==GLFW_KEY_K) s.handle({{},Command::TutorialPlay});
            else if(key==GLFW_KEY_J || key==GLFW_KEY_L) s.handle({{},Command::TutorialShuttle,key==GLFW_KEY_J ? -1 : 1});
            else if(key==GLFW_KEY_ESCAPE) s.handle({{},Command::ClosePanel});
            else if(key==GLFW_KEY_M) s.handle({{},Command::Motion});
        }
        return;
    }
    if(s.screen.panel==Panel::None && s.game.phase()==Phase::Playing && (encounter.maze || encounter.duel>=0)) {
        if(key==GLFW_KEY_ESCAPE) {s.handle({{},Command::SessionMenu});return;}
        if(encounter.maze && (key==GLFW_KEY_F1 || key==GLFW_KEY_H)) {s.handle({{},Command::GalleryHelp});return;}
        if(encounter.maze && encounter.duel<0 && key==GLFW_KEY_M) {s.handle({{},Command::FieldZoom});return;}
        if(key!=GLFW_KEY_TAB && key!=GLFW_KEY_ENTER && key!=GLFW_KEY_KP_ENTER && key!=GLFW_KEY_F12 && key!=GLFW_KEY_GRAVE_ACCENT) return;
    }
    if(s.screen.panel==Panel::None && s.game.prisonMap().outside && encounter.duel<0 && mode==GLFW_PRESS) {
        if(key==GLFW_KEY_E && s.game.mapRoomAtDoor()>=0)
            {s.handle({{},Command::PrisonMap,mapCode(MapMove::Enter,s.game.mapRoomAtDoor())});return;}
        if(key==GLFW_KEY_H || key==GLFW_KEY_F1) {s.handle({{},Command::GalleryHelp});return;}
        if(key==GLFW_KEY_G) {s.handle({{},Command::PrisonMap,mapCode(MapMove::Whistle)});return;}
    }
    if(key==GLFW_KEY_GRAVE_ACCENT && mode==GLFW_PRESS) {s.handle({{},Command::Console});return;}
    if(s.screen.panel==Panel::Console) {
        if(key==GLFW_KEY_ENTER || key==GLFW_KEY_KP_ENTER) s.handle({{},Command::ConsoleRun});
        else if(key==GLFW_KEY_ESCAPE) s.handle({{},Command::ClosePanel});
        else if(key==GLFW_KEY_BACKSPACE && !s.screen.consoleInput.empty()) s.screen.consoleInput.pop_back();
        else if(key==GLFW_KEY_UP) s.screen.scroll=std::max(0,s.screen.scroll-3);
        else if(key==GLFW_KEY_DOWN) s.screen.scroll=std::min(20000,s.screen.scroll+3);
        return;
    }
    if(s.screen.editEstimate) {
        if(key==GLFW_KEY_BACKSPACE && !s.screen.estimateText.empty()) s.screen.estimateText.pop_back();
        else if(key==GLFW_KEY_TAB || key==GLFW_KEY_ENTER || key==GLFW_KEY_ESCAPE) s.screen.editEstimate=false;
        return;
    }
    if(s.screen.editDays) {
        if(key==GLFW_KEY_BACKSPACE || key==GLFW_KEY_DELETE) {
            if(s.screen.replaceDays) s.screen.daysText.clear();
            else if(!s.screen.daysText.empty()) s.screen.daysText.pop_back();
            s.screen.replaceDays=false;
        } else if(key==GLFW_KEY_A && (mods&GLFW_MOD_CONTROL)) s.screen.replaceDays=true;
        else if(key==GLFW_KEY_ENTER || key==GLFW_KEY_KP_ENTER || key==GLFW_KEY_ESCAPE) s.screen.editDays=false;
        else if(key==GLFW_KEY_TAB) s.screen.editDays=false;
        if(key!=GLFW_KEY_TAB) return;
    }
    if(mode==GLFW_REPEAT && key!=GLFW_KEY_UP && key!=GLFW_KEY_DOWN) return;
    if(s.game.theft().item>=0 && key>=GLFW_KEY_1 && key<=GLFW_KEY_4) {
        s.handle({{},Command::TheftChoice,key-GLFW_KEY_1});
        return;
    }
    if(key==GLFW_KEY_TAB) {
        s.nextFocus((mods&GLFW_MOD_SHIFT)!=0);
        return;
    }
    if(key==GLFW_KEY_ENTER || key==GLFW_KEY_KP_ENTER) {
        if(s.screen.focus>=0 && s.screen.focus<static_cast<int>(s.interface.controls().size()))
            s.handle(s.interface.controls()[static_cast<std::size_t>(s.screen.focus)]);
        else if(s.game.phase()==Phase::Ready) s.handle({{},Command::Begin});
        return;
    }
    if(s.screen.panel==Panel::None && (key==GLFW_KEY_UP || key==GLFW_KEY_DOWN) &&
       s.interface.stepWorldMenu(key==GLFW_KEY_UP ? -1.f : 1.f)) {
        s.screen.focus=-1;
        return;
    }
    switch(key) {
        case GLFW_KEY_ESCAPE: s.handle({{},Command::ClosePanel}); break;
        case GLFW_KEY_SPACE: s.handle({{},Command::Pause}); break;
        case GLFW_KEY_1: case GLFW_KEY_2: case GLFW_KEY_4:
            s.handle({{},Command::Speed,key-GLFW_KEY_0}); break;
        case GLFW_KEY_C: s.handle({{},Command::CloseCamera}); break;
        case GLFW_KEY_R: s.handle({{},Command::OrbitHome}); break;
        case GLFW_KEY_M: s.handle({{},Command::Motion}); break;
        case GLFW_KEY_L: s.handle({{},Command::Log}); break;
        case GLFW_KEY_S: if(mods&GLFW_MOD_CONTROL) s.handle({{},Command::Save}); break;
        case GLFW_KEY_O: if(mods&GLFW_MOD_CONTROL) s.handle({{},Command::Load}); break;
        case GLFW_KEY_F1: s.handle({{},Command::Help}); break;
        case GLFW_KEY_F12:
            try {
                std::filesystem::create_directories(s.data);
                s.nextScreenshot=s.data/"frame.ppm";
            } catch(const std::exception& e) { s.notice(e.what()); }
            break;
        case GLFW_KEY_UP: s.screen.scroll=std::max(0,s.screen.scroll-3); break;
        case GLFW_KEY_DOWN: s.screen.scroll=std::min(20000,s.screen.scroll+3); break;
        default: break;
    }
}
void cursor(GLFWwindow* w,double x,double y) {
    auto& s=*static_cast<Session*>(glfwGetWindowUserPointer(w));
    int a,b,c,d;
    glfwGetWindowSize(w,&a,&b); glfwGetFramebufferSize(w,&c,&d);
    const float xx=static_cast<float>(x*c/std::max(1,a)), yy=static_cast<float>(y*d/std::max(1,b));
    s.movePointer(xx,yy);
}
void mouse(GLFWwindow* w,int button,int mode,int mods) {
    auto& s=*static_cast<Session*>(glfwGetWindowUserPointer(w));
    if(button==GLFW_MOUSE_BUTTON_RIGHT)
        s.drag=mode==GLFW_PRESS && s.screen.panel!=Panel::Tutorial && s.frame.viewport.contains(s.cursorX,s.cursorY);
    if(button==GLFW_MOUSE_BUTTON_LEFT) s.primaryPointer(mode==GLFW_PRESS,(mods&GLFW_MOD_SHIFT)!=0);
}
void scrollAtPointer(Session& s,double amount) {
    if(amount==0) return;
    const int direction=amount>0 ? -1 : 1;
    if(s.screen.panel==Panel::Storage) {
        if(auto site=s.interface.storageDrop(s.cursorX,s.cursorY)) {
            const int index=*site==StorageSite::Carry ? 1 : 0;
            auto& offset=s.screen.storageScroll[index];
            offset=std::clamp(offset+direction,0,s.interface.storageMaxOffset(index));
        }
    } else if(s.infoTableOpen()) {
        const int lane=s.interface.infoLaneAt(s.cursorX,s.cursorY);
        if(lane>=0) s.screen.infoScroll[lane]=std::clamp(s.screen.infoScroll[lane]+direction,0,s.interface.infoMaxOffset(lane));
    } else if(s.screen.panel==Panel::People && s.screen.peopleTab==2 && s.game.trading()) {
        const int lane=s.interface.tradeLaneAt(s.cursorX,s.cursorY);
        if(lane>=0) s.screen.tradeScroll[lane]=std::clamp(s.screen.tradeScroll[lane]+direction,0,s.interface.tradeMaxOffset(lane));
    } else if(s.screen.panel==Panel::WorkForm) {
        if(s.screen.formTab==0) s.handle({{},Command::FormPage,direction});
    } else if(s.screen.panel!=Panel::None || ended(s.game)) {
        s.screen.scroll=std::clamp(s.screen.scroll-static_cast<int>(amount*3),0,20000);
    } else if(auto offset=s.interface.scrollGalleryCrew(s.cursorX,s.cursorY,s.screen.galleryCrewOffset,direction)) {
        s.screen.galleryCrewOffset=*offset;s.screen.focus=-1;
    } else if(s.interface.scrollWorld(s.cursorX,s.cursorY,amount)) s.screen.focus=-1;
    else if(s.frame.viewport.contains(s.cursorX,s.cursorY)) {
        s.camera.zoom=std::clamp(s.camera.zoom*std::pow(1.08f,static_cast<float>(amount)),.70f,1.7f);
        s.camera.manual=true;
    }
}
void scroll(GLFWwindow* w,double,double y) {
    scrollAtPointer(*static_cast<Session*>(glfwGetWindowUserPointer(w)),y);
}
void smoke(Session& s,Renderer& renderer,GLFWwindow* window,const std::filesystem::path& capture,Audio* audio,bool registrationOnly) {
    // Hover checks drive framebuffer coordinates directly. Native pointer events can arrive after a resize.
    if(window) glfwSetCursorPosCallback(window,nullptr);
    s.usePrisonMap=false;s.useOperationBoard=false;
    auto require=[](bool condition,const char* message) { if(!condition) throw std::runtime_error(message); };
    std::set<std::pair<int,int>> pointerChecks;
    auto clickable=[&](const Control& c) {
        const float scale=std::min({1.30f,renderer.width()/1100.f,renderer.height()/790.f});
        for(float v:{.5f,.15f,.85f}) for(float u:{.5f,.15f,.85f}) {
            const float px=(c.box.x+c.box.w*u)*scale,py=(c.box.y+c.box.h*v)*scale;
            if(px<0 || py<0 || px>=renderer.width() || py>=renderer.height()) continue;
            const auto hit=s.interface.hit(px,py);
            if(hit.command==c.command && hit.argument==c.argument) return true;
        }
        return false;
    };
    auto checkPanel=[&] {
        if(s.screen.panel==Panel::None) return;
        const auto& buttons=s.interface.controls();
        auto first=buttons.begin();
        // Underlying scene controls are deliberately covered by the modal background.
        for(auto it=buttons.begin();it!=buttons.end();++it) if(it->command==Command::None) first=it+1;
        for(auto it=first;it!=buttons.end();++it) {
            if(!clickable(*it)) throw std::runtime_error("Unreachable button "+std::to_string(int(it->command))+
                "/"+std::to_string(it->argument)+" in panel "+std::to_string(int(s.screen.panel))+" at "+s.game.clock());
            pointerChecks.emplace(int(it->command),it->argument);
        }
    };
    auto draw=[&](const std::filesystem::path& image={}) {
        for(int i=0;i<30;++i) {
            if(window) glfwPollEvents();
            if(audio) audio->update(s.game,s.screen.muted,s.screen.musicMuted,s.tape());
            if(s.paint(renderer,image)) {checkPanel();return;}
            std::this_thread::sleep_for(milliseconds(14));
        }
        throw std::runtime_error("Smoke test could not present a frame.");
    };
    auto control=[&](Command command,int argument=0) {
        for(const auto& c:s.interface.controls()) if(c.command==command && c.argument==argument) {
            const float scale=std::min({1.30f,renderer.width()/1100.f,renderer.height()/790.f});
            for(float v:{.5f,.15f,.85f}) for(float u:{.5f,.15f,.85f}) {
                const float px=(c.box.x+c.box.w*u)*scale,py=(c.box.y+c.box.h*v)*scale;
                if(px<0 || py<0 || px>=renderer.width() || py>=renderer.height()) continue;
                const auto actual=s.interface.hit(px,py);
                if(actual.command==command && actual.argument==argument) {
                    s.movePointer(px,py);s.primaryPointer(true);s.primaryPointer(false);return;
                }
            }
        }
        throw std::runtime_error("Smoke test could not find control "+std::to_string(int(command))+
            " with argument "+std::to_string(argument)+" at "+s.game.clock()+".");
    };
    const auto hover=[&](Hotspot kind,int item=0) {
        draw();
        const auto& controls=s.interface.controls();
        const auto dot=std::find_if(controls.begin(),controls.end(),[&](const Control& c){
            return c.command==Command::WorldObject && c.argument==hotspotKey(kind,item);
        });
        if(dot==controls.end()) throw std::runtime_error("Missing scene dot "+std::to_string(int(kind))+" in venue "+std::to_string(int(s.game.publicPlace()))+".");
        const float scale=std::min({1.30f,renderer.width()/1100.f,renderer.height()/790.f});
        s.cursorX=(dot->box.x+dot->box.w*.5f)*scale;
        s.cursorY=(dot->box.y+dot->box.h*.5f)*scale;
        draw();std::this_thread::sleep_for(milliseconds(165));draw();
    };
    const auto saveTest=[&] {
        s.handle({{},Command::Save});s.handle({{},Command::SaveSlot,1});
        if(s.screen.panel==Panel::SaveMenu) s.handle({{},Command::SaveSlot,1});
    };
    const auto loadTest=[&] {
        s.handle({{},Command::Load});s.handle({{},Command::LoadSlot,1});
    };
    const auto sceneShot=[&](std::string_view suffix) {
        if(s.game.operations() && s.screen.panel!=Panel::None) {draw();std::this_thread::sleep_for(milliseconds(160));}
        draw(capture.parent_path()/(capture.stem().string()+"-"+std::string(suffix)+".ppm"));
    };
    const auto originalSeed=s.fixedSeed;
    if(!registrationOnly) {
      {
        s.usePrisonMap=true;s.useOperationBoard=true;s.fixedSeed=15u;s.admissionLevel=0;s.newGame(8);draw();control(Command::Begin);
        hover(Hotspot::Locker);control(Command::Locker,0);draw();control(Command::PlanBoard);sceneShot("operation-choose");
        // The board is also reachable through a stale panel or legacy shortcut. Confirm
        // that confinement locks it without leaving live hit targets or trapping the clock.
        const auto beforeBooth=s.game;
        UiVerification::holdInBooth(s.game,45);
        sceneShot("operation-board-locked");
        require(s.game.confined() && s.game.operationBoardAccessReason().find("holding booth")!=std::string::npos &&
            std::ranges::none_of(s.interface.controls(),[](const Control& c) {
                return c.command==Command::OperationDo || c.command==Command::OperationShare || c.command==Command::PlanTab;
            }),"The holding booth left planning controls enabled.");
        control(Command::ClosePanel);draw();
        require(s.screen.panel==Panel::None,"The locked board could not be closed.");
        s.screen.panel=Panel::Locker;s.screen.lockerTab=0;
        sceneShot("operation-locker-locked");
        require(std::ranges::none_of(s.interface.controls(),[](const Control& c) {return c.command==Command::PlanBoard;}),
            "The holding-booth locker showed a live planning shortcut.");
        s.game=beforeBooth;s.screen.panel=Panel::PlanBoard;draw();
        require(s.game.operationBoardAccessReason().empty(),"The board stayed locked in an ordinary cell.");
        control(Command::OperationDo,operationCode(OperationMove::Choose,1));sceneShot("operation-scout");
        control(Command::ClosePanel);draw();
        const auto common=s.game.dailyPlan(0).common.open;
        s.game.advance((common-480)*s.game.minuteSteps()-s.game.tick());
        s.game.homeAction(HomeAction::Transfer,int(PublicPlace::Common));s.game.advance(215);draw();
        const int target=s.game.mapSceneRoom();
        for(int actor:s.game.scenePeople()) if(!Game::isWarden(actor)) {
            s.game.developer(DevAction::Trust,actor,100);
            s.game.encounter(encounterCode(EncounterAction::Invite,actor));
        }
        require(s.game.teamRoster().size()>1,"Operation audit could not recruit a teammate.");
        hover(Hotspot::Door);control(Command::PrisonMap,mapCode(MapMove::Sneak));draw();
        require(s.game.prisonMap().board.stage==OperationStage::Scout && s.game.operationKnows(target),"Scouting did not chart the room.");
        control(Command::PrisonMap,mapCode(MapMove::Leave));draw();
        hover(Hotspot::Locker);control(Command::Locker,0);draw();control(Command::PlanBoard);draw();
        control(Command::OperationDo,operationCode(OperationMove::Target,target));draw();
        control(Command::OperationDo,operationCode(OperationMove::Advance));sceneShot("operation-prepare");
        control(Command::PlanTab,1);draw();
        const auto team=s.game.teamRoster();
        const auto first=*std::ranges::find_if(team,[](int id){return id!=eliSlot;});
        control(Command::OperationDo,operationCode(OperationMove::Order,first*16+int(OperationTask::FindMask)));
        sceneShot("operation-crew");
        require(s.game.prisonMap().board.members[first].order.status==OrderState::Sent,"The crew order did not enter the queue.");
        control(Command::PlanTab,0);draw();control(Command::OperationDo,operationCode(OperationMove::Advance));draw();
        control(Command::OperationMember,teamSlot);draw();
        const auto& controls=s.interface.controls();
        const auto slider=std::ranges::find(controls,Command::OperationShare,&Control::command);
        require(slider!=controls.end(),"The crew split slider was absent.");
        const auto track=slider->box;
        const float scale=std::min({1.30f,renderer.width()/1100.f,renderer.height()/790.f});
        s.movePointer((track.x+track.w*.17f)*scale,(track.y+track.h*.5f)*scale);s.primaryPointer(true);
        s.movePointer((track.x+track.w*.33f)*scale,s.cursorY);s.primaryPointer(false);sceneShot("operation-cuts");
        require(s.game.prisonMap().board.shares[teamSlot]==33 && s.game.prisonMap().board.shares[eliSlot]==67,
            "Dragging the cut slider did not produce an exact split.");
        std::cout<<"Operation board smoke passed: new-plan cards, scouting target, preparation, crew report and percentage drag.\n";
        s.useOperationBoard=false;
      }
        s.usePrisonMap=true;s.fixedSeed=15u;s.admissionLevel=0;s.newGame(8);draw();control(Command::Begin);
        s.game.advance((s.game.dailyPlan(0).meals[0].open-480)*s.game.minuteSteps());
        hover(Hotspot::Door);control(Command::PrisonMap,mapCode(MapMove::Sneak));draw();
        require(s.game.prisonMap().outside && s.game.mapRoomAtDoor()==0,"The door dot did not start the shared map at Eli's door.");
        require(s.game.prisonMap().revised,"New intake did not generate the expanded prison.");
        sceneShot("prison-corridors");control(Command::PrisonMap,mapCode(MapMove::Enter,0));draw();
        require(s.game.prisonMap().eliFeed.action==FeedAction::OpenDoor && s.game.prisonMap().outside,"The TV missed the animated door entry.");
        s.game.advance(8);sceneShot("prison-door-feed");s.game.advance(16);draw();
        require(!s.game.prisonMap().outside && s.game.publicPlace()==PublicPlace::Cell,"Entering the cell did not return to its 3D scene.");
        hover(Hotspot::Locker);control(Command::Locker,0);draw();
        control(Command::PlanBoard);draw();control(Command::PlanTab,4);sceneShot("prison-notebook");
        require(s.screen.planTab==4 && s.screen.panel==Panel::PlanBoard,"The explored map was missing from the locker board.");
        control(Command::ClosePanel);draw();
        require(!s.game.facilityOpen(PublicPlace::Infirmary),"The clinic opened before its scheduled hours.");
        const auto consultation=s.game.infirmaryHours(0);
        s.game.advance((consultation.open-480)*s.game.minuteSteps()-s.game.tick());draw();
        hover(Hotspot::Door);control(Command::HomeAction,int(HomeAction::Transfer)*65536+int(PublicPlace::Infirmary));
        s.game.advance(214);draw();
        require(s.game.publicPlace()==PublicPlace::Infirmary,"The scheduled infirmary visit did not open.");
        hover(Hotspot::Clinic);sceneShot("scheduled-infirmary");
        s.game.advance((consultation.close-480)*s.game.minuteSteps()-s.game.tick());
        require(s.game.publicPlace()==PublicPlace::Cell,"Closing time did not return Eli from the infirmary.");
        const auto common=s.game.dailyPlan(0).common.open;
        s.game.advance((common-480)*s.game.minuteSteps()-s.game.tick());
        s.game.homeAction(HomeAction::Transfer,int(PublicPlace::Common));s.game.advance(215);draw();
        const auto people=s.game.scenePeople();
        require(!people.empty(),"No one was available for the private-corner regression.");
        const auto guest=people.front();
        s.game.developer(DevAction::Trust,guest,100);
        hover(Hotspot::Person,guest);control(Command::PersonMenu,guest);draw();
        control(Command::PeopleTab,0);draw();
        control(Command::PeopleTab,4);draw();
        control(Command::PeopleTab,3);draw();
        for(int i=0;i<6 && !s.game.inCorner();++i) {
            control(Command::Contact,int(CommunityAction::Invite)*8+1);
            if(!s.game.inCorner()) {s.game.advance(121);draw();}
        }
        require(s.game.inCorner() && s.screen.panel==Panel::None,"Accepting the invitation left the walk hidden behind the conversation.");
        const auto invited=s.game.tick();s.clock(1.0);
        require(s.game.tick()>invited,"Time did not resume for the walk to the private corner.");
        s.game.advance(101);sceneShot("private-corner-fixed");
        s.handle({{},Command::Contact,int(CommunityAction::Leave)*8});s.game.advance(101);draw();
        for(int actor:s.game.scenePeople()) if(!Game::isWarden(actor)) {
            s.game.developer(DevAction::Trust,actor,100);
            s.game.encounter(encounterCode(EncounterAction::Invite,actor));
        }
        require(s.game.crewCount()>0,"The camera audit had no teammates to show.");
        s.interface.dismissWorldMenu();s.movePointer(0,0);draw();
        hover(Hotspot::Door);control(Command::PrisonMap,mapCode(MapMove::Sneak));sceneShot("prison-crew-cameras");
        require(s.game.prisonMap().outside,"The crew camera audit did not reach the global map.");
        const auto crew=s.game.teamRoster();
        const int lost=*std::ranges::find_if(crew,[](int id){return id!=eliSlot;});
        s.game.advance(5);s.game.developer(DevAction::Kill,lost,0);s.game.advance(5);
        require(s.game.prisonMap().actors[lost].feed.action==FeedAction::Dead,"The crew camera missed a teammate's death.");
        sceneShot("prison-crew-signal-loss");
        control(Command::PrisonMap,mapCode(MapMove::Surrender));s.game.advance(10);sceneShot("prison-surrender-feed");
        s.game.advance(22);sceneShot("prison-signal-loss");
        require(!s.game.prisonMap().outside && s.game.prisonMap().eliFeed.action==FeedAction::Caught,
            "Surrender did not end the map visit and cut Eli's TV signal.");
        std::cout<<"Prison map smoke passed: exploration fog, the locker sketch, scheduled clinic hours, door entry, private invitation and TV signal loss.\n";
        s.usePrisonMap=false;
        s.fixedSeed=12u;s.admissionLevel=0;s.newGame(8);draw();control(Command::Pack,10);control(Command::Begin);
        for(int i=0;i<12;++i)
            require(s.game.submitActivity({ActivityType::Routine,int(Action::Walk)},true).empty(),"Could not populate a long dot menu.");
        hover(Hotspot::Eli);
        const auto menuBox=[&](Command command,int argument) {
            auto row=std::ranges::find_if(s.interface.controls(),[&](const auto& c) {
                return c.command==command && c.argument==argument;
            });
            require(row!=s.interface.controls().end(),"Missing option in the continuous-scroll audit.");
            return row->box;
        };
        const int topRow=int(s.game.actionQueue()[1].id), tailRow=int(s.game.actionQueue().back().id);
        const Rect track=menuBox(Command::MenuScroll,1);
        const auto rowTop=[&] {
            return menuBox(Command::RemoveQueuedActivity,topRow).y-menuBox(Command::MenuScroll,1).y;
        };
        const float scale=std::min({1.30f,renderer.width()/1100.f,renderer.height()/790.f});
        s.movePointer((track.x-90)*scale,(track.y+118)*scale);draw();
        const float position=rowTop();
        scrollAtPointer(s,-.5);draw();
        const float firstMove=position-rowTop();
        require(firstMove>0 && firstMove<20.f,"Fractional scroll did not animate between positions.");
        for(int i=0;i<3;++i) {std::this_thread::sleep_for(milliseconds(65));draw();}
        const float finalMove=position-rowTop();
        require(finalMove>19.f && finalMove<22.5f,"A fractional scroll was rounded to an entire menu row.");
        sceneShot("dot-menu-scroll");
        s.movePointer((track.x+track.w*.5f)*scale,(track.y+15)*scale);s.primaryPointer(true);
        s.movePointer(s.cursorX,(track.y+track.h+14)*scale);draw();s.primaryPointer(false);draw();
        const auto last=menuBox(Command::RemoveQueuedActivity,tailRow);
        require(last.y>=track.y-.1f && last.y+last.h<=track.y+track.h+.1f,"A scrolled option escaped its list bounds.");
        control(Command::RemoveQueuedActivity,tailRow);
        require(s.game.actionQueue().size()==11,"Clicking a scrolled choice did not activate the intended row.");
        while(!s.game.actionQueue().empty()) s.game.removeQueuedActivity(s.game.actionQueue().back().id);
        s.interface.dismissWorldMenu();s.movePointer(0,0);draw();
        std::cout<<"Dot menu smoke passed: fractional wheel input, eased and clipped rows, scrollbar drag, and clicking after scrolling.\n";
        hover(Hotspot::Eli);control(Command::Inventory,int(StorageSite::Cell));draw();
        const auto apple=storageId(StorageKind::Property,10);
        const auto dragItem=[&](StorageSite from,StorageSite to,bool stack) {
            const auto& controls=s.interface.controls();
            const auto item=std::ranges::find_if(controls,[&](const Control& c) {
                return c.command==Command::StorageItem && c.argument==int(from)*1048576+apple;
            });
            require(item!=controls.end(),"A stack could not be picked up in storage.");
            const float scale=std::min({1.30f,renderer.width()/1100.f,renderer.height()/790.f});
            s.movePointer((item->box.x+22)*scale,(item->box.y+17)*scale);
            if(from==StorageSite::Cell) sceneShot("storage-hover");
            s.primaryPointer(true,stack);
            for(float py=renderer.height()*.52f,px=25;px<renderer.width();px+=10) {
                if(s.interface.storageDrop(px,py)!=to) continue;
                s.movePointer(px,py);
                if(from==StorageSite::Cell) sceneShot("storage-drag");
                s.primaryPointer(false);draw();return;
            }
            throw std::runtime_error("The destination pane was not reachable.");
        };
        dragItem(StorageSite::Cell,StorageSite::Carry,true);
        require(s.game.storedCount(StorageSite::Carry,apple)==2,"The physical Shift-drag did not move the stack.");
        dragItem(StorageSite::Carry,StorageSite::Cell,false);
        require(s.game.storedCount(StorageSite::Cell,apple)==1 && s.game.storedCount(StorageSite::Carry,apple)==1,
            "A normal drag did not move exactly one item back to the locker.");
        control(Command::ClosePanel);
        s.game.developer(DevAction::Credits,0,100);
        const auto opening=s.game.dailyPlan(0).shop.open;
        s.game.advance((opening-480)*s.game.minuteSteps());
        s.game.homeAction(HomeAction::Transfer,int(PublicPlace::Shop));s.game.advance(200);
        hover(Hotspot::Shop);control(Command::ShopCounter);draw();control(Command::ShopShelf,1);draw();
        const int soap=storageId(StorageKind::Supply,int(Supply::Soap)),paper=storageId(StorageKind::Supply,int(Supply::Paper));
        const int paperBefore=s.game.storedCount(StorageSite::Cell,paper);
        control(Command::DeliveryChoice,int(StorageSite::Carry));draw();control(Command::BuySupply,int(Supply::Soap));
        sceneShot("shop-checkout");control(Command::DeliveryChoice,int(StorageSite::Cell));draw();control(Command::BuySupply,int(Supply::Paper));draw();
        require(s.game.storedCount(StorageSite::Carry,soap)==2 && s.game.storedCount(StorageSite::Cell,paper)==paperBefore+2,
            "The two counter destinations did not store the purchases correctly.");
        control(Command::ShopShelf,2);draw();
        for(int i=0;i<int(cellUpgrades.size())/5;++i) {control(Command::ShopPage,1);draw();}
        control(Command::StorageOrder,int(StorageSite::Cell));sceneShot("installation-order");
        require(s.game.capacityOrdered(StorageSite::Cell) && s.game.storageTier(StorageSite::Cell)==0,
            "The counter expanded the locker before the fitting shift.");
        saveTest();loadTest();draw();
        require(s.game.storageEnabled() && s.game.capacityOrdered(StorageSite::Cell) && s.game.storedCount(StorageSite::Carry,soap)==2,
            "Loading lost the counter purchase or the paid installation order.");
        hover(Hotspot::Shop);control(Command::Locker,4);draw();
        control(Command::DeliveryChoice,int(StorageSite::Carry));sceneShot("clothing-checkout");
        control(Command::ClosePanel);
        std::cout<<"Storage graphics smoke passed: drag and Shift-drag, both checkout destinations, fitting orders and desktop save restore.\n";
        s.useStorage=false;
    }
    s.fixedSeed=15u;s.admissionLevel=0;s.newGame(4);draw();
    control(Command::Tutorial);
    s.clock(2.8);sceneShot("tutorial-intake");
    require(s.screen.panel==Panel::Tutorial && s.game.phase()==Phase::Ready && s.game.tick()==0 && s.screen.tutorialTime>0,
        "The tutorial did not animate independently of the sentence.");
    s.handle({{},Command::Begin});
    require(s.game.phase()==Phase::Ready,"The tutorial allowed an intake shortcut to start the sentence.");
    control(Command::TutorialPlay);
    const auto still=s.screen.tutorialTime;
    s.clock(2.5);draw();
    require(s.screen.tutorialTime==still,"Pausing the tutorial did not hold its frame.");
    const auto track=std::ranges::find_if(s.interface.controls(),[](const auto& c){return c.command==Command::TutorialTimeline;});
    require(track!=s.interface.controls().end(),"The tutorial had no seek bar.");
    const auto bar=track->box;
    const float uiScale=std::min({1.30f,renderer.width()/1100.f,renderer.height()/790.f});
    const auto pointerAt=[&](float portion,float offset=0.f) {
        constexpr float knobGutter=10.f, trackLength=565.f;
        const float fraction=(knobGutter+trackLength*portion)/(trackLength+2*knobGutter);
        s.movePointer((bar.x+bar.w*fraction)*uiScale,(bar.y+bar.h*.5f)*uiScale+offset);
    };
    const auto seek=[&](float seconds) {
        pointerAt(seconds/tutorialBeats.back());
        s.primaryPointer(true);s.primaryPointer(false);
        require(std::abs(s.screen.tutorialTime-seconds)<.02f,"The seek bar landed on the wrong time.");
    };
    seek(tutorialBeats[5]+4);
    sceneShot("tutorial-social");
    pointerAt(.30f);s.primaryPointer(true);
    pointerAt(.66f,50);
    const auto dragged=s.screen.tutorialTime;
    s.clock(3);
    require(s.screen.tutorialScrubbing && std::abs(dragged-tutorialBeats.back()*.66f)<.02f &&
        s.screen.tutorialTime==dragged,"Dragging outside the bar failed to seek and hold the tutorial.");
    s.primaryPointer(false);
    require(!s.screen.tutorialScrubbing && s.screen.tutorialPaused,"Releasing the seek bar did not preserve pause.");
    seek(tutorialBeats[7]+10);
    sceneShot("tutorial-work");
    control(Command::TutorialShuttle,-1);s.clock(1.0);
    require(s.screen.tutorialRate==-2 && std::abs(s.screen.tutorialTime-tutorialBeats[7]-8.f)<.02f,
        "Rewind did not play in reverse.");
    control(Command::TutorialShuttle,-1);
    require(s.screen.tutorialRate==-4,"Repeated rewind did not change transport speed.");
    control(Command::TutorialShuttle,1);s.clock(1.5);
    require(s.screen.tutorialRate==2 && std::abs(s.screen.tutorialTime-tutorialBeats[7]-11.f)<.02f,
        "Fast-forward did not advance the tutorial.");
    pointerAt(.5f);s.primaryPointer(true);s.clock(1.0);s.primaryPointer(false);
    const auto resumed=s.screen.tutorialTime;
    s.clock(.5);
    require(s.screen.tutorialTime==resumed+1.f,"Scrubbing while playing did not resume the selected speed.");
    control(Command::TutorialPlay);
    for(std::size_t i=0;i+1<tutorialBeats.size();++i) {
        const float start=tutorialBeats[i],end=tutorialBeats[i+1];
        seek(mix(start,end,.3f));draw();
        seek(mix(start,end,.74f));draw();
    }
    seek(tutorialBeats[4]+11);
    sceneShot("tutorial-canteen");
    seek(tutorialBeats[9]+9);
    sceneShot("tutorial-infirmary");
    if(window) {
        key(window,GLFW_KEY_HOME,0,GLFW_PRESS,0);
        key(window,GLFW_KEY_ENTER,0,GLFW_PRESS,0);
        key(window,GLFW_KEY_RIGHT,0,GLFW_PRESS,0);
        require(s.game.phase()==Phase::Ready && s.screen.tutorialTime==10,"Tutorial keyboard seeking changed intake state.");
        key(window,GLFW_KEY_END,0,GLFW_PRESS,0);
        require(s.screen.tutorialTime==tutorialBeats.back(),"The End key did not seek to the end of the tape.");
    }
    seek(tutorialBeats.back()-1);
    control(Command::TutorialPlay);s.clock(3);draw();
    require(s.screen.tutorialPaused && s.screen.tutorialTime==tutorialBeats.back(),"End of tape did not hold the final frame.");
    control(Command::TutorialPlay);
    require(s.screen.tutorialTime==0,"Tutorial playback could not restart after the final chapter.");
    control(Command::TutorialShuttle,-1);s.clock(2);draw();
    require(s.screen.tutorialPaused && s.screen.tutorialTime==0,"Rewind ran past the start of the tape.");
    control(Command::ClosePanel);draw();
    require(s.game.phase()==Phase::Ready && s.game.tick()==0,"Closing the tutorial started the sentence.");
    control(Command::Begin);
    require(s.game.registrationRounds(),"The release did not enable morning registration visits.");
    s.screen.speed=16;
    s.game.advance(s.game.registrationOpens()-s.game.tick());
    for(int i=0;i<200 && s.game.registrationRound().stage==RegistrationStage::Idle;++i) s.clock(.061);
    require(s.game.registrationRound().stage==RegistrationStage::Approaching,
        "An officer did not arrive during morning registration.");
    s.clock(.76);sceneShot("registration-officer");
    require(std::ranges::any_of(s.interface.controls(),[](const auto& c) {
        return c.command==Command::WorldObject && c.argument==hotspotKey(Hotspot::RegistrationOfficer);
    }),"The arriving officer had no scene interaction.");
    s.clock(2.2);
    const auto pausedAt=s.game.tick();
    require(s.game.registrationRound().stage==RegistrationStage::Waiting && s.screen.panel==Panel::WorkForm &&
        pausedAt==s.game.registrationRound().stageSince,"The form did not open and pause precisely at the officer's arrival.");
    s.clock(2.5);
    require(s.game.tick()==pausedAt,"Time moved while the work application was open.");
    draw();
    control(Command::FormTab,1);sceneShot("skill-evaluation");
    control(Command::FormTab,0);draw();
    const auto formBox=std::ranges::find_if(s.interface.controls(),[](const auto& c){return c.command==Command::FormChoice;});
    require(formBox!=s.interface.controls().end(),"The form offered no available selections.");
    const auto selected=formBox->argument;
    control(Command::FormChoice,selected);draw(capture);
    saveTest();loadTest();s.clock(0);
    require(s.game.tick()==pausedAt && s.screen.panel==Panel::WorkForm &&
        s.game.registrationRound().stage==RegistrationStage::Waiting,
        "Loading a waiting visit did not reopen the paused form.");
    draw();control(Command::FormChoice,selected);draw();control(Command::FileWorkForm);
    require(s.game.tick()==pausedAt && s.game.filedForms()==1 && s.game.registrationRound().stage==RegistrationStage::Leaving &&
        s.screen.panel==Panel::None,"Filing did not resume the morning round.");
    s.clock(.8);sceneShot("registration-departure");
    require(s.game.tick()>pausedAt,"Filing the form left the game paused.");
    std::cout<<"Tutorial and registration graphics smoke passed: all chapters, pause, rewind, fast-forward, drag-to-seek, end stops, timed officer arrival, paused work form, qualitative evaluation, save restore and departure."
        <<" Validation warnings and errors: "<<renderer.validationMessages()<<".\n";
    if(registrationOnly) return;
    // Verify the normal desktop controls for the arcade, including a restore inside it.
    const auto openBoard=[&]{
        hover(Hotspot::Locker);control(Command::Locker,0);draw();control(Command::PlanBoard);draw();
    };
    s.newGame(4);draw();control(Command::Begin);
    hover(Hotspot::Door);
    require(std::ranges::none_of(s.interface.controls(),[](const auto& c){
        return c.command==Command::PlanBoard || c.command==Command::Escape;
    }),"The door still opens the operation board.");
    s.interface.dismissWorldMenu();
    hover(Hotspot::Eli);control(Command::GalleryInventory,eliSlot);draw();
    control(Command::PackTab,1);sceneShot("packing-list");
    control(Command::ClosePanel);draw();
    openBoard();
    control(Command::PlanOrder,planCode(PlanAction::Method,eliSlot,1));sceneShot("operation-board");
    control(Command::PlanTab,2);draw();control(Command::FieldDo,fieldCode(FieldAction::Ledger,eliSlot,1));sceneShot("team-locker");
    control(Command::PlanTab,0);draw();control(Command::FieldDo,fieldCode(FieldAction::Survey));draw();
    const auto& survey=s.game.plan();const int arch=s.game.encounters().cell;
    const std::array travel{-survey.width,1,survey.width,-1};
    std::queue<int> frontier;frontier.push(arch);
    std::vector<int> via(survey.tiles.size(),-1);via[arch]=4;
    int cache=-1;
    while(!frontier.empty() && cache<0) {
        int at=frontier.front();frontier.pop();
        if(survey.tiles[at]>='a' && survey.tiles[at]<='a'+cashFind) {cache=at;break;}
        for(int d=0;d<4;++d) {
            int n=at+travel[d];if(s.game.mazeTile(n)=='#' || via[n]>=0) continue;
            via[n]=d;frontier.push(n);
        }
    }
    require(cache>=0,"The survey had no reachable cache.");
    std::vector<int> path;
    for(int at=cache;at!=arch;at-=travel[via[at]]) path.push_back(via[at]);
    auto explore=[&](int d){
        const std::array keys{GLFW_KEY_W,GLFW_KEY_D,GLFW_KEY_S,GLFW_KEY_A};
        const int next=s.game.encounters().cell+travel[d];
        const int x=(next%survey.width)*galleryUnit+galleryUnit/2;
        const int y=(next/survey.width)*galleryUnit+galleryUnit/2;
        const auto& body=s.game.field().clock.motion.eli;
        for(int step=0;step<32 && (std::abs(x-body.x)>122 || std::abs(y-body.y)>122);++step) {
            s.game.developer(DevAction::Health,0,10000);
            while(s.game.encounters().duel>=0) {
                s.game.developer(DevAction::Health,0,10000);
                s.game.encounter(encounterCode(EncounterAction::Round,0));
                s.game.advance(15);
            }
            s.galleryKey(keys[d],GLFW_PRESS);s.game.advance(1);
        }
        s.galleryKey(keys[d],GLFW_RELEASE);s.game.advance(4);
        require(s.game.encounters().cell==next,"The new movement control could not follow an ordinary passage.");
    };
    for(auto it=path.rbegin();it!=path.rend();++it) explore(*it);
    draw();control(Command::FieldDo,fieldCode(FieldAction::Mark));sceneShot("grounds-survey");
    control(Command::GalleryHelp);sceneShot("gallery-help");
    const auto beforeHelp=s.game.tick();s.clock(.4);
    require(s.game.tick()==beforeHelp,"Reading gallery help advanced the patrol clock.");
    control(Command::ClosePanel);draw();
    require(std::ranges::count(s.interface.controls(),Command::GalleryInventory,&Control::command)==1 &&
        std::ranges::none_of(s.interface.controls(),[](const auto& c){return c.command==Command::GalleryCrewOffset;}),
        "A solo survey displayed crew controls or a second monitor.");
    control(Command::GalleryInventory,eliSlot);draw();
    control(Command::PackTab,2);sceneShot("gallery-find-inventory");
    require(s.game.galleryPack(eliSlot).finds!=GalleryPack{}.finds,"The inventory missed the find carried by Eli.");
    control(Command::ClosePanel);draw();
    control(Command::FieldZoom,0);sceneShot("grounds-chart");control(Command::FieldZoom,0);
    for(int d:path) explore((d+2)%4);
    draw();control(Command::FieldDo,fieldCode(FieldAction::ComeHome));sceneShot("haul-settlement");
    control(Command::ClosePanel);s.clock(.3);draw();require(s.screen.panel==Panel::None && s.game.field().payout,"Closing the haul reopened it or lost the satchel.");
    hover(Hotspot::Locker);control(Command::FieldOpen,3*64);draw();
    s.nextFocus(false);
    require(s.screen.focus>=0 && s.interface.controls()[s.screen.focus].command==Command::ClosePanel,"Keyboard focus escaped the haul window.");
    control(Command::FieldDo,fieldCode(FieldAction::Honor));draw();
    openBoard();control(Command::PlanLaunch);draw();
    require(s.game.encounters().maze,"Committing to an escape did not open the arcade.");
    const bool initialMusic=s.screen.musicMuted,initialSound=s.screen.muted;
    s.handle({{},Command::Music});
    require(s.screen.musicMuted!=initialMusic && s.screen.muted==initialSound,"Arcade music could not be muted independently.");
    s.handle({{},Command::Music});
    const int direction=s.game.mazeTile(s.game.encounters().cell+1)=='#' ? 2 : 1;
    const int move=direction==1 ? GLFW_KEY_D : GLFW_KEY_S;
    s.galleryKey(GLFW_KEY_LEFT_SHIFT,GLFW_PRESS);s.galleryKey(move,GLFW_PRESS);
    s.game.advance(Game::mazeStride);sceneShot("escape-circuit");
    require(s.game.field().clock.motion.eli.running,"Shift did not make Eli run.");
    s.galleryKey(move,GLFW_RELEASE);s.galleryKey(GLFW_KEY_LEFT_SHIFT,GLFW_RELEASE);
    require(s.game.encounters().turn>0 && std::ranges::count(s.game.plan().seen,0)>0,"Movement or fog failed on the generated board.");
    const auto circuitDigest=s.game.digest();saveTest();loadTest();
    require(s.game.digest()==circuitDigest && s.game.encounters().maze,"A saved arcade run did not resume at the same square.");
    draw();control(Command::Encounter,encounterCode(EncounterAction::Withdraw));
    s.useRegistrationRounds=false;
    bool sawResidentLead=false;
    for(unsigned seed=1;seed<=120 && !sawResidentLead;++seed) {
        s.fixedSeed=seed;s.newGame(7);s.handle({{},Command::Begin});
        const auto hours=s.game.dailyPlan(0).common;
        if(!hours || hours.open<480) continue;
        s.game.advance((hours.open-480)*s.game.minuteSteps());
        s.game.homeAction(HomeAction::Transfer,int(PublicPlace::Common));s.game.advance(200);
        if(s.game.publicPlace()!=PublicPlace::Common) continue;
        const auto people=s.game.scenePeople();
        if(std::ranges::count_if(people,[&](int actor){return !s.game.isWarden(actor);})<4) continue;
        for(int actor:people) {
            if(s.game.isWarden(actor)) continue;
            s.game.developer(DevAction::Trust,actor,95);
            if(!s.game.proposesEscape(actor)) continue;
            s.game.encounter(encounterCode(EncounterAction::Invite,actor));
            if(s.game.plan().leader>=0) break;
        }
        const int leader=s.game.plan().leader;
        if(leader<0) continue;
        for(int actor:people) if(actor!=leader && !s.game.isWarden(actor))
            s.game.encounter(encounterCode(EncounterAction::Invite,actor));
        if(s.game.crewCount()<4) continue;
        s.game.fieldAction(fieldCode(FieldAction::Survey));
        if(!s.game.lawfulSurvey()) continue;
        s.game.fieldAction(fieldCode(FieldAction::Mark));
        s.game.fieldAction(fieldCode(FieldAction::ComeHome));
        for(int actor:s.game.teamRoster()) if(actor!=eliSlot)
            s.game.fieldAction(fieldCode(FieldAction::Brief,actor));
        s.game.homeAction(HomeAction::Transfer,int(PublicPlace::Cell));s.game.advance(215);
        if(!s.game.escapeBarrier().empty() || !s.game.planBarrier().empty()) continue;
        openBoard();control(Command::PlanLaunch);draw();
        const auto visibleCrew=[&] {
            std::vector<int> shown;
            for(const auto& c:s.interface.controls()) if(c.command==Command::GalleryInventory && c.argument!=eliSlot)
                shown.push_back(c.argument);
            return shown;
        };
        require(std::ranges::count_if(s.game.plan().members.begin(),s.game.plan().members.begin()+inmateCount,
            [](const auto& member){return member.cell>=0;})>=4,"The crew did not assemble before the gallery test.");
        const auto first=visibleCrew();
        require(first.size()==3 && first.front()==leader,"The crew section did not show three teammates with the resident leader first.");
        sceneShot("resident-led-crew");
        control(Command::GalleryInventory,leader);sceneShot("resident-led-pack");
        require(s.screen.panel==Panel::GalleryPack && s.screen.packActor==leader,"A crew card did not open the correct person's inventory.");
        control(Command::ClosePanel);draw();
        const auto& controls=s.interface.controls();
        const auto portrait=std::ranges::find_if(controls,[&](const auto& c){
            return c.command==Command::GalleryInventory && c.argument==leader;
        });
        require(portrait!=controls.end(),"The leader vanished when closing a pack.");
        const float scale=std::min({1.30f,renderer.width()/1100.f,renderer.height()/790.f});
        s.movePointer((portrait->box.x+5)*scale,(portrait->box.y+5)*scale);
        const auto before=s.game.tick();
        scrollAtPointer(s,-1);draw();
        const auto second=visibleCrew();
        require(s.game.tick()==before && s.screen.panel==Panel::None && s.screen.galleryCrewOffset==1 &&
            second.size()==3 && second.front()==first[1] && second.back()!=first.back(),
            "Wheel scrolling did not reveal the next teammate without opening a panel.");
        sceneShot("crew-monitor-scrolled");
        scrollAtPointer(s,1);draw();
        require(visibleCrew()==first,"Scrolling back did not restore the first three teammates.");
        control(Command::GalleryCrewOffset,1);draw();
        require(visibleCrew()==second,"The next crew arrow did not scroll to the same roster.");
        control(Command::GalleryCrewOffset,0);draw();
        control(Command::Encounter,encounterCode(EncounterAction::Withdraw));
        sawResidentLead=true;
    }
    require(sawResidentLead,"No resident-led expedition with a scrollable crew could be verified.");
    bool sawIncoming=false,sawChat=false,checkedTeamLocker=false;
    for(unsigned seed=1;seed<45 && !(sawIncoming && sawChat);++seed) {
        s.fixedSeed=seed;s.newGame(6);s.handle({{},Command::Begin});
        const auto hours=s.game.dailyPlan(0).common;if(!hours || hours.open<480) continue;
        s.game.advance((hours.open-480)*s.game.minuteSteps());s.game.homeAction(HomeAction::Transfer,int(PublicPlace::Common));
        s.game.advance(200);if(s.game.publicPlace()!=PublicPlace::Common) continue;
        if(!checkedTeamLocker) {
            hover(Hotspot::TeamStore);control(Command::TeamLocker);draw();
            require(s.screen.panel==Panel::TeamLocker && std::ranges::none_of(s.interface.controls(),[](const auto& c){
                return c.command==Command::PlanTab || c.command==Command::PlanBoard;
            }),"The team locker exposed operation planning.");
            control(Command::FieldDo,fieldCode(FieldAction::Ledger,eliSlot,1));draw();
            require(s.game.field().ledgerOpen,"The standalone team locker lost access to the transfer ledger.");
            control(Command::ClosePanel);require(!s.game.field().ledgerOpen,"Closing the team locker left its ledger open.");
            checkedTeamLocker=true;
        }
        if(!sawChat) for(int actor:s.game.scenePeople()) {
            s.handle({{},Command::PersonMenu,actor});draw();
            const auto move=[&](Game::SocialMove m,int topic=0){control(Command::SocialChoice,Game::socialCode(actor,m,topic));draw();};
            move(Game::SocialMove::Open);
            if(s.game.socialLife().stage==Game::ChatStage::Choosing) {
                move(Game::SocialMove::Topic,1);sceneShot("small-talk");move(Game::SocialMove::Ask);sawChat=true;
            }
            control(Command::ClosePanel);if(sawChat) break;
        }
        if(sawIncoming) continue;
        for(int i=0;i<hours.close-hours.open && s.game.publicPlace()==PublicPlace::Common;++i) {
            if(s.game.offerNearby() && s.game.tick()-s.game.socialLife().approached>=132) {
                s.showBidIfReady();sceneShot("resident-offer");
                require(s.screen.incomingBid && s.screen.dealCounter.has_value(),"The caller didn't open both trade slips.");
                Tick hold=s.game.tick();s.clock(.4);require(s.game.tick()==hold,"Reviewing an incoming offer advanced the clock.");
                control(Command::BidReply,1);draw();require(!s.screen.dealCounter && s.screen.incomingBid,"The resident's offer didn't become editable.");
                control(Command::BidReply,0);require(s.screen.panel==Panel::None && !s.game.offerNearby(),"Declining left an invitation open.");
                sawIncoming=true;break;
            }
            s.game.advance(s.game.minuteSteps());
        }
    }
    require(sawIncoming && sawChat && checkedTeamLocker,"The live social interface scenarios were unavailable.");
    bool sawGym=false;
    for(unsigned seed=1;seed<60 && !sawGym;++seed) {
        s.fixedSeed=seed;s.newGame(5);draw();control(Command::Begin);
        const auto hours=s.game.dailyPlan(0).common;
        if(!hours || hours.open<480) continue;
        s.game.advance((hours.open-480)*s.game.minuteSteps());
        s.game.homeAction(HomeAction::Transfer,int(PublicPlace::Gym));s.game.advance(180);
        if(s.game.publicPlace()!=PublicPlace::Gym) continue;
        draw();require(std::ranges::any_of(s.frame.interactions,[](const auto& pin){return pin.kind==int(Hotspot::TrainingRack);}),"Gym equipment had no interaction dot.");
        s.game.encounter(encounterCode(EncounterAction::Train,1));
        require(s.game.encounters().trainingEnd>s.game.tick(),"Gym training could not start.");
        s.game.advance(s.game.encounters().trainingStart-s.game.tick()+80);
        sceneShot("gym-training");sawGym=true;
    }
    if(sawGym) {
        s.game.encounter(encounterCode(EncounterAction::StopTraining));
        for(int id:s.game.scenePeople()) if(!Game::isWarden(id)) {
            s.game.developer(DevAction::Trust,id,90);s.game.encounter(encounterCode(EncounterAction::Invite,id));
            if(!s.game.crewCount()) continue;
            s.handle({{},Command::FieldDo,fieldCode(FieldAction::Call)});draw();
            control(Command::FieldDo,fieldCode(FieldAction::Brief));sceneShot("crew-meeting");control(Command::ClosePanel);draw();
            s.handle({{},Command::FieldOpen,128+id});draw();
            auto gifts=s.game.giftOptions(id);auto next=std::ranges::find_if(gifts,[](int n){return n>=int(Goods::Count);});
            if(next!=gifts.end()) {s.handle({{},Command::FieldIndex,int(next-gifts.begin())});sceneShot("clothing-gift");}
            break;
        }
    }
    require(sawGym,"No gym session was rendered.");
    s.fixedSeed=15u;s.admissionLevel=0;s.newGame(4);draw();
    control(Command::Begin);s.game.developer(DevAction::Item,8,2);s.game.developer(DevAction::Item,10,2);draw();
    const auto expectPopupPause=[&](Panel panel,const char* message) {
        const auto tick=s.game.tick();
        s.clock(2.0);
        require(s.screen.panel==panel && s.game.tick()==tick,message);
    };
    const auto onlyDots=[&] {
        return std::none_of(s.interface.controls().begin(),s.interface.controls().end(),[](const Control& c) {
            const auto id=c.command;
            return id==Command::Tab || id==Command::Switch || id==Command::Action || id==Command::Locker ||
                id==Command::Daily || id==Command::Progress || id==Command::Escape || id==Command::HealthReport;
        });
    };
    require(onlyDots(),"Scene actions leaked into the header, status strip or viewport.");
    const auto leaveMenu=[&] {s.interface.dismissWorldMenu();s.cursorX=s.cursorY=0;draw();};
    for(auto hotspot:{Hotspot::Door,Hotspot::Sink,Hotspot::Toilet,Hotspot::Bed,Hotspot::Window,Hotspot::Radio,
        Hotspot::Lamp,Hotspot::Fan,Hotspot::Heater,Hotspot::Ceiling,Hotspot::Curtain,Hotspot::Locker})
        if(!std::any_of(s.interface.controls().begin(),s.interface.controls().end(),[&](const Control& c){
            return c.command==Command::WorldObject && c.argument==hotspotKey(hotspot);
        })) {
            sceneShot("default-cell");
            throw std::runtime_error("Default camera concealed hotspot "+std::to_string(int(hotspot))+".");
        }
    hover(Hotspot::Sink);sceneShot("sink-actions");
    const auto clickChoice=[&](Command command,int argument) {
        const auto choice=std::ranges::find_if(s.interface.controls(),[&](const auto& c) {return c.command==command && c.argument==argument;});
        require(choice!=s.interface.controls().end(),"The targeted dropdown choice was missing.");
        const float scale=std::min({1.30f,renderer.width()/1100.f,renderer.height()/790.f});
        s.cursorX=(choice->box.x+choice->box.w*.5f)*scale;s.cursorY=(choice->box.y+choice->box.h*.5f)*scale;
        draw();
        const auto hit=s.interface.hit(s.cursorX,s.cursorY);
        require(hit.command==command && hit.argument==argument,"Moving from the dot to the menu lost the intended option.");
        s.handle(hit);
    };
    require(std::ranges::any_of(s.interface.controls(),[](const auto& c) {
        return c.command==Command::Action && c.argument==int(Action::Brush);
    }),"The admission sink was missing its toothpaste action.");
    clickChoice(Command::Action,int(Action::Wash));
    require(s.game.current().request.action==Action::Wash,"The sink did not wash Eli's face.");
    leaveMenu();hover(Hotspot::Sink);clickChoice(Command::Action,int(Action::Brush));
    leaveMenu();hover(Hotspot::Sink);clickChoice(Command::Action,int(Action::Hands));
    leaveMenu();hover(Hotspot::Eli);clickChoice(Command::Action,int(Action::Walk));
    require(s.game.actionQueue().size()==3,"Scene actions did not form a queue.");
    leaveMenu();hover(Hotspot::Eli);sceneShot("action-queue");
    const auto hands=s.game.actionQueue()[1].id;
    clickChoice(Command::RemoveQueuedActivity,int(hands));
    require(s.game.actionQueue().size()==2 && s.game.current().request.action==Action::Wash,
        "Removing one item interrupted the current action.");
    leaveMenu();hover(Hotspot::Eli);clickChoice(Command::Stop,0);
    require(!s.game.current().request.id && s.game.actionQueue().size()==2,"Stopping the action cleared the queue.");
    s.game.advance(1);draw();
    require(s.game.current().request.action==Action::Brush && s.game.actionQueue().size()==1,
        "The next queue item did not start after stopping the current action.");
    for(int step=0;s.game.current().request.action==Action::Brush && step<450;++step) s.game.advance(1);
    s.game.advance(1);
    require(s.game.current().request.action==Action::Walk,"The queue did not advance after toothbrushing.");
    s.game.stopActivity();s.game.advance(95);draw();
    leaveMenu();hover(Hotspot::Eli);
    require(std::any_of(s.interface.controls().begin(),s.interface.controls().end(),[](const Control& c){
        return c.command==Command::Action && c.argument==int(Action::Walk);
    }),"The Eli dot did not offer walking.");
    leaveMenu();hover(Hotspot::Window);control(Command::Switch,0);s.story+=.22f;sceneShot("window-switch");
    require(s.game.switchOn(0),"The window menu did not toggle the window.");
    leaveMenu();hover(Hotspot::Locker);sceneShot("simple-locker-actions");
    require(std::ranges::count_if(s.interface.controls(),[](const Control& c){return c.command==Command::Locker;})==1,
        "The locker dot exposed shortcuts for inventory tabs.");
    const auto lockerHoverTick=s.game.tick();
    s.clock(.4);
    require(s.game.tick()>lockerHoverTick && s.screen.panel==Panel::None,"Hovering over the locker paused the clock.");
    clickChoice(Command::Locker,0);draw();control(Command::LockerTab,1);draw();
    for(int item:{8,10}) require(std::any_of(s.interface.controls().begin(),s.interface.controls().end(),[&](const Control& c){
        return c.command==Command::LockerSelect && c.argument==foodCount+item;
    }),"Apples or tea were missing from Food & drink.");
    expectPopupPause(Panel::Locker,"The clock ran while browsing the locker.");
    s.handle({{},Command::Pause});
    sceneShot("food-and-drink");control(Command::ClosePanel);
    const auto lockerClosedTick=s.game.tick();
    s.clock(.4);
    require(!s.screen.paused && s.game.tick()>lockerClosedTick,"Closing the locker left the clock paused.");
    draw();control(Command::Pause);
    const auto manuallyPausedTick=s.game.tick();
    leaveMenu();hover(Hotspot::Locker);clickChoice(Command::Locker,0);
    draw();expectPopupPause(Panel::Locker,"The manually paused locker advanced the clock.");
    control(Command::ClosePanel);draw();s.clock(.4);
    require(s.screen.paused && s.game.tick()==manuallyPausedTick,
        "Closing the locker cleared the player's manual pause.");
    control(Command::Pause);leaveMenu();
    hover(Hotspot::Door);sceneShot("door-destinations");
    control(Command::HomeAction,int(HomeAction::Transfer)*65536+int(PublicPlace::Infirmary));
    s.game.advance(37);sceneShot("corridor-trip");
    require(s.game.exitSceneProgress()<1.f && s.game.travelDestination()==PublicPlace::Infirmary,"The infirmary trip skipped the corridor.");
    s.game.advance(192);draw();
    require(s.game.publicPlace()==PublicPlace::Infirmary,"The corridor trip did not reach the infirmary.");
    hover(Hotspot::Clinic);sceneShot("infirmary-actions");
    control(Command::HomeAction,int(HomeAction::Clinic)*65536+int(ClinicCare::Exam));
    s.game.advance(120);sceneShot("infirmary-exam");
    s.game.advance(220);draw();
    require(s.game.canReadMedicalReport() && s.game.medicalReport().find("Infirmary")!=std::string::npos,
        "The consultation did not file a clinic report.");
    hover(Hotspot::Door);control(Command::HomeAction,int(HomeAction::Transfer)*65536);
    s.game.advance(150);draw();hover(Hotspot::Locker);control(Command::Locker,0);draw();
    control(Command::LockerTab,3);draw();
    control(Command::LockerSelect,s.game.lockerNotes().back());sceneShot("filed-clinic-report");
    control(Command::ClosePanel);leaveMenu();
    for(int minute=480;minute<900;++minute) if(s.game.dailyPlan(0).meals[0].contains(minute) && minute>=530) {
        s.game.advance(std::max<Tick>(0,(minute-480)*s.game.minuteSteps()-s.game.tick()));
        break;
    }
    if(s.game.facilityOpen(PublicPlace::Dining)) {
        hover(Hotspot::Door);control(Command::HomeAction,int(HomeAction::Transfer)*65536+int(PublicPlace::Dining));
        s.game.advance(245);draw();
        const auto actor=std::find_if(s.interface.controls().begin(),s.interface.controls().end(),[](const Control& c){
            return c.command==Command::WorldObject && c.argument/128==int(Hotspot::Person);
        });
        require(actor!=s.interface.controls().end(),"The dining hall showed no clickable people.");
        const auto id=actor->argument%128;
        hover(Hotspot::Person,id);sceneShot("person-actions");
        const auto hoveredAt=s.game.tick();
        s.clock(.4);
        require(s.game.tick()>hoveredAt && s.screen.panel==Panel::None,"Hovering over a person paused the clock.");
        require(std::ranges::count(s.interface.controls(),Command::PersonMenu,&Control::command)==1 &&
            std::ranges::none_of(s.interface.controls(),[](const auto& c) {
                return c.command==Command::FieldOpen || c.command==Command::PlanOrder || c.command==Command::FileIncident || c.command==Command::MenuScroll;
            }),"The person dot repeated conversation actions.");
        clickChoice(Command::PersonMenu,id);draw();
        require(s.screen.panel==Panel::People && s.screen.inmate==id && s.screen.peopleTab==4,"Person menu did not open the conversation topics.");
        sceneShot("illustrated-conversation");
        s.game.developer(DevAction::Credits,0,10);
        s.game.developer(DevAction::Trust,id,-100);draw();
        require(!s.game.tradeWilling(id) && std::ranges::none_of(s.interface.controls(),[](const Control& c) {
            return c.command==Command::PeopleTab && c.argument==2;
        }),"An unwilling contact still showed a trade option.");
        s.game.developer(DevAction::Trust,id,100);draw();
        require(s.game.tradeWilling(id),"A willing contact lacked a trade option.");
        control(Command::PeopleTab,2);draw();
        constexpr int stride=Game::exchangeEmpty+1;
        auto findTradeRow=[&](int lane,int item) {
            for(int offset=0;offset<=s.interface.tradeMaxOffset(lane);++offset) {
                s.handle({{},Command::DealScroll,lane*4096+offset});draw();
                for(const auto& c:s.interface.controls()) if(c.command==Command::DealRow && c.argument==lane*stride+item)
                    return c.box;
            }
            throw std::runtime_error("Trade row unavailable: "+std::to_string(lane)+"/"+std::to_string(item));
        };
        auto clickRow=[&](int lane,int item) {
            findTradeRow(lane,item);control(Command::DealRow,lane*stride+item);draw();
        };
        const auto ownStock=s.game.exchangeOptions(id,true);
        require(ownStock.size()>1,"No belongings to offer in the trade fixture.");
        const auto item=ownStock[1];
        const auto beforeDraft=s.game.digest();
        clickRow(0,item);
        require(s.screen.dealDraft.give[item]==1,"Clicking stock did not add it to the offer.");
        const int amount=s.game.exchangeStock(id,item,true);
        if(amount>1) {
            const auto source=findTradeRow(0,item),target=findTradeRow(2,item);
            const float sc=std::min({1.30f,renderer.width()/1100.f,renderer.height()/790.f});
            s.movePointer((source.x+source.w*.5f)*sc,(source.y+source.h*.5f)*sc);
            s.primaryPointer(true,true);
            s.movePointer((target.x+target.w*.5f)*sc,(target.y+target.h*.5f)*sc);
            s.primaryPointer(false);draw();
            require(s.screen.dealDraft.give[item]==amount,"Dragging a stack to the table did not reserve it.");
        }
        clickRow(2,item);
        require(s.screen.dealDraft.give[item]==amount-1,"Clicking the table did not return an item.");
        if(s.game.credits()>=5) {
            control(Command::DealCash,0);draw();
            require(s.screen.dealDraft.pay==5,"The credit shortcut did not add five credits.");
            control(Command::DealCash,2);draw();
            require(s.screen.dealDraft.pay==0,"The credit shortcut did not return five credits.");
        }
        if(s.screen.dealDraft.give[item]) {control(Command::DealClear);draw();}
        require(s.screen.dealDraft.give[item]==0 && s.game.digest()==beforeDraft,"Drafting and clearing changed actual assets.");
        Game::TradeBasket candidate;
        bool counterFound=false,acceptedFound=false;
        // Find a payable offer and, where possible, exercise the counteroffer path as well.
        for(int give:s.game.exchangeOptions(id,true)) for(int want:s.game.exchangeOptions(id,false)) {
            if(give==Game::exchangeEmpty || want==Game::exchangeEmpty || give==want) continue;
            Game::TradeBasket terms;terms.give[give]=1;terms.want[want]=1;terms.charge=s.game.tradeMoney(id,false);
            Game probe=s.game;const auto reply=probe.proposeTrade(id,terms);
            if(reply.counter && probe.proposeTrade(id,*reply.counter).accepted) {
                candidate=terms;counterFound=true;break;
            }
            if(reply.accepted && !counterFound) {candidate=terms;acceptedFound=true;}
        }
        require(counterFound || acceptedFound,"No payable trade in the seeded fixture.");
        for(int k=0;k<Game::exchangeEmpty;++k) {
            if(candidate.give[k]) clickRow(0,k);
            if(candidate.want[k]) clickRow(1,k);
        }
        if(candidate.charge) {
            const auto cash=findTradeRow(1,Game::exchangeEmpty);
            const float sc=std::min({1.30f,renderer.width()/1100.f,renderer.height()/790.f});
            s.movePointer((cash.x+14)*sc,(cash.y+cash.h*.5f)*sc);
            s.primaryPointer(true,true);s.primaryPointer(false);draw();
        }
        require(s.screen.dealDraft.encode()==candidate.encode(),"The proposed table did not match the selected goods and credits.");
        expectPopupPause(Panel::People,"The trade table did not hold the clock.");
        sceneShot("trade-table");
        const auto beforeTrade=s.game.digest();
        control(Command::DealSubmit);draw();
        if(counterFound) {
            sceneShot("trade-counteroffer");
            require(s.screen.dealCounter.has_value() && s.game.digest()==beforeTrade,"A counteroffer settled before player approval.");
            control(Command::DealDecline);draw();
            require(!s.screen.dealCounter && s.screen.dealDraft.encode()==candidate.encode() && s.game.digest()==beforeTrade,"Declining a counteroffer lost the original terms.");
            control(Command::DealSubmit);draw();control(Command::DealSubmit);draw();
        }
        require(!s.screen.dealCounter && s.game.digest()!=beforeTrade,"Accepting the agreed trade failed.");
        control(Command::PeopleTab,4);draw();control(Command::PeopleTab,5);draw();
        control(Command::Encounter,encounterCode(EncounterAction::AskPlan,id));sceneShot("crew-conversation");
        control(Command::PeopleTab,4);draw();control(Command::Encounter,encounterCode(EncounterAction::Fight,id));sceneShot("encounter-round");
        control(Command::Encounter,encounterCode(EncounterAction::Round,3));draw();
        hover(Hotspot::Person,id);control(Command::PersonMenu,id);draw();
        control(Command::PeopleTab,1);draw();
        if(s.screen.infoMode==1) {control(Command::InfoMode,0);draw();}
        control(Command::InfoPick,2);draw();
        const auto draftBefore=s.game.digest();
        const auto firstInfoItem=std::find_if(s.interface.controls().begin(),s.interface.controls().end(),[](const auto& c) {
            return c.command==Command::InfoRow && c.argument<infoCurrency;});
        if(firstInfoItem!=s.interface.controls().end()) {
            const int first=firstInfoItem->argument;
            const auto source=firstInfoItem->box;
            control(Command::InfoRow,first);draw();
            require(s.screen.infoItem==first,"Clicking an item did not put it on the information table.");
            const auto target=std::ranges::find_if(s.interface.controls(),[&](const auto& c) {
                return c.command==Command::InfoRow && c.argument==infoRowStride+first;
            });
            require(target!=s.interface.controls().end(),"The offer could not be removed.");
            const auto box=target->box;
            const float sc=std::min({1.30f,renderer.width()/1100.f,renderer.height()/790.f});
            s.movePointer((box.x+box.w*.5f)*sc,(box.y+box.h*.5f)*sc);s.primaryPointer(true);
            s.movePointer((source.x+source.w*.5f)*sc,(source.y+source.h*.5f)*sc);s.primaryPointer(false);draw();
            require(s.screen.infoItem<0,"Dragging payment back didn't remove the item.");
            control(Command::InfoRow,first);draw();
            sceneShot("information-item-offer");
            control(Command::InfoClear);draw();
            require(s.screen.infoItem<0,"Clear payment left an item on the information table.");
        }
        if(s.game.credits()>=5) {
            control(Command::InfoCash,5);draw();
            require(s.screen.infoCredits==5,"Adding credits to the information table failed.");
            control(Command::InfoCash,-5);draw();
            require(s.screen.infoCredits==0,"Removing credits from the information table failed.");
            control(Command::InfoCash,5);draw();
        }
        require(s.game.digest()==draftBefore,"Editing the information offer changed actual resources.");
        sceneShot("information-exchange");
        s.game.advance(25);draw();
        const auto beforeInfo=s.game.input().size();
        control(Command::InfoSend);draw();
        require(s.screen.infoFinished && !s.screen.infoReply.empty() && s.game.input().size()>beforeInfo,
            "The information request failed to submit or show a response.");
        sceneShot("information-reply");
        // Exercise the question table using an actual question posed by the resident.
        const auto completedInfo=s.game;
        std::optional<Game> questionFixture;
        int questionActor=-1;
        for(unsigned seed=1;seed<=40 && !questionFixture;++seed) {
            Game sample(s.writing,seed,8,false,true,true,true,0,true,true,true,true,true,true,true);
            sample.begin();sample.encounter(encounterCode(EncounterAction::Enable));sample.planAction(planCode(PlanAction::Enable));
            sample.fieldAction(fieldCode(FieldAction::Enable));sample.exchangeDeal(-1);sample.exchangeDeal(-2);
            const auto hours=sample.dailyPlan(0).common;
            if(!hours || hours.open<480) continue;
            sample.advance((hours.open-480)*sample.minuteSteps());sample.homeAction(HomeAction::Transfer,int(PublicPlace::Common));sample.advance(245);
            if(sample.publicPlace()!=PublicPlace::Common) continue;
            for(int resident:sample.scenePeople()) {
                if(sample.isWarden(resident)) continue;
                auto trial=sample;
                trial.developer(DevAction::Trust,resident,100);
                for(int attempt=0;attempt<28;++attempt) {
                    const auto present=trial.scenePeople();
                    if(trial.question().actor>=0 && std::ranges::find(present,trial.question().actor)!=present.end()) {
                        questionFixture=trial;questionActor=trial.question().actor;break;
                    }
                    trial.interact(CommunityAction::Talk,resident);trial.advance(24);
                }
                if(questionFixture) break;
            }
        }
        require(questionFixture.has_value(),"No reachable incoming question fixture.");
        s.game=*questionFixture;s.screen.inmate=questionActor;
        control(Command::PeopleTab,4);draw();control(Command::PeopleTab,1);draw();
        require(s.screen.infoMode==1,"A pending question didn't open the answer table.");
        control(Command::EditEstimate);s.digit('1');s.digit('2');draw();
        require(s.screen.estimateText=="12","The answer field didn't take typed digits.");
        const auto reward=std::find_if(s.interface.controls().begin(),s.interface.controls().end(),[](const auto& c) {
            return c.command==Command::InfoRow && c.argument<infoCurrency;});
        if(reward!=s.interface.controls().end()) {
            const int requested=reward->argument;control(Command::InfoRow,requested);draw();
            require(s.screen.infoItem==requested,"The requested inventory item wasn't added to the answer.");
            sceneShot("information-answer");
            control(Command::InfoClear);draw();
        } else sceneShot("information-answer");
        const auto beforeAnswer=s.game.input().size();
        control(Command::InfoSend);draw();
        require(s.game.input().size()>beforeAnswer && s.game.question().actor<0 && s.screen.infoFinished,
            "A typed free answer didn't resolve the pending question.");
        s.game=*questionFixture;control(Command::PeopleTab,4);draw();control(Command::PeopleTab,1);draw();
        control(Command::InfoPass);draw();
        require(s.game.question().actor<0 && s.screen.infoFinished,"Declining the pending question failed.");
        s.game=completedInfo;s.screen.inmate=id;
        control(Command::PeopleTab,4);draw();control(Command::PeopleTab,1);draw();
        if(s.screen.infoMode==1) {control(Command::InfoMode,0);draw();}
        expectPopupPause(Panel::People,"Choosing a conversation topic did not hold the clock.");
        sceneShot("conversation-paused");
        const auto conversationClosedAt=s.game.tick();
        control(Command::ClosePanel);s.clock(.4);leaveMenu();
        require(s.game.tick()>conversationClosedAt,"Closing the conversation did not resume the clock.");
        hover(Hotspot::Door);
        control(Command::HomeAction,int(HomeAction::Transfer)*65536+int(PublicPlace::Infirmary));s.game.advance(244);
        require(s.game.publicPlace()==PublicPlace::Infirmary,"Public scenes could not connect directly.");
    }
    if(s.game.publicPlace()!=PublicPlace::Cell) {
        s.game.homeAction(HomeAction::Transfer,int(PublicPlace::Cell));s.game.advance(175);
    }
    s.game.developer(DevAction::Upgrade,int(CellUpgrade::Shower),1);
    s.game.advance(60);draw();hover(Hotspot::Shower);sceneShot("shower-products");
    const int portions=s.game.hygieneStock(1);
    clickChoice(Command::HomeAction,int(HomeAction::TakeShower)*65536);
    s.game.advance(350);draw();
    require(s.game.hygieneStock(1)==portions,"Picking a water-only rinse consumed soap.");
    s.game.advance(std::max<Tick>(0,361*s.game.minuteSteps()-s.game.tick()));
    leaveMenu();hover(Hotspot::Locker);clickChoice(Command::Locker,0);
    draw();control(Command::LockerTab,2);draw();control(Command::LockerSelect,garmentCount);draw();
    sceneShot("wardrobe-socks");
    control(Command::Action,int(Action::Socks));
    require(s.screen.panel==Panel::None && s.game.current().request.action==Action::Socks,
        "Using clean socks from the wardrobe did not close the locker and start the action.");
    std::cout<<"Scene-control smoke passed: hover and popup clock behavior, action queue and cancellation, one locker entry, wardrobe socks, clinic notes, conversation topics and optional shower supplies.\n";
    s.cursorX=s.cursorY=0;
    s.useRefinedServices=true;s.useStorage=true;
    s.newGame(4);draw();control(Command::Begin);draw();
    require(s.game.refinedServices(),"The desktop release did not enable the current service rules.");
    const auto breakfastHours=s.game.dailyPlan(0).meals[0];
    s.game.advance(std::max<Tick>(0,(breakfastHours.open-480)*s.game.minuteSteps()));
    s.game.developer(DevAction::Credits,0,26);draw();
    hover(Hotspot::Door);clickChoice(Command::HomeAction,int(HomeAction::Transfer)*65536+int(PublicPlace::Dining));
    s.game.advance(213);draw();hover(Hotspot::Meals);clickChoice(Command::Food,5*64);
    s.game.advance(41);sceneShot("canteen-line");
    require(s.game.mealQueued(),"Eli did not start walking into the canteen line.");
    s.screen.speed=16;
    for(int i=0;i<50 && s.screen.panel==Panel::None;++i) s.clock(.25);
    s.screen.speed=1;draw();
    require(s.screen.panel==Panel::CanteenMenu && s.game.tick()==s.game.diningTray().ready,
        "The accelerated clock skipped the exact moment the canteen menu opened.");
    int courses=0;
    for(int category=0;category<3;++category) {
        const auto dishes=s.game.canteenDishes(category,false);
        if(dishes.empty()) continue;
        control(Command::SelectDish,category*64+dishes.front());draw();++courses;
    }
    require(courses==3,"The canteen smoke seed did not offer all three courses.");
    expectPopupPause(Panel::CanteenMenu,"The canteen clock ran while assembling the tray.");
    sceneShot("canteen-menu");control(Command::CollectTray);draw();
    const auto orderTick=s.game.tick();
    s.clock(.3);
    require(s.game.tick()>orderTick && s.game.needsDiningTable(),"The clock stayed paused after collecting the tray.");
    hover(Hotspot::DiningTable,5);sceneShot("choose-table");clickChoice(Command::SitAtTable,5);
    s.game.advance(149);sceneShot("canteen-seated");
    s.game.advance(35*s.game.minuteSteps());draw();
    require(s.game.diningTray().finished,"Eli did not finish his tray.");
    leaveMenu();hover(Hotspot::Meals);clickChoice(Command::CanteenMenu,1);sceneShot("canteen-takeaway");
    expectPopupPause(Panel::CanteenMenu,"The clock ran while browsing takeaway.");
    const auto takeaway=std::ranges::find_if(s.interface.controls(),[](const Control& c) {
        return c.command==Command::Food && c.argument/64==2;
    });
    require(takeaway!=s.interface.controls().end(),"The takeaway menu offered no item.");
    const int order=takeaway->argument,dish=order%64,packed=s.game.packedFood(dish);
    control(Command::DeliveryChoice,int(StorageSite::Cell));draw();control(Command::Food,order);
    require(s.game.packedFood(dish)==packed+1,"Auto-pause blocked a takeaway purchase.");
    draw();control(Command::DeliveryChoice,int(StorageSite::Carry));draw();control(Command::Food,order);
    require(s.game.packedFood(dish)==packed+1 && s.game.storedCount(StorageSite::Carry,storageId(StorageKind::Food,dish))==1,
        "The takeaway counter did not hand the food to Eli.");
    sceneShot("canteen-takeaway");control(Command::ClosePanel);
    const auto takeawayClosedAt=s.game.tick();
    s.clock(.4);leaveMenu();
    require(s.game.tick()>takeawayClosedAt,"The clock stayed paused after closing takeaway.");
    std::cout<<"Canteen graphics smoke passed: working line, exact service pause, three-course tray, chosen table and both takeaway destinations.\n";
    s.useStorage=false;s.newGame(4);draw();control(Command::Begin);
    const auto preserve=[&](Tick target) {
        while(s.game.tick()<target && s.game.phase()==Phase::Playing) {
            for(auto n:{Need::Food,Need::Hydration,Need::Warmth,Need::Sleep,Need::Stamina})
                s.game.developer(DevAction::Need,int(n),8200);
            s.game.developer(DevAction::Mood,0,7800);s.game.developer(DevAction::Distress,0,500);
            s.game.developer(DevAction::Health,0,10000);
            s.game.advance(std::min(target-s.game.tick(),85*s.game.minuteSteps()));
        }
    };
    preserve(s.game.registrationOpens());
    const auto assignment=s.game.dailyPlan(1).work[0];
    s.game.applyForWork(0,ApplyMode::Standard);
    preserve(958*s.game.minuteSteps());
    require(s.game.booked(0,true),"The graphics smoke could not get its scheduled bindery shift.");
    preserve((1440+assignment.start-480)*s.game.minuteSteps());
    s.game.advance(76);draw();hover(Hotspot::WorkOfficer);sceneShot("work-pickup");
    s.game.advance(124);sceneShot("work-escort");
    require(s.game.shift().job==Action::Bind && s.game.shiftEscort()>=inmateCount,
        "The officer did not lead Eli to his booked shift.");
    s.game.advance(116);draw();hover(Hotspot::Workbench);clickChoice(Command::Stop,0);
    require(std::ranges::any_of(s.game.events(),[](const Event& event){return event.kind==Kind::WorkDiscipline;}),
        "Leaving a shift early did not register discipline.");
    std::cout<<"Work graphics smoke passed: officer pickup, corridor escort and early-departure penalty.\n";
    s.useRefinedServices=false;
    s.screen.legacyControls=true;
    s.fixedSeed=15u;s.admissionLevel=0;s.newGame(4);draw();
    require(s.game.operations() && s.screen.panel==Panel::None,"The release did not start with an empty admissions view.");
    control(Command::Begin);draw();
    const auto walkClock=[&](Tick until) {
        while(s.game.tick()<until && s.game.phase()==Phase::Playing) {
            for(auto need:{Need::Food,Need::Hydration,Need::Sleep,Need::Warmth,Need::Stamina})
                s.game.developer(DevAction::Need,int(need),8450);
            s.game.developer(DevAction::Mood,0,7200);
            s.game.developer(DevAction::Distress,0,520);
            s.game.developer(DevAction::Health,0,10000);
            s.game.advance(std::min(until-s.game.tick(),140*s.game.minuteSteps()));
        }
    };
    const auto serviceTime=[&](int day,int minute){return (Tick(day)*1440+minute-480)*s.game.minuteSteps();};
    require(std::any_of(s.frame.interactions.begin(),s.frame.interactions.end(),[](auto pin){return pin.kind==1;}),"The wall timetable had no clickable anchor.");
    control(Command::Locker,0);draw();control(Command::LockerTab,2);draw();control(Command::LockerSelect,1);sceneShot("wardrobe-v12");
    control(Command::HomeAction,int(HomeAction::Wear)*65536+1);
    s.game.advance(s.game.current().duration+550);draw();
    require(s.game.wornGarment(0)==1,"The wardrobe controls did not change the visible garment.");
    s.game.homeAction(HomeAction::Laundry,0);
    walkClock(s.game.registrationOpens());draw();
    control(Command::Daily);draw();
    s.handle({{},Command::RotaSelect,1});sceneShot("application-v12");
    control(Command::WorkApply,4);draw();
    require(s.game.workCrew(1,true).eliApplied && !s.game.booked(1),"The registration screen returned a decision immediately.");
    control(Command::ClosePanel);draw();
    const auto washDay=s.game.dailyPlan(1).shower ? 1 : 2;
    const auto wash=s.game.dailyPlan(washDay).shower;
    require(bool(wash),"The test seed needs a scheduled shower.");
    walkClock(serviceTime(washDay,wash.open)); draw();
    control(Command::Facility,int(PublicPlace::Showers));draw();
    control(Command::HomeAction,int(HomeAction::TakeShower)*65536+1);
    s.game.advance(90);sceneShot("showers-v12");
    walkClock(serviceTime(washDay,wash.close));
    require(s.game.publicPlace()==PublicPlace::Cell && s.game.exitSceneProgress()<1.f,"Closing time skipped the return animation.");
    s.game.advance(44);sceneShot("return-v12");
    s.game.advance(95);
    s.game.request(Action::Medical);s.game.advance(900);draw();
    require(s.game.canReadMedicalReport() && s.game.medicalReport().find('%')==std::string::npos,
        "The health report displayed numerical reserves.");
    control(Command::HealthReport);sceneShot("clinic-v12");control(Command::ClosePanel);
    s.newGame(1);draw();control(Command::SentenceType);control(Command::Begin);
    walkClock(s.game.sentenceSteps());
    require(s.game.phase()==Phase::Executed,"The execution sequence did not enter the ending.");
    s.endTime=2.12f;sceneShot("execution-escort-v12");
    for(auto weather:{Weather::Rain,Weather::Snow,Weather::Fog,Weather::Storm}) {
        for(unsigned seed=2;seed<31;++seed) {
            Game outside(s.writing,seed,4,false,true,true,true,0,true,true,true,true,true,true);
            outside.begin();
            if(outside.weather()!=weather) continue;
            s.game=std::move(outside);s.endTime=0;s.story=weather==Weather::Storm ? 2.49f : 1.31f;
            sceneShot(weather==Weather::Rain ? "rain-v12" : weather==Weather::Snow ? "snow-v12" :
                weather==Weather::Fog ? "fog-v12" : "storm-v12");
            break;
        }
    }
    std::cout<<"Services graphics smoke passed: wall timetable, application form, real wardrobe, shower room, closure transit, qualitative clinic and execution escort.\n";
    s.fixedSeed=originalSeed;
    s.useOperations=false;s.admissionLevel=0;s.newGame(4);draw();
    require(s.game.community() && s.screen.panel==Panel::None && !s.game.dailyPlan(0).shop && s.game.roomDescription().find("timetable")==std::string::npos,
        "The new intake displayed or generated a timetable.");
    sceneShot("intake-uncluttered");
    control(Command::Begin);draw();
    require(s.game.dailyPlan(0).shop && s.game.hasCompany()==false,"Starting the session did not open the simulation.");
    control(Command::Daily);sceneShot("first-day-schedule");
    control(Command::ClosePanel);draw();
    s.handle({{},Command::Console});
    for(char c:std::string("/help")) s.digit(unsigned(c));
    s.handle({{},Command::ConsoleRun});sceneShot("developer");
    for(char c:std::string("/credits 22")) s.digit(unsigned(c));
    s.handle({{},Command::ConsoleRun});
    require(s.game.credits()==22,"Developer credits could not be applied from console input.");
    const auto opening=s.game.dailyPlan(0).common.open;
    s.handle({{},Command::ClosePanel});
    s.game.advance((opening-480)*s.game.minuteSteps());
    draw();control(Command::Facility,int(PublicPlace::Common));draw();control(Command::People);draw();
    const auto visitor=s.game.scenePeople().front();
    control(Command::SelectInmate,visitor);draw();
    control(Command::Contact,int(CommunityAction::Talk)*8);draw();
    control(Command::PeopleTab,1);sceneShot("contact-information");
    s.game.advance(25);control(Command::Contact,int(CommunityAction::AskInfo)*8);draw();
    s.game.developer(DevAction::Trust,visitor,100);draw();
    control(Command::PeopleTab,2);sceneShot("contact-trade");
    s.game.advance(25);s.game.developer(DevAction::Trust,visitor,100);
    control(Command::PeopleTab,3);draw();
    for(int i=0;i<6 && !s.game.inCorner();++i) {
        control(Command::Contact,int(CommunityAction::Invite)*8+1);s.game.advance(25);draw();
    }
    require(s.game.inCorner(),"The conversation controls could not open a private meeting.");
    control(Command::ClosePanel);s.game.advance(101);sceneShot("quiet-corner");
    control(Command::Save);sceneShot("save-browser");
    control(Command::SaveSlot,2);draw();
    if(s.screen.panel==Panel::SaveMenu) {control(Command::SaveSlot,2);draw();}
    const auto saved=s.game.digest();
    s.game.advance(30);
    control(Command::Load);sceneShot("load-browser");
    control(Command::LoadSlot,2);draw();
    require(s.game.inCorner() && s.game.digest()==saved,"Loading a slot lost the private meeting or the active game state.");

    s.game.interact(CommunityAction::Leave,0);
    s.game.visitPublic(PublicPlace::Cell);
    const auto maintainUntil=[&](Tick when) {
        while(s.game.tick()<when && s.game.phase()==Phase::Playing) {
            for(auto need:{Need::Food,Need::Hydration,Need::Sleep,Need::Warmth,Need::Stamina})
                s.game.developer(DevAction::Need,int(need),8500);
            s.game.advance(std::min(when-s.game.tick(),180*s.game.minuteSteps()));
        }
    };
    maintainUntil(s.game.nextNoticeTick());
    require(s.game.bookingBarrier(0).empty(),"The work rota did not accept a normal booking.");
    s.game.bookWork(0);
    const auto start=s.game.dailyPlan(1).work[0].start;
    const auto startTick=(1440+start-480)*s.game.minuteSteps();
    maintainUntil(startTick-55*s.game.minuteSteps());
    s.game.request(Action::Toilet);
    s.game.advance(s.game.current().duration+80);
    maintainUntil(startTick+shiftTravelSteps+4);
    require(s.game.shift().stage==ShiftStage::Working && !s.game.scenePeople().empty(),
        "The worksite had no co-workers while the booked shift was under way.");
    sceneShot("worksite-company");
    bool contested=false;
    for(unsigned seed=1;seed<=90 && !contested;++seed) {
        Game candidate(s.writing,seed,4,false,true,true,true,0,true,true,true,true,true);candidate.begin();
        candidate.advance((candidate.dailyPlan(0).meals[0].open-480)*candidate.minuteSteps());
        candidate.visitPublic(PublicPlace::Dining);candidate.beginTheft(0);
        if(candidate.theft().item<0 || candidate.rivals()[0].actor<0) continue;
        s.game=std::move(candidate);s.screen.panel=Panel::None;
        s.game.advance(s.game.theft().reveal-s.game.tick()+3);
        if(s.game.theft().item<0) continue;
        sceneShot("contested-theft");
        contested=true;
    }
    require(contested,"The native smoke did not find a contested theft.");
    s.fixedSeed=originalSeed;
    std::cout<<"Community graphics smoke passed: clean intake, session schedule, developer console, conversations, quiet corner, slot browser and competing theft.\n";
    s.useCommunity=false;s.admissionLevel=0;s.newGame(4);draw();
    require(s.game.communal() && s.screen.panel==Panel::Daily,"Intake did not present today's timetable.");
    control(Command::ClosePanel);draw();control(Command::Begin);draw();
    const auto day=s.game.dailyPlan(0);
    const auto water=[&] {s.game.request(Action::Water);s.game.advance(200);};
    const auto eatAt=[&](int dayIndex,TimeWindow meal) {
        s.game.advance((dayIndex*1440+meal.open-480)*s.game.minuteSteps()-s.game.tick());
        s.game.visitPublic(PublicPlace::Dining);
        s.game.choosePublicFood(0,5);s.game.advance(20*s.game.minuteSteps());
        for(int food:{s.game.visibleMenu()[0],s.game.visibleMenu()[2]}) {
            s.game.choosePublicFood(food,0);s.game.advance(490);
        }
        s.game.visitPublic(PublicPlace::Cell);
    };
    const auto goToMinute=[&](int dayIndex,int minute) {
        s.game.advance((dayIndex*1440+minute-480)*s.game.minuteSteps()-s.game.tick());
        draw();
    };
    goToMinute(0,day.meals[0].open);
    control(Command::Facility,int(PublicPlace::Dining));draw();control(Command::Food,5*64);
    sceneShot("meal-queue");
    require(s.game.mealQueued() && s.game.crowdCount()>8 && s.game.sceneLoot(0),
        "The meal queue did not show people and exposed food.");
    control(Command::PublicTab,2);sceneShot("canteen-stock");
    control(Command::PublicTab,0);
    s.game.advance(26*s.game.minuteSteps());draw();
    const auto breakfast=s.game.visibleMenu()[0];
    require(s.game.mealReady() && breakfast>=0,"The free meal line did not reach the counter.");
    control(Command::Food,breakfast);
    s.game.advance(97);sceneShot("dining");
    s.game.advance(500);draw();control(Command::Facility,int(PublicPlace::Cell));
    water();
    goToMinute(0,day.shop.open);
    control(Command::ShopEnter);s.game.advance(96);draw();
    require(s.game.shopping() && s.game.sceneLoot(0),"The shop did not open onto interactive stock.");
    sceneShot("public-shop");
    control(Command::ShopLeave);s.game.advance(96);draw();
    eatAt(0,day.meals[1]);
    water();
    goToMinute(0,day.common.open);
    control(Command::Facility,int(PublicPlace::Common));draw();
    const auto person=s.game.nearbyPrisoners().front().id;
    control(Command::SelectInmate,person);draw();control(Command::Social,person+64);
    s.game.advance(47);sceneShot("common");
    require(s.game.playingSport(),"The sport control did not start a paired activity.");
    control(Command::Facility,int(PublicPlace::Cell));draw();
    water();
    eatAt(0,day.meals[2]);
    water();
    const auto posting=s.game.nextNoticeTick();
    s.game.advance(posting-s.game.tick()-4);
    s.clock(.7);
    require(s.screen.noticePause && s.game.tick()==posting && s.screen.reviewDay==1,"The evening timetable did not pause precisely at posting.");
    sceneShot("evening");
    control(Command::Book,0);draw();
    require(s.game.booked(0),"The timetable's booking control did not reserve the shift.");
    s.clock(.8);
    require(s.game.tick()==posting,"The clock advanced behind the notice.");
    control(Command::ClosePanel);s.clock(.5);
    require(s.game.tick()>posting && !s.screen.noticePause,"Dismissing the notice did not resume time.");
    s.game.request(Action::Sleep);
    const auto morning=s.game.dailyPlan(1).meals[0];
    goToMinute(1,morning.open-13);
    water();eatAt(1,morning);water();
    goToMinute(1,s.game.dailyPlan(1).work[0].start);
    require(s.game.shift().stage==ShiftStage::Departing,"The booked shift skipped its transition or did not start.");
    s.game.advance(shiftTravelSteps+3);sceneShot("booked-work");
    require(s.game.atWork() && s.game.sceneLoot(0),"The booked workshop did not show its exposed items.");
    std::cout<<"Shared prison graphics smoke passed: canteen queue, scene stock, serving, shop, recreation, automatic notice pause and timed work travel.\n";
    s.useCommunal=false;
    s.admissionLevel=0;s.newGame(4);draw();
    require(s.game.enterprise() && s.screen.panel==Panel::Schedule,"The first week's hours were not displayed before intake.");
    draw(capture.parent_path()/(capture.stem().string()+"-timetable.ppm"));
    control(Command::ClosePanel);draw();control(Command::Begin);draw();
    s.game.advance(90*s.game.minuteSteps());control(Command::Tab,5);draw();
    control(Command::Action,int(Action::Bind));s.game.advance(shiftTravelSteps+2);draw();
    control(Command::TheftStart);
    draw(capture.parent_path()/(capture.stem().string()+"-theft.ppm"));
    s.game.advance(s.game.theft().reveal-s.game.tick());
    draw();
    while(s.game.theft().item>=0)
        control(Command::TheftChoice,s.game.theft().sequence[s.game.theft().entered]);
    draw();
    while(s.game.shift().round<3) {
        const auto& shift=s.game.shift();
        control(Command::WorkInput,(shift.step+3-(shift.pattern>>16)%3)%3);
    }
    s.game.advance(s.game.duration(Action::Bind)+shiftTravelSteps+3);draw();
    control(Command::Market);draw();control(Command::ShopEnter);s.game.advance(95);draw();
    require(s.game.shopping() && s.game.tradeStock(5)==1,"Canteen or awarded voucher was unavailable.");
    control(Command::ShopShelf,4);draw();control(Command::Quota,1);draw();
    control(Command::ShopShelf,2);draw();control(Command::ShopPage,1);draw();
    control(Command::Install,int(CellUpgrade::Hooks));
    s.game.advance(18);
    draw(capture.parent_path()/(capture.stem().string()+"-canteen.ppm"));
    control(Command::ShopShelf,0);draw();control(Command::ShopPage,1);draw();control(Command::ShopPage,1);draw();
    control(Command::Trade,0);draw();control(Command::ShopLeave);s.game.advance(92);draw();
    require(s.game.installed(CellUpgrade::Hooks) && s.game.shiftsLeft()==1 && s.game.licensed(Action::Archive),
        "Property, fitting, or quota was lost when returning from the canteen.");
    s.game.advance(360*s.game.minuteSteps()-s.game.tick());
    control(Command::Tab,5);draw();control(Command::Page,1);draw();
    control(Command::Action,int(Action::Archive));s.game.advance(shiftTravelSteps+5);
    require(s.game.atWork() && s.game.shift().job==Action::Archive,"The specialist job did not open through the paid manual.");
    draw(capture.parent_path()/(capture.stem().string()+"-archive.ppm"));
    s.game.stopActivity();s.game.advance(shiftTravelSteps+4);
    saveTest();draw();loadTest();draw();
    require(s.game.enterprise() && s.game.installed(CellUpgrade::Hooks) && s.game.shiftsLeft()==0,"Economy changed on desktop load.");
    const auto launchSeed=s.fixedSeed;
    s.fixedSeed=2u;s.newGame(4);draw();control(Command::Begin);draw();
    while(s.game.tick()<725*s.game.minuteSteps() && s.game.phase()==Phase::Playing) {
        const auto& needs=s.game.needs();
        const auto activity=needs[int(Need::Hydration)]<6500 ? Action::Water :
            needs[int(Need::Food)]<6300 && s.game.mealsAvailable()>0 ? Action::Meal :
            needs[int(Need::Sleep)]<5300 ? Action::Sleep :
            needs[int(Need::Toileting)]<4800 || needs[int(Need::Bowels)]<4700 ? Action::Toilet : Action::Count;
        if(activity==Action::Count) s.game.advance(30*s.game.minuteSteps());
        else {s.game.request(activity);s.game.advance(s.game.duration(activity)+200);}
    }
    control(Command::Tab,5);draw();control(Command::Page,1);draw();
    control(Command::Action,int(Action::Stockroom));s.game.advance(shiftTravelSteps+2);draw();
    control(Command::TheftStart);
    s.game.advance(s.game.theft().deadline-s.game.tick()+1);
    require(s.game.confined(),"The failed theft did not reach its holding-booth outcome.");
    draw(capture.parent_path()/(capture.stem().string()+"-booth.ppm"));
    s.fixedSeed=launchSeed;s.newGame(4);draw();control(Command::Begin);
    s.game.advance(s.game.sentenceSteps());
    require(s.game.phase()==Phase::Dead && s.game.report().find("DOCTOR'S DEATH REPORT")!=std::string::npos,
        "The duty timeline did not produce the doctor's final summary.");
    s.endTime=5.1f;
    draw(capture.parent_path()/(capture.stem().string()+"-doctor-summary.ppm"));
    std::cout<<"Presented the timetable, canteen, theft puzzle, archive, holding booth, and doctor summary."<<std::endl;

    s.useEnterprise=false;
    s.admissionLevel=0; s.newGame(3); draw();
    draw(capture.parent_path()/(capture.stem().string()+"-admission-limited.ppm"));
    require(s.game.packLimit()==2 && !s.game.canPack(3),"Starting property was not gated.");
    control(Command::Begin);draw();control(Command::Progress);draw();
    require(!s.game.catalogueShows(Action::Exercise),"Exercise was available before its unlock.");
    control(Command::ClosePanel);draw();
    s.clock(0);
    s.game.advance(90*s.game.minuteSteps());s.retainUnlocks();draw();
    require(s.admissionLevel>=1 && readAdmissionLevel(s.data/"admission.wd")==s.admissionLevel,
        "An earned tier did not persist for later admissions.");
    control(Command::Tab,5);draw();
    control(Command::Action,int(Action::Bind));
    s.game.advance(shiftTravelSteps+5);
    draw(capture.parent_path()/(capture.stem().string()+"-day-shift.ppm"));
    for(int i=0;i<32 && s.game.shift().round<3;++i) {
        const auto& shift=s.game.shift();
        control(Command::WorkInput,(shift.step+3-(shift.pattern>>16)%3)%3);
    }
    s.game.advance(s.game.duration(Action::Bind)+shiftTravelSteps+3);draw();
    require(s.game.credits()==9,"The first timed assignment did not produce wages.");
    control(Command::Market);draw();
    control(Command::Buy,2);draw();
    require(s.game.unavailable(Action::Puzzle).empty(),"Canteen property failed to open its activity.");
    control(Command::Upgrades);draw();
    control(Command::Install,int(CellUpgrade::Training));draw();
    require(s.game.installed(CellUpgrade::Training) && s.game.credits()==0,"Training installation failed through the property panel.");
    draw(capture.parent_path()/(capture.stem().string()+"-v7-upgrades.ppm"));
    control(Command::ClosePanel);draw();
    const auto showRoutine=[&](Action action,float phase,const char* shot) {
        control(Command::Tab,int(info(action).group));draw();
        const auto shown=[&] {
            return std::any_of(s.interface.controls().begin(),s.interface.controls().end(),[&](const Control& c) {
                return c.command==Command::Action && c.argument==int(action);
            });
        };
        for(int page=0;!shown() && page<9;++page) {control(Command::Page,1);draw();}
        control(Command::Action,int(action));
        for(int i=0;i<1050 && s.game.visual().routine.progress<phase;++i) s.game.step();
        require(s.game.visual().routine.motion==routine(action).motion,"A cell activity did not animate.");
        draw(capture.parent_path()/(capture.stem().string()+"-v7-"+shot+".ppm"));
        control(Command::Stop);s.game.advance(32);draw();
    };
    showRoutine(Action::Exercise,.425f,"training");
    showRoutine(Action::Read,.44f,"reading");
    saveTest();
    const auto improvedDigest=s.game.digest();
    loadTest();
    require(s.game.installed(CellUpgrade::Training) && s.game.digest()==improvedDigest,"The save lost the installed room fitting.");
    draw(capture.parent_path()/(capture.stem().string()+"-v7-cell.ppm"));
    const auto advanceCared=[&](Tick minute) {
        while(s.game.tick()<minute*s.game.minuteSteps() && s.game.phase()==Phase::Playing) {
            const auto& needs=s.game.needs();
            const auto care=needs[int(Need::Hydration)]<6500 ? Action::Water :
                needs[int(Need::Food)]<6400 && s.game.mealsAvailable()>0 ? Action::Meal :
                needs[int(Need::Sleep)]<5450 ? Action::Sleep :
                needs[int(Need::Toileting)]<4800 || needs[int(Need::Bowels)]<4700 ? Action::Toilet : Action::Count;
            if(care==Action::Count) s.game.advance(30*s.game.minuteSteps());
            else {
                s.game.request(care);
                s.game.advance(s.game.duration(care)+220);
            }
        }
    };
    advanceCared(835);
    s.game.switchRoom(2);draw(capture.parent_path()/(capture.stem().string()+"-v7-lamplight.ppm"));
    advanceCared(1440);
    control(Command::Tab,5);draw();
    control(Command::Action,int(Action::Grow));
    s.game.advance(shiftTravelSteps+5);draw();
    require(s.game.shift().stage==ShiftStage::Working,"Eli could not start the second day's greenhouse assignment.");
    for(int i=0;i<32 && s.game.shift().round<3;++i) {
        const auto& shift=s.game.shift();
        control(Command::WorkInput,shift.value==shift.target ? 2 : shift.target-shift.value>=3 ? 1 : 0);
    }
    s.game.advance(s.game.duration(Action::Grow)+shiftTravelSteps+3);draw();
    control(Command::Market);draw();control(Command::Upgrades);draw();
    control(Command::Install,int(CellUpgrade::Shower));
    control(Command::Install,int(CellUpgrade::Mattress));draw();
    require(s.game.installed(CellUpgrade::Shower) && s.game.installed(CellUpgrade::Mattress),"Second-day pay did not install two fittings.");
    control(Command::ClosePanel);draw();
    showRoutine(Action::Shower,.45f,"shower");
    showRoutine(Action::Nap,.47f,"nap");
    s.newGame(3);draw();control(Command::Begin);draw();
    advanceCared(815);
    control(Command::Tab,5);draw();control(Command::Action,int(Action::Bind));
    s.game.advance(shiftTravelSteps+4);
    require(s.game.balanced() && s.game.shift().stage==ShiftStage::Working &&
            outsideDaylight(float((480+s.game.tick()/s.game.minuteSteps())%1440)/60.f)==0.f,
        "The test could not start a workshop after dark.");
    draw(capture.parent_path()/(capture.stem().string()+"-night-shift.ppm"));
    const auto& nightShift=s.game.shift();
    control(Command::WorkInput,(3-(nightShift.pattern>>16)%3)%3);
    draw();control(Command::Stop);s.game.advance(shiftTravelSteps+5);draw();
    require(s.game.credits()==1,"Early checkout failed to pay for the accepted signature.");
    control(Command::Action,int(Action::Medical));draw();
    control(Command::HealthReport);draw();
    require(s.screen.panel==Panel::Health && s.game.medicalReport().find("assessment is pending")!=std::string::npos,
        "Calling medical staff did not make a waiting report available.");
    s.game.advance(405);
    draw(capture.parent_path()/(capture.stem().string()+"-health-report.ppm"));
    require(s.game.medicalReport().find("Treatment strength / 100%")!=std::string::npos,"The live medical report omitted treatment.");
    control(Command::ClosePanel);s.game.advance(125);draw();
    control(Command::Action,int(Action::Medical));s.game.advance(405);draw();
    control(Command::HealthReport);
    draw(capture.parent_path()/(capture.stem().string()+"-health-repeat.ppm"));
    require(s.screen.panel==Panel::Health && s.game.visit().benefit<2400,"A repeat call did not reduce treatment strength.");
    std::cout<<"Presented renovated activities, day and night work, and the live health report."<<std::endl;

    // Exercise the existing v6 save timeline with the same renderer and UI.
    s.useRenovations=false;
    s.admissionLevel=4; s.newGame(14);draw();
    draw();
    s.clock(1);
    require(s.game.tick()==0,"Intake advanced game time.");
    control(Command::ChooseDays);
    s.digit('1'); s.digit('4');
    control(Command::Pack,7); control(Command::Pack,8); control(Command::Pack,10);
    draw(capture.parent_path()/(capture.stem().string()+"-intake.ppm"));
    control(Command::Begin);
    require(s.game.days()==14 && s.game.stock(8)==2,"Admission did not retain sentence and possessions.");
    draw();
    control(Command::Pause);
    s.clock(1);
    require(s.game.tick()==0,"Pause advanced game time.");
    control(Command::Pause);
    control(Command::Speed,2);
    s.clock(.5);
    require(s.game.tick()==30,"2x speed did not advance correctly.");
    control(Command::Speed,4);
    s.clock(.25);
    require(s.game.tick()==60,"4x speed did not advance correctly.");
    control(Command::Speed,1);
    control(Command::Action,static_cast<int>(Action::Water));
    s.clock(1.54);
    require(s.game.visual().held==Held::Cup && s.game.visual().rightContact,"Drinking missed the physical grasp.");
    // Save both the normal play view and the built-in portrait view for visual verification.
    draw(capture);
    s.camera.orbit(-72,4); control(Command::CloseCamera);
    draw(capture.parent_path()/(capture.stem().string()+"-close.ppm"));
    control(Command::OrbitHome); draw();
    std::cout<<"Presented the drinking frame. Checking care, panels and resize."<<std::endl;
    require(s.screen.panel==Panel::None,"Attributes were visible without opting in.");
    saveTest();
    const auto digest=s.game.digest();
    s.clock(1);
    loadTest();
    require(s.game.digest()==digest && s.game.visual().held==Held::Cup,"Saving and loading changed the native drinking state.");
    s.clock(4);
    control(Command::Action,static_cast<int>(Action::Meal));
    s.game.advance(s.game.duration(Action::Meal)+250);
    control(Command::Tab,1);
    draw();
    control(Command::Action,static_cast<int>(Action::Sleep));
    for(int i=0;i<1100 && s.game.visual().restBlend<=.65f;++i) s.game.step();
    require(s.game.visual().restBlend>.55f,"Sleep did not reach a visible resting pose.");
    draw();
    control(Command::Stop);
    control(Command::Action,static_cast<int>(Action::Medical));
    s.clock(7);
    require(s.game.visit().stage==Stage::Assessment && s.game.visual().staffVisible,"The doctor did not reach the room.");
    draw();
    s.clock(12);
    require(s.game.visitsCompleted()==1,"The native visit did not complete care.");
    control(Command::Log);
    draw();
    require(s.screen.panel==Panel::Log,"Event log did not open.");
    control(Command::ClosePanel);
    draw();
    const auto captureCare=[&](Action a,int group,std::initializer_list<std::pair<float,const char*>> shots) {
        control(Command::Tab,group); draw();
        const auto visible=[&] {
            auto& controls=s.interface.controls();
            return std::any_of(controls.begin(),controls.end(),[&](const Control& c){return c.command==Command::Action && c.argument==int(a);});
        };
        for(int i=0;!visible() && i<8;++i) {control(Command::Page,1);draw();}
        control(Command::Action,int(a));
        require(s.game.current().request.action==a,"Expected care activity was declined.");
        for(const auto& [progress,file]:shots) {
            int waits=0;
            while(s.game.current().request.action==a && s.game.visual().care.progress<progress && waits++<900) s.game.step();
            require(s.game.current().request.action==a && s.game.visual().care.progress>=progress,"Care pose did not reach its contact phase.");
            draw(capture.parent_path()/(capture.stem().string()+"-"+file+".ppm"));
        }
        s.game.advance(s.game.duration(a)+220);
        draw();
    };
    s.newGame(14); draw(); control(Command::Pack,10); control(Command::Pack,11); control(Command::Begin); draw();
    captureCare(Action::Meal,0,{{.332f,"meal"},{.73f,"meal-last"}});
    captureCare(Action::Wash,1,{{.34f,"wash"},{.77f,"towel"}});
    captureCare(Action::Toilet,1,{{.45f,"toilet"},{.806f,"flush"}});
    captureCare(Action::Clothes,1,{{.42f,"wardrobe"},{.80f,"changed"}});
    require(s.game.outfit()==1,"Issue shirt was not changed.");
    s.game.advance(150*s.game.minuteSteps());
    captureCare(Action::Fruit,0,{{.463f,"apple"}});
    s.game.advance(220*s.game.minuteSteps());
    captureCare(Action::Oats,0,{{.60f,"oats"}});
    captureCare(Action::Hands,1,{{.38f,"hands"}});
    require(s.game.stock(10)==1 && s.game.stock(11)==1,"Food animations consumed the wrong supplies.");
    require(s.game.report().find("Activity details")!=std::string::npos,"Activity report omitted the new records.");
    const auto captureRoutine=[&](Action action,const char* name,float phase) {
        control(Command::Tab,int(info(action).group)); draw();
        auto shown=[&]{const auto& keys=s.interface.controls();return std::any_of(keys.begin(),keys.end(),
            [&](const auto& key){return key.command==Command::Action && key.argument==int(action);});};
        for(int i=0;!shown() && i<10;++i) {control(Command::Page,1);draw();}
        control(Command::Action,int(action));
        for(int i=0;i<1250 && (s.game.visual().routine.progress<phase || s.game.visual().routine.motion!=routine(action).motion);++i) s.game.step();
        if(s.game.visual().routine.motion!=routine(action).motion)
            throw std::runtime_error(std::string("New routine did not play: ")+info(action).label+" / "+
                s.game.unavailable(action)+" / "+s.game.subtitle().words);
        draw(capture.parent_path()/(capture.stem().string()+"-"+name+".ppm"));
        s.game.stopActivity();s.game.advance(30);draw();
    };
    captureRoutine(Action::Sleep,"sleep",.37f);
    captureRoutine(Action::Read,"reading",.51f);
    captureRoutine(Action::Exercise,"exercise",.46f);
    captureRoutine(Action::WallPush,"wall-exercise",.52f);
    captureRoutine(Action::Brush,"brush",.44f);
    captureRoutine(Action::Shower,"shower",.41f);
    for(int i=0;i<int(roomSwitchNames.size());++i) control(Command::Switch,i);
    require(s.game.lampOn() && s.game.windowOpen() && s.game.radioOn(),"Room switch failed.");
    draw();
    for(auto job:jobs) {
        const int index=jobIndex(job);
        if(index>0) {s.newGame(14); draw(); control(Command::Begin); draw();}
        control(Command::Tab,5); draw();
        if(index>=5) {control(Command::Page,1); draw();}
        control(Command::Action,int(job));
        require(s.game.shift().stage==ShiftStage::Departing,"Job skipped departure.");
        if(index==0) {s.game.advance(63); draw(capture.parent_path()/(capture.stem().string()+"-corridor.ppm"));}
        s.game.advance(shiftTravelSteps);draw(capture.parent_path()/(capture.stem().string()+"-"+info(job).id+".ppm"));
        require(s.game.shift().job==job && s.game.atWork(),"Job not started.");
        int moves=0;
        while(s.game.shift().round<3 && moves++<40) {
            const auto& current=s.game.shift();
            int choice=0;
            if(job==Action::Bind) choice=(current.step+3-(current.pattern>>16)%3)%3;
            if(job==Action::Sort) choice=current.target%3;
            if(job==Action::Grow) choice=current.value==current.target ? 2 : current.target-current.value>=3 ? 1 : 0;
            if(job==Action::Print) choice=current.value==0 ? 2 : current.value>0 ? 0 : 1;
            if(index>=4) choice=(current.target%3+3-(current.pattern>>18)%3)%3;
            control(Command::WorkInput,choice);
        }
        require(s.game.shift().round==3,"Failed to finish workshop batch.");
        s.game.advance(9);
        draw(capture.parent_path()/(capture.stem().string()+"-hands-"+info(job).id+".ppm"));
        s.game.advance(s.game.duration(job)+shiftTravelSteps+3); draw();
        require(s.game.shift().job==Action::Count && s.game.credits()>0 && s.game.workedToday(),"Shift did not settle and return.");
    }
    control(Command::Market); draw();
    control(Command::Buy,6); require(s.game.stock(6)==1,"Pay could not purchase the comb.");
    control(Command::ClosePanel); draw();
    control(Command::Escape); draw();
    control(Command::Route,0); draw(); control(Command::Commit);
    require(s.game.escapeRoute()==0,"Could not begin escape through normal controls.");
    draw(capture.parent_path()/(capture.stem().string()+"-yard.ppm")); control(Command::Decision,0); s.game.advance(240); draw();
    if(s.game.phase()!=Phase::Playing) {s.newGame(14);s.handle({{},Command::Begin});draw();}
    s.newGame(14); draw(); control(Command::Begin); draw();control(Command::Tab,5);draw();
    control(Command::Action,int(Action::Bind));s.game.advance(shiftTravelSteps+3);draw();
    control(Command::Action,int(Action::Medical));s.game.advance(190);draw();
    require(s.game.visit().stage==Stage::Assessment && s.game.visit().worksite==Action::Bind && s.game.atWork(),
        "Emergency doctor did not reach the active workshop.");
    draw(capture.parent_path()/(capture.stem().string()+"-emergency.ppm"));
    control(Command::HealthReport);s.game.advance(200);draw();
    require(s.screen.panel==Panel::Health && s.game.medicalReport().find("bindery")!=std::string::npos,
        "The workplace report lost its location.");
    control(Command::ClosePanel);s.game.advance(200+shiftTravelSteps);draw();
    require(s.game.visitsCompleted()==1 && s.game.shift().job==Action::Count && s.game.credits()==0,"Workplace care did not settle.");
    const auto resizeCount=renderer.recreations();
    if(window) {
        glfwSetWindowSize(window,1184,768);
        for(int i=0;i<50;++i) {
            glfwPollEvents();
            int w,h;
            glfwGetFramebufferSize(window,&w,&h);
            if(w!=startingWidth || h!=startingHeight) { renderer.resize(w,h); break; }
            std::this_thread::sleep_for(milliseconds(20));
        }
    } else renderer.resize(1184,768);
    draw();
    require(renderer.recreations()>resizeCount,"Resize did not recreate the swapchain.");
    std::cout<<"Resize presented. Checking suspend and restore."<<std::endl;
    renderer.resize(0,0);
    require(!s.paint(renderer),"Drawing continued with a zero-sized framebuffer.");
    if(window) {
        std::cout<<"Requesting desktop minimize."<<std::endl;
        glfwIconifyWindow(window);
        for(int i=0;i<40 && !glfwGetWindowAttrib(window,GLFW_ICONIFIED);++i) {
            glfwPollEvents(); std::this_thread::sleep_for(milliseconds(15));
        }
        require(glfwGetWindowAttrib(window,GLFW_ICONIFIED),"The window manager did not confirm minimize.");
        std::cout<<"Minimized. Requesting desktop restore."<<std::endl;
        if(glfwGetPlatform()==GLFW_PLATFORM_X11) glfwFocusWindow(window);
        else glfwRestoreWindow(window);
        for(int i=0;i<40 && glfwGetWindowAttrib(window,GLFW_ICONIFIED);++i) {
            glfwPollEvents(); std::this_thread::sleep_for(milliseconds(15));
        }
        std::cout<<"Restore returned. Confirming window state."<<std::endl;
        require(!glfwGetWindowAttrib(window,GLFW_ICONIFIED),"The window manager did not confirm restore.");
        int w,h;
        glfwGetFramebufferSize(window,&w,&h); renderer.resize(w,h);
    } else renderer.resize(1184,768);
    draw();
    std::cout<<"Restored and presented. Checking ending and restart."<<std::endl;
    s.game.advance(s.game.sentenceSteps());
    require(s.game.phase()==Phase::Dead,"The neglected native sentence did not reach the death ending.");
    s.endTime=5.1f;
    draw();
    control(Command::Restart);
    require(s.game.phase()==Phase::Ready && s.game.tick()==0 && s.screen.panel==Panel::None,"Restart left stale state.");
    draw();
    control(Command::ChooseDays); s.digit('1'); control(Command::Begin);
    while(s.game.phase()==Phase::Playing) {
        const auto need=[&](Need n){return s.game.needs()[static_cast<unsigned>(n)];};
        if(!s.game.current().request.id) {
            auto action=Action::Count;
            if(need(Need::Hydration)<5600) action=Action::Water;
            else if(need(Need::Food)<5700 && s.game.mealsAvailable()) action=Action::Meal;
            else if(need(Need::Sleep)<3900) action=Action::Sleep;
            else if(need(Need::Warmth)<5500 && !s.game.blanketOn()) action=Action::Blanket;
            else if(s.game.illness()>5200 && s.game.visit().stage==Stage::Idle) action=Action::Medical;
            if(action!=Action::Count) s.handle({{},Command::Action,static_cast<int>(action)});
        }
        s.clock(.7);
    }
    require(s.game.phase()==Phase::Released,"The cared-for native sentence did not reach release.");
    const auto release=s.game.digest();
    s.clock(2.85);
    draw();
    s.clock(2.4);
    draw();
    require(release==s.game.digest(),"Release animation changed the final gameplay state.");
    for(auto [seed,phase]:{std::pair{14u,Phase::Escaped},std::pair{2u,Phase::Dead}}) {
        s.fixedSeed=seed; s.newGame(1); draw(); control(Command::SentenceType);
        control(Command::Begin); draw(); control(Command::Escape); draw(); control(Command::Route,2); draw();
        control(Command::Commit); draw(); control(Command::Decision,1); s.game.advance(240);
        require(s.game.phase()==phase,"Seeded confrontation did not reach its expected ending.");
        s.endTime=5.1f; draw();
        control(Command::Export);
        require(std::filesystem::is_regular_file(s.data/"closing-report.txt"),"Ending report was not exported.");
        if(phase==Phase::Escaped) draw(capture.parent_path()/(capture.stem().string()+"-escape-report.ppm"));
    }
    s.fixedSeed=40u; s.newGame(3); draw(); control(Command::Begin);
    s.game.advance(1260*s.game.minuteSteps()); draw();
    control(Command::Tab,5);draw();control(Command::Action,int(Action::Bind));
    s.game.advance(s.game.duration(Action::Bind)+shiftTravelSteps);
    require(s.game.phase()==Phase::Dead && s.game.atWork() && s.game.report().find("Workplace: bindery")!=std::string::npos,
        "A natural worksite death was lost.");
    s.endTime=5.1f;draw(capture.parent_path()/(capture.stem().string()+"-work-report.ppm"));control(Command::Export);
    s.fixedSeed=12u; s.newGame(1); draw();control(Command::SentenceType);
    draw(capture.parent_path()/(capture.stem().string()+"-capital-intake.ppm"));
    control(Command::Begin);s.game.advance(s.game.sentenceSteps()-1);draw();
    saveTest();loadTest();require(s.game.deathSentence(),"Capital sentence was lost on desktop load.");
    s.game.step();require(s.game.phase()==Phase::Executed,"Custody at the deadline failed to trigger execution.");
    s.endTime=5.1f;draw(capture.parent_path()/(capture.stem().string()+"-execution.ppm"));
    control(Command::Export);
    if(audio && audio->available())
        require(audio->submittedBlocks()>0,"Audio opened but never queued samples.");
    require(!renderer.validationMessages(),"Vulkan validation reported a warning or error.");
    std::cout<<"Pointer audit passed for "<<pointerChecks.size()<<" distinct command and argument pairs on the displayed panels.\n";
    std::cout<<"Graphics smoke passed: scheduled canteen, paid licences, extra quotas, theft and confinement, doctor death summary, live and workplace health reports, repeat-call effectiveness, partial wages, day/night workshop lighting, typed intake, property, seven staged care sequences, ten playable workshops, travel, workplace emergency care, canteen purchase, escape, wardrobe, eight room switches, drinking, pause, speeds, event log, resize, "
        <<(window ? "desktop minimize and restore" : "zero-size suspend and restore")
        <<", death in custody and at work, restart, release, escape victory, fatal confrontation, execution at expiry and report export. Swapchains created: "<<renderer.recreations()<<". Validation warnings and errors: "
        <<renderer.validationMessages()<<".\n";
}
}
}

int main(int argc,char** argv) try {
    using namespace wd;
    const auto o=options(argc,argv);
    struct Desktop {
        bool initialized{};
        GLFWwindow* window{};
        ~Desktop() { if(window) glfwDestroyWindow(window); if(initialized) glfwTerminate(); }
    } desktop;
    int width=startingWidth,height=startingHeight;
    if(!o.headless) {
        glfwSetErrorCallback([](int,const char* error){std::cerr<<"Window system: "<<error<<'\n';});
        if(o.x11) glfwInitHint(GLFW_PLATFORM,GLFW_PLATFORM_X11);
        if(!glfwInit()) throw std::runtime_error("Could not open a desktop display.");
        desktop.initialized=true;
        glfwWindowHint(GLFW_CLIENT_API,GLFW_NO_API);
        desktop.window=glfwCreateWindow(width,height,"Window Diary",nullptr,nullptr);
        if(!desktop.window) throw std::runtime_error("Could not create the game window.");
        glfwSetWindowSizeLimits(desktop.window,800,580,GLFW_DONT_CARE,GLFW_DONT_CARE);
        glfwGetFramebufferSize(desktop.window,&width,&height);
    }
    const auto w=desktop.window;
    Renderer renderer(w,o.assets,o.validation,width,height);
    Session session(o);
    std::unique_ptr<Audio> audio;
    if(!o.headless || (o.smoke && std::getenv("SDL_AUDIO_DRIVER"))) audio=std::make_unique<Audio>(o.assets);
    session.playback=audio.get();session.screen.audioAvailable=audio && audio->available();
    if(w) {
        glfwSetWindowUserPointer(w,&session);
        glfwSetKeyCallback(w,key);
        glfwSetCharCallback(w,[](GLFWwindow* win,unsigned c){static_cast<Session*>(glfwGetWindowUserPointer(win))->digit(c);});
        glfwSetCursorPosCallback(w,cursor);
        glfwSetMouseButtonCallback(w,mouse);
        glfwSetWindowFocusCallback(w,[](GLFWwindow* win,int focused) {
            if(focused) return;
            auto& s=*static_cast<Session*>(glfwGetWindowUserPointer(win));
            s.drag=false;s.screen.draggedStorage=-1;s.screen.draggedDeal=-1;s.primaryPointer(false);s.clearGalleryKeys();
        });
        glfwSetScrollCallback(w,scroll);
    }
    if(o.smoke) { smoke(session,renderer,w,o.screenshot,audio.get(),o.registrationSmoke); return 0; }
    auto last=std::chrono::steady_clock::now();
    while(!glfwWindowShouldClose(w)) {
        glfwPollEvents();
        glfwGetFramebufferSize(w,&width,&height);
        if(glfwGetWindowAttrib(w,GLFW_ICONIFIED) || width==0 || height==0) {
            renderer.resize(0,0);
            audio->update(session.game,true,true);
            glfwWaitEventsTimeout(.10);
            last=std::chrono::steady_clock::now();
            continue;
        }
        renderer.resize(width,height);
        const auto now=std::chrono::steady_clock::now();
        auto dt=std::min(.25,std::chrono::duration<double>(now-last).count()); last=now;
        session.clock(dt);
        audio->update(session.game,session.screen.muted,session.screen.musicMuted,session.tape());
        if(session.paint(renderer,session.nextScreenshot) && !session.nextScreenshot.empty()) {
            session.nextScreenshot.clear();
            session.notice("Screenshot saved to frame.ppm.");
        }
    }
    session.autosave(true);
    return 0;
} catch(const std::exception& e) {
    std::cerr<<"Window Diary: "<<e.what()<<'\n';
    return 1;
}
