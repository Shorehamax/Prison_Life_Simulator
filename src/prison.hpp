#pragma once
#include <array>
#include <bitset>
#include <cstdint>
#include <string_view>

namespace wd {
enum class Action;
enum class PublicPlace { Cell, Dining, Common, Shop, Corner, Showers, Infirmary, Gym };
enum class FoodKind { Meal, Soup, Sweet, Snack };
struct TimeWindow {
    int open=-1, close=-1;
    bool contains(int minute) const { return minute>=open && minute<close; }
    explicit operator bool() const {return open>=0;}
};
inline constexpr TimeWindow clinicHours{8*60,20*60};
struct Food {
    const char* name;
    FoodKind kind;
    int price, hunger, hydration;
    std::array<int,3> flavours;
};
constexpr int foodCount=32, inmateCount=26, flavoursCount=13, facilityJobs=16;
constexpr int originalServiceJobs=facilityJobs+1;
constexpr int installationJob=17, shopCleaningJob=18, kitchenSanitationJob=19, inventoryAuditJob=20,
    equipmentCalibrationJob=21, ledgerReconciliationJob=22, constructionJob=23, serviceJobs=24;
extern const std::array<Food,foodCount> foods;
struct Prisoner {
    int hunger{}, thirst{}, rest{}, mood{}, distress{}, health=10000;
    int temperament{}, rapport{}, penalty{}, supplies{}, earnings{};
    bool alive() const {return health>0;}
};
std::string_view prisonerName(int i);
struct PrisonerView { int id; std::string_view name; };
struct WorkSlot { int start=-1, end=-1; };
struct NoticeDay {
    std::array<TimeWindow,3> meals;
    TimeWindow shop, common, shower;
    std::array<WorkSlot,serviceJobs> work;
    int emergency=-1, kind{}, renovation=-1;
};
enum class LootType { None, Trade, Food, Property };
struct Loot {
    LootType type{};
    int item{}, risk{};
    explicit operator bool() const {return type!=LootType::None;}
};
std::string_view lootName(Loot loot);
struct PrisonState {
    std::array<Prisoner,inmateCount> people;
    std::array<int,foodCount> foodStock{}, pantry{}, dishAppeal{};
    std::array<int,flavoursCount> appetite{};
    std::array<std::array<Loot,3>,facilityJobs+3> exposed{};
    std::array<int,10> goods{};
    std::array<int,12> property{};
    std::array<int,9> materials{};
    std::array<int,5> mealMenu{};
    std::array<int,3> portions{};
    std::array<int,facilityJobs> payHeld{};
    std::bitset<facilityJobs> tomorrow, today, uncalled;
    std::bitset<inmateCount> servedResidents;
    std::int64_t noticeDay{}, day{}, socialUntil{}, readyAt{}, entranceTick{};
    NoticeDay plan{};
    PublicPlace place{};
    int wallet=450, nextSlots=1, mealService=-1, queueAhead=-1, freeClaimed{}, selectedFood=-1, plate=-1;
    bool mealReady{}, lockdown{}, theftUsed{}, queued{}, departed{}, sports{};
    int interaction=-1, incident=-1, incidentKind{}, recoveredFood=-1, recoveredTrade=-1, serverCursor{};
    int placeVisit{}, latestFood=-1, lootPlace=-1, lootSlot=-1, plateBites{};
    Loot theftReward;
    std::int64_t plateSince{}, plateEnd{};
    int dietBalance=6600, freshFood=6600, sharedTime=6800, senseOfSafety=7600;
    std::uint32_t rng{};
};
}
