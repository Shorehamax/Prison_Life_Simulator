#pragma once
#include "field.hpp"
#include "operation_board.hpp"

namespace wd {
enum class MapRoom { Cell, Dining, Gym, Common, Shop, Clinic, Showers, Laundry, Library, Office,
    Security, Armoury, Loading, Kitchen, Workshop, Records, Stores, Yard, Utility, Vault, Stair, Gate, ServiceExit };
enum class MapMove { Enable, Sneak, Launch, Steer, Enter, Key, Force, Leave, Collect, Whistle, Report, Surrender,
    Diversion, SurveyMark, RecordPerson, SellNote, AskRoute, EnableRevised, Peek, CameraControl, Count };
constexpr int mapCode(MapMove move,int argument=0) {return int(move)*65536+argument;}
enum class FeedAction { Idle, SlipOut, PickUp, OpenDoor, Unlock, ForceDoor, Stairs, Speak, Listen,
    Whistle, Fight, Search, Dig, Surrender, Caught, Dead, Left };
struct MapFeed {
    FeedAction action{};
    std::int64_t start{},until{};
    int subject=-1,generation=-1;
    unsigned serial{};
    std::string name;
    bool lost() const {return action==FeedAction::Caught || action==FeedAction::Dead || action==FeedAction::Left;}
};
struct MapPoint {int x{},y{};};
struct MapRect {
    int x{},y{},w{},h{};
    bool contains(MapPoint point,int margin=0) const {
        return point.x>=x+margin && point.x<=x+w-margin && point.y>=y+margin && point.y<=y+h-margin;
    }
};
struct PrisonRoom {
    MapRoom kind{};
    int floor{},number{},link=-1,fittings{},stock{},takeCount{},node=-1;
    MapRect bounds{};
    MapPoint door{};
    bool unlocked{},underConstruction{};
    std::string name;
};
struct MapNode {MapPoint position;std::vector<int> links;};
struct MapShortcut {MapRect area;int a{},b{};bool open{};};
struct MapSketchDoor {int room{};MapPoint position;};
enum class MapTrap { AlarmPlate, LooseGrate, SteamVent };
struct PrisonTrap {MapPoint position;int floor{};MapTrap kind{};std::int64_t readyAt{};};
struct PrisonFloor {
    int width{},height{};
    std::vector<MapRect> halls,open;
    std::vector<MapNode> nodes;
    std::vector<unsigned char> chart;
    std::string name;
    std::vector<MapShortcut> shortcuts;
    std::vector<MapSketchDoor> chartDoors;
    int chartRevision{};
};
struct MapActor {
    MapPoint position{},previous{};
    int floor{},generation=-1,node=-1,toward=-1,destination=-1,room=-1,justLeft=-1;
    std::int64_t reactsAt{},turnAt{},entryAt{},pursuitUntil{};
    int entering=-1,breath=10000,cargo=-1,cargoCredits{};
    bool outside{},searching{},running{};
    MapFeed feed;
};
struct PrisonFind {MapPoint position;int floor{},item{},day{};bool gone{};};
struct PrisonCamera {MapPoint position;int floor{},phase{};};
struct PersonNote {
    int generation=-1,topic=-1,day{};
    std::string name,observation;
};
struct MapExcursion {
    int room=-1;
    std::int64_t ends{};
    std::array<int,inmateCount> participants{}; // Roster generation + 1, or 0 for a nonparticipant.
};
struct PrisonMap {
    bool enabled{},outside{},alarm{},violent{},objective{};
    bool revised{},scheduledClinic{};
    int floor{},room=-1,origin=-1,keys{},vx{},vy{},breath=10000,operation=-1,security{},revision{},lastCheck=-1,pendingRoom=-1;
    int watcher=-1,haulCredits{},haulValue{},lastWork=-1,chatTurns{},lastInvited=-1;
    std::int64_t pursuitAt{},safeUntil{},summonAt{},nextTurn{},useAt{},invitedAt{},tunnelAt{},entryAt{},surrenderAt{};
    MapPoint position{},previous{};
    std::vector<PrisonFloor> floors;
    std::vector<PrisonRoom> rooms;
    std::array<MapActor,actorCount> actors;
    MapFeed eliFeed;
    MapExcursion excursion;
    OperationBoardState board;
    std::bitset<inmateCount> deployed,monitored;
    std::array<PersonNote,actorCount> notes;
    std::array<int,findNames.size()> haul{};
    std::vector<PrisonFind> finds;
    std::vector<PrisonCamera> cameras;
    std::vector<PrisonTrap> traps;
    int incidentFloor=-1,incidentKind{};
    std::int64_t incidentUntil{},slowedUntil{};
    std::string line;
};
inline constexpr int mapRadioHearing=7200,mapSight=5800,mapChartScale=960;
}
