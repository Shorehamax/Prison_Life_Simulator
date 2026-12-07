#pragma once
#include <optional>
#include "physics.hpp"
#include "care.hpp"
#include "routine.hpp"
#include "prison.hpp"
#include "community.hpp"
#include "operations.hpp"
#include "field.hpp"
#include "prison_map.hpp"
#include "storage.hpp"
#include "encounter.hpp"
#include <array>
#include <bitset>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>

namespace wd {
using Tick = std::int64_t;
constexpr int stepsPerSecond=30;
constexpr Tick stepsPerMinute=5, stepsPerDay=1440*stepsPerMinute;
constexpr float fixedStep=1.f/stepsPerSecond;
enum class Need {
    Food, Hydration, Sleep, Washing, Movement, Companionship, Autonomy, Quiet,
    Novelty, Tidiness, Family, Privacy, Warmth, Ventilation, Toileting, Oral,
    Clothing, Light, Time, Purpose, Eyes, Posture, Bedding, Expression, Stamina, Bowels, Grooming, Nails, Footwear, Focus, Confidence, Dexterity, Outdoors, Learning, Skin, Rhythm, Count
};
extern const std::array<const char*,static_cast<int>(Need::Count)> needLabels;
enum class Action {
    Meal, Soup, Water, Tea, Sleep, Toilet, Wash, Brush, Clothes, Blanket, Cushion, Bedding,
    WindowOpen, WindowClose, RadioOn, RadioOff, LampOn, LampOff, Quilt, Organize,
    Walk, Stretch, Read, Family, Letter, Clock, Eyes, Diary, Talk, Alone, Choose, Medical, Nap, Shower, Hands, Floss, Comb, NailCare, Socks, Laundry, Sweep, Basin, Shoes, Plan, Breathe, Exercise, Daylight, Draw, Puzzle, Study, Music, Photo, Mend, Reflect, CallHome, SkinCare, Fruit, Oats, RestLegs, Bind, Sort, Grow, Print,
    WipeDesk, CleanMirror, RinseCup, ScrubFloor, HangTowel, TurnMattress, SortDrawer, CountSupplies, WarmHands, CoolFace, FootSoak, HandStretch, Balance, WallPush, EarRest, LieAwake, WatchClouds, ReadAloud, Origami, ShadowShapes, RecallSong, MakeCalendar, MemoryGame, CopyPoem, StoryDraft, PracticeLetter, FamilyList, PersonalCheck, ChatDoor, SlowSip, Kitchen, Tailor, Dispatch, Stockroom, Repair, YardWork, BlanketOff, CurtainOn, CurtainOff, FanOn, FanOff, HeaterOn, HeaterOff, CeilingOn, CeilingOff, Archive, Lab, Canteen, Electronics, Upholstery, Quality, Records, Chess, Plant, Television, Coffee, Craft, Magazines, Tape, WasteCollection, Count
};
enum class Group { Food, Body, Room, Activity, Social, Work };
enum class Tone { Ordinary, Cheerful, Elated, Discouraged, Distressed, Desperate };
enum class Stage { Idle, Approaching, Assessment, Treatment, Leaving };
enum class Phase { Ready, Playing, Released, Dead, Escaped, Executed };
constexpr bool isTerminal(Phase phase) { return phase!=Phase::Ready && phase!=Phase::Playing; }
enum class Kind {
    Begin, Requested, Accepted, Deferred, Declined, Interrupted, Completed,
    MildOnset, SevereOnset, Stabilized, Recovered, Called, Arrived, Assessed, Treated,
    Departed, VisitInterrupted, Released, Died, ToiletResult, Garment, ShiftPay, Purchase, Rested, EscapeBid, Escaped, Extension, OfficerDied, PoliceForce, EscapeDeath, EscapeDecision, Withdrew, ExecutionScheduled, EscapeReturned, Executed, DeadlineNotice, ShiftDeparture, ShiftArrival, ShiftReturn, ShiftStopped, WorkDeath, AwakeRest, TransitDeath, CareArrival, MealServed, MealBite, TapOpened, FaceRinsed, TowelUsed, ToiletSeated, ToiletFlushed, ShirtFetched, ShirtStowed, HandsWashed, RoutineArrival, RoutineDone, RoutinePaused, TierUnlocked, SupplyUsed, SupplyBought, CellImproved, ShiftQuality, ShopSchedule, ShopEntered, TradeItem, Permit, Quota, TheftStarted, TheftTaken, TheftCaught, Fine, ShoppingBan, RationsLost, Isolation, IsolationEnded, Crisis, CrisisEased, DailyNotice, ShiftBooked, ShiftMissed, FacilityClosed, EnteredDining, EnteredCommon, QueuedMeal, FoodServed, FoodBought, AteFood, PostedLetter, Social, SocialIncident, SocialReport, WagesOwed, WagesPaid, HeardInformation, SharedInformation, PersonalExchange, MeetPrivately, SocialConfrontation, DisciplinaryExtension, CapitalRuling, RivalTookItem, WorkDeclined, WorkCovered, JobPractice, LaundryOut, LaundryBack, RubbishTaken, RubbishBack, WasteLoose, ServicePerk, ClothesBought, ClinicShared, NoteDiscarded, BladderAccident, FloorCleaned, CustodyObserved, WorkSubmitted, WorkInformation, FalseEmergency, ActionQueued, QueueRemoved, QueueSkipped, DiningStopped, WorkCalled, WorkDiscipline, TrayCollected, TableChosen, QueueLeft, RegistrationVisit, RegistrationCollected, RegistrationPassed
};
enum class Aid { None, Water, Food, Bedding, Listening, Rest };
enum class MedicalMeasure { Health, Illness, Hydration, Food, Sleep, Warmth, Stamina, Air, Bladder, Bowels, Count };
constexpr auto medicalMeasureCount=int(MedicalMeasure::Count);
constexpr int medicalGrades=4, medicalVariants=6;
enum class Death { None, Alone, Resting, Approaching, Bedside, Execution, Workplace, MentalCrisis };
enum class ShiftStage { None, Departing, Working, Returning };
constexpr Tick shiftTravelSteps=116;
enum class Pose { Standing, Walking, Sitting, Resting, Stretching, Reading };
enum class Cue { None, Thirst, Hunger, Drowsy, Cold, Ill };
enum class Held { None, Cup, Bowl, Book, Letter, Diary };
struct ActionInfo { const char* id; const char* label; Group group; Tick duration; Need primary; };
extern const std::array<ActionInfo,static_cast<int>(Action::Count)> actions;
extern const std::array<const char*,static_cast<int>(Need::Count)> needLabels;
const ActionInfo& info(Action action);
bool drinkAction(Action action);

struct Line {
    std::string id, channel, subject, condition;
    Tone tone{};
    std::string words;
};
struct Event;
std::string_view needKey(unsigned n);
class Writing {
public:
    explicit Writing(const std::filesystem::path& path);
    std::array<std::array<std::string,6>,static_cast<int>(Need::Count)> needPhrases;
    std::vector<std::string> contexts;
    std::array<std::array<std::string,12>,static_cast<int>(Need::Count)> needVoices;
    std::array<std::array<std::string,4>,10> observations;
    std::array<std::array<std::string,4>,17> careNotes;
    std::unordered_map<std::string,std::vector<std::string>> ambient;
    std::unordered_map<std::string,std::vector<std::string>> ambientExpanded;
    std::unordered_map<std::string,std::vector<std::string>> casebook;
    std::array<std::array<std::string,12>,static_cast<int>(Need::Count)> extraNeedVoices;
    std::array<std::array<std::string,4>,5> assessments;
    std::array<std::array<std::vector<std::string>,2>,16> workshopNotes;
    std::array<std::vector<std::string>,4> workPayNotes;
    std::unordered_map<std::string,std::vector<std::string>> enterpriseWords, communityWords, serviceWords;
    std::array<std::array<std::array<std::string,medicalVariants>,medicalGrades>,medicalMeasureCount> medicalNotes;
    std::string needSpeech(int need,int grade,int context,int ask) const;
    std::string evidence(const std::vector<Event>& events) const;
    const std::vector<Line>& lines() const { return lines_; }
private:
    void loadTables(const std::filesystem::path& directory);
    std::vector<Line> lines_;
};

struct Event { Tick tick{}; Kind kind{}; Action action=Action::Count; unsigned request{}; int detail{}; std::string participant, note; };
struct Input { Tick tick{}; Action action{}; int command=0, argument=0; std::string payload; };
struct Request { Action action=Action::Count; unsigned id{}; };
enum class ActivityType { Routine, Wear, Shower, CleanSpill, PackedMeal, CounterMeal };
struct ActivityOrder {
    ActivityType type{};
    int value{};
    int code() const {return int(type)*256+value;}
    static ActivityOrder decode(int code) {return {ActivityType(code/256),code%256};}
};
struct QueuedActivity {
    ActivityOrder order;
    unsigned id{};
    PublicPlace place{};
    int visit{}, service=-1;
    Tick day{};
};
std::string activityName(ActivityOrder order);
struct Task {
    Request request;
    Tick elapsed{};
    std::vector<Vec> route;
    std::size_t next{};
    Vec propStart{};
    Tick duration{};
    int plannedOutfit=-1,priorOutfit=-1, packedFood=-1;
};
enum class ClinicCare { None, Exam, Support, Injection, Surgery, Count };
std::string_view clinicName(ClinicCare care);

struct Visit {
    Stage stage{};
    Tick elapsed{};
    Request request{Action::Medical,0};
    Aid aid{};
    int benefit{};
    Action worksite=Action::Count;
    Aid secondary{};
    ClinicCare clinic{};
    bool emergency{};
};
struct HealthReading {
    Tick tick{};
    std::array<int,medicalMeasureCount> levels{};
};
struct MedicalRecord {
    unsigned request{};
    Tick called{};
    Action worksite=Action::Count;
    Aid planned{}, secondary{};
    int benefit{};
    std::optional<HealthReading> assessment, afterCare;
    Stage interrupted{};
    ClinicCare clinic{};
    bool emergency{}, unjustified{};
};
struct SupplyInfo { const char* name; int price, admission, daily; };
extern const std::array<SupplyInfo,int(Supply::Count)> supplies;
int propertyLevel(int item);
int roomSwitchLevel(int item);
std::string_view progressName(int level);
enum class Weather { Clear, Overcast, Rain, Snow, Fog, Storm };
enum class CellUpgrade { None=-1, Mattress, Training, Desk, Shower, Phone, Hooks, Stool, Tray, Rug, Plant, Magazines, Chess, Records, Tape, Coffee, Bookshelf, Craft, AirFilter, Armchair, Television, Soundproof, Count };
struct UpgradeInfo { const char* name; const char* effect; const char* voice; int price; };
extern const std::array<UpgradeInfo,int(CellUpgrade::Count)> cellUpgrades;
int activityProperty(Action a);
CellUpgrade activityUpgrade(Action a);
struct Property { const char* name; const char* use; int price; bool consumed; };
extern const std::array<Property,12> properties;
struct Shift {
    Action job=Action::Count;
    unsigned pattern{};
    int round{}, errors{}, cursor{}, target{}, value{}, step{}, lastChoice=1, lastResult{}, assignment=-1;
    ShiftStage stage{};
    Tick stageSince{}, gestureAt=-1000;
    Vec doorStart{};
    std::vector<Vec> path;
    bool waitingForDoctor{}, showerMaintenance{}, canteenStock{};
};
extern const std::array<const char*,3> escapeNames;
struct JobInfo { const char* room; int rate, reward, exertion; };
extern const std::array<Action,10> jobs;
extern const std::array<Action,6> premiumJobs;
constexpr int jobCount=originalServiceJobs;
struct Licence { int item, fee; };
extern const std::array<Licence,6> licences;
enum class MarketStage { Away, Entering, Inside, Leaving };
struct ShopHours { int open=-1, close=-1; };
struct TradeItem { const char* name; const char* description; int price; int risk; };
extern const std::array<TradeItem,10> tradeItems;
enum class Sanction { Fine, Shopping, Meals, Injury, Booth };
struct TheftGame {
    int item=-1, entered{}, mistakes{};
    Tick started{}, reveal{}, deadline{};
    std::array<int,9> sequence{};
    int length{}, rank{}, source{}, challenge{}, lastBeat=-1;
};
const JobInfo& jobInfo(Action a);
int jobIndex(Action a);
int unitsPerBatch(Action a);
int completedWorkUnits(const Shift& shift);
bool isJob(Action action);
bool isSwitchAction(Action a);
constexpr std::array roomSwitchNames{"Window","Radio","Reading lamp","Blanket","Curtain","Fan","Heater","Ceiling light"};
std::string workPrompt(const Shift& s);
std::array<std::string,3> workOptions(const Shift& s);
float outsideDaylight(float hour);
struct Visual {
    std::array<int,3> garments{-1,-1,-1}, garmentSoil{};
    Vec resident=residentHome, staff=exitDoor, cup=cupRest, bowl{}, hand{}, gaze{}, hip{}, mouth{}, support{};
    float facing=.18f, staffFacing{}, gait{}, window{}, door{}, step{}, bend{}, weariness{}, bright{}, cupTip{};
    float seatBlend{}, restBlend{}, stretchBlend{}, readBlend{}, rightGrip{}, medicalContact{}, soupTip{}, tuck{};
    float cupScale=1; int outfit{}; bool awakeRest{}; float gesture{}; Action activity=Action::Count; float activityPhase{};
    Aid showingAid=Aid::None;
    CarePose care;
    RoutinePose routine;
    Pose pose=Pose::Standing;
    Cue cue=Cue::None;
    float cueAmount{};
    Held held=Held::None;
    bool staffVisible{}, engaged{}, rightContact{}, soupVisible{};
};
struct End {
    Tick tick{};
    Death death{};
    Stage visit{};
    Visual visual;
};
struct SaveInfo { int phase{}, days{}, day{}, hour{}, minute{}; };
struct Subtitle { std::string id, speaker, words; Tick expires{}; };
class Game {
public:
    Game(std::shared_ptr<const Writing> writing,unsigned seed,int days);
    void begin();
    explicit Game(std::shared_ptr<const Writing> writing,unsigned seed,int days,bool classic,bool expanded=false,bool choreography=false,bool progressive=false,int initialLevel=0,bool renovations=false,bool balanced=false,bool enterprise=false,bool communal=false,bool community=false,bool operations=false,bool dailyFormLimits=false);
    Tick minuteSteps() const { return classic_ ? 5 : 20; }
    Tick sentenceSteps() const { return Tick(days_)*1440*minuteSteps(); }
    bool deathSentence() const { return deathSentence_; }
    void setDeathSentence(bool enabled);
    std::string deadlineCountdown() const;
    bool progressive() const {return progressive_;}
    int progressLevel() const {return progressLevel_;}
    int packLimit() const;
    bool canPack(int item) const;
    bool catalogueShows(Action a) const;
    int supplyStock(int i) const {return supplies_.at(i);}
    std::string progressHint() const;
    void buySupply(int index);
    bool renovations() const {return renovations_;}
    bool balanced() const {return balanced_;}
    bool enterprise() const {return enterprise_;}
    bool communal() const {return communal_;}
    bool dailyFormLimits() const {return dailyFormLimits_;}
    int formAllowance(bool eli=true) const;
    bool refinedServices() const {return service_.refined;}
    void enableRefinedServices();
    const WorkCall& workCall() const {return service_.workCall;}
    int shiftEscort() const {return service_.shiftEscort;}
    void refuseWorkCall();
    int sleepQuality() const;
    std::string_view radioReaction() const;
    const DiningTray& diningTray() const {return service_.tray;}
    float mealLineProgress(float alpha=0) const;
    int mealLinePosition() const {return prison_.queueAhead;}
    std::vector<int> canteenDishes(int category,bool extras,bool displayStock=false) const;
    bool awaitingDiningTray() const;
    bool needsDiningTable() const;
    bool diningTableFree(int table) const;
    std::string trayBarrier(const std::array<int,3>& dishes) const;
    void collectTray(std::array<int,3> dishes);
    void chooseDiningTable(int table);
    int filedForms() const;
    bool operations() const {return operations_;}
    int workListingCount() const {
        return !operations_ ? facilityJobs : atlas_.enabled ? serviceJobs : storageEnabled() ? constructionJob : originalServiceJobs;
    }
    Action jobAt(int index) const;
    int activeWorkAssignment() const;
    int assignmentRate(int job) const;
    bool essentialAssignment(int job,const NoticeDay& plan) const;
    bool laterAssignment(int job) const;
    bool shopCleaning() const;

    bool storageEnabled() const {return storage_.enabled;}
    const PrisonMap& prisonMap() const {return atlas_;}
    std::string mapAction(int command);
    std::string operationAction(int code);
    std::string operationBarrier() const;
    std::string operationBoardAccessReason() const;
    bool operationKnows(int room) const;
    bool operationFollows(int actor) const;
    bool operationHas(int actor,int item) const;
    int operationStock(int task) const;
    static int operationItem(int task);
    std::string mapEntryBarrier() const;
    int mapRoomAtDoor() const;
    bool mapRoomUnlocked(int room) const;
    int mapFindNearby() const;
    std::vector<int> mapPeopleNearby() const;
    int mapAssignmentRoom(PublicPlace place,Tick day,int actor=eliSlot,int sitting=0) const;
    int mapWorkRoom(int job,Tick day) const;
    int mapSceneRoom() const;
    int mapDanger() const;
    std::string mapDoorStatus(int room) const;
    bool mapVisible(int floor,MapPoint point) const;
    bool mapCameraSees(const PrisonCamera& camera,MapPoint point) const;
    bool mapCharted(int floor,MapPoint point) const;
    bool hasFittingOrder(int index) const {return storage_.fittingOrders.test(index);}
    int storageTier(StorageSite site) const;
    bool capacityOrdered(StorageSite site) const;
    int capacityOrderPrice(StorageSite site) const;
    bool canAccessStorage(StorageSite site) const;
    int storageWeight(StorageSite site) const;
    int storageCapacity(StorageSite site) const;
    int storedCount(StorageSite site,int id) const;
    std::vector<int> storedItems(StorageSite site) const;
    std::string storageName(int id) const;
    std::string_view storageHint(int id) const;
    static int storageKitId(int kit);
    int itemWeight(int id) const;
    std::string storageAction(int code);
    const AssignedCrew& workCrew(int index,bool tomorrow) const;
    std::string workApplicationBarrier(int job,ApplyMode mode) const;
    void applyForWork(int job,ApplyMode mode);
    bool applicationsPosted() const {return operations_ && service_.next.day==calendarDay()+1;}
    bool applicationsDecided() const {return service_.next.decided;}
    Tick registrationOpens() const;
    bool registrationRounds() const {return service_.roundsEnabled;}
    const RegistrationRound& registrationRound() const {return service_.registration;}
    bool registrationIsOpen() const;
    bool officerOnRegistrationRound(int actor) const;
    Tick registrationBoundary() const;
    void enableRegistrationRounds();
    void finishRegistrationVisit(bool filed);
    std::array<WorkEvaluation,int(WorkFamily::Count)> workEvaluation() const;
    WorkFamily workFamily(int job) const;
    std::string_view preferredQualification(int job) const;
    std::string_view workDuty(int job,const NoticeDay& plan) const;
    std::string_view assignmentTitle(int job,const NoticeDay& plan) const;
    Tick registrationCloses() const {return service_.next.closesAt;}
    int priorityChits() const {return service_.priorityChits;}
    std::string_view trainingHint(int job) const;
    std::string_view assignmentReason(int job,const NoticeDay& plan) const;
    const GarmentRecord& garment(int id) const {return service_.wardrobe.at(id);}
    int wornGarment(int part) const {return service_.worn.at(part);}
    bool stockedGarment(int id) const {return service_.shopClothes.at(id)>0;}
    std::string garmentCondition(int id) const;
    int wasteCount(int kind) const;
    bool binInCell() const {return !service_.binAway;}
    std::string homeBarrier(HomeAction action,int value,bool planning=false) const;
    void homeAction(HomeAction action,int value=0);
    std::vector<int> lockerNotes() const;
    std::string noteTitle(int id) const;
    std::string readLockerNote(int id) const;
    std::vector<int> crewOnSite() const;
    std::string operationsHint() const;
    ActorMovement actorMovement(int actor,float alpha=0) const;
    const CustodyCue& caughtCue() const {return service_.caught;}
    float exitSceneProgress(float alpha=0) const;
    bool escortedExit() const {return service_.escortedExit;}
    bool wetFloor() const {return service_.wetFloor;}
    int hygieneStock(int product) const;
    bool community() const {return community_;}
    bool hasCompany() const;
    bool inCorner() const {return community_ && prison_.place==PublicPlace::Corner;}
    int cornerGuest() const {return communityState_.cornerGuest;}
    float cornerArrival(float alpha=0) const;
    std::vector<int> scenePeople() const;
    std::string personName(int actor) const;
    static bool isWarden(int actor) {return actor>=inmateCount;}
    const Invitation& invitation() const {return communityState_.invitation;}
    const Question& question() const {return communityState_.question;}
    const auto& rivals() const {return communityState_.rivals;}
    std::string contactLine() const {return contactLine_;}
    const std::string& contactLabel() const {return contactLabel_;}
    std::string communityBarrier(CommunityAction action,int actor,int argument) const;
    void interact(CommunityAction action,int actor,int argument=0);
    int personalStock(Goods good) const;
    void developer(DevAction action,int subject,int value);
    std::vector<std::string> developerStatus(std::string_view scope) const;
    int theftAnswer() const;
    bool theftBeatOpen() const;
    std::string_view theftInstructions() const;
    PublicPlace publicPlace() const {return prison_.place;}
    bool facilityOpen(PublicPlace place) const;
    TimeWindow infirmaryHours(Tick day) const;
    std::string facilityBarrier(PublicPlace place) const;
    void visitPublic(PublicPlace place);
    NoticeDay dailyPlan(Tick day) const;
    std::string dailyNotice(Tick day) const;
    Tick planPosted() const {return prison_.noticeDay;}
    Tick nextNoticeTick() const;
    int planningSlots() const;
    bool booked(int job,bool tomorrow=true) const;
    std::string bookingBarrier(int job) const;
    void bookWork(int job);
    int mealService() const {return prison_.mealService;}
    bool mealReady() const {return prison_.mealReady;}
    bool mealQueued() const {return prison_.queued;}
    std::array<int,5> visibleMenu() const;
    std::string foodBarrier(int id,int mode,bool planning=false) const;
    void choosePublicFood(int id,int mode);
    int packedFood(int id) const {return prison_.pantry.at(id);}
    int diningPlate() const {return prison_.plate;}
    float diningProgress(float alpha=0) const;
    float publicArrival(float alpha=0) const;
    bool sharedServicesSuspended() const {return prison_.lockdown;}
    int crowdCount() const;
    std::vector<PrisonerView> nearbyPrisoners() const;
    int socialPartner() const {return prison_.interaction;}
    bool playingSport() const {return prison_.sports;}
    float socialProgress(float alpha=0) const;
    void interactPublic(int person,int action);
    std::string socialBarrier(int person,int action) const;
    bool incidentOpen() const {return prison_.incident>=0 && prison_.incidentKind!=3;}
    void reportIncident();
    Loot sceneLoot(int slot) const;
    bool mayTake(int slot) const;
    std::string_view theftItemName() const;
    bool vendorAvailable(int category,int item) const;
    MarketStage marketStage() const { return marketStage_; }
    float marketTravel(float alpha=0) const;
    float marketGesture(float alpha=0) const;
    bool shopping() const { return marketStage_==MarketStage::Inside; }
    ShopHours shopHours(Tick day) const;
    bool shopOpen() const;
    std::string shopSchedule() const;
    std::string shopBarrier() const;
    std::string tradeBarrier() const;
    void visitShop(bool enter);
    int tradeStock(int item) const { return tradeStock_.at(item); }
    void buyTradeItem(int item);
    bool licensed(Action job) const;
    std::string licenceBarrier(Action job) const;
    void buyLicence(int job);
    int shiftsLeft() const;
    std::string quotaBarrier(int offer) const;
    void acquireQuota(int offer);
    const TheftGame& theft() const { return theft_; }
    int workLoot() const;
    void beginTheft(int slot=0);
    void chooseTheft(int symbol);
    bool confined() const { return isolationUntil_>tick_; }
    Tick confinementEnd() const { return isolationUntil_; }
    int expectations() const;
    bool crisisWarning() const { return crisisMinutes_>=20; }
    bool installed(CellUpgrade upgrade) const {return upgrade!=CellUpgrade::None && upgrades_.test(int(upgrade));}
    bool canBuyProperty(int item) const;
    std::string activityAccess(Action action) const;
    std::string upgradeBarrier(int index) const;
    void installUpgrade(int index);
    Weather weather() const;
    std::string roomDescription() const;
    bool choreography() const { return choreography_; }
    int trayBites() const {return trayBites_;}
    bool trayServed() const {return trayServed_;}
    Action trayFood() const {return trayFood_;}
    int hamperShirt() const {return hamperShirt_;}
    bool expanded() const { return expanded_; }
    Tick calendarDay() const { return (480+tick_/minuteSteps())/1440; }
    bool workedToday() const { return lastShiftDay_==calendarDay(); }
    bool switchOn(int index) const;
    float shiftTravel(float alpha=0) const;
    bool atWork() const;
    bool classic() const { return classic_; }
    void setProperty(unsigned mask);
    void workChoice(int choice);
    void buy(int item);
    bool canStopActivity() const;
    void stopActivity();
    bool activityMustWait() const;
    std::string activityBarrier(ActivityOrder order,bool planning) const;
    std::string submitActivity(ActivityOrder order,bool paused);
    std::string enqueueActivity(ActivityOrder order);
    bool removeQueuedActivity(unsigned id);
    const auto& actionQueue() const {return actionQueue_;}
    int escapeRoute() const { return escapeRoute_; }
    void decideEscape(int choice);
    int escapeDecision() const { return escapeDecision_; }
    Tick escapeElapsed() const { return tick_-escapeStarted_; }
    int escapeChance(int route) const;
    std::string escapeBarrier() const;
    const auto& residentTray(int actor) const {return residentTrays_.at(actor);}
    const FieldBook& field() const {return field_;}
    static constexpr int exchangeClothes=int(Goods::Count),exchangeFinds=exchangeClothes+garmentCount,exchangeGear=exchangeFinds+cashFind-4,exchangeEmpty=exchangeGear+int(arenaGear.size());
    static_assert(exchangeEmpty<64);
    struct TradeBasket {
        std::array<int,exchangeEmpty> give{},want{};
        int pay{},charge{};
        std::string encode() const;
        static TradeBasket decode(const std::string& data);
    };
    struct TradeReply {
        std::string words;
        std::optional<TradeBasket> counter;
        bool accepted{};
    };
    enum class SocialMove { Open, Listen, Ask, Dismiss, Insist, Leave, PassOffer, Topic, Disagree=20, ChangeSubject, ShareThought };
    static constexpr std::array smallTopics{"Food","Music","Sport","Work","Weather","Family","Books","Old neighbourhoods"};
    static constexpr int socialCode(int actor,SocialMove move,int topic=0) {return actor*32+int(move)+topic;}
    enum class ChatStage { Closed, Choosing, Talking, Refused, Answered };
    struct ConversationMemory {
        int generation=-1,pressure{},visits{};
        Tick quietUntil{},lastReward=-100000;
        std::array<int,smallTopics.size()> topicDay{};
    };
    struct SocialLife {
        bool enabled{}, occasionalBids{};
        int caller=-1,callerGeneration=-1,requested=-1,chatActor=-1,topic=-1;
        PublicPlace place=PublicPlace::Cell;
        Tick approached{},nextOffer{},returnAt{};
        int returnActor=-1;
        PublicPlace returnPlace=PublicPlace::Cell;
        TradeBasket bid{};
        std::string opening;
        ChatStage stage=ChatStage::Closed;
        std::array<ConversationMemory,actorCount> memory;
    };
    const SocialLife& socialLife() const {return socialLife_;}
    bool offerNearby() const;
    void socialAction(int code);
    TradeReply proposeTrade(int actor,const TradeBasket& terms);
    int exchangeStock(int actor,int item,bool mine) const;
    static int exchangeCode(int actor,int offered,int wanted,int cash) {return (actor<<22)|(offered<<16)|(wanted<<10)|(std::clamp(cash,-511,511)+511);}
    void exchangeDeal(int code);
    bool trading() const {return trading_;}
    bool tradeTable() const {return tradeTable_;}
    bool tradeWilling(int actor) const;
    int tradeMoney(int actor,bool mine) const;
    static int exchangeStorageId(int item);
    std::vector<int> exchangeOptions(int actor,bool mine) const;
    std::string exchangeLabel(int id) const;
    std::string exchangeCondition(int actor,int id,bool mine,int first=0,int count=1) const;
    void fieldAction(int code);
    bool visitorHours(int district) const;
    int galleryMinutesLeft() const;
    int galleryBreathLimit() const;
    int packCapacity(int id) const;
    int packWeight(int id) const;
    const GalleryPack& galleryPack(int id) const;
    bool fieldPackingAvailable(int id) const;
    std::string galleryDescription() const;
    bool lawfulSurvey() const;
    int renovationDistrict(Tick day) const;
    static constexpr int mazeStride=9;
    std::string surveyBarrier() const;
    bool briefable(int id) const;
    std::vector<int> giftOptions(int actor) const;
    std::string giftLabel(int item) const;
    int fieldSecurity() const {return field_.enabled ? field_.deploymentHeat : plan_.runs;}
    int shareWeight() const;
    const GiftStock* personalGifts(int id) const {return field_.enabled && id>=0 && id<actorCount && field_.gifts[id].generation==communityState_.contacts[id].generation+1 ? &field_.gifts[id] : nullptr;}
    void planAction(int code);
    const PlanState& plan() const {return plan_;}
    int mapWidth() const {return plan_.live ? plan_.width : mazeWidth;}
    int mapHeight() const {return plan_.live ? plan_.height : mazeHeight;}
    std::vector<int> teamRoster() const;
    int sealOfficer() const;
    int carriedKit(int item) const;
    std::string planBarrier(int route=-1) const;
    int combatGear(int item) const;
    const Encounters& encounters() const {return encounters_;}
    void encounter(int code);
    std::string trainingBarrier(int station) const;
    char mazeTile(int cell) const;
    int escapeKit(int route) const;
    std::string kitDescription(int route) const;
    int crewCount() const;
    int gymStation(int actor) const {return (actor+int(calendarDay()))/3%3;}
    bool refusesPayment(int actor) const {return encounters_.used && isWarden(actor) && communityState_.contacts[actor].honesty>=77 && communityState_.contacts[actor].regard<45;}
    int gearPrice(int actor,int item) const {return arenaGear.at(item).price+std::max(0,-communityState_.contacts.at(actor).regard)/12;}
    int gearAvailable(int actor,int item) const;
    bool capitalResident(int actor) const;
    bool proposesEscape(int actor) const;
    std::string greeting(int actor) const;
    void attemptEscape(int route);
    void switchRoom(int index);
    unsigned property() const { return packed_; }
    int stock(int i) const { return inventory_.at(i); }
    int credits() const { return credits_; }
    int outfit() const { return outfit_; }
    int mealsAvailable() const { return std::max(0,(enterprise_ && rationDay_==calendarDay() ? rationLimit_ : 3)-freeMeals_); }
    std::string propertySummary() const;
    std::string unavailable(Action a) const;
    Tick duration(Action a) const;
    const auto& shift() const { return shift_; }
    void request(Action action);
    void step();
    void advance(Tick steps);
    void save(const std::filesystem::path& path) const;
    static SaveInfo inspectSave(const std::filesystem::path& path);
    static Game load(std::shared_ptr<const Writing> writing,const std::filesystem::path& path);
    std::string eventText(const Event& event) const;
    std::string report() const;
    std::string clinicBarrier(ClinicCare care) const;
    PublicPlace travelDestination() const {return service_.destination<0 ? PublicPlace::Cell : PublicPlace(service_.destination);}
    bool canReadMedicalReport() const;
    bool hasMedicalReport() const { return !medicalRecords_.empty(); }
    std::string_view medicalCondition() const;
    std::string medicalReport() const;
    std::string_view activityEffects(Action action) const;
    std::string conditionWords() const;
    std::string clock() const;
    Tone tone() const;
    Visual interpolated(float alpha) const;
    const auto& needs() const { return needs_; }
    const auto& events() const { return events_; }
    const auto& input() const { return input_; }
    const auto& subtitle() const { return subtitle_; }
    const auto& current() const { return task_; }
    const auto& deferred() const { return pending_; }
    const auto& visit() const { return visit_; }
    const auto& finalState() const { return ending_; }
    const auto& visual() const { return view_; }
    const auto& recent() const { return recent_; }
    Tick tick() const { return tick_; }
    int days() const { return days_; }
    int health() const { return health_; }
    int illness() const { return illness_; }
    int mood() const { return mood_; }
    int shaken() const { return shaken_; }
    int visitsCompleted() const { return visitsCompleted_; }
    unsigned seed() const { return seed_; }
    Phase phase() const { return phase_; }
    bool windowOpen() const { return window_; }
    bool radioOn() const { return radio_; }
    bool lampOn() const { return lamp_; }
    bool blanketOn() const { return blanket_; }
    std::uint64_t digest() const;
private:
    void buildPrisonMap();
    void tickOperationBoard();
    void settleOperationBoard(bool success,bool caught);
    void normalizeOperationShares(int excluded=-1);
    void giveOperationSupply(int actor,StoredItem item);
    void rememberOperationRoute(int actor,int room);
    void tickPrisonMap();
    void mapConstruction(bool playerWorked,bool annex=false);
    void buildPrisonWings();
    void renovatePrisonWings(bool playerWorked,bool annex);
    void surveyPrisonFloor(int level,MapPoint at,int radius,int entered=-1);
    void mapContact(int actor);
    void mapClose(bool caught);
    void mapSettleCrew(bool caught,bool escaped=false);
    void mapRaiseAlarm(std::string reason,bool violent=false);
    void mapSetPosition(int room);
    void mapFeed(FeedAction action,int actor=-1,int subject=-1);
    void mapEnterRoom(int room);
    void mapRemember();
    PrisonMap atlas_;
    friend struct Verification;
    friend struct UiVerification;
    void log(Kind kind,Request request={},int detail=0);
    unsigned random(unsigned bound);
    void speak(std::string_view channel,std::string_view subject,std::string_view condition,
               std::string_view person="Eli",bool important=false);
    const Line& fragment(std::string_view subject,unsigned salt) const;
    void remember(const std::string& id);
    void accept(Request request);
    void evaluate(Request request,bool mayDefer);
    void updateTask();
    void updateActionQueue();
    void updateRoomComfort(bool resting);
    void updateDiningTray();
    void cancelDiningAction();
    void updateWorkCall();
    void recordWorkDiscipline(Action job,int officer,bool refusal);
    void runActivity(ActivityOrder order,bool record);
    void request(Action action,bool record);
    void homeAction(HomeAction action,int value,bool record);
    void choosePublicFood(int id,int mode,bool record);
    bool canStopConsultation() const;
    void advanceProgression();
    void markPractice(Action a);
    void useStationSupply(Request request);
    void writeProgress(std::ostream& out) const;
    void writeCaseNotes(std::ostream& out) const;
    void updateRoutineVisual(Visual& v) const;
    Tick elapsedRest() const;
    void logRest();
    void advanceCare(Request r);
    void updateCareVisual(Visual& v) const;
    void writeCareReport(std::ostream& report) const;
    void applyToiletResult(Request r);
    void applyOutfit(Request r,int outfit);
    void careReaction(std::string_view subject);
    void complete(Request request);
    void cutTask();
    void updateVisit();
    void updateEnterprise();
    unsigned socialRandom(unsigned bound);
    void initCommunity();
    void updateCommunity(int minute);
    void fundCommunity();
    void refreshCommunityRoster();
    void stockContact(int person,bool first);
    void setContactRegard(int person,int amount);
    void contactSpeech(int person,std::string_view subject,std::string followup={});
    bool contactPresent(int actor) const;
    void runConversation(int actor);
    void requestCorner(int actor,int reason);
    void enterCorner(int actor,int reason,int motive);
    void leaveCorner();
    void resolveConfrontation(int actor,bool initiated,int roundImpact=0);
    void askForInformation(int actor,int topic,int price,int gift=-1);
    void answerQuestion(int actor,int argument);
    int estimateTruth(int topic) const;
    void exchangePerson(int actor,Goods good,int price,bool selling);
    int personalLimit(Goods item) const;
    void transferGood(int actor,Goods good,int direction);
    void sendSalesOffer(int item,int price,bool fitting);
    int countWatching() const;
    void setupTheftChallenge(int rank);
    bool rivalWon();
    NoticeDay arrangeServices(Tick day,NoticeDay plan,bool live) const;
    void initServices();
    void postWorkDesk(Tick day);
    void updateRegistrationRound();
    bool eligibleForRegistrationVisit() const;
    void startRegistrationRound();
    void openWorkDay(Tick day);
    void decideApplications();
    void askWorkInformation(int actor,int job,int offer);
    void updateServices(int minute);
    void settleServiceWork(Action job,bool completed);
    void coverShift(int job,int minute);
    void beginBookedService(int job,int end);
    void updateWardrobe();
    void updateBladderAccident();
    void updateTravel();
    void beginSceneExit(bool escort=false);
    void markCaught(int actor);
    void collectActorNotes();
    void giveClothingImpression(int actor);
    void wearFromLocker(Request r);
    void produceWaste(Waste type);
    void offerClinicCopy(int actor,int offer);
    unsigned serviceRandom(unsigned bound);
    void serviceSpeech(std::string_view topic,std::string_view speaker="Eli",std::string detail={});
    void initPrison();
    void updatePrison();
    void openMeal(int service);
    void updatePrisoners(int minute);
    void publicConflict(int person,int kind);
    void foodThought(int id,bool tiredOfIt);
    void distributeFunding();
    void refillLoot();
    void pickPrisonFood(int id,bool addFlavour);
    void consumePackedBite(int id,bool first);
    void startBookedShift();
    unsigned prisonRandom(unsigned bound);
    void reportPublicIncident(int person,int kind);
    void resolvePublicTheft(bool success);
    void preparePublicTheft(int slot);
    void applySanction(int severity);
    void updateWellbeing(int critical,int care,bool resting);
    void finishTheft(bool success);
    bool wants(Need need) const;
    void enterpriseSpeech(std::string_view topic,std::string_view speaker="Eli");
    std::string doctorSummary() const;
    void planMedicalCare();
    int medicalBenefit();
    void applyMedicalAid(Aid aid,int effect);
    void recordMedicalEvent(Kind kind,Request request,int detail);
    HealthReading healthReading() const;
    std::string medicalStatus(const MedicalRecord& record) const;
    std::string medicalHint(MedicalMeasure measure) const;
    void writeMedicalVisit(std::ostream& out,const MedicalRecord& record) const;
    void updateBody();
    void dailyMetabolism(bool resting);
    void startWork(Action a);
    void updateShift();
    bool likelyAwake(Action a) const;
    void startReturn();
    void giveNeedVoice(int n);
    std::string writingReport() const;
    void payWork(Request r);
    void settleWork(Request r);
    void balanceActivity(Action action);
    void contextualNeed(int n);
    bool classic_{},deathSentence_{},expanded_{},choreography_{},progressive_{},renovations_{},balanced_{},enterprise_{},communal_{},community_{},operations_{},dailyFormLimits_{},initialDeathSentence_{};
    PrisonState prison_;
    ServiceState service_;
    StorageState storage_;
    int rawCellCount(int id) const;
    int sharedKitIndex(int id) const;
    int canStow(StorageSite site,int id) const;
    StoredItem takeStored(StorageSite site,int id);
    void stowItem(StorageSite site,StoredItem item);
    bool installationPending() const;
    void finishInstallations();
    CommunityState communityState_;
    std::string contactLine_, contactLabel_;
    std::bitset<int(CellUpgrade::Count)> upgrades_;
    int initialLevel_{},progressLevel_{},variety_{};
    std::bitset<int(Action::Count)> completedActivities_;
    std::array<int,int(Supply::Count)> supplies_{};
    bool trayServed_{};
    Action trayFood_=Action::Meal;
    int trayBites_{},hamperShirt_=-1;
    Tick careInterruptedAt_=-100,routineInterruptedAt_=-100;
    CarePose interruptedCare_;
    RoutinePose interruptedRoutine_;

    std::array<bool,4> roomSettings_{};
    Tick lastShiftDay_=-1;
    bool awakeRest_{};
    std::array<unsigned,static_cast<int>(Need::Count)> needVoiceCount_{};
    std::unordered_map<std::string,unsigned> sceneVoiceUses_;
    std::array<std::array<unsigned,24>,static_cast<int>(Need::Count)> voiceLastUsed_{};
    unsigned packed_{};
    std::array<int,12> inventory_{};
    int credits_{}, outfit_{}, freeMeals_{}, bladder_=1420, bowel_=900, fluid_{}, foodTransit_{};
    Shift shift_;
    MarketStage marketStage_{};
    Tick marketSince_{}, tradedAt_=-1000, banUntil_{}, isolationUntil_{}, rationDay_=-1;
    int shiftsUsed_{}, extraQuotas_{}, rationLimit_=1;
    std::array<int,10> tradeStock_{};
    std::bitset<6> licences_;
    TheftGame theft_;
    bool theftUsed_{}, crisisDeath_{};
    int crisisMinutes_{}, neglectedMinutes_{}, decisiveDamage_{};
    std::array<int,5> criticalMinutes_{};
    std::array<std::array<int,3>,inmateCount> residentTrays_{};
    Encounters encounters_{};
    PlanState plan_{};
    FieldBook field_{};
    bool trading_{},tradeTable_{};
    int exchangeCarried(int item) const;
    int exchangeWear(int actor,int item,bool mine,int copy=0) const;
    int exchangeCarryId(int item) const;
    SocialLife socialLife_;
    void socialMinute(int minute);
    bool draftBid(int actor);
    void endBid();
    void startSocialDuel(int actor);
    std::string socialWords(int actor,std::string key);
    void tellContact(int actor,std::string words);
    void stockExchange(int actor);

    int exchangeValue(int actor,int item,bool buyingFromEli,int copy=0) const;
    void moveExchangeItem(int actor,int item,bool toEli);
    int inspectionMinute(int id) const;
    int patrolSector(int guard,int leg) const;
    void fieldMinute();
    void prepareDistrict(int district);
    void renovateDistrict(int district,bool participated);
    void walkDistricts(int minute);
    std::string shareSketch(int actor,int district,bool paid);
    void patrolRuling();
    void districtBeat();
    void spawnGalleryBodies();
    void moveThroughGallery();
    void stopGallery();
    void moveGalleryCrew();
    bool finishGalleryExit();
    void assessGalleryHazard();
    std::string fieldVoice(int id,int subject);
    void observeField();
    void enterField();
    void concludeField(bool clear);
    void giveShare(int id,int item,int count);
    void honorShares();
    void finishShares();
    std::string fieldReport(int id,int topic,bool paid);
    void relayBrief(int actor);
    void mapDiscovery(int cell,int carrier=eliSlot);
    void fieldSupplies(FieldAction action,int id,int item);
    void returnGalleryPacks();
    bool addGalleryReward(int item);
    void totalGalleryFinds(bool returnedOnly);
    int activeCrewSize() const;
    int fieldPatrolGoal(int guard) const;
    bool deployable(int id) const;
    void generateOperation();
    void resolveOperation(bool success);
    void crewTurn();
    void revealMap();
    void updateCrew();
    int planRoll(int bound);
    void moveKit(int item,int amount);
    int nextMapStep(int from,int to,bool avoidPatrol) const;
    void changePersonalGood(Goods item,int direction);
    void startRound(int actor,int guard);
    void settleCrew(bool eliClear);
    void mazeTurn(int direction);
    void endMaze(bool caught);
    void fightRound(int move);
    void updateTraining();
    int rivalGear(int actor) const;
    int escapeRoute_=-1, escapeDecision_=-1, initialDays_{}; Tick escapeStarted_{}, nextEscape_{};
    void resolveEscape();

    void updateVisual();
    void finish(Phase phase);
    void relief(Need need,int amount);
    int need(Need n) const;
    std::shared_ptr<const Writing> writing_;
    unsigned seed_, rng_;
    int days_;
    Tick tick_{}, nextEpisode_{}, nextPrompt_{}, lastVisit_{-99999};
    Phase phase_=Phase::Ready;
    std::array<int,static_cast<int>(Need::Count)> needs_{};
    int health_=10000, illness_{}, mood_=5550, shaken_{}, immunity_{}, episode_{}, visitsCompleted_{};
    int medicalFatigue_{};
    bool severe_{}, window_{}, radio_{}, lamp_{}, blanket_{}, heldCup_{};
    unsigned serial_{};
    Physics physics_=roomPhysics();
    Hinge hinge_;
    Vec resident_=residentHome;
    float facing_=.18f, stride_{};
    Task task_;
    std::optional<Request> pending_;
    std::vector<QueuedActivity> actionQueue_;
    unsigned lastQueueId_{};
    Tick pendingReady_{};
    std::vector<std::string> reportLines_;
    std::array<Tick,static_cast<int>(Need::Count)> lastPrompt_{};
    Visit visit_;
    std::vector<MedicalRecord> medicalRecords_;
    Visual view_, previous_;
    End ending_;
    Subtitle subtitle_;
    std::vector<std::string> recent_;
    std::vector<Input> input_;
    std::vector<Event> events_;
};
std::string timestamp(Tick tick,Tick minuteSteps=5);
std::string aidWords(Aid aid);
}
