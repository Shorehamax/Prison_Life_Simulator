#pragma once
#include "prison.hpp"
#include <array>
#include <cstdint>
#include <string_view>

namespace wd {
constexpr int guardCount=8, actorCount=inmateCount+guardCount;
enum class Goods { Apple, Bread, Yogurt, Tea, Puzzle, Balm, Sketchbook, Primer, Comb, Paper, Thread, Oats, WorkshopToken, ShiftVoucher, SewingKit, Harmonica, Count };
inline constexpr std::array goodsNames{"Apple","Bread","Yogurt","Tea sachet","Puzzle book","Skin balm","Sketchbook","Study primer","Pocket comb","Writing paper","Thread","Rolled oats","Workshop token","Shift voucher","Sewing kit","Harmonica"};
inline constexpr std::array infoNames{"Residents","Wardens","Food stores","Recent arrivals","Recent departures"};
inline constexpr std::array meetingNames{"A quiet chat","Exchange information","Trade something"};
enum class CommunityAction {
    Talk, AskInfo, Buy, Offer, Invite, Accept, Decline, Leave, Confront, Answer, DeclineQuestion, Sport, TakeFrom, AskInfoForItem, SellCell, SellFitting, Count
};
enum class DevAction { Credits, Food, Item, Supply, Upgrade, Need, Health, Mood, Distress, Kill, Release, Hire, Trust, Lockdown, Stock, Fund, ActorHealth, Token, Permit, ShiftSlots, Count };
struct Contact {
    int personality{}, courage{}, honesty{}, regard{}, generation{};
    int focus{}, energy{}, morale{}, credits{}, tenure{}, requests{};
    std::array<int,int(Goods::Count)> possessions{};
    bool onRoster{};
};
struct Invitation {
    int actor=-1, reason{}, motive{};
    std::int64_t expires{};
};
struct Question {
    int actor=-1, topic{};
    std::int64_t expires{};
};
struct CrossCheck {
    int actor=-1, generation{}, topic{}, guess{}, expected{};
    std::int64_t due{};
};
struct Rival {
    int actor=-1;
    std::int64_t finish{};
};
struct CommunityState {
    std::array<Contact,actorCount> contacts{};
    std::array<CrossCheck,4> checks{};
    std::array<Rival,2> rivals{};
    Invitation invitation{};
    Question question{};
    PublicPlace cornerOrigin{};
    int cornerGuest=-1, arrivals{}, releases{}, removals{}, staffChanges{}, lastArrival=-1, lastDeparture=-1;
    int nextFundingDay=3, grant=400, lastRosterRefresh=-1, lastDepartureKind{};
    std::int64_t lastExchange{}, cornerSince{}, cornerUntil{}, forewarnedUntil{};
    unsigned rng{};
};
}
