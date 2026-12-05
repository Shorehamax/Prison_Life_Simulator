#include "sim.hpp"
#include <algorithm>

namespace wd {
namespace {
constexpr Tick doorApproach=92, doorReturn=82;
}

void Game::enableRegistrationRounds() {
    if(!operations_ || registrationRounds() || phase_!=Phase::Playing) return;
    input_.push_back({tick_,Action::Count,30,0});
    service_.roundsEnabled=true;
}

bool Game::registrationIsOpen() const {
    if(!operations_ || phase_!=Phase::Playing || !applicationsPosted() ||
        tick_<service_.next.opensAt || tick_>=registrationCloses() || sharedServicesSuspended()) return false;
    return std::ranges::any_of(service_.next.crews,[](const auto& crew){return crew.seats>0;});
}

bool Game::officerOnRegistrationRound(int actor) const {
    const auto& round=registrationRound();
    return actor>=inmateCount && actor<actorCount && round.officer==actor && round.day==calendarDay() &&
        (round.stage!=RegistrationStage::Idle || (round.nextCell>=0 && registrationIsOpen()));
}

bool Game::eligibleForRegistrationVisit() const {
    return publicPlace()==PublicPlace::Cell && !confined() && !shopping() && marketStage_==MarketStage::Away &&
        shift_.job==Action::Count && exitSceneProgress()>=1.f && escapeRoute_<0 &&
        visit_.stage==Stage::Idle && workCall().job<0 && !sharedServicesSuspended();
}

void Game::startRegistrationRound() {
    auto& round=service_.registration;
    round={};
    round.day=calendarDay();
    const unsigned rotation=seed_*17u+unsigned(round.day)*43u;
    round.eliCell=2+int((rotation/3)%9);
    round.rotation=int(rotation%inmateCount);
    const auto first=std::ranges::find_if(service_.next.crews,[](const auto& crew){return crew.seats>0 && crew.officer>=0;});
    if(first!=service_.next.crews.end()) round.officer=first->officer;
    else for(int id=inmateCount;id<actorCount;++id) if(communityState_.contacts[id].onRoster) {
        round.officer=id;break;
    }
    if(round.officer<0) {
        round.finished=true;
        return;
    }
    round.nextCell=tick_+(1+rotation%4)*minuteSteps();
}

Tick Game::registrationBoundary() const {
    if(!registrationRounds() || phase_!=Phase::Playing) return -1;
    const auto& round=registrationRound();
    if(!applicationsPosted() && tick_<registrationOpens()) return registrationOpens();
    if(!registrationIsOpen()) return round.stage==RegistrationStage::Leaving ? round.stageEnd : -1;
    if(round.day!=calendarDay() || (round.eliDue && round.stage==RegistrationStage::Idle && eligibleForRegistrationVisit()))
        return tick_+1;
    if(round.stage!=RegistrationStage::Idle) return round.stageEnd;
    return round.nextCell;
}

void Game::finishRegistrationVisit(bool filed) {
    auto& round=service_.registration;
    if(phase_!=Phase::Playing || round.stage!=RegistrationStage::Waiting) return;
    input_.push_back({tick_,Action::Count,31,int(filed)});
    log(filed ? Kind::RegistrationCollected : Kind::RegistrationPassed,{},round.officer);
    round.finished=true;
    round.stage=RegistrationStage::Leaving;
    round.stageSince=tick_;
    round.stageEnd=tick_+doorReturn;
    subtitle_={"",personName(round.officer),filed ?
        "I'll take that to the duty desk. Check the posted decisions later." : "All right. I'll move on to the next cell.",tick_+175};
}

void Game::updateRegistrationRound() {
    auto& round=service_.registration;
    if(round.stage==RegistrationStage::Leaving && tick_>=round.stageEnd) round.stage=RegistrationStage::Idle;
    if(!registrationIsOpen()) {
        if(round.stage==RegistrationStage::Approaching || round.stage==RegistrationStage::Waiting)
            round.stage=RegistrationStage::Idle;
        return;
    }
    if(round.day!=calendarDay()) startRegistrationRound();
    if(round.officer<0) return;

    if(round.stage==RegistrationStage::Approaching || round.stage==RegistrationStage::Waiting) {
        if(!eligibleForRegistrationVisit()) {
            round.stage=RegistrationStage::Idle;
            round.eliDue=true;
        } else if(tick_>=round.stageEnd) {
            if(round.stage==RegistrationStage::Waiting) {
                round.stage=RegistrationStage::Leaving;
                round.stageSince=tick_;round.stageEnd=tick_+doorReturn;
                round.finished=true;
                log(Kind::RegistrationPassed,{},round.officer);
            } else {
                round.stage=RegistrationStage::Waiting;
                round.stageSince=tick_;
                round.stageEnd=std::min(tick_+4*minuteSteps(),registrationCloses());
                log(Kind::RegistrationVisit,{},round.officer);
                constexpr std::array greetings{
                    "Morning, Mercer. Here is tomorrow's work form. I'll wait while you fill it in.",
                    "Tomorrow's work is up on the duty sheet. Mark what you want to apply for and hand it back.",
                    "Work registration. Look through the shifts you want. I'll take the form when you're done.",
                    "I'm collecting tomorrow's applications. Read the duties first, then mark the jobs you want."
                };
                subtitle_={"",personName(round.officer),greetings[(seed_+round.day)%greetings.size()],tick_+235};
            }
        }
        return;
    }
    if(round.stage==RegistrationStage::Leaving) return;
    if(round.nextCell>=0 && tick_>=round.nextCell) {
        const int stop=round.cell++;
        if(stop==round.eliCell) round.eliDue=true;
        else {
            const int actor=(round.rotation+stop-int(stop>round.eliCell))%inmateCount;
            if(communityState_.contacts[actor].onRoster && prison_.people[actor].alive()) round.delivered.set(actor);
        }
        round.nextCell=round.cell>inmateCount ? -1 : tick_+(2+(seed_+round.day+stop)%3)*minuteSteps();
    }
    if(round.eliDue && !round.finished && eligibleForRegistrationVisit() && tick_+doorApproach<registrationCloses()) {
        round.eliDue=false;
        round.stage=RegistrationStage::Approaching;
        round.stageSince=tick_;round.stageEnd=tick_+doorApproach;
    }
}
}
