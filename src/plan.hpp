#pragma once
#include "community.hpp"
#include <vector>
namespace wd {
enum class PlanAction { Enable, Target, Method, Deposit, Request, Take, Assign, Return, Duty, Entry, Badge, Commission, Extract, Count };
enum class Duty { Follow, Scout, Recover, Carry, Gather, Procure };
inline constexpr std::array planTargets{"Jailbreak","Shop haul","Treasury vault"};
inline constexpr std::array roles{"Stay with Eli","Scout the map","Recover seals","Carry supplies","Contribute supplies","Procure stock"};
inline constexpr std::array kitNames{"Apple","Thread","Puzzle book","Workshop token","Blue office seal","Alarm tile","Practice bat","Clasp knife","Stage blade","Signal pistol","Revolver","Ammunition"};
inline constexpr int eliSlot=inmateCount,kitCount=int(kitNames.size());
constexpr int planCode(PlanAction action,int member=eliSlot,int item=0) {return int(action)*2048+member*32+item;}
enum CrewPosition { Inside, Clear, Caught };
struct CrewOrder {
    int generation{},role{},pendingRole=-1,request{},cell=-1,state{},goal=-1;
    std::int64_t review{};
    std::array<int,kitCount> kit{};
    std::string update;
};
struct PlanState {
    bool enabled{},live{},loud{};
    int kind{},method{},leader=-1,runs{},width{},height{},exit=-1,assignedTask{};
    unsigned random{};
    std::int64_t nextPetition{};
    std::array<int,kitCount> shared{};
    std::array<CrewOrder,inmateCount+1> members{};
    std::vector<char> tiles;
    std::vector<unsigned char> seen,visible;
    std::string notice;
};
}
