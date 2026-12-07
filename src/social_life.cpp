#include "sim.hpp"
#include <algorithm>

namespace wd {
namespace {
unsigned mixSeed(unsigned n) {
    n^=n>>16;n*=0x7feb352du;n^=n>>15;n*=0x846ca68bu;return n^(n>>16);
}
constexpr std::array topicKeys{"food","music","sport","work","weather","family","books","home"};
bool privateTopic(int topic) {return topic==5 || topic==7;}
}
std::string Game::socialWords(int actor,std::string key) {
    const auto& lines=writing_->communityWords.at(key);
    const int generation=communityState_.contacts[actor].generation;
    const auto counter=key+"@"+std::to_string(actor)+"/"+std::to_string(generation);
    const unsigned start=mixSeed(seed_+actor*73u+generation*101u+key.size()*13u);
    const auto used=sceneVoiceUses_[counter]++;
    if(field_.clock.motion.enabled) {
        const auto more=writing_->communityWords.find("extra_"+key);
        if(more!=writing_->communityWords.end()) {
            const auto index=(start+used)%(lines.size()+more->second.size());
            return index<lines.size() ? lines[index] : more->second[index-lines.size()];
        }
    }
    return lines[(start+used)%lines.size()];
}
void Game::tellContact(int actor,std::string words) {
    if(atlas_.outside || atlas_.room>=0) {mapFeed(FeedAction::Speak,actor);mapFeed(FeedAction::Speak,-1,actor);}
    contactLabel_=personName(actor);contactLine_=std::move(words);
    subtitle_={"",contactLabel_,contactLine_,tick_+std::max<Tick>(260,contactLine_.size()*2)};
}
void Game::endBid() {
    auto& s=socialLife_;
    if(s.caller>=0) {s.returnActor=s.caller;s.returnPlace=s.place;s.returnAt=tick_;}
    s.caller=-1;s.callerGeneration=-1;s.requested=-1;
    s.opening.clear();s.bid={};
}
bool Game::offerNearby() const {
    const auto& s=socialLife_;
    return s.enabled && s.caller>=0 && phase_==Phase::Playing && s.place==publicPlace() && !confined() &&
        encounters_.duel<0 && !plan_.live && !(theft_.item>=0) && exitSceneProgress()>=1 &&
        tick_-s.approached<30*minuteSteps() && communityState_.contacts[s.caller].generation==s.callerGeneration && contactPresent(s.caller);
}
bool Game::draftBid(int actor) {
    const auto& c=communityState_.contacts[actor];const bool officer=isWarden(actor);
    const int hunger=officer ? c.energy*100 : prison_.people[actor].hunger;
    const int mood=officer ? c.morale*100 : prison_.people[actor].mood;
    const int wallet=officer ? c.credits : prison_.people[actor].earnings;
    const unsigned roll=mixSeed(seed_+actor*331u+unsigned(tick_/minuteSteps())*53u);
    // Asked-for items are drawn exclusively from the caller's situation. Eli hasn't disclosed his locker.
    int request=-1,priority=-1;
    auto consider=[&](int id,int need) {
        const int stock=exchangeStock(actor,id,false);
        if(stock && id>=exchangeClothes && id<exchangeFinds) return;
        const int score=need-32*stock+int(mixSeed(roll+id)%14);
        if(score>priority) {priority=score;request=id;}
    };
    constexpr std::array snacks{Goods::Apple,Goods::Bread,Goods::Yogurt,Goods::Oats};
    const int thirst=officer ? c.energy*100 : prison_.people[actor].thirst;
    if(socialLife_.occasionalBids) {
        auto has=[&](Goods goods) {return exchangeStock(actor,int(goods),false)>0;};
        auto wants=[&](Goods goods,int urgency) {if(!has(goods)) consider(int(goods),urgency);};
        if(hunger<(officer ? 4100 : 4800) && std::ranges::none_of(snacks,has))
            for(auto snack:snacks) consider(int(snack),50+(4800-hunger)/70);
        if(thirst<(officer ? 5100 : 4900)) wants(Goods::Tea,44+(5100-thirst)/80);
        if(!officer && prison_.people[actor].health<8700)
            wants(Goods::Balm,65+(8700-prison_.people[actor].health)/70);
        if(has(Goods::Sketchbook)) wants(Goods::Paper,24+(c.personality==4 ? 13 : 0));
        if(mood<4800 && !has(Goods::Puzzle) && !has(Goods::Primer) && !has(Goods::Harmonica)) {
            consider(int(Goods::Puzzle),30+(4800-mood)/90);
            const int keepsake=exchangeFinds+int(roll%8);
            if(!exchangeStock(actor,keepsake,false)) consider(keepsake,31+(4800-mood)/90);
        }
        if(!officer && service_.residentHygiene[actor]<4700)
            consider(exchangeClothes+int(roll%3)*6+1,35+(4700-service_.residentHygiene[actor])/80);
    } else {
        for(Goods food:{Goods::Apple,Goods::Bread,Goods::Oats}) consider(int(food),18+(8000-hunger)/100);
        consider(int(Goods::Tea),16+(8000-thirst)/100);
        consider(int(Goods::Balm),officer ? 12 : 12+(9000-prison_.people[actor].health)/70);
        consider(int(Goods::Paper),22+(c.personality==5 ? 16 : 0));
        consider(int(Goods::Puzzle),18+(7500-mood)/100);
        consider(exchangeFinds+int(roll%8),17+(7600-mood)/95+(c.personality==4 ? 12 : 0));
        consider(exchangeClothes+int(roll%3)*6+1,22+(officer ? 0 : (7600-service_.residentHygiene[actor])/95));
    }
    if(request<0) return false;
    TradeBasket terms;
    terms.give[request]=1;
    // Quote a price for an unseen copy. The invitation promises that price if Eli has the item.
    const int budget=request<exchangeClothes ? exchangeValue(actor,request,true) :
        request<exchangeFinds ? garments[request-exchangeClothes].price : findValues[4+request-exchangeFinds];
    int spare=-1,best=-1;
    for(int id=0;id<exchangeGear;++id) {
        const int count=exchangeStock(actor,id,false);
        if(id==request || !count || (id<=int(Goods::Yogurt) && hunger<5000 && count<2)) continue;
        const int value=exchangeValue(actor,id,false);
        if(value>budget+2) continue;
        int score=std::min(4,count)*6-std::abs(value-budget)+int(mixSeed(roll+id*7)%8);
        if(score>best) {best=score;spare=id;}
    }
    if(spare>=0 && (wallet<budget || roll%3!=0)) {
        terms.want[spare]=1;
        terms.charge=std::min(wallet,std::max(0,budget-exchangeValue(actor,spare,false)));
    } else if(wallet>0) terms.charge=std::min(wallet,std::max(1,budget));
    else return false;
    auto& s=socialLife_;s.bid=terms;s.caller=actor;s.callerGeneration=c.generation;s.place=publicPlace();s.approached=tick_;s.requested=request;
    s.nextOffer=s.occasionalBids ? ((calendarDay()+1)*1440-480)*minuteSteps() :
        tick_+(62+roll%49)*minuteSteps();
    std::string reason=request<=int(Goods::Yogurt) || request==int(Goods::Oats) ? "bid_food" : request==int(Goods::Tea) ? "bid_tea" :
        request==int(Goods::Balm) ? "bid_balm" : request==int(Goods::Paper) ? "bid_paper" : request>=exchangeClothes && request<exchangeFinds ? "bid_clothes" : "bid_hobby";
    s.opening=socialWords(actor,reason)+" Do you have one to spare? ("+exchangeLabel(request)+")";
    s.opening+=" "+socialWords(actor,std::ranges::any_of(terms.want,[](int n){return n>0;}) ? "bid_barter" : "bid_cash");
    tellContact(actor,s.opening);return true;
}
void Game::socialMinute(int minute) {
    auto& s=socialLife_;
    if(s.caller>=0 && !offerNearby()) endBid();
    if(s.chatActor>=0 && (!contactPresent(s.chatActor) || s.memory[s.chatActor].generation!=communityState_.contacts[s.chatActor].generation)) {
        s.chatActor=-1;s.stage=ChatStage::Closed;s.topic=-1;
    }
    const int interval=s.occasionalBids ? 23 : 13;
    if(s.caller>=0 || tick_<s.nextOffer || minute%interval!=int(seed_%interval) ||
        (publicPlace()!=PublicPlace::Common && publicPlace()!=PublicPlace::Dining) ||
        publicArrival()<1 || exitSceneProgress()<1 || mealQueued() || mealReady() || needsDiningTable() || diningPlate()>=0 ||
        playingSport() || task_.request.id || confined() || encounters_.duel>=0 || plan_.live || theft_.item>=0 ||
        communityState_.invitation.actor>=0 || communityState_.question.actor>=0 || field_.meeting) return;
    auto people=scenePeople();
    const unsigned turn=mixSeed(seed_+unsigned(tick_/minuteSteps()));
    if(people.empty() || turn%100>=(s.occasionalBids ? 16 : 52)) return;
    for(size_t n=0;n<people.size();++n) {
        int id=people[(turn+n)%people.size()];
        if((s.memory[id].generation==communityState_.contacts[id].generation && s.memory[id].quietUntil>tick_) || communityState_.contacts[id].regard<-45) continue;
        if(publicPlace()==PublicPlace::Dining && !isWarden(id) && actorMovement(id).activity!=ActorRoutine::Waiting) continue;
        if(draftBid(id)) break;
    }
}
void Game::socialAction(int code) {
    auto& s=socialLife_;
    if(!trading_ || phase_!=Phase::Playing) return;
    auto record=[&]{input_.push_back({tick_,Action::Count,37,code});};
    if(code==-1) {if(!s.enabled) {record();s.enabled=true;}return;}
    if(code==-2) {
        if(s.occasionalBids) return;
        record();s.enabled=true;s.occasionalBids=true;
        if(s.approached>0 && (480+s.approached/minuteSteps())/1440==calendarDay())
            s.nextOffer=std::max(s.nextOffer,((calendarDay()+1)*1440-480)*minuteSteps());
        return;
    }
    if(!s.enabled || code<0 || code/32>=actorCount) return;
    const int id=code/32,move=code%32;
    if(move==int(SocialMove::PassOffer)) {
        if(s.caller!=id) return;
        record();if(contactPresent(id)) tellContact(id,socialWords(id,"bid_pass"));endBid();return;
    }
    if(!contactPresent(id) || encounters_.duel>=0 || plan_.live) return;
    auto& c=communityState_.contacts[id];auto& m=s.memory[id];
    const auto action=SocialMove(move);
    if(action==SocialMove::Open) {
        record();if(m.generation!=c.generation) {m={};m.generation=c.generation;}
        if(atlas_.enabled) {mapContact(id);atlas_.chatTurns=0;}
        s.chatActor=id;s.topic=-1;
        if(m.quietUntil>tick_) {s.stage=ChatStage::Refused;tellContact(id,socialWords(id,"chat_space"));return;}
        m.pressure=0;++m.visits;
        const int mood=isWarden(id) ? c.morale*100 : prison_.people[id].mood;
        const int chance=std::clamp(82+c.regard/3+(mood-6000)/320-(c.personality==2 || c.personality==5 ? 20 : 0)-(atWork() ? 22 : 0),12,96);
        if(int(mixSeed(seed_+id*193u+c.generation*19u+m.visits*113u)%100)>=chance) {
            s.stage=ChatStage::Refused;m.quietUntil=tick_+(36+id%20)*minuteSteps();
            tellContact(id,socialWords(id,"chat_busy"));return;
        }
        s.stage=ChatStage::Choosing;tellContact(id,socialWords(id,"chat_welcome"));return;
    }
    if(s.chatActor!=id || s.stage==ChatStage::Closed) return;
    if(action==SocialMove::Leave) {
        record();tellContact(id,socialWords(id,s.stage==ChatStage::Refused ? "chat_respect" : "chat_bye"));
        s.stage=ChatStage::Closed;s.chatActor=-1;s.topic=-1;return;
    }
    if(action==SocialMove::Insist && s.stage==ChatStage::Refused) {
        record();++m.pressure;setContactRegard(id,-std::min(8,2+m.pressure));m.quietUntil=tick_+90*minuteSteps();
        if(m.pressure>=2 && c.personality!=5 && int(mixSeed(seed_+id*37u+m.pressure*173u+m.visits)%100)<
            std::clamp((c.personality==3 ? 65 : c.personality==0 ? 5 : 14)+c.courage/6+m.pressure*6-c.regard/5,3,96)) {
            tellContact(id,socialWords(id,"chat_snap"));startSocialDuel(id);encounters_.line=contactLine_;
            s.stage=ChatStage::Closed;s.chatActor=-1;endBid();
        } else tellContact(id,socialWords(id,m.pressure==1 ? "chat_warn" : "chat_last"));
        return;
    }
    if(atlas_.enabled && action==SocialMove::ChangeSubject && s.stage==ChatStage::Talking) {
        record();s.stage=ChatStage::Choosing;s.topic=-1;
        tellContact(id,"Sure. What else was on your mind?");return;
    }
    if(atlas_.enabled && action==SocialMove::Disagree && s.stage==ChatStage::Talking) {
        record();++atlas_.chatTurns;
        const bool uneasy=c.personality==3 || c.regard<-10 || atlas_.chatTurns>=4;
        if(uneasy) {
            setContactRegard(id,-2);s.stage=ChatStage::Answered;
            tellContact(id,"We can leave it there. I don't want to spend the afternoon arguing.");
        } else tellContact(id,"I see how you got there. Here's what I still disagree with. "+
            socialWords(id,std::string("more_")+topicKeys[s.topic]));
        return;
    }
    int topic=move-int(SocialMove::Topic);
    if(topic>=0 && topic<int(smallTopics.size()) && (s.stage==ChatStage::Choosing || s.stage==ChatStage::Answered)) {
        record();s.topic=topic;
        if(atlas_.enabled) atlas_.chatTurns=0;
        if(privateTopic(topic) && (c.personality==2 || c.personality==5 || c.regard<-10) && c.regard<28) {
            setContactRegard(id,-2);s.stage=ChatStage::Refused;m.quietUntil=tick_+35*minuteSteps();
            tellContact(id,socialWords(id,"chat_private"));return;
        }
        const bool hungry=topic==0 && !isWarden(id) && prison_.people[id].hunger<2900;
        const bool tired=topic==3 && (atWork() || (isWarden(id) && c.energy<42)) && c.personality!=1;
        if(hungry || tired) {
            setContactRegard(id,-1);s.stage=ChatStage::Refused;m.quietUntil=tick_+20*minuteSteps();
            tellContact(id,socialWords(id,hungry ? "chat_hungry" : "chat_workbusy"));return;
        }
        auto line=socialWords(id,std::string("small_")+topicKeys[topic]);
        if(m.topicDay[topic]==calendarDay()+1) line=socialWords(id,"chat_again")+" "+line;
        s.stage=ChatStage::Talking;tellContact(id,std::move(line));return;
    }
    const bool share=atlas_.board.enabled && action==SocialMove::ShareThought;
    if(s.stage!=ChatStage::Talking || (!share && action!=SocialMove::Listen && action!=SocialMove::Ask && action!=SocialMove::Dismiss)) return;
    record();s.stage=ChatStage::Answered;
    if(action==SocialMove::Dismiss) {
        setContactRegard(id,-3-(c.personality==3));m.quietUntil=tick_+45*minuteSteps();
        s.stage=ChatStage::Refused;tellContact(id,socialWords(id,"chat_rude"));return;
    }
    if(m.topicDay[s.topic]!=calendarDay()+1 && tick_-m.lastReward>=25*minuteSteps()) {
        setContactRegard(id,1+(action==SocialMove::Ask && c.personality==4));m.lastReward=tick_;
    }
    m.topicDay[s.topic]=calendarDay()+1;
    const auto prefix=share ? "personal_" : atlas_.board.enabled && action==SocialMove::Ask && atlas_.chatTurns>0 ? "deep_" :
        action==SocialMove::Ask ? "more_" : "heard_";
    auto reply=socialWords(id,std::string(prefix)+topicKeys[s.topic]);
    if(atlas_.enabled) {
        ++atlas_.chatTurns;
        auto& note=atlas_.notes[id];
        mapContact(id);note.topic=s.topic;note.day=int(calendarDay());
        const int interest=int(mixSeed(seed_+id*691u+c.generation*83u+s.topic*137u)%8);
        note.observation=smallTopics[s.topic];
        note.observation+=interest>=3 || c.regard>18 ? " seemed to hold their interest." : " may be a touchy subject.";
        const int patience=std::clamp(2+interest/3+c.regard/28-(atWork() ? 1 : 0)+
            (atlas_.board.enabled && c.regard>15 ? 2 : 0),1,atlas_.board.enabled ? 8 : 6);
        if(atlas_.chatTurns>=patience) {
            s.stage=ChatStage::Answered;
            reply+=' ';reply+=socialWords(id,"chat_bye");
            if(c.regard<12 || atWork()) {s.stage=ChatStage::Closed;s.chatActor=-1;s.topic=-1;}
        } else {
            s.stage=ChatStage::Talking;
            if(atlas_.chatTurns>1) reply=c.personality==3 ? "I don't see it that way. "+reply : reply+" What do you think?";
        }
    }
    tellContact(id,std::move(reply));
}
}
