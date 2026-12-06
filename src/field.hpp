#pragma once
#include "operations.hpp"
#include "plan.hpp"

namespace wd {
enum class FieldAction { Enable, Survey, Mark, ComeHome, Call, Brief, Dismiss, Attend, Cut, ReserveCut,
    Ledger, CashIn, CashOut, Ask, Dispatch, Gift, Pay, Honor, Use, CloseMeeting, CollectibleIn, CollectibleOut, Agenda, LiveClock, Sketch, Gather, Challenge, FreeMotion, Provision, EatRation, DiscardFind, PackTool, Count };
constexpr int fieldCode(FieldAction action,int actor=eliSlot,int item=0) {return int(action)*4096+actor*64+item;}
inline constexpr int teamSlot=eliSlot+1;
inline constexpr std::array findNames{"Apple","Thread","Puzzle book","Workshop token","Lucky button","Chalk tin","Picture postcard","Pocket almanac","Embroidered patch","Carved chess rook","Folded paper star","Book of riddles","Credits"};
inline constexpr int cashFind=int(findNames.size())-1;
inline constexpr std::array findValues{2,2,5,6,3,4,5,7,4,6,3,5,1};
inline constexpr std::array findGoods{Goods::Apple,Goods::Thread,Goods::Puzzle,Goods::WorkshopToken};
struct FieldMap {
    int width{},height{};
    std::vector<char> floor;
    std::vector<unsigned char> chart,pins,spent;
};
struct FieldMember {
    int generation{},briefed{},weight=1,errand=-1,earned{},tripGeneration{},lastLedgerDay=-1;
    bool invited=true;
    std::int64_t reportAt{};
    std::string pendingTip;
};
// Previously collected copies without a grade have ordinary wear.
struct FindCondition {
    std::array<std::vector<unsigned char>,cashFind-4> pieces;
    unsigned char next(int item,int copy=0) const {
        const auto& stack=pieces[item];
        return size_t(copy)<stack.size() ? stack[stack.size()-1-copy] : 1;
    }
    unsigned char take(int item) {
        auto grade=next(item);
        if(!pieces[item].empty()) pieces[item].pop_back();
        return grade;
    }
    void moveTo(FindCondition& destination,int item,int count=1) {
        for(int i=0;i<count;++i) destination.pieces[item].push_back(take(item));
    }
};
struct GiftStock {
    FindCondition condition;
    int generation{};
    std::array<int,cashFind-4> objects{};
    std::array<GarmentRecord,garmentCount> clothes{};
};
struct MapWalker {
    int generation=-1,cell=-1;
    std::vector<int> notes;
};
inline constexpr std::array expeditionFood{Goods::Apple,Goods::Bread,Goods::Yogurt};
inline constexpr std::array rationWeight{190,310,220};
inline constexpr std::array gearWeight{190,140,380,290,180,540,830,330,410,690,880,75};
inline constexpr std::array findWeight{190,140,380,290,160,280,130,520,200,340,120,460,60};
struct GalleryPack {
    std::array<int,expeditionFood.size()> rations{};
    std::array<int,findNames.size()> finds{};
    std::array<int,6> tools{};
    FindCondition condition;
};
inline constexpr int galleryUnit=1024;
inline constexpr int galleryUp=1,galleryRight=2,galleryDown=4,galleryLeft=8,gallerySprint=16;
struct GalleryBody {
    int x{},y{},previousX{},previousY{},vx{},vy{},breath{},waypoint=-1;
    bool running{},winded{};
    GalleryPack pack;
};
struct GalleryMotion {
    bool enabled{};
    int keys{},endurance{},recovery{};
    std::int64_t nextHazard{},restUntil{};
    GalleryBody eli;
    std::array<int,expeditionFood.size()> plannedFood{};
    std::array<int,6> plannedTools{};
    std::array<int,inmateCount> conditioning{};
    std::array<GalleryBody,inmateCount> crew;
};
struct DistrictClock {
    GalleryMotion motion;
    bool enabled{},offence{},reported{};
    int direction=4,previous=-1,renovatedDay=-1;
    std::int64_t strikeAt{},opponentAt{};
    std::array<int,guardCount> previousGuard{};
    std::array<int,3> edition{};
    std::array<std::vector<int>,3> changes;
    std::array<std::array<MapWalker,3>,actorCount> walkers;
};
struct FieldBook {
    DistrictClock clock;
    FindCondition carriedCondition,reserveCondition,haulCondition;
    bool enabled{},survey{},surveyDraft{},noticed{},payout{},ledgerOpen{},meeting{};
    int revision=1,heat{},deploymentHeat{},fund{},reserveWeight=1,visitDay=-1,totalValue{},kindBefore{},meetingSite=-1;
    std::int64_t lastCheck=-1;
    std::array<FieldMap,3> maps;
    std::array<std::array<int,2>,guardCount> stops{};
    std::array<int,cashFind-4> collectibles{},reserve{};
    std::array<int,findNames.size()> haul{};
    std::array<FieldMember,eliSlot+1> members;
    std::array<GiftStock,actorCount> gifts;
    std::array<std::array<unsigned,6>,actorCount> voiceUses{};
    std::vector<int> present;
    std::string report,said;
};
}
