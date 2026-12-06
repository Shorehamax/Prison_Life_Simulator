#include "sim.hpp"
#include <bit>
#include <sstream>

namespace wd {
using A=Action;
using U=CellUpgrade;

const std::array<UpgradeInfo,int(U::Count)> cellUpgrades{{
    {"Mattress topper","Nap and put feet up. Improves bedding comfort after rest.","install_mattress",4},
    {"Training mat","Mat workouts and balance drills. Workouts use stamina and water.","install_training",5},
    {"Writing station","Copy poetry and draft stories. Easier on Eli's eyes at the desk.","install_desk",6},
    {"Warm shower","Shower or soak feet. A hot wash helps skin and warmth.","install_shower",8},
    {"Wall telephone","Call home to ease loneliness and homesickness.","install_phone",7},
    {"Wall hooks","Keep clothes and belongings off the floor.","fitting",2},
    {"Padded stool","Ease stiffness between desk activities.","fitting",4},
    {"Serving tray","Helps Eli keep a regular routine.","fitting",5},
    {"Woven rug","Adds warmth near the bed.","fitting",6},
    {"Potted plant","Tend it and bring some of the outdoors in.","fitting",8},
    {"Magazine rack","Browse changing articles on the desk.","fitting",10},
    {"Chess set","Solve positions to train focus and confidence.","fitting",13},
    {"Record player","Choose a record for novelty and expression.","fitting",17},
    {"Cassette deck","Listen for quiet and relief from distress.","fitting",21},
    {"Coffee station","Make a warming drink that helps focus.","fitting",25},
    {"Reading shelves","Sustain learning between activities.","fitting",29},
    {"Model bench","Build models to improve purpose and hand skills.","fitting",35},
    {"Air purifier","Improves room air without a cold draft.","fitting",45},
    {"Reading chair","Improves bedding comfort and gives the room a place to rest.","fitting",56},
    {"Television","Watch programmes for novelty and company.","fitting",78},
    {"Acoustic wall panels","Reduce sustained noise in the cell.","fitting",102}
}};
namespace {
constexpr int minutes[]{90,360,720,1500};
constexpr int milestones[]{3,7,12,20};
std::string timeLeft(Tick minutes) {
    return minutes>=60 ? std::to_string(minutes/60)+"h "+std::to_string(minutes%60)+"m" : std::to_string(minutes)+"m";
}
int naturalTier(A a,bool modern) {
    if(modern && (a==A::Brush || a==A::Hands)) return 0;
    if(a==A::StoryDraft) return 2;
    if(activityProperty(a)>=0 || activityUpgrade(a)!=U::None) return 0;
    return activityLevel(a);
}
}
int activityProperty(A a) {
    constexpr std::array activities{A::Photo,A::Draw,A::Puzzle,A::Study,A::Music,A::Mend,A::Comb,A::Count,A::Tea,A::SkinCare,A::Fruit,A::Oats};
    if(a==A::Count) return -1;
    const auto it=std::find(activities.begin(),activities.end(),a);
    return it==activities.end() ? -1 : int(it-activities.begin());
}
U activityUpgrade(A a) {
    switch(a) {
        case A::Nap: case A::RestLegs: return U::Mattress;
        case A::Exercise: case A::Balance: return U::Training;
        case A::CopyPoem: case A::StoryDraft: return U::Desk;
        case A::Shower: case A::FootSoak: return U::Shower;
        case A::CallHome: return U::Phone;
        case A::Records: return U::Records; case A::Chess: return U::Chess;
        case A::Plant: return U::Plant; case A::Television: return U::Television;
        case A::Coffee: return U::Coffee; case A::Craft: return U::Craft;
        case A::Magazines: return U::Magazines; case A::Tape: return U::Tape;
        default: return U::None;
    }
}


const std::array<SupplyInfo,int(Supply::Count)> supplies{{
    {"Soap portions",1,6,4}, {"Toothpaste uses",2,3,2}, {"Sheets of paper",2,4,3},
    {"Lengths of floss",1,2,1}, {"Pairs of socks",2,2,1}, {"Laundry detergent",2,2,1},
    {"Clean cloths",1,3,2}, {"Shoe polish uses",2,2,1}, {"Lengths of thread",2,2,1}
}};
int propertyLevel(int i) {
    return std::array{0,1,2,2,3,3,0,2,1,1,0,3}.at(i);
}
int roomSwitchLevel(int i) {
    return std::array{0,1,0,0,0,2,1,2}.at(i);
}
std::string_view progressName(int level) {
    constexpr std::array stages{"Admission","Settled routine","Extended activities","Trusted assignments","Full catalogue"};
    return stages.at(level);
}
int Game::packLimit() const {
    return progressive_ ? std::min(4,2+std::max(initialLevel_,progressLevel_)) : 4;
}
bool Game::canPack(int item) const {
    return !progressive_ || propertyLevel(item)<=std::max(initialLevel_,progressLevel_);
}
bool Game::canBuyProperty(int item) const {
    return !progressive_ || renovations_ || propertyLevel(item)<=progressLevel_;
}
bool Game::catalogueShows(A a) const {
    if(a==A::WasteCollection && !operations_) return false;
    if(a>=A::Archive && !enterprise_) return false;
    if(communal_ && (a==A::Meal || a==A::Soup || isJob(a))) return false;
    if(enterprise_ && confined() && !unavailable(a).empty()) return false;
    if(a==A::Medical || (a>=A::WindowOpen && a<=A::LampOff)) return false;
    if(!expanded_) return a<=A::Print;
    if(isSwitchAction(a)) return false;
    if(!progressive_) return true;
    if(!renovations_) return activityLevel(a)<=progressLevel_;
    const auto tier=naturalTier(a,dailyFormLimits_);
    if(tier>progressLevel_) return false;
    const int item=activityProperty(a);
    const auto upgrade=activityUpgrade(a);
    return progressLevel_>0 || ((item<0 || stock(item)>0) && (upgrade==U::None || installed(upgrade)));
}
std::string Game::activityAccess(A a) const {
    if(a>=A::Archive && !enterprise_) return "Start a new sentence for this activity.";
    if(a==A::WasteCollection) return operations_ ? "" : "Start a new sentence for waste collection.";
    if(jobIndex(a)>=int(jobs.size()) && !licensed(a)) {
        const auto& permit=licences[jobIndex(a)-jobs.size()];
        return permit.item>=0 && !tradeStock_[permit.item] ? std::string("Needs ")+tradeItems[permit.item].name :
            "Buy the permit at the canteen.";
    }
    if(!progressive_) return {};
    if(!renovations_) {
        const int tier=activityLevel(a);
        if(tier>progressLevel_) return "Unlock "+std::string(progressName(tier))+" to use this activity.";
        return {};
    }
    const int tier=naturalTier(a,dailyFormLimits_);
    if(tier>progressLevel_) return "Opens in "+timeLeft(minutes[tier-1]-tick_/minuteSteps())+".";
    const int item=activityProperty(a);
    if(item>=0 && !stock(item)) return std::string(properties[item].name)+" needed from Property.";
    const auto upgrade=activityUpgrade(a);
    if(upgrade!=U::None && !installed(upgrade)) return std::string(cellUpgrades[int(upgrade)].name)+" needed from Cell upgrades.";
    return {};
}
std::string Game::upgradeBarrier(int index) const {
    if(!renovations_ || index<0 || index>=int(U::Count) || phase_!=Phase::Playing) return "Upgrades are available during a new sentence.";
    if(index>=5 && !enterprise_) return "Start a new sentence for the extended upgrades.";
    if(enterprise_ && !tradeBarrier().empty()) return tradeBarrier();
    if(installed(U(index))) return "Already installed.";
    if(storageEnabled() && hasFittingOrder(index)) return "Installation is already booked.";
    if(escapeRoute_>=0 || shift_.job!=A::Count || visit_.stage!=Stage::Idle || task_.request.id || pending_) return "Wait until Eli is free in the cell.";
    if(credits_<cellUpgrades[index].price) return "Complete a paid shift to earn more credits.";
    return {};
}
void Game::installUpgrade(int index) {
    if(!upgradeBarrier(index).empty()) return;
    input_.push_back({tick_,A::Count,8,index});
    credits_-=cellUpgrades[index].price;
    if(communal_) prison_.wallet+=cellUpgrades[index].price;
    if(storageEnabled()) {
        storage_.fittingOrders.set(index);
        subtitle_={"","Duty desk","The fitting has been ordered. An installation crew will bring it to your cell.",tick_+230};
        return;
    }
    upgrades_.set(index);
    log(Kind::CellImproved,{},index);
    if(index>=5) enterpriseSpeech("fitting"); else careReaction(cellUpgrades[index].voice);
}
void Game::advanceProgression() {
    if(!progressive_ || progressLevel_>=4) return;
    while(progressLevel_<4 && (tick_/minuteSteps()>=minutes[progressLevel_] ||
        (!renovations_ && variety_>=milestones[progressLevel_]))) {
        ++progressLevel_;
        log(Kind::TierUnlocked,{},progressLevel_);
        constexpr std::array cue{"tier_one","tier_two","tier_three","tier_four"};
        if(renovations_ && task_.request.action!=A::Sleep && task_.request.action!=A::Nap && subtitle_.expires<=tick_)
            careReaction(cue[progressLevel_-1]);
    }
}
void Game::markPractice(A a) {
    if(!progressive_ || a==A::Count || a==A::Medical || isSwitchAction(a)) return;
    if(!completedActivities_.test(int(a))) {
        completedActivities_.set(int(a));
        ++variety_;
    }
    advanceProgression();
}
std::string Game::progressHint() const {
    if(progressLevel_>=4) return renovations_ ? "All timed activities have opened. Check Property and Cell upgrades for equipment." :
        "All activities and property are listed.";
    const auto remain=std::max<Tick>(0,minutes[progressLevel_]-tick_/minuteSteps());
    const std::string name(progressName(progressLevel_+1));
    if(renovations_) return name+" opens in "+timeLeft(remain)+". Paid activities open when Eli gets their equipment.";
    const int activitiesLeft=std::max(0,milestones[progressLevel_]-variety_);
    return std::to_string(activitiesLeft)+" more different activities or "+std::to_string(remain/60)+"h "+
        std::to_string(remain%60)+"m served to unlock "+name+".";
}
void Game::buySupply(int s) {
    if(!progressive_ || !tradeBarrier().empty() || phase_!=Phase::Playing || shift_.job!=A::Count || escapeRoute_>=0 ||
       s<0 || s>=int(supplies.size()) || !vendorAvailable(1,s) || credits_<supplies[s].price) return;
    input_.push_back({tick_,A::Count,7,s});
    credits_-=supplies[s].price;
    supplies_[s]+=2;
    if(communal_) {--prison_.materials[s];prison_.wallet+=supplies[s].price;}
    log(Kind::SupplyBought,{},s);
}
void Game::useStationSupply(Request request) {
    const auto supply=activitySupply(request.action);
    if(supply==Supply::None || (operations_ && request.action==A::Shower && (prison_.place==PublicPlace::Showers || service_.explicitShower))) return;
    const auto step=std::max<Tick>(1,task_.duration/4);
    if(task_.elapsed==step && supplies_[int(supply)]>0) {
        --supplies_[int(supply)];
        log(Kind::SupplyUsed,request,int(supply));
    }
}
void Game::writeProgress(std::ostream& out) const {
    out<<"\nAccess and supplies\n";
    out<<"Current access: "<<progressName(progressLevel_)<<". ";
    out<<variety_<<" different activities completed.\n";
    if(progressLevel_<4 && phase_==Phase::Playing) out<<progressHint()<<"\n";
    if(renovations_) {
        out<<"Cell fittings installed";
        for(int i=0;i<int(U::Count);++i) if(installed(U(i))) out<<" / "<<cellUpgrades[i].name;
        if(upgrades_.none()) out<<" / Original fittings";
        out<<". Available wages: "<<credits_<<" credits.\n";
    }
    std::array<int,int(Supply::Count)> used{};
    for(const auto& event:events_) if(event.kind==Kind::SupplyUsed) ++used[event.detail];
    for(unsigned i=0;i<used.size();++i) if(used[i])
        out<<supplies[i].name<<" used: "<<used[i]<<". Remaining: "<<supplies_[i]<<".\n";
}
}
