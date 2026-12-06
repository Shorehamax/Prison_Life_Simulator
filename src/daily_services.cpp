#include "sim.hpp"
#include <algorithm>

namespace wd {
void Game::enableRefinedServices() {
    if(!operations_ || phase_!=Phase::Playing || service_.refined) return;
    input_.push_back({tick_,Action::Count,26,0});
    service_.refined=true;
    const auto extend=[](NoticeDay& plan) {
        for(auto& meal:plan.meals) if(meal) meal.close+=18;
    };
    extend(prison_.plan);
    if(service_.today.day==calendarDay()) service_.today.plan.meals=prison_.plan.meals;
    if(service_.next.day==calendarDay()+1) extend(service_.next.plan);
    if(prison_.plate>=0) service_.tray.served=true;
    if(prison_.mealService>=0) {
        const auto& menu=prison_.mealMenu;
        service_.additionalDishes={-1,13+(menu[2]-13+2)%7,20+(std::max(0,menu[3]-20)+2)%6};
    }
}

int Game::sleepQuality() const {
    if(!refinedServices()) return 100;
    const int hour=int((480+tick_/minuteSteps())/60%24);
    return 100-(lamp_ ? 17 : 0)-(roomSettings_[3] ? 28 : 0)-(radio_ ? 12 : 0)-(hour>=7 && hour<19 ? 7 : 0);
}

std::string_view Game::radioReaction() const {
    return service_.radioWear<1350 ? "The station sounds fresh." : service_.radioWear<2800 ?
        "Eli has heard most of this programme." : "The repeats are wearing on Eli. A break would help.";
}

void Game::updateRoomComfort(bool resting) {
    if(!radio_) {
        service_.radioWear=std::max(0,service_.radioWear-29);
        return;
    }
    if(publicPlace()!=PublicPlace::Cell || shift_.job!=Action::Count || shopping() || confined()) return;
    relief(Need::Quiet,resting ? -19 : -8);
    if(resting) return;
    const int before=service_.radioWear;
    service_.radioWear=std::min(4000,before+55);
    relief(Need::Novelty,std::max(-5,(3200-service_.radioWear)/235));
    if(before<2800 && service_.radioWear>=2800 && subtitle_.expires<=tick_) {
        constexpr std::array lines{
            "That tune again. I could do with some quiet.",
            "I know the next line by heart now. The radio can have a rest.",
            "I used to wait for that programme. Now I can hear the repeats coming."
        };
        subtitle_={"","Eli",lines[(seed_+calendarDay())%lines.size()],tick_+170};
    }
}

void Game::recordWorkDiscipline(Action job,int officer,bool refusal) {
    const auto now=calendarDay();
    if(now-service_.lastWorkOffence>=7) service_.workOffences=0;
    service_.lastWorkOffence=now;
    ++service_.workOffences;
    service_.formsRestrictedUntil=std::max(service_.formsRestrictedUntil,now+(service_.workOffences>=3 ? 4 : 2));
    if(officer>=inmateCount) setContactRegard(officer,refusal ? -13 : -8);
    if(refusal || shift_.stage!=ShiftStage::Working) settleServiceWork(job,false);
    const int fine=service_.workOffences>=3 ? std::min(credits_,std::min(10,2*service_.workOffences)) : 0;
    credits_-=fine;prison_.wallet+=fine;
    log(Kind::WorkDiscipline,{job,0},(fine+1)*(refusal ? -1 : 1));
    subtitle_={"","Duty desk",fine ? "The missed work has been recorded. A fine and an application restriction are on your file." :
        "The missed work has been recorded. The duty desk will take only one application from you for now.",tick_+250};
}

void Game::refuseWorkCall() {
    if(!refinedServices() || phase_!=Phase::Playing || service_.workCall.job<0) return;
    input_.push_back({tick_,Action::Count,29,0});
    const auto call=service_.workCall;
    service_.workCall={};
    log(Kind::ShiftMissed,{jobAt(call.job),0});
    recordWorkDiscipline(jobAt(call.job),call.officer,true);
}

void Game::updateWorkCall() {
    const auto call=service_.workCall;
    if(call.job<0) return;
    if(sharedServicesSuspended()) {service_.workCall={};return;}
    if(tick_<call.due) return;
    service_.workCall={};
    beginBookedService(call.job,service_.today.plan.work[call.job].end);
    if(shift_.job==jobAt(call.job)) service_.shiftEscort=call.officer>=0 ? call.officer : inmateCount;
}

namespace {
constexpr int tableCount=6;
constexpr Tick walkWithTray=95;
}

float Game::mealLineProgress(float alpha) const {
    return saturate((float(tick_-service_.tray.lineSince)+alpha)/100.f);
}

bool Game::awaitingDiningTray() const {
    return refinedServices() && publicPlace()==PublicPlace::Dining && prison_.mealReady && !service_.tray.served;
}

bool Game::needsDiningTable() const {
    return refinedServices() && publicPlace()==PublicPlace::Dining && service_.tray.served &&
        !service_.tray.finished && service_.tray.collected>0 && service_.tray.table<0;
}

bool Game::diningTableFree(int table) const {
    if(table<0 || table>=tableCount) return false;
    // Residents take four places per table. Leave the last two at the quieter end open.
    int occupied=0;
    for(int actor=0;actor<inmateCount;++actor) {
        const auto activity=actorMovement(actor).activity;
        if(activity==ActorRoutine::ToTable || activity==ActorRoutine::AtTable) ++occupied;
    }
    return occupied<(table+1)*4 || table>=tableCount-2;
}

std::vector<int> Game::canteenDishes(int category,bool extras,bool displayStock) const {
    std::vector<int> out;
    if(category<0 || category>3 || prison_.mealService<0) return out;
    const auto add=[&](int id) {
        if(id<0 || prison_.foodStock[id]<=0 || std::ranges::find(out,id)!=out.end()) return;
        if(displayStock || (extras ? (credits_>=foods[id].price && prison_.pantry[id]<99) :
            (category<3 && prison_.portions[category]>0 && !(prison_.freeClaimed&(1<<category)))))
            out.push_back(id);
    };
    if(category==0) {add(prison_.mealMenu[0]);add(prison_.mealMenu[1]);}
    else add(prison_.mealMenu[category+1]);
    if(category<3) add(service_.additionalDishes[category]);
    return out;
}

std::string Game::trayBarrier(const std::array<int,3>& dishes) const {
    if(!awaitingDiningTray() || !facilityOpen(PublicPlace::Dining) || workCall().job>=0)
        return "The serving counter is unavailable.";
    if(rationDay_==calendarDay() && (rationLimit_==0 || (rationLimit_==1 && prison_.mealService!=1)))
        return "Free food is restricted today.";
    if(std::ranges::all_of(dishes,[](int dish){return dish==-1;})) return "Choose at least one dish.";
    for(int category=0;category<3;++category) {
        if(dishes[category]==-1) continue;
        const auto items=canteenDishes(category,false);
        if(std::ranges::find(items,dishes[category])==items.end()) return "That dish has run out. Choose another or leave it off the tray.";
    }
    return {};
}

void Game::collectTray(std::array<int,3> dishes) {
    if(!trayBarrier(dishes).empty()) return;
    const int code=(dishes[0]+1)+64*(dishes[1]+1)+4096*(dishes[2]+1);
    input_.push_back({tick_,Action::Count,27,code});
    for(int category=0;category<3;++category) if(dishes[category]>=0) {
        --prison_.foodStock[dishes[category]];--prison_.portions[category];
        prison_.freeClaimed|=1<<category;
    }
    auto& tray=service_.tray;
    tray.dishes=dishes;tray.served=true;tray.collected=tick_;
    prison_.mealReady=false;
    log(Kind::TrayCollected);
    subtitle_={"","Duty desk","Take your tray to any table with a free seat.",tick_+230};
}

void Game::chooseDiningTable(int table) {
    if(!needsDiningTable() || !diningTableFree(table) || workCall().job>=0) return;
    input_.push_back({tick_,Action::Count,28,table});
    auto& tray=service_.tray;
    const auto first=std::ranges::find_if(tray.dishes,[](int id){return id>=0;});
    tray.table=table;
    tray.seatedAt=tick_+walkWithTray;
    prison_.plate=*first;prison_.plateBites=0;prison_.plateSince=tick_;
    const auto dishes=std::ranges::count_if(tray.dishes,[](int id){return id>=0;});
    prison_.plateEnd=tray.seatedAt+(16+dishes*4)*minuteSteps();
    log(Kind::TableChosen,{},table);
}

void Game::cancelDiningAction() {
    if(prison_.plate>=0) log(Kind::DiningStopped,{},prison_.plate);
    else if(prison_.queued || prison_.mealReady) log(Kind::QueueLeft);
    prison_.plate=-1;
    prison_.plateEnd=tick_;
    prison_.queued=false;prison_.mealReady=false;prison_.queueAhead=-1;
    const bool finished=service_.tray.finished, served=service_.tray.served;
    service_.tray={};
    service_.tray.finished=finished;
    service_.tray.served=served;
}

void Game::updateDiningTray() {
    auto& tray=service_.tray;
    if(publicPlace()!=PublicPlace::Dining) {
        if(tray.lineSince || tray.collected) tray={};
        return;
    }
    if(prison_.queued && prison_.queueAhead<=0 && tick_>=prison_.readyAt) {
        prison_.queued=false;prison_.mealReady=true;
        tray.ready=tick_;
    }
    if(needsDiningTable() && tick_-tray.collected>=14*minuteSteps()) {
        cancelDiningAction();
        return;
    }
    if(prison_.plate<0 || tray.table<0) return;
    const auto biteAt=tray.seatedAt+((prison_.plateEnd-tray.seatedAt)*(prison_.plateBites+1))/bitesPerMeal;
    if(tick_<biteAt) return;
    for(int id:tray.dishes) if(id>=0) consumePackedBite(id,prison_.plateBites==0);
    if(++prison_.plateBites>=bitesPerMeal) {
        tray.finished=true;
        prison_.plate=-1;
        subtitle_={"","Eli","I can check the counter for something to take back.",tick_+180};
    }
}
}
