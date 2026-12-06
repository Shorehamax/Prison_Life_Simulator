#include "sim.hpp"
#include <algorithm>

namespace wd {
namespace {
using T=ActivityType;
constexpr std::array showerNames{"Water-only rinse","Shower with soap","Shower with body wash","Shower with shampoo"};
constexpr int servingModes=64;
}

std::string activityName(ActivityOrder order) {
    switch(order.type) {
        case T::Routine: return info(Action(order.value)).label;
        case T::Wear: return std::string("Put on ")+garments.at(order.value).name;
        case T::Shower: return showerNames.at(order.value);
        case T::CleanSpill: return "Clean the floor";
        case T::PackedMeal: return foods.at(order.value).name;
        case T::CounterMeal: return foods.at(order.value%servingModes).name;
    }
    return "Activity";
}

bool Game::activityMustWait() const {
    return encounters_.trainingEnd || task_.request.id || pending_ || workCall().job>=0 || prison_.plate>=0 || visit_.stage!=Stage::Idle ||
        std::ranges::any_of(actionQueue_,[&](const auto& entry){return entry.place==prison_.place;});
}

std::string Game::activityBarrier(ActivityOrder order,bool planning) const {
    if(!operations_ || phase_!=Phase::Playing || escapeRoute_>=0 || shift_.job!=Action::Count ||
        marketStage_!=MarketStage::Away || theft_.item>=0 || exitSceneProgress()<1.f || confined())
        return "Eli cannot arrange an activity here.";
    if(order.value<0 || order.value>=256) return "That activity is unavailable.";
    const bool inCell=prison_.place==PublicPlace::Cell;
    switch(order.type) {
        case T::Routine: {
            const auto action=Action(order.value);
            if(!inCell || action>=Action::Count || action==Action::Medical || isJob(action) || isSwitchAction(action))
                return "That activity cannot be queued here.";
            return unavailable(action);
        }
        case T::Wear: return homeBarrier(HomeAction::Wear,order.value,planning);
        case T::Shower: return homeBarrier(HomeAction::TakeShower,order.value,planning);
        case T::CleanSpill: return order.value==0 ? homeBarrier(HomeAction::CleanSpill,0,planning) : "That activity is unavailable.";
        case T::PackedMeal: return foodBarrier(order.value,3,planning);
        case T::CounterMeal:
            if(order.value/servingModes>1) return "Choose a meal from the serving counter.";
            return foodBarrier(order.value%servingModes,order.value/servingModes,planning);
    }
    return "That activity is unavailable.";
}

std::string Game::submitActivity(ActivityOrder order,bool paused) {
    if(paused || activityMustWait()) return enqueueActivity(order);
    if(auto reason=activityBarrier(order,false);!reason.empty()) return reason;
    runActivity(order,true);
    return {};
}

std::string Game::enqueueActivity(ActivityOrder order) {
    if(auto reason=activityBarrier(order,true);!reason.empty()) return reason;
    input_.push_back({tick_,Action::Count,24,order.code()});
    actionQueue_.push_back({order,++lastQueueId_,prison_.place,prison_.placeVisit,prison_.mealService,calendarDay()});
    log(Kind::ActionQueued,{},order.code());
    return {};
}

bool Game::removeQueuedActivity(unsigned id) {
    if(phase_!=Phase::Playing) return false;
    const auto entry=std::ranges::find(actionQueue_,id,&QueuedActivity::id);
    if(entry==actionQueue_.end()) return false;
    input_.push_back({tick_,Action::Count,25,int(id)});
    log(Kind::QueueRemoved,{},entry->order.code());
    actionQueue_.erase(entry);
    return true;
}

void Game::runActivity(ActivityOrder order,bool record) {
    switch(order.type) {
        case T::Routine: request(Action(order.value),record);break;
        case T::Wear: homeAction(HomeAction::Wear,order.value,record);break;
        case T::Shower: homeAction(HomeAction::TakeShower,order.value,record);break;
        case T::CleanSpill: homeAction(HomeAction::CleanSpill,0,record);break;
        case T::PackedMeal: choosePublicFood(order.value,3,record);break;
        case T::CounterMeal: choosePublicFood(order.value%servingModes,order.value/servingModes,record);break;
    }
}

void Game::updateActionQueue() {
    const auto skip=[&](ActivityOrder order,std::string reason) {
        log(Kind::QueueSkipped,{},order.code());
        events_.back().note=std::move(reason);
        subtitle_={"","Eli",eventText(events_.back()),tick_+160};
    };
    std::erase_if(actionQueue_,[&](const auto& entry) {
        if(entry.place==PublicPlace::Cell) return false;
        const bool serviceEnded=entry.place==PublicPlace::Dining &&
            (entry.service!=prison_.mealService || entry.day!=calendarDay());
        if(!serviceEnded && entry.place==prison_.place && entry.visit==prison_.placeVisit && facilityOpen(entry.place))
            return false;
        skip(entry.order,"That service is no longer open to Eli.");
        return true;
    });
    if(encounters_.trainingEnd || task_.request.id || pending_ || workCall().job>=0 || prison_.plate>=0 || visit_.stage!=Stage::Idle || confined() ||
        escapeRoute_>=0 || shift_.job!=Action::Count || marketStage_!=MarketStage::Away || theft_.item>=0 ||
        exitSceneProgress()<1.f)
        return;
    const auto entry=std::ranges::find(actionQueue_,prison_.place,&QueuedActivity::place);
    if(entry==actionQueue_.end()) return;
    const auto order=entry->order;
    actionQueue_.erase(entry);
    if(auto reason=activityBarrier(order,false);!reason.empty()) skip(order,std::move(reason));
    else runActivity(order,false);
}
}
