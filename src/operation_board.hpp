#pragma once

#include "storage.hpp"
#include "field.hpp"
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace wd {
enum class OperationStage { Empty, Scout, Prepare, Ready, Active, Result };
enum class OperationMove { Enable, Choose, Target, Advance, Back, Cancel, Order, Require, Approach,
    Attend, Share, Ship, GiftCredits, Reward, Count };
enum class OperationTask { ScoutRoute, FindSeal, FindDisguise, FindMask, FindLoop, FindFeed, FindTool, Count };
enum class OperationGear { Disguise, Mask, CameraLoop, PatrolFeed, Count };
enum class OrderState { Idle, Sent, Accepted, Done, Failed, Declined };
constexpr int operationStride=1<<25;
constexpr int operationCode(OperationMove move,int arg=0) {return int(move)*operationStride+arg;}
constexpr int operationGearCount=int(OperationGear::Count);
inline constexpr std::array operationGearNames{"Maintenance outfit","Face covering","Camera-loop cartridge","Patrol display"};
inline constexpr std::array operationTaskNames{"Scout a route","Find an office seal","Find a maintenance outfit",
    "Find a face covering","Find a camera loop","Find a patrol display","Find a heavy tool"};

struct OperationOrder {
    OrderState status{};
    int task{},target=-1,serial{};
    std::int64_t contactAt{},finishAt{};
    std::string report;
};
struct OperationMember {
    int generation=-1,sneakDay=-1,frustration{},bonus=-1;
    bool attending{};
    std::int64_t heardCall{};
    OperationOrder order;
    std::vector<int> routes;
    bool sharesKnowledge{};
    std::vector<StoredItem> locker;
};
struct OperationShipment {
    int recipient{},generation{};
    StoredItem item;
    std::int64_t due{};
};
struct OperationBoardState {
    bool enabled{},loot{},loud{},workCover{},cameraOverride{},leftWorkCover{};
    OperationStage stage{};
    int target=-1,eliSneakDay=-1,peek=-1;
    std::int64_t cctvUntil{},lockdownUntil{},whistleUntil{},leaderRevisits{};
    std::array<int,int(OperationTask::Count)> required{};
    std::array<int,teamSlot+1> shares{};
    std::array<int,operationGearCount> cellKit{};
    std::array<OperationMember,inmateCount> members;
    std::vector<OperationShipment> shipments;
    std::vector<StoredItem> heldGoods;
    std::string message,summary;
};
}
