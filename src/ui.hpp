#pragma once
#include "scene.hpp"
#include <chrono>
#include <algorithm>
namespace wd {
enum class Command {
    None, ChooseDays, Begin, Action, Speed, Pause, Tab, Log, Report,
    ClosePanel, Restart, Save, Load, OrbitHome, CloseCamera, Motion, Export, Help, Sound, Market, Escape, Pack, Buy, Page, WorkInput, Stop, Switch, Route, Commit, Decision, SentenceType, Supplies, Progress, BuySupply, Upgrades, Install, HealthReport, Schedule, ShopEnter, ShopLeave, ShopShelf, ShopPage, Trade, Permit, Quota, TheftStart, TheftChoice, Facility, Daily, DailyPage, DayReview, Book, Food, PublicTab, SelectInmate, Social, FileIncident, Pantry, SaveSlot, LoadSlot, People, PeopleTab, ChooseTopic, ChooseGood, OfferPrice, Contact, EditEstimate, GoodsPage, SellProperty, SellTab, SaleItem, Console, ConsoleRun, WorldObject, Locker, LockerTab, LockerPage, LockerSelect, HomeAction, RotaSelect, RotaFilter, WorkApply, ApplicationMode, AskWork, SessionMenu, ShopCounter, PersonMenu, MenuScroll, RemoveQueuedActivity, CanteenMenu, SelectDish, CollectTray, SitAtTable, RefuseWork, WorkForm, FormTab, FormPage, FormJob, FormChoice, FormMethod, FileWorkForm,
    Encounter, DealOffer, DealWant, DealCash, DealQuantity, MapDistrict, DealPage, DealDecline, SocialChoice, BidReply, DealSubmit, SetWanted, PlanBoard, PlanTab, PlanKit, PlanPerson, PlanOrder, PlanLaunch, FieldOpen, FieldDo, FieldIndex, FieldRecipient, FieldZoom, Music, Tutorial, TutorialPlay, TutorialShuttle, TutorialSkip, TutorialTimeline, TeamLocker, GalleryHelp, GalleryCrewOffset, GalleryInventory, PackTab, PackPage, Inventory, StorageItem, StorageScroll, StorageAction, DeliveryChoice, StorageOrder, PrisonMap, MapFloor, ProfileActor, ProfilePage, DealCatalog, OperationDo, OperationMember, OperationPage, OperationSupply, OperationShare, DealRow, DealScroll, DealClear, InfoMode, InfoPick, InfoRow, InfoCash, InfoScroll, InfoClear, InfoSend, InfoPass
};
inline std::optional<ActivityOrder> activityOrder(HomeAction action,int value) {
    switch(action) {
        case HomeAction::Wear: return ActivityOrder{ActivityType::Wear,value};
        case HomeAction::TakeShower: return ActivityOrder{ActivityType::Shower,value};
        case HomeAction::CleanSpill: return ActivityOrder{ActivityType::CleanSpill,value};
        default: return std::nullopt;
    }
}
struct Control { Rect box; Command command{}; int argument{}; };
enum class Panel { None, Log, Report, Help, Market, Escape, Supplies, Progress, Upgrades, Health, Schedule, Daily, Pantry, SaveMenu, LoadMenu, People, Sell, Console, Locker, Bin, Object, Session, ShopCounter, CanteenMenu, WorkForm, PlanBoard, Field, Tutorial, TeamLocker, GalleryHelp, GalleryPack, Storage };
inline constexpr std::array<float,16> tutorialBeats{0,13,28,42,56,71,87,102,119,133,147,161,176,191,209,224};
// The information table uses the existing single-item or credit agreement.
constexpr int infoClinic=5,infoSketch=6,infoDistrict=7,infoWorkBase=32,infoCurrency=int(Goods::Count),infoRowStride=infoCurrency+1;
struct Screen {
    int dayChoice=1, speed=1, group=0, scroll=0, focus=-1;
    bool paused{}, reduced{}, cameraClose{}, muted{}, audioAvailable{};
    Panel panel{};
    Tick reviewDay{}; int bookingPage{}, foodPage{}, publicTab{}, inmate=-1; bool noticePause{};
    std::string daysText="1"; unsigned packed{}; int activityPage{}, route=-1, shopShelf{}, shopPage{}; bool editDays{}, replaceDays{}, deathSentence{};
    std::array<std::string,8> saveSlots;
    int confirmSave=-1, peopleTab{}, topic{}, good{}, goodsPage{}, offerPrice=3, wanted{}, saleKind{}, saleItem=-1;
    int dealOffer=Game::exchangeEmpty,dealWant=Game::exchangeEmpty;
    Game::TradeBasket dealDraft{};
    std::optional<Game::TradeBasket> dealCounter;
    int mapDistrict{},galleryCrewOffset{};
    int mapFloor=-1,profileActor=-1,profilePage{};
    int operationMember=eliSlot,operationPage{},operationSupply{};
    int packActor=eliSlot,packTab{},packPage{};
    StorageSite delivery=StorageSite::Cell, storageSite=StorageSite::Cell;
    std::array<int,2> storageScroll{};
    int selectedStorage=-1,draggedStorage=-1;
    float grabbedX{},grabbedY{};
    bool dragStack{};
    bool incomingBid{},haulDeferred{};
    std::array<int,4> tradeScroll{};
    int draggedDeal=-1;
    std::array<int,2> dealPages{};
    int dealCatalog=-1,dealCatalogPage{};
    std::string dealReply;
    int infoMode{},infoSelection=-1,infoItem=-1,infoCredits{},draggedInfo=-1;
    std::array<int,3> infoScroll{};
    bool infoFinished{};
    std::string infoReply;
    bool editEstimate{}, devSpecs{};
    int lockerTab{}, lockerPage{}, lockerItem=-1, paperJob=-1, objectItem=-1, applicationMode{};
    bool onlyWork{}, legacyControls{}, extrasMenu{}, tutorialPaused{}, tutorialScrubbing{};
    float tutorialTime{},galleryAlpha{};unsigned tutorialSeek{};
    int tutorialRate=1, planTab{},planKit{},planPerson{};bool musicMuted{},mapWide{};int fieldPage{},fieldActor{},fieldIndex{},fieldRecipient{};
    std::array<int,3> dishes{-1,-1,-1};
    Tick formDay=-1;
    int formTab{}, formPage{}, formJob=-1;
    std::array<int,serviceJobs> formChoices{};
    std::string estimateText="0", consoleInput;
    std::vector<std::string> consoleLines;
    std::string notice,fieldReply;
    bool popupOpen() const {return panel!=Panel::None && panel!=Panel::Tutorial;}
};
class Interface {
public:
    explicit Interface(const std::filesystem::path& asset);
    void compose(Frame& frame,const Game& game,const Screen& ui,int width,int height,
                 float mouseX,float mouseY,float endingTime,bool hasSave);
    void sceneMarkers(Frame& frame,const Game& game,const Screen& ui,float cursorX,float cursorY,float time);
    Control hit(float x,float y) const;
    int operationShareAt(float x) const {return std::clamp(int((x/scale_-opSlider_.x)*100/opSlider_.w+.5f),0,100);}
    float tutorialSeekTime(float cursorX) const;
    void toggleWorldMenu(int key);
    bool dismissWorldMenu(float seconds=0.f);
    bool scrollWorld(float x,float y,double amount);
    bool beginWorldScroll(float x,float y);
    void dragWorldScroll(float y);
    void endWorldScroll() {menuDragging_=false;}
    void holdWorldScroll() {menuTarget_=menuOffset_;}
    std::optional<StorageSite> storageDrop(float x,float y) const;
    int storageMaxOffset(int index) const {return storageMaxOffset_.at(index);}
    int tradeLaneAt(float x,float y) const;
    int tradeMaxOffset(int lane) const {return tradeMaxOffset_.at(lane);}
    int infoLaneAt(float x,float y) const;
    int infoMaxOffset(int lane) const {return infoMaxOffset_.at(lane);}
    std::optional<int> scrollGalleryCrew(float x,float y,int offset,int delta) const;
    bool stepWorldMenu(float rows);
    const std::vector<Control>& controls() const { return controls_; }
private:
    friend class TutorialArt;
    struct Glyph { int x{},y{},w{},h{},left{},top{}; float advance{}; };
    using Typeface=std::array<Glyph,95>;
    std::array<Typeface,4> faces_;
    void rect(Rect box,Ink color);
    void round(Rect box,float radius,Ink color);
    void point(float x,float y,float r,Ink color);
    void polygon(std::initializer_list<std::array<float,2>> points,Ink color);
    void rule(float x,float y,float width,Ink color);
    void border(Rect box,Ink color);
    float label(float x,float baseline,std::string_view words,float size,Ink color,int face=0);
    float measure(std::string_view words,float size,int face=0) const;
    std::vector<std::string> wrap(std::string_view words,float size,float width,int face=0) const;
    void toggle(Rect box,std::string_view label,Command c,int n,bool state);
    void button(Rect box,std::string_view words,Command command,int n,bool selected=false,bool light=false,bool strong=false);
    bool bind(Rect box,Command command,int n=0);
    void header(const Game& game,const Screen& ui,float w);
    void intake(const Game& game,const Screen& ui,Rect rail,bool hasSave);
    void care(const Game& game,const Screen& ui,Rect rail);
    void shop(const Game& game,const Screen& ui,Rect rail);
    void sharedRoom(const Game& game,const Screen& ui,Rect rail);
    void lootOptions(const Game& game,float x,float y,float w);
    void theftOptions(const Game& game,float x,float y,float w);
    void notes(const Game& game,const Screen& ui,Rect room);
    void sceneStatus(const Game& game,const Screen& ui,Rect room);
    void sceneMenus(Frame& frame,const Game& game,const Screen& ui,float time);
    void illustratedCard(Rect box,Ink fill,float radius=9);
    void portrait(float x,float ground,float scale,int actor,bool speaking,bool reduced,const Game* game=nullptr);
    void fieldPanel(const Game& game,const Screen& ui,Rect bounds);
    void planBoard(const Game& game,const Screen& ui,Rect room);
    void operationBoard(const Game& game,const Screen& ui,Rect room);
    Rect opSlider_{};
    void arcadePanel(const Game& game,const Screen& ui,Rect room);
    void galleryPanel(const Game& game,const Screen& ui,Rect room);
    void prisonMapPanel(const Game& game,const Screen& ui,Rect room);
    void prisonMapHelp(Rect room);
    void prisonSketchBoard(const Game& game,const Screen& ui,Rect room);
    void profileBoard(const Game& game,const Screen& ui,Rect room);
    void galleryHelp(const Game& game,Rect room);
    void galleryInventory(const Game& game,const Screen& ui,Rect room);
    void storagePanel(const Game& game,const Screen& ui,Rect room);
    void deliveryChoice(const Screen& ui,Rect box);
    void galleryTelevision(const Game& game,const Screen& ui,Rect body,int actor=-1);
    std::unordered_map<std::uint64_t,float> hoverLevels_;
    std::chrono::steady_clock::time_point lastFrame_{};
    float uiSeconds_{},uiDelta_{};
    bool still_{};int seenPeopleTab_=-1,seenActor_=-1;float topicAt_{};
    int boardTurn_=-1,boardRoute_=-1,shownRound_=-1;
    float boardTime_{},roundTime_{};
    std::array<int,guardCount+1> oldPawns_{},newPawns_{};
    struct FeedPlayback {Tick start=-1;unsigned serial{};float shownAt{};};
    std::array<FeedPlayback,actorCount+1> feeds_;
    void peoplePanel(const Game& game,const Screen& ui,Rect b);
    void tradeTable(const Game& game,const Screen& ui,Rect box);
    void informationTable(const Game& game,const Screen& ui,Rect box);
    std::array<Rect,3> infoBounds_{};
    std::array<int,3> infoMaxOffset_{};
    std::array<Rect,4> tradeBounds_{};
    std::array<int,4> tradeMaxOffset_{};
    void tutorial(const Screen& ui,Rect screen);
    void workForm(const Game& game,const Screen& ui,Rect b);
    void timetablePaper(const Game& game,const Screen& ui,Rect b);
    void canteenMenu(const Game& g,const Screen& ui,Rect b);
    void publicNotices(const Game& g,float width,float y);
    void lockerPanel(const Game& game,const Screen& ui,Rect b);
    void inventoryIcon(Rect rect,int category,int item);
    void storageIcon(Rect rect,int id);
    void salePanel(const Game& game,const Screen& ui,Rect b);
    void panel(const Game& game,const Screen& ui,Rect room,bool ending);
    void icon(float x,float y,float size,Ink color,int type);
    std::vector<UiVertex>* vertices_=nullptr;
    int atlasWidth_{},atlasHeight_{},fontSize_{};
    float scale_=1,mouseX_{},mouseY_{},hoverFade_{},hoverAt_{};
    int hoverPin_=-1, pinned_=-1, suppressed_=-1;
    float lastMenuHit_{},menuOffset_{},menuTarget_{},menuLimit_{},menuDragGrab_{};
    bool menuDragging_{};
    Rect menuTrack_{},menuThumb_{};
    std::optional<Rect> textClip_;
    Rect menuBounds_{},galleryCrewBounds_{};
    int galleryCrewMaxOffset_{};
    std::array<Rect,3> storageBounds_{};
    std::array<int,2> storageMaxOffset_{};
    Rect tutorialTrack_{};
    Panel seenPanel_=Panel::None;
    std::chrono::steady_clock::time_point panelAt_{};
    int focus_=-1;
    std::vector<Control> controls_;
};
}
