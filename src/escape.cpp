#include "sim.hpp"
namespace wd {
const std::array<const char*,3> escapeNames{"Solitary bid","Group bid","Confrontation"};
int Game::escapeChance(int route) const {
    if(route<0 || route>2) return 0;
    const int fitness=(need(Need::Stamina)+need(Need::Focus)+health_)/6000;
    return std::array{2,3,1}[route]+fitness+(escapeDecision_==1 && escapeRoute_==route && route!=2 ? 1 : 0);
}
std::string Game::escapeBarrier() const {
    if(communal_ && prison_.place!=PublicPlace::Cell) return "Return to the cell first.";
    if(enterprise_ && (confined() || marketStage_!=MarketStage::Away || theft_.item>=0))
        return "Eli cannot make an attempt from this location.";
    if(encounters_.trainingEnd) return "Finish training or leave the station first.";
    if(classic_) return "Available in a new sentence.";
    if(phase_!=Phase::Playing) return "The sentence must be in progress.";
    if(escapeRoute_>=0) return "An attempt is already in progress.";
    if(task_.request.id || shift_.job!=Action::Count || pending_ || visit_.stage!=Stage::Idle) return "Finish the current activity and medical visit first.";
    if(tick_<nextEscape_) return "The next attempt is available at "+timestamp(nextEscape_,minuteSteps())+".";
    return {};
}
void Game::attemptEscape(int route) {
    if(route<0 || route>2 || !escapeBarrier().empty() || (plan_.enabled && !planBarrier(route).empty())) return;
    input_.push_back({tick_,Action::Count,4,route});
    escapeRoute_=route; escapeDecision_=-1; escapeStarted_=tick_;
    log(Kind::EscapeBid,{},route);
    subtitle_={"","Eli",route==2 ? "If this turns violent, somebody might never come back." :
        "I keep thinking about the other side of this place.",tick_+190};
}
void Game::decideEscape(int choice) {
    if(phase_!=Phase::Playing || escapeRoute_<0 || escapeDecision_>=0 || choice<0 || choice>2) return;
    input_.push_back({tick_,Action::Count,6,choice});
    log(Kind::EscapeDecision,{},escapeRoute_*3+choice);
    if(choice==2) {
        log(Kind::Withdrew); nextEscape_=tick_+1440*minuteSteps();
        escapeRoute_=-1;
        subtitle_={"","Eli","I came back. I need a minute.",tick_+160};
        return;
    }
    escapeDecision_=choice;
    if(choice==1) relief(escapeRoute_==1 ? Need::Companionship : Need::Stamina,escapeRoute_==1 ? 600 : -700);
}
void Game::resolveEscape() {
    if(escapeRoute_<0 || escapeDecision_<0 || tick_-escapeStarted_<12*minuteSteps()) return;
    const int route=escapeRoute_;
    const int chance=escapeChance(route);
    const bool success=int(random(100))<chance;
    const bool violent=route==2 && escapeDecision_==1;
    const unsigned risk=route==2 ? (violent ? 42 : 11) : route==1 ? (escapeDecision_ ? 7 : 4) : (escapeDecision_ ? 3 : 1);
    const bool lethalForce=(violent || !success) && random(100)<risk;
    if(lethalForce) {
        log(Kind::PoliceForce);
        if(violent && random(100)<7) log(Kind::OfficerDied);
        if(!success && random(100)<(route==2 ? 51u : 30u)) {
            health_=0; log(Kind::EscapeDeath); finish(Phase::Dead); return;
        }
    }
    if(success) {finish(Phase::Escaped);return;}
    std::string outcome;
    if(deathSentence_) {
        log(Kind::EscapeReturned,{},route);
        outcome="The attempt failed. The execution date still stands.";
    } else {
        const int more=std::array{2,3,7}[route]+static_cast<int>(random(4));
        days_+=more;
        log(Kind::Extension,{},more);
        outcome="The attempt ended in custody. The sentence was extended by "+std::to_string(more)+" days.";
    }
    nextEscape_=tick_+1440*minuteSteps(); escapeRoute_=-1; escapeDecision_=-1;
    relief(Need::Stamina,-1700);
    subtitle_={"","Duty desk",outcome,tick_+240};
}
}
