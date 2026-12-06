#pragma once
#include "community.hpp"
#include <array>
#include <bitset>
#include <string>
#include <vector>

namespace wd {
constexpr int serviceJobs=facilityJobs+1;
constexpr int garmentCount=18;
enum class GarmentKind { Top, Trousers, Shoes };
enum class GarmentState { Missing, InLocker, Queued, InWash };
enum class Waste { Food, Wrapper, Paper, Cloth, Count };
enum class WorkFamily { Finishing, Supply, Food, Technical, Grounds, Count };
enum class ApplyMode { Standard, Favour, Payment, Count };
enum class HomeAction { Wear, Laundry, BuyGarment, BinWaste, DropWaste, DiscardNote, AskNote, CleanSpill, TakeShower, BuyWash, AskWork, Clinic, FieldCall, Transfer, Count };
struct Garment {
    const char* name;
    const char* hint;
    GarmentKind kind;
    int price, style;
    std::array<float,3> colour;
};
extern const std::array<Garment,garmentCount> garments;
inline const char* clothingCondition(int soil) {return soil>4400 ? "Very dirty" : soil>1900 ? "Needs washing" : soil>680 ? "Worn" : "Fresh";}
struct GarmentRecord {
    GarmentState state{};
    int soil{};
};
struct Training {
    int skill{}, experience{};
};
struct AssignedCrew {
    std::bitset<inmateCount> residents, applicants, officialBriefing;
    std::array<int,inmateCount> knownApplicationCount{};
    int seats{}, reserved{}, officer=-1;
    bool eli{}, eliWorked{}, started{}, completed{}, eliApplied{};
    ApplyMode method{};
};
struct NoticePaper {
    std::int64_t day=-1, opensAt{}, closesAt{}, decideAt{};
    bool decided{};
    NoticeDay plan;
    std::array<AssignedCrew,serviceJobs> crews;
};
struct ClinicCopy {
    std::string patient, text;
    int day{}, actor=-1, generation{};
    bool discarded{};
};
enum class ActorRoutine { Away, Waiting, ToTable, AtTable, Leisure, AtCounter, Working, Patrol, Shower, Registration };
struct ActorMovement { int actor; ActorRoutine activity; float progress; };
struct CustodyCue {
    int actor=-1, officer=-1;
    PublicPlace place{};
    std::int64_t since=-1000;
};
struct WorkCall { int job=-1, officer=-1; std::int64_t at{}, due{}; };
struct DiningTray {
    std::array<int,3> dishes{-1,-1,-1};
    int table=-1;
    std::int64_t lineSince{}, ready{}, collected{}, seatedAt{};
    bool served{}, finished{};
};
enum class RegistrationStage { Idle, Approaching, Waiting, Leaving };
struct RegistrationRound {
    RegistrationStage stage{};
    std::int64_t day=-1, nextCell=-1, stageSince{}, stageEnd{};
    int officer=-1, cell{}, rotation{}, eliCell{};
    bool eliDue{}, finished{};
    std::bitset<inmateCount> delivered;
};
struct WorkEvaluation { std::string_view family, skill, experience; };
struct ServiceState {
    NoticePaper next, today;
    std::array<GarmentRecord,garmentCount> wardrobe{};
    std::array<int,3> worn{0,6,12};
    std::array<int,garmentCount> shopClothes{};
    int pendingGarment=-1, priorityChits{}, payHeld{}, prepMeals{}, lastWash=-10, lastRubbish=-3;
    std::array<int,int(Waste::Count)> loose{}, bin{}, floor{}, inTransit{};
    std::array<std::array<Training,int(WorkFamily::Count)>,inmateCount+1> training{};
    std::array<int,actorCount> impressions{};
    std::array<int,actorCount> ownedNotes{}, borrowedNotes{}, noteDue{};
    std::array<int,inmateCount> residentBins{}, residentHygiene{};
    std::array<int,2> washSupplies{}, shopWash{4,4};
    std::bitset<inmateCount> showered;
    int showerProduct{};
    std::array<std::int64_t,inmateCount> mealsServedAt{};
    CustodyCue caught;
    std::int64_t exitSince=-1000;
    int destination=-1;
    bool escortedExit{}, wetFloor{}, binAway{}, explicitShower{};
    int bladderMinutes{}, falseCalls{};
    bool refined{}, roundsEnabled{};
    RegistrationRound registration;
    int radioWear{}, workOffences{};
    std::int64_t formsRestrictedUntil{}, lastWorkOffence=-10000;
    WorkCall workCall;
    int shiftEscort=-1;
    DiningTray tray;
    std::array<int,3> additionalDishes{-1,-1,-1};
    std::vector<ClinicCopy> copies;
    std::vector<unsigned> discardedVisits;
    unsigned rng{};
    std::int64_t sceneGesture{};
};
}
