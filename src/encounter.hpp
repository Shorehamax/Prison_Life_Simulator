#pragma once
#include "community.hpp"
#include "plan.hpp"
#include <array>
#include <string>
namespace wd {
enum class EncounterAction { StartMaze, Move, Withdraw, AskPlan, Invite, ShowKit, Fight, Round, Train, BuyGear, Barter, Enable, Swap, FitGym, StopTraining, Steer, Count };
constexpr int encounterCode(EncounterAction a,int value=0) {return int(a)*16384+value;}
struct ArenaGear {const char* name; int price, power, rarity;};
inline constexpr std::array arenaGear{
    ArenaGear{"Practice bat",8,3,3}, ArenaGear{"Old clasp knife",15,4,7}, ArenaGear{"Silver stage blade",27,5,13},
    ArenaGear{"Signal pistol",52,9,23}, ArenaGear{"Antique revolver",78,12,41}, ArenaGear{"Round of ammunition",11,0,6}
};
struct ArcadeGuard {int cell{}, heading{}, alert{}, target{}, waiting{}, actor=-1;};
struct Encounters {
    bool used{}, maze{};
    int cell{}, turn{}, seals{}, shields{}, duel=-1, rivalHP{}, round{}, guardIndex=-1, strength{}, charges{};
    int trainingStation=-1, cellEquipment{}, damageDealt{}, trainingPlace=-1;
    std::array<int,3> trail{};
    std::int64_t trainingStart{}, trainingEnd{}, lastBeat{};
    std::array<ArcadeGuard,guardCount> guards{};
    std::array<int,actorCount> crew{}, proven{}, vendorGeneration{};
    std::array<std::array<int,arenaGear.size()>,actorCount> sold{};
    std::array<int,arenaGear.size()> gear{};
    std::string line;
};
inline constexpr int mazeWidth=19,mazeHeight=11;
}
