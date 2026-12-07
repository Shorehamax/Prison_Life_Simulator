#include "sim.hpp"
#include <algorithm>
#include <cmath>
#include <sstream>

namespace wd {
namespace {
using C=CommunityAction;
enum Temperament { Generous, Businesslike, Guarded, Hotheaded, Curious, Reserved };
constexpr std::array guardNames{"Avery","Rhodes","Parker","Quinn","Bennett","Reed","Foster","Riley"};
constexpr std::array laterNames{"Morgan","Rowan","Rossi","Ellis","Cole","Roman","Yusuf","Ortega","Reyes","Cruz","Bryce","Clark","Wynn","Evans","Santos","Miles"};
constexpr std::array voiceNames{"generous","business","guarded","hot","curious","reserved"};
constexpr std::array<int,int(Goods::Count)> listedPrices{2,2,3,3,5,3,4,6,3,2,2,3,7,8,5,6};
constexpr int commandBase=32768;
constexpr int actorBase=64;
constexpr std::array questText{"How many residents are on this wing, roughly?", "How many wardens do you think work this rota?",
    "About how many hundreds of food portions are in storage?", "How many new arrivals would you put down for this week?",
    "How many people do you think left in the last week?"};
bool food(Goods item) { return item<=Goods::Yogurt || item==Goods::Oats; }
bool tradeToken(Goods item) {return item==Goods::WorkshopToken || item==Goods::ShiftVoucher;}
bool keepsake(Goods item) {return item==Goods::Puzzle || item==Goods::Sketchbook || item==Goods::Primer || item==Goods::Comb || item==Goods::SewingKit || item==Goods::Harmonica;}
}
int Game::personalLimit(Goods item) const {return keepsake(item) ? 1 : tradeToken(item) ? 9 : 99;}
unsigned Game::socialRandom(unsigned bound) {
    auto& state=communityState_.rng;
    state=state*747796405u+2891336453u;
    unsigned word=((state>>((state>>28u)+4u))^state)*277803737u;
    return ((word>>22u)^word)%bound;
}
void Game::initCommunity() {
    communityState_.rng=seed_^0xc927b4e5u;
    for(int i=0;i<actorCount;++i) {
        stockContact(i,true);
        auto& p=communityState_.contacts[i];
        p.onRoster=i<22 || (isWarden(i) && i<inmateCount+5);
        if(i<inmateCount && !p.onRoster) prison_.people[i].health=0;
    }
}
void Game::stockContact(int id,bool first) {
    auto& contact=communityState_.contacts[id];
    const int generation=contact.generation+int(!first);
    contact={};
    contact.generation=generation;
    contact.personality=int(socialRandom(voiceNames.size()));
    contact.courage=20+int(socialRandom(75));
    contact.honesty=40+int(socialRandom(55));
    contact.focus=75+int(socialRandom(24));contact.energy=70+int(socialRandom(28));contact.morale=65+int(socialRandom(32));
    contact.credits=isWarden(id) ? 12+int(socialRandom(24)) : 4+int(socialRandom(13));
    contact.onRoster=true;
    for(int draws=0;draws<5;++draws) ++contact.possessions[socialRandom(int(Goods::WorkshopToken))];
    if(trading_) stockExchange(id);
    if(isWarden(id)) return;
    auto& p=prison_.people[id];
    if(!first) p={5100+int(socialRandom(2700)),6000+int(socialRandom(2200)),5000+int(socialRandom(4200)),
        5300+int(socialRandom(3300)),int(socialRandom(2300)),9900,int(socialRandom(5)),0,0,2,0};
    p.earnings=contact.credits;
}
std::string Game::personName(int actor) const {
    if(actor<0 || actor>=actorCount) return {};
    if(!community_ && actor<inmateCount) return std::string(prisonerName(actor));
    const int generation=communityState_.contacts[actor].generation;
    if(!generation && actor<inmateCount) return std::string(prisonerName(actor));
    std::string out=isWarden(actor) ? "Officer " : "";
    if(!generation) out+=guardNames[actor-inmateCount];
    else out+=laterNames[(actor*7+generation*3)%laterNames.size()];
    return out;
}
bool Game::hasCompany() const {
    if(!inCorner() && (atlas_.outside || atlas_.room>=0)) return !mapPeopleNearby().empty();
    return community_ && phase_==Phase::Playing && (inCorner() || prison_.place==PublicPlace::Common ||
        prison_.place==PublicPlace::Dining || prison_.place==PublicPlace::Gym || shopping() || (atWork() && !shift_.waitingForDoctor));
}
std::vector<int> Game::scenePeople() const {
    if(!inCorner() && (atlas_.outside || atlas_.room>=0)) return mapPeopleNearby();
    if(!hasCompany()) return {};
    if(inCorner()) return {communityState_.cornerGuest};
    if(operations_ && atWork()) return crewOnSite();
    std::vector<int> actors;
    const auto place=prison_.place;
    const int site=shopping() ? facilityJobs+2 : place==PublicPlace::Dining ? facilityJobs :
        (place==PublicPlace::Common || place==PublicPlace::Gym) ? facilityJobs+1 : jobIndex(shift_.job);
    const int key=int(calendarDay()*11)+site*7+prison_.placeVisit*3;
    const int residentLimit=place==PublicPlace::Dining || place==PublicPlace::Common ? 6 : shopping() ? 2 : 4;
    const auto venue=shopping() ? PublicPlace::Shop : place;
    const int slot=venue==PublicPlace::Dining ? std::max(0,prison_.mealService) : 0;
    const int assigned=atlas_.enabled ? mapAssignmentRoom(venue,calendarDay(),eliSlot,slot) : -1;
    for(int i=0;i<inmateCount && int(actors.size())<residentLimit;++i) {
        const int id=(key+i*5)%inmateCount;
        if(!communityState_.contacts[id].onRoster || !prison_.people[id].alive() || prison_.people[id].penalty) continue;
        if(assigned>=0 && mapAssignmentRoom(venue,calendarDay(),id,slot)!=assigned) continue;
        if(operations_) {
            const auto state=actorMovement(id).activity;
            if(place==PublicPlace::Dining && state!=ActorRoutine::Waiting && state!=ActorRoutine::ToTable && state!=ActorRoutine::AtTable) continue;
            if((place==PublicPlace::Common || place==PublicPlace::Gym) && state!=ActorRoutine::Leisure) continue;
            if(place==PublicPlace::Gym && (id+calendarDay())%3!=0) continue;
            if(encounters_.used && place==PublicPlace::Common && (id+calendarDay())%3==0) continue;
            if(shopping() && state!=ActorRoutine::AtCounter) continue;
        }
        actors.push_back(id);
    }
    // Officers move between assignments. A floor may be unstaffed during a quiet interval.
    const int minute=int((480+tick_/minuteSteps())%1440);
    const int round=minute/38;
    const bool watch=shopping() || unsigned(key*31+round*13+seed_)%9< (place==PublicPlace::Dining ? 7u : 4u);
    if(watch) for(int i=0;i<guardCount;++i) {
        const int id=inmateCount+(key+round+i)%guardCount;
        const auto& officer=communityState_.contacts[id];
        if(officer.onRoster && officer.energy>24 && !officerOnRegistrationRound(id) &&
            (!operations_ || actorMovement(id).activity==ActorRoutine::Patrol || shopping())) {
            actors.push_back(id);
            if(!shopping() && place!=PublicPlace::Common && (key+round)%11==0) continue;
            break;
        }
    }
    return actors;
}
bool Game::contactPresent(int actor) const {
    if(actor<0 || actor>=actorCount || !communityState_.contacts[actor].onRoster) return false;
    if(actor<inmateCount && !prison_.people[actor].alive()) return false;
    const auto actors=scenePeople();
    return std::find(actors.begin(),actors.end(),actor)!=actors.end();
}
void Game::setContactRegard(int actor,int amount) {
    auto& value=communityState_.contacts[actor].regard;
    value=std::clamp(value+amount,-100,100);
}
void Game::contactSpeech(int actor,std::string_view subject,std::string followup) {
    if(atlas_.outside || atlas_.room>=0) {mapFeed(FeedAction::Speak,actor);mapFeed(FeedAction::Speak,-1,actor);}
    const auto choose=[&](std::string_view topic)->const std::string& {
        const auto& lines=writing_->communityWords.at(std::string(topic));
        const unsigned used=sceneVoiceUses_[std::string(topic)+"-contact"]++;
        return lines[(seed_+unsigned(actor*13)+used)%lines.size()];
    };
    const auto& contact=communityState_.contacts[actor];
    contactLabel_=personName(actor);
    contactLine_=choose(subject);
    if(!followup.empty()) contactLine_+=" "+followup;
    if(subject==std::string_view("chat") || subject==std::string_view("question"))
        contactLine_=choose(voiceNames[contact.personality])+" "+contactLine_;
    subtitle_={"",personName(actor),contactLine_,tick_+std::max<Tick>(260,contactLine_.size()*2)};
}
int Game::personalStock(Goods item) const {
    switch(item) {
        case Goods::Apple: return prison_.pantry[26]+inventory_[10];
        case Goods::Bread: return prison_.pantry[27];
        case Goods::Yogurt: return prison_.pantry[31];
        case Goods::Tea: return inventory_[8];
        case Goods::Puzzle: return inventory_[2];
        case Goods::Balm: return inventory_[9];
        case Goods::Sketchbook: return inventory_[1];
        case Goods::Primer: return inventory_[3];
        case Goods::Comb: return inventory_[6];
        case Goods::Paper: return supplies_[int(Supply::Paper)];
        case Goods::Thread: return supplies_[int(Supply::Thread)];
        case Goods::Oats: return inventory_[11];
        case Goods::WorkshopToken: return tradeStock_[9];
        case Goods::ShiftVoucher: return tradeStock_[5];
        case Goods::SewingKit: return inventory_[5];
        case Goods::Harmonica: return inventory_[4];
        default: return 0;
    }
}
void Game::transferGood(int actor,Goods item,int direction) {
    communityState_.contacts[actor].possessions[int(item)]-=direction;
    changePersonalGood(item,direction);
}
void Game::changePersonalGood(Goods item,int direction) {
    switch(item) {
        case Goods::Apple:
            if(direction<0 && prison_.pantry[26]==0) inventory_[10]+=direction;
            else prison_.pantry[26]+=direction;
            break;
        case Goods::Bread: prison_.pantry[27]+=direction;break;
        case Goods::Yogurt: prison_.pantry[31]+=direction;break;
        case Goods::Tea: inventory_[8]+=direction;break;
        case Goods::Puzzle: inventory_[2]+=direction;break;
        case Goods::Balm: inventory_[9]+=direction;break;
        case Goods::Sketchbook: inventory_[1]+=direction;break;
        case Goods::Primer: inventory_[3]+=direction;break;
        case Goods::Comb: inventory_[6]+=direction;break;
        case Goods::Paper: supplies_[int(Supply::Paper)]+=direction;break;
        case Goods::Thread: supplies_[int(Supply::Thread)]+=direction;break;
        case Goods::Oats: inventory_[11]+=direction;break;
        case Goods::WorkshopToken: tradeStock_[9]+=direction;break;
        case Goods::ShiftVoucher: tradeStock_[5]+=direction;break;
        case Goods::SewingKit: inventory_[5]+=direction;break;
        case Goods::Harmonica: inventory_[4]+=direction;break;
        default: break;
    }
}
void Game::exchangePerson(int actor,Goods good,int price,bool selling) {
    auto& contact=communityState_.contacts[actor];
    auto& purse=isWarden(actor) ? contact.credits : prison_.people[actor].earnings;
    const int item=int(good);
    const auto& p=prison_.people[isWarden(actor) ? 0 : actor];
    const int hunger=isWarden(actor) ? contact.energy*95 : p.hunger;
    const int mood=isWarden(actor) ? contact.morale*100 : p.mood;
    const int owned=contact.possessions[item];
    const int need=food(good) ? (6400-hunger)/1150 : keepsake(good) ? (6600-mood)/1300 : 1;
    const int valuation=std::max(1,listedPrices[item]+need-owned*2);
    const int kindness=(contact.personality==Generous ? 3 : contact.personality==Businesslike ? -2 : 0)+contact.regard/24;
    const auto& name=goodsNames[item];
    if(selling) {
        if(personalStock(good)==0) {setContactRegard(actor,-12);contactSpeech(actor,"false_offer",name);return;}
        if(owned>=5 || (owned>0 && valuation<listedPrices[item]-1)) {
            contactSpeech(actor,"unwanted",std::string("I can get by without another ")+name+".");return;
        }
        if(price>valuation+std::max(0,kindness) || price>purse) {
            if(price>valuation+4) setContactRegard(actor,-7);
            contactSpeech(actor,"price_refused");return;
        }
        if(price==0) setContactRegard(actor,8+std::clamp(need,0,4));
        else if(price<=valuation/2) setContactRegard(actor,5);
        else setContactRegard(actor,2);
        transferGood(actor,good,-1);credits_+=price;purse-=price;
        contactSpeech(actor,price==0 ? "gift" : "trade_complete",name);
    } else {
        if(!owned) {contactSpeech(actor,"no_stock");return;}
        if(personalStock(good)>=personalLimit(good)) {contactSpeech(actor,"have_enough");subtitle_.speaker="Eli";contactLabel_="Eli";return;}
        if(price>credits_) {contactSpeech(actor,"no_credits");return;}
        if((food(good) && hunger<3200 && owned==1) || (keepsake(good) && mood<2900 && owned==1)) {
            contactSpeech(actor,"keep_needed");return;
        }
        if(price<std::max(0,valuation+1-kindness)) {contactSpeech(actor,"price_refused");return;}
        transferGood(actor,good,1);credits_-=price;purse+=price;
        setContactRegard(actor,3);
        contactSpeech(actor,"trade_complete",name);
    }
    log(Kind::PersonalExchange,{},actor);
}
int Game::estimateTruth(int topic) const {
    const auto& cs=communityState_;
    switch(topic) {
        case 0: return int(std::count_if(prison_.people.begin(),prison_.people.end(),[](const Prisoner& p){return p.alive();}));
        case 1: return int(std::count_if(cs.contacts.begin()+inmateCount,cs.contacts.end(),[](const Contact& p){return p.onRoster;}));
        case 2: {
            int amount=0;
            for(int i=0;i<26;++i) amount+=prison_.foodStock[i];
            return amount;
        }
        case 3: return cs.arrivals;
        default: return cs.releases+cs.removals;
    }
}
void Game::askForInformation(int actor,int topic,int price,int gift) {
    auto& contact=communityState_.contacts[actor];
    const int trust=contact.regard;
    const bool free=price==0 && gift<0;
    const bool guarded=contact.personality==Guarded || contact.personality==Reserved;
    if(!free && refusesPayment(actor)) {setContactRegard(actor,-2);contactSpeech(actor,"bribe_declined");return;}
    if(isWarden(actor) && !refusesPayment(actor) && free && trust<38 && socialRandom(100)<72) {
        contactSpeech(actor,"bribe_hint");return;
    }
    if(gift>=0) {
        const auto good=Goods(gift);
        if(!personalStock(good)) {setContactRegard(actor,-12);contactSpeech(actor,"false_offer");return;}
        const auto& p=prison_.people[isWarden(actor) ? 0 : actor];
        const bool wants=contact.possessions[gift]<2 && (!food(good) ||
            (isWarden(actor) ? contact.energy<65 : p.hunger<5500));
        if(!wants) {contactSpeech(actor,"unwanted");return;}
        price=2+listedPrices[gift];
        transferGood(actor,good,-1);
        setContactRegard(actor,6);
    } else if(price) {
        if(credits_<price) {contactSpeech(actor,"no_credits");return;}
        credits_-=price;
        (isWarden(actor) ? contact.credits : prison_.people[actor].earnings)+=price;
        setContactRegard(actor,price>=5 ? 4 : 1);
    } else if(socialRandom(100)<unsigned(std::clamp(28-trust/4+(guarded ? 26 : 0),5,85))) {
        contactSpeech(actor,"refuse_info");return;
    }
    const int real=estimateTruth(topic);
    const int odds=std::clamp(contact.honesty+trust/6+price*5+(isWarden(actor) ? 8 : 0)-17,12,96);
    const bool reliable=socialRandom(100)<unsigned(odds);
    const int span=topic==2 ? std::max(real/10,6) : reliable ? 2 : 5;
    const int deviation=span+int(socialRandom(span+2));
    const int estimate=reliable ? real : std::max(0,real+(socialRandom(2) ? deviation : -deviation));
    const std::array subjects{"residents on this wing","officers on the rota","portions in storage","new arrivals this week","people leaving this week"};
    std::string clue;
    if(topic==2) {
        const int level=estimate/50*50;
        clue="I would guess "+std::to_string(level)+" to "+std::to_string(level+49)+" "+subjects[topic]+".";
    } else {
        const int wiggle=topic==0 ? 2 : 1;
        clue="My guess is "+std::to_string(std::max(0,estimate-wiggle))+" to "+std::to_string(estimate+wiggle)+" "+subjects[topic]+".";
    }
    if(topic>=3 && socialRandom(100)<56) {
        const int recent=topic==3 ? communityState_.lastArrival : communityState_.lastDeparture;
        if(recent>=0) {
            const auto name=personName(reliable ? recent : int(socialRandom(inmateCount)));
            if(topic==3) clue+=" The newest name I heard was "+name+".";
            else if(reliable && communityState_.lastDepartureKind==2) clue+=" I heard "+name+" was executed.";
            else if(reliable && communityState_.lastDepartureKind==1) clue+=" I heard "+name+" was released.";
            else clue+=" The name I heard was "+name+".";
        }
    }
    if(topic==2 && price>=4 && reliable) communityState_.forewarnedUntil=tick_+150*minuteSteps();
    contactSpeech(actor,reliable ? "clue" : "rumour",std::move(clue));
    relief(Need::Learning,650);
    log(Kind::HeardInformation,{},actor+topic*actorBase);
}
void Game::answerQuestion(int actor,int argument) {
    auto& cs=communityState_;
    auto& contact=cs.contacts[actor];
    const auto pending=cs.question;
    const int guess=(argument/32)*(pending.topic==2 ? 100 : 1), demand=argument%32;
    auto& purse=isWarden(actor) ? contact.credits : prison_.people[actor].earnings;
    const int budget=2+contact.regard/17+(contact.personality==Curious ? 4 : 1);
    if(demand>=16) {
        const int item=demand-16;
        const auto good=Goods(item);
        const auto& p=prison_.people[isWarden(actor) ? 0 : actor];
        const bool keeping=food(good) ? (!isWarden(actor) && p.hunger<5800) :
            keepsake(good) && (!isWarden(actor) && p.mood<4100);
        if(contact.possessions[item]==0 || (keeping && contact.possessions[item]==1) ||
            listedPrices[item]>budget || personalStock(good)>=personalLimit(good)) {
            contactSpeech(actor,"keep_needed");return;
        }
        transferGood(actor,good,1);
    } else {
        if(demand>purse || (demand>0 && demand>budget)) {
            if(demand>budget+5) setContactRegard(actor,-6);
            contactSpeech(actor,"price_refused");return;
        }
        purse-=demand;credits_+=demand;
    }
    setContactRegard(actor,demand ? 2 : 6);
    if(socialRandom(100)<unsigned(contact.personality==Curious || contact.personality==Guarded ? 70 : 38)) {
        auto check=std::find_if(cs.checks.begin(),cs.checks.end(),[](auto x){return x.actor<0;});
        if(check!=cs.checks.end())
            *check={actor,contact.generation,pending.topic,guess,estimateTruth(pending.topic),tick_+(30+socialRandom(140))*minuteSteps()};
        contactSpeech(actor,"cross_check");
    } else contactSpeech(actor,"accepted_info");
    cs.question={};
    log(Kind::SharedInformation,{},actor+pending.topic*actorBase);
}
void Game::runConversation(int actor) {
    if(socialLife_.enabled && socialLife_.memory[actor].generation==communityState_.contacts[actor].generation &&
       socialLife_.memory[actor].quietUntil>tick_) {tellContact(actor,socialWords(actor,"chat_space"));return;}
    auto& cs=communityState_;
    auto& contact=cs.contacts[actor];
    relief(Need::Companionship,isWarden(actor) ? 530 : 1400);
    relief(Need::Expression,430);
    const int quietBonus=contact.personality==Generous ? 650 : 270;
    mood_=std::min(10000,mood_+quietBonus);
    shaken_=std::max(0,shaken_-quietBonus);
    setContactRegard(actor,2);
    ++contact.requests;
    if(contact.requests%3==0 && cs.question.actor<0 && socialRandom(100)<36) {
        const int topic=int(socialRandom(infoNames.size()));
        cs.question={actor,topic,tick_+34*minuteSteps()};
        contactSpeech(actor,"question",questText[topic]);return;
    }
    const auto& p=prison_.people[isWarden(actor) ? 0 : actor];
    const auto wanted=Goods(p.hunger<4800 && !isWarden(actor) ? int(socialRandom(3)) :
        p.mood<4200 && !isWarden(actor) ? int(Goods::Puzzle) : int(socialRandom(int(Goods::Count))));
    if(contact.requests%3==1 && contact.possessions[int(wanted)]==0 && socialRandom(100)<47) {
        contactSpeech(actor,"ask_goods",std::string("Do you happen to have: ")+goodsNames[int(wanted)]+"?");return;
    }
    if(!inCorner() && prison_.place!=PublicPlace::Cell && cs.invitation.actor<0 && socialRandom(100)<12) {
        const int reason=int(socialRandom(meetingNames.size()));
        cs.invitation={actor,reason,contact.personality==Hotheaded && contact.regard<0 && socialRandom(100)<50 ? 3 : reason,
            tick_+34*minuteSteps()};
        contactSpeech(actor,"invite_incoming",meetingNames[reason]);return;
    }
    giveClothingImpression(actor);
    if(!operations_ || subtitle_.speaker!=personName(actor) || subtitle_.expires!=tick_+265) contactSpeech(actor,"chat");
}
void Game::requestCorner(int actor,int reason) {
    auto& contact=communityState_.contacts[actor];
    const int chance=32+contact.courage/3+contact.regard/3+(contact.personality==Reserved ? -20 : 0);
    if(socialRandom(100)>=unsigned(std::clamp(chance,8,96))) {
        contactSpeech(actor,"refuse_corner");return;
    }
    enterCorner(actor,reason,reason);
}
void Game::enterCorner(int actor,int reason,int motive) {
    auto& cs=communityState_;
    cs.cornerOrigin=prison_.place;cs.cornerGuest=actor;cs.cornerSince=tick_;cs.cornerUntil=tick_+35*minuteSteps();
    prison_.place=PublicPlace::Corner;prison_.queued=false;prison_.mealReady=false;
    prison_.interaction=-1;prison_.socialUntil=0;prison_.sports=false;
    cs.invitation={};
    contactSpeech(actor,"corner",meetingNames[reason]);
    if(motive==3) resolveConfrontation(actor,false);
    log(Kind::MeetPrivately,{},actor);
}
void Game::leaveCorner() {
    auto& cs=communityState_;
    const bool stillOpen=facilityOpen(cs.cornerOrigin);
    if(!stillOpen && operations_) {beginSceneExit();serviceSpeech("venue_close","Duty desk");}
    prison_.place=stillOpen ? cs.cornerOrigin : PublicPlace::Cell;
    prison_.entranceTick=tick_;cs.cornerGuest=-1;cs.cornerUntil=0;
}
float Game::cornerArrival(float alpha) const {
    return saturate((float(tick_-communityState_.cornerSince)+alpha)/93.f);
}
void Game::resolveConfrontation(int actor,bool initiated,int roundImpact) {
    auto& target=communityState_.contacts[actor];
    auto& opponent=prison_.people[isWarden(actor) ? 0 : actor];
    const bool hidden=inCorner();
    const int allies=countWatching();
    const int retaliation=380+int(socialRandom(820))+(target.personality==Hotheaded ? 380 : 0);
    const int impact=roundImpact ? roundImpact : 900+int(socialRandom(3200));
    if(!roundImpact && (!initiated || socialRandom(100)<unsigned(target.courage))) {
        health_=std::max(0,health_-retaliation);if(!health_) decisiveDamage_=retaliation;
    }
    mood_=std::max(0,mood_-890);shaken_=std::min(10000,shaken_+1400);
    bool fatal=false;
    if(initiated) {
        if(isWarden(actor)) {
            target.energy=std::max(0,target.energy-impact/65);
            fatal=target.energy==0 && socialRandom(100)<20;
            if(fatal) {target.onRoster=false;++communityState_.staffChanges;}
        } else {
            opponent.health=std::max(0,opponent.health-impact);
            fatal=opponent.health==0;
            if(fatal) {
                target.onRoster=false;++communityState_.removals;
                communityState_.lastDeparture=actor;communityState_.lastDepartureKind=0;
            }
        }
        if(fatal) mapFeed(FeedAction::Dead,actor);
        setContactRegard(actor,-41);
        for(const int observer:scenePeople()) if(observer!=actor) {
            const bool rivals=(observer*7+actor*11+communityState_.contacts[observer].generation)%9==0;
            setContactRegard(observer,rivals ? 8 : -15);
        }
        const auto witness=hidden ? 13 : allies ? 88 : 59;
        if(fatal || socialRandom(100)<unsigned(witness)) {
            const int extra=fatal ? 12+int(socialRandom(7)) : 1+int(socialRandom(isWarden(actor) ? 7 : 4));
            days_=std::min(9999,days_+extra);
            log(Kind::DisciplinaryExtension,{},extra);
            if(fatal && !deathSentence_ && (isWarden(actor) || socialRandom(100)<55)) {
                deathSentence_=true;log(Kind::CapitalRuling);
            }
            if(hidden) leaveCorner();
            prison_.place=PublicPlace::Cell;marketStage_=MarketStage::Away;applySanction(fatal ? 6 : isWarden(actor) ? 4 : 3);
        }
        contactSpeech(actor,fatal ? "fatal" : "fight");
    } else {
        setContactRegard(actor,-22);
        contactSpeech(actor,"ambush");
        reportPublicIncident(actor,0);
    }
    log(Kind::SocialConfrontation,{},actor+(initiated ? actorBase : 0)+(fatal ? actorBase*2 : 0));
}
std::string Game::communityBarrier(C action,int actor,int argument) const {
    if(!community_ || phase_!=Phase::Playing || theft_.item>=0 || action<C::Talk || action>=C::Count)
        return "This interaction is unavailable.";
    if(action==C::Leave) return inCorner() ? "" : "Eli is already back.";
    if(action==C::SellCell || action==C::SellFitting) {
        if(prison_.place!=PublicPlace::Cell || marketStage_!=MarketStage::Away || isJob(shift_.job) || task_.request.id || visit_.stage!=Stage::Idle)
            return "Send a sale offer while Eli is free in his cell.";
        if(tick_<communityState_.lastExchange) return "Wait for the next staff round.";
        if(argument<0 || argument/16>=(action==C::SellCell ? int(properties.size()) : int(CellUpgrade::Count)))
            return "Choose a property or fitting.";
        if(action==C::SellCell && !inventory_[argument/16]) return "Eli does not have that property.";
        if(action==C::SellFitting && !installed(CellUpgrade(argument/16))) return "That fitting is not installed.";
        return {};
    }
    if(!contactPresent(actor)) return "That person has left.";
    if(prison_.plate>=0 && action!=C::Decline) return "Finish the plate first.";
    const auto& cs=communityState_;
    const bool freshInvitation=atlas_.enabled && action==C::Invite &&
        (atlas_.lastInvited!=actor || tick_>=atlas_.invitedAt+120);
    const bool pendingAnswer=action==C::Answer && cs.question.actor==actor;
    if(tick_<cs.lastExchange && !freshInvitation && !pendingAnswer && action!=C::Accept && action!=C::Decline && action!=C::DeclineQuestion)
        return "Give them a moment to respond.";
    if(argument<0 || argument>=commandBase) return "The offer is out of range.";
    switch(action) {
        case C::AskInfo: case C::AskInfoForItem:
            if(argument/16>=int(infoNames.size()) || (action==C::AskInfoForItem && argument%16>=int(Goods::Count))) return "Choose a topic and an offer.";
            break;
        case C::Buy: case C::Offer:
            if(argument/16>=int(Goods::Count)) return "Choose an item.";
            break;
        case C::Invite:
            if(inCorner() || (prison_.place!=PublicPlace::Dining && prison_.place!=PublicPlace::Common)) return "Meet privately from the dining hall or common area.";
            if(argument>=int(meetingNames.size())) return "Choose a reason.";
            break;
        case C::Accept: case C::Decline:
            if(cs.invitation.actor!=actor || tick_>=cs.invitation.expires || inCorner()) return "The invitation has expired.";
            break;
        case C::Answer: case C::DeclineQuestion:
            if(cs.question.actor!=actor || tick_>=cs.question.expires) return "There is no pending question.";
            if(action==C::Answer && (argument/32>999 || argument%32>=16+int(Goods::Count))) return "That answer is out of range.";
            break;
        case C::Sport:
            if(prison_.place!=PublicPlace::Common || isWarden(actor)) return "Choose a resident on the court.";
            break;
        case C::TakeFrom:
            if(isWarden(actor)) return "The officer keeps their belongings close.";
            break;
        default: break;
    }
    return {};
}
void Game::interact(C action,int actor,int argument) {
    if(!communityBarrier(action,actor,argument).empty()) return;
    if(action==C::Leave || action==C::SellCell || action==C::SellFitting) actor=0;
    input_.push_back({tick_,Action::Count,20,(int(action)*commandBase+argument)*actorBase+actor});
    if(action!=C::Leave && action!=C::SellCell && action!=C::SellFitting) mapContact(actor);
    auto& cs=communityState_;
    cs.lastExchange=tick_+22;
    switch(action) {
        case C::Talk: runConversation(actor);break;
        case C::AskInfo: askForInformation(actor,argument/16,argument%16);break;
        case C::AskInfoForItem: askForInformation(actor,argument/16,0,argument%16);break;
        case C::Buy: case C::Offer: exchangePerson(actor,Goods(argument/16),argument%16,action==C::Offer);break;
        case C::Invite:
            if(atlas_.enabled) {atlas_.lastInvited=actor;atlas_.invitedAt=tick_;}
            requestCorner(actor,argument);break;
        case C::Accept: enterCorner(actor,cs.invitation.reason,cs.invitation.motive);break;
        case C::Decline: cs.invitation={};contactSpeech(actor,"decline");break;
        case C::Leave: leaveCorner();break;
        case C::SellCell: case C::SellFitting: sendSalesOffer(argument/16,argument%16,action==C::SellFitting);break;
        case C::Confront: resolveConfrontation(actor,true);break;
        case C::Answer: answerQuestion(actor,argument);break;
        case C::DeclineQuestion: cs.question={};contactSpeech(actor,"decline");break;
        case C::Sport:
            prison_.interaction=actor;prison_.socialUntil=tick_+185;prison_.sports=true;
            relief(Need::Movement,2250);relief(Need::Companionship,2010);
            relief(Need::Hydration,-550);relief(Need::Stamina,-610);
            mood_=std::min(10000,mood_+790);shaken_=std::max(0,shaken_-900);
            prison_.sharedTime=std::min(10000,prison_.sharedTime+1250);
            setContactRegard(actor,7);contactSpeech(actor,"sport");
            log(Kind::Social,{},actor+32);
            break;
        case C::TakeFrom: {
            auto& content=cs.contacts[actor].possessions;
            const int good=argument%int(Goods::Count);
            if(socialRandom(100)<unsigned(33+countWatching()*23) || content[good]==0) {
                setContactRegard(actor,-20);contactSpeech(actor,"false_offer");
                if(countWatching()) applySanction(2);
            } else if(personalStock(Goods(good))<personalLimit(Goods(good))) {
                transferGood(actor,Goods(good),1);contactSpeech(actor,"trade_complete",goodsNames[good]);
                log(Kind::PersonalExchange,{},actor);
            }
            break;
        }
        default: break;
    }
}
void Game::refreshCommunityRoster() {
    if(communityState_.lastRosterRefresh==calendarDay()) return;
    communityState_.lastRosterRefresh=int(calendarDay());
    if(calendarDay()%7==0) {
        communityState_.arrivals=0;communityState_.releases=0;communityState_.removals=0;communityState_.staffChanges=0;
    }
    for(int id=0;id<actorCount;++id) {
        auto& contact=communityState_.contacts[id];
        if(!contact.onRoster) continue;
        ++contact.tenure;
        if(isWarden(id)) {
            const int burnout=contact.morale<30 ? 8 : 1;
            if(contact.tenure>=4 && socialRandom(100)<unsigned(burnout)) {
                contact.onRoster=false;++communityState_.staffChanges;
            }
        } else {
            auto& p=prison_.people[id];
            const bool died=!p.alive();
            const bool capital=encounters_.used && capitalResident(id);
            const bool release=contact.tenure>1 && socialRandom(100)<3 && !capital;
            const bool execution=encounters_.used ? capital && contact.tenure>=5+(int(seed_%23)+id*7+contact.generation)%24 : contact.tenure>3 && socialRandom(1200)==0;
            if(died || release || execution) {
                p.health=0;contact.onRoster=false;
                if(release) ++communityState_.releases; else ++communityState_.removals;
                communityState_.lastDeparture=id;communityState_.lastDepartureKind=release ? 1 : execution ? 2 : 0;
            }
        }
    }
    int residents=estimateTruth(0), officers=estimateTruth(1);
    for(int id=0;id<actorCount;++id) if(!communityState_.contacts[id].onRoster) {
        if(isWarden(id)) {
            if(officers>=5 || (officers>=3 && socialRandom(100)>31)) continue;
            stockContact(id,false);++officers;++communityState_.staffChanges;
        } else {
            if(residents>=23 || id==communityState_.lastDeparture || (residents>=18 && socialRandom(100)>24)) continue;
            stockContact(id,false);++residents;++communityState_.arrivals;communityState_.lastArrival=id;
        }
    }
}
void Game::fundCommunity() {
    const int occupants=estimateTruth(0), officers=estimateTruth(1);
    auto& cs=communityState_;
    const bool funded=calendarDay()>=cs.nextFundingDay || prison_.wallet<55;
    if(funded) {
        cs.grant=290+occupants*7+int(socialRandom(170));
        prison_.wallet+=cs.grant;cs.nextFundingDay=int(calendarDay())+3+int(socialRandom(3));
    }
    const int procurement=std::min(prison_.wallet/6,30+occupants);
    prison_.wallet-=procurement;
    const int baseline=3+occupants/3;
    for(int i=0;i<foodCount;++i) {
        const int produced=(i<13 || i==18 || i==26 || i==30) ? occupants/4 : 0;
        prison_.foodStock[i]=std::min(180,prison_.foodStock[i]+baseline+produced+procurement/8+int(socialRandom(6)));
    }
    const auto stock=[&](auto& pool,int target) {
        for(auto& units:pool) if(units<target) units+=1+int(socialRandom(2));
    };
    if(!operations_) {stock(prison_.goods,2);stock(prison_.property,2);stock(prison_.materials,5);}
    const int staffBill=officers*4;
    prison_.wallet=std::max(0,prison_.wallet-staffBill);
    for(int i=0;i<facilityJobs;++i) if(prison_.payHeld[i]>0 && prison_.wallet>0) {
        const int payment=std::min(prison_.wallet,prison_.payHeld[i]);
        prison_.payHeld[i]-=payment;prison_.wallet-=payment;credits_+=payment;
        log(Kind::WagesPaid,{i<int(jobs.size()) ? jobs[i] : premiumJobs[i-jobs.size()],0},payment);
    }
}
void Game::updateCommunity(int minute) {
    auto& cs=communityState_;
    if(inCorner() && (tick_>=cs.cornerUntil || !facilityOpen(cs.cornerOrigin))) leaveCorner();
    if(cs.invitation.actor>=0 && (tick_>=cs.invitation.expires || !contactPresent(cs.invitation.actor))) cs.invitation={};
    if(cs.question.actor>=0 && (tick_>=cs.question.expires || !contactPresent(cs.question.actor))) cs.question={};
    for(auto& check:cs.checks) if(check.actor>=0 && tick_>=check.due) {
        auto& person=cs.contacts[check.actor];
        if(person.onRoster && person.generation==check.generation) {
            const int actual=check.expected;
            const int gap=std::abs(check.guess-actual);
            const int allowed=check.topic==2 ? std::max(25,actual/6) : 2;
            setContactRegard(check.actor,gap<=allowed ? 9 : -15);
            if(contactPresent(check.actor)) contactSpeech(check.actor,gap<=allowed ? "confirmed" : "contradicted");
        }
        check={};
    }
    if(minute%21==0 && !inCorner() && (prison_.place==PublicPlace::Dining || prison_.place==PublicPlace::Common) &&
       cs.invitation.actor<0 && prison_.plate<0 && theft_.item<0 && socialRandom(1000)<10) {
        const auto actors=scenePeople();
        if(!actors.empty()) {
            const int id=actors[socialRandom(unsigned(actors.size()))];
            const auto& person=cs.contacts[id];
            const int reason=int(socialRandom(meetingNames.size()));
            const int motive=person.personality==Hotheaded && person.regard<4 && socialRandom(100)<48 ? 3 : reason;
            cs.invitation={id,reason,motive,tick_+28*minuteSteps()};
            contactSpeech(id,"invite_incoming",meetingNames[reason]);
        }
    }
    if(encounters_.used && minute%17==0 && subtitle_.expires<=tick_ && hasCompany()) {
        for(int id:scenePeople()) if(proposesEscape(id)) {contactSpeech(id,"crew_offer");break;}
    }
    if(encounters_.used && minute%31==0 && hasCompany() && !inCorner() && subtitle_.expires<=tick_ &&
       cs.question.actor<0 && cs.invitation.actor<0) {
        auto nearby=scenePeople();
        if(!nearby.empty()) {
            const unsigned turn=unsigned(calendarDay()*47+minute/31)+seed_;
            const int actor=nearby[turn%nearby.size()];
            if(turn%4==0) {
                int topic=int(turn%infoNames.size());
                cs.question={actor,topic,tick_+18*minuteSteps()};
                contactSpeech(actor,"question",questText[topic]);
            } else if(turn%4==1 && !socialLife_.occasionalBids) contactSpeech(actor,"ask_items");
            else if(turn%4==2) contactSpeech(actor,"chat");
        }
    }
    if(minute%29==0 && subtitle_.expires<=tick_ && (inCorner() || countWatching()>0)) {
        const std::string cue=inCorner() ? "eli_private" : "eli_watched";
        const auto& lines=writing_->communityWords.at(cue);
        const auto& words=lines[(seed_+sceneVoiceUses_[cue]++)%lines.size()];
        subtitle_={"","Eli",words,tick_+245};
    }
    if(socialLife_.enabled) socialMinute(minute);
    if(minute%45!=0) return;
    for(int id=inmateCount;id<actorCount;++id) {
        auto& officer=cs.contacts[id];
        if(!officer.onRoster) continue;
        const bool working=minute>=420 && minute<=1270;
        officer.energy=std::clamp(officer.energy+(working ? -2 : 7)+int(socialRandom(4)),0,100);
        officer.focus=std::clamp((officer.focus*3+officer.energy)/4+int(socialRandom(5))-2,10,100);
        officer.morale=std::clamp(officer.morale+(prison_.lockdown ? -3 : officer.energy>50 ? 1 : -1),0,100);
    }
    for(int id=0;id<inmateCount;++id) {
        auto& p=prison_.people[id];
        auto& c=cs.contacts[id];
        if(!p.alive()) continue;
        for(int i=0;i<int(Goods::Count);++i) if(food(Goods(i)) && c.possessions[i]>0 && p.hunger<3800) {
            --c.possessions[i];p.hunger=std::min(10000,p.hunger+1400);p.thirst=std::min(10000,p.thirst+220);break;
        }
        if(minute%180==0 && p.earnings>=2 && !p.penalty && !prison_.lockdown && socialRandom(100)<14) {
            int i=int(socialRandom(int(Goods::WorkshopToken)));
            if(c.possessions[i]<3) {++c.possessions[i];p.earnings-=2;prison_.wallet+=2;}
        }
    }
}
}

namespace wd {
int Game::countWatching() const {
    const auto actors=scenePeople();
    return int(std::count_if(actors.begin(),actors.end(),[&](int id){
        return isWarden(id) && (!inCorner() || id==cornerGuest());
    }));
}
void Game::setupTheftChallenge(int rank) {
    constexpr std::array ends{2,4,5,8,8,8};
    const int scope=ends[std::clamp(rank,0,5)];
    theft_.challenge=1+int(socialRandom(scope));
    if(rank>=4 && theft_.challenge<3) theft_.challenge+=3;
    if(socialRandom(100)<33) theft_.challenge=9+int(socialRandom(3));
    if(theft_.challenge==9) {theft_.length=std::max(3,rank);theft_.deadline+=60;}
    if(theft_.challenge==10) {theft_.reveal=theft_.started+19;theft_.deadline-=12;}
    if(theft_.challenge==5 && theft_.length%2) --theft_.length;
    for(int i=0;i<theft_.length;++i) theft_.sequence[i]=int(socialRandom(4));
    auto& rivals=communityState_.rivals;
    rivals={};
    for(int actor:scenePeople()) {
        if(isWarden(actor)) continue;
        const auto& resident=prison_.people[actor];
        const int greed=communityState_.contacts[actor].personality==Businesslike ? 4 : 0;
        const int opportunity=resident.hunger<5300 ? 8 : 4;
        if(socialRandom(100)<unsigned(opportunity+greed)) {
            const auto rival=std::find_if(rivals.begin(),rivals.end(),[](Rival r){return r.actor<0;});
            if(rival==rivals.end()) break;
            const auto time=theft_.deadline-theft_.reveal;
            *rival={actor,theft_.reveal+time*(47+socialRandom(73))/100};
        }
    }
}
int Game::theftAnswer() const {
    const auto& s=theft_;
    const int rank=communal_ ? s.rank : tradeItems.at(s.item).risk;
    const int i=s.entered;
    switch(s.challenge) {
        case 1: return s.sequence[i];
        case 2: return s.sequence[s.length-i-1];
        case 3: return (s.sequence[i]+1)%4;
        case 4: return (s.sequence[s.length-i-1]+1)%4;
        case 5: return s.sequence[i^1];
        case 6: return (s.sequence[i]+i%2+1)%4;
        case 7: return s.sequence[(i+s.length-1)%s.length];
        case 8: return (s.sequence[s.length-i-1]+i%2+1)%4;
        case 9: case 10: return s.sequence[i];
        case 11: return (s.sequence[i]+3)%4;
        default: {
            const int position=rank>=3 ? s.length-i-1 : i;
            return (s.sequence[position]+(rank>=4 ? 1 : 0)+(rank>=5 && i%2 ? 1 : 0))%4;
        }
    }
}
bool Game::theftBeatOpen() const {
    const auto beat=(tick_-theft_.reveal)%16;
    return beat>=2 && beat<=(theft_.rank>=4 ? 9 : 12) && (tick_-theft_.reveal)/16!=theft_.lastBeat;
}
std::string_view Game::theftInstructions() const {
    constexpr std::array rules{"", "Repeat the symbols in order.", "Repeat the symbols in reverse order.",
        "Keep the order. Move each symbol one place forward.", "Reverse the order. Move each symbol one place forward.",
        "Swap the first and second symbols in each pair.", "Keep the order. Shift the symbols forward by one, then two, alternating.",
        "Move the final symbol to the front. Keep the remaining symbols in order.",
        "Reverse the order. Shift forward by one, then two, alternating.",
        "Press the displayed symbol when the cue says Now.", "Find each displayed symbol before the timer expires.",
        "Keep the order. Move each symbol one place back."};
    return rules.at(theft_.challenge);
}
bool Game::rivalWon() {
    const auto& rivals=communityState_.rivals;
    const auto early=std::min_element(rivals.begin(),rivals.end(),[](Rival a,Rival b) {
        if(a.actor<0) return false;
        return b.actor<0 || a.finish<b.finish;
    });
    if(early==rivals.end() || early->actor<0 || tick_<early->finish || tick_>=theft_.deadline) return false;
    const auto loot=prison_.theftReward;
    if(loot.type==LootType::Food) {
        if(prison_.foodStock[loot.item]>0) --prison_.foodStock[loot.item];
        auto& p=prison_.people[early->actor];
        p.hunger=std::min(10000,p.hunger+foods[loot.item].hunger);
    } else if(loot.type==LootType::Property) {
        if(prison_.property[loot.item]>0) --prison_.property[loot.item];
        const int kind=loot.item==1 ? int(Goods::Sketchbook) : loot.item==2 ? int(Goods::Puzzle) :
            loot.item==3 ? int(Goods::Primer) : int(Goods::Comb);
        auto& item=communityState_.contacts[early->actor].possessions[kind];
        item=std::min(6,item+1);
    } else if(loot.type==LootType::Trade && prison_.goods[loot.item]>0) {
        --prison_.goods[loot.item];++prison_.people[early->actor].supplies;
    }
    prison_.exposed[prison_.lootPlace][prison_.lootSlot]={};
    if(operations_ && countWatching()>0 && serviceRandom(100)<28) {
        markCaught(early->actor);
        prison_.people[early->actor].penalty=85;
    }
    theft_={};prison_.theftReward={};
    log(Kind::RivalTookItem,{},early->actor);
    contactSpeech(early->actor,"rival_won");
    communityState_.rivals={};
    return true;
}
}

namespace wd {
void Game::sendSalesOffer(int item,int price,bool fitting) {
    auto& cs=communityState_;
    cs.lastExchange=tick_+100;
    const auto& name=fitting ? cellUpgrades[item].name : properties[item].name;
    const int listPrice=fitting ? cellUpgrades[item].price : properties[item].price;
    const bool consumable=!fitting && properties[item].consumed;
    const int sample=int(socialRandom(inmateCount));
    for(int i=0;i<7;++i) {
        const int id=(sample+i*5)%inmateCount;
        auto& p=prison_.people[id];
        if(!p.alive() || p.penalty || p.earnings<price) continue;
        const auto& c=cs.contacts[id];
        const int demand=std::clamp(46+c.regard/5+(consumable ? (7200-p.hunger)/160 : (6000-p.mood)/210)-
            (price>std::max(1,listPrice*3/4) ? 43 : 0),3,92);
        if(socialRandom(100)>=unsigned(demand)) continue;
        credits_+=price;p.earnings-=price;
        if(fitting) upgrades_.reset(item); else --inventory_[item];
        if(consumable) ++p.supplies;
        else {
            auto& asset=cs.contacts[id].possessions[int(Goods::Puzzle)+item%6];
            asset=std::min(6,asset+1);
        }
        setContactRegard(id,price<listPrice/2 ? 6 : 2);
        contactSpeech(id,"sale_cell",std::string(name));
        subtitle_.speaker="Duty desk";contactLabel_="Duty desk";
        log(Kind::PersonalExchange,{},id);
        return;
    }
    contactSpeech(inmateCount,"sale_unsold");
}
void Game::developer(DevAction action,int subject,int value) {
    if(!community_ || phase_!=Phase::Playing || subject<0 || subject>=64 ||
       value< -10000 || value>10000 || action<DevAction::Credits || action>=DevAction::Count) return;
    const bool legal=[&] {
        switch(action) {
            case DevAction::Food: case DevAction::Stock: return subject<foodCount;
            case DevAction::Item: return subject<int(properties.size());
            case DevAction::Supply: return subject<int(Supply::Count);
            case DevAction::Token: return subject<int(tradeItems.size());
            case DevAction::Permit: return subject<int(premiumJobs.size()) && (value==0 || value==1);
            case DevAction::Upgrade: return subject<int(CellUpgrade::Count) && (value==0 || value==1);
            case DevAction::Need: return subject<int(Need::Count);
            case DevAction::Kill: return subject<actorCount || subject==63;
            case DevAction::Release: case DevAction::Trust: case DevAction::ActorHealth: return subject<actorCount;
            case DevAction::Hire: return subject<actorCount;
            default: return true;
        }
    }();
    if(!legal) return;
    input_.push_back({tick_,Action::Count,21,(int(action)*64+subject)*20001+value+10000});
    auto& cs=communityState_;
    const auto remove=[&](int id,bool released) {
        auto& c=cs.contacts[id];
        if(!c.onRoster) return;
        c.onRoster=false;
        if(isWarden(id)) ++cs.staffChanges;
        else {
            prison_.people[id].health=0;
            (released ? cs.releases : cs.removals)++;
            cs.lastDeparture=id;cs.lastDepartureKind=int(released);
        }
    };
    switch(action) {
        case DevAction::Credits: credits_=std::clamp(credits_+value,0,99999);break;
        case DevAction::Food: prison_.pantry[subject]=std::clamp(prison_.pantry[subject]+value,0,99);break;
        case DevAction::Item: inventory_[subject]=std::clamp(inventory_[subject]+value,0,99);break;
        case DevAction::Supply: supplies_[subject]=std::clamp(supplies_[subject]+value,0,99);break;
        case DevAction::Upgrade: upgrades_.set(subject,value!=0);break;
        case DevAction::Token: tradeStock_[subject]=std::clamp(tradeStock_[subject]+value,0,9);break;
        case DevAction::Permit: licences_.set(subject,value!=0);break;
        case DevAction::ShiftSlots: prison_.nextSlots=std::clamp(value,1,3);break;
        case DevAction::Need: needs_[subject]=std::clamp(value,0,10000);break;
        case DevAction::Health: health_=std::clamp(value,0,10000);break;
        case DevAction::Mood: mood_=std::clamp(value,0,10000);break;
        case DevAction::Distress: shaken_=std::clamp(value,0,10000);break;
        case DevAction::Kill:
            if(subject==63) for(int id=0;id<actorCount;++id) remove(id,false);
            else remove(subject,false);
            break;
        case DevAction::Release: remove(subject,true);break;
        case DevAction::Hire:
            stockContact(subject,false);
            if(isWarden(subject)) ++cs.staffChanges;
            else {++cs.arrivals;cs.lastArrival=subject;}
            break;
        case DevAction::ActorHealth:
            if(value<=0) remove(subject,false);
            else if(isWarden(subject)) cs.contacts[subject].energy=std::clamp(value/100,1,100);
            else if(cs.contacts[subject].onRoster) prison_.people[subject].health=std::min(10000,value);
            break;
        case DevAction::Trust: cs.contacts[subject].regard=std::clamp(value,-100,100);break;
        case DevAction::Lockdown:
            prison_.lockdown=value>0;
            if(prison_.lockdown) {
                theft_={};cs.rivals={};
                if(shift_.job!=Action::Count && task_.request.id) cutTask();
                prison_.place=PublicPlace::Cell;prison_.plate=-1;
                prison_.queued=false;prison_.mealReady=false;marketStage_=MarketStage::Away;
            }
            break;
        case DevAction::Stock: prison_.foodStock[subject]=std::clamp(value,0,250);break;
        case DevAction::Fund: prison_.wallet=std::clamp(prison_.wallet+value,0,99999);break;
        default: break;
    }
}
std::vector<std::string> Game::developerStatus(std::string_view scope) const {
    std::vector<std::string> lines;
    if(scope=="items") {
        for(int i=0;i<foodCount;++i)
            lines.push_back("Food "+std::to_string(i)+"  "+foods[i].name+" / pantry "+std::to_string(prison_.pantry[i])+
                " / prison "+std::to_string(prison_.foodStock[i])+" / appeal "+std::to_string(prison_.dishAppeal[i]));
        for(unsigned i=0;i<properties.size();++i)
            lines.push_back("Item "+std::to_string(i)+"  "+properties[i].name+" / own "+std::to_string(inventory_[i]));
        for(unsigned i=0;i<supplies.size();++i)
            lines.push_back("Supply "+std::to_string(i)+"  "+supplies[i].name+" / own "+std::to_string(supplies_[i]));
        for(unsigned i=0;i<tradeItems.size();++i)
            lines.push_back("Trade "+std::to_string(i)+"  "+tradeItems[i].name+" / own "+std::to_string(tradeStock_[i]));
    } else if(scope=="upgrades") {
        for(unsigned i=0;i<cellUpgrades.size();++i)
            lines.push_back(std::to_string(i)+"  "+cellUpgrades[i].name+(installed(CellUpgrade(i)) ? " / installed" : ""));
    } else if(scope=="needs") {
        for(unsigned i=0;i<needs_.size();++i)
            lines.push_back(std::to_string(i)+"  "+std::string(needLabels[i])+" / "+std::to_string(needs_[i]));
    } else if(scope=="people") {
        for(int i=0;i<actorCount;++i) {
            const auto& c=communityState_.contacts[i];
            const auto& p=prison_.people[isWarden(i) ? 0 : i];
            std::ostringstream out;
            out<<i<<"  "<<personName(i)<<"  "<<(c.onRoster ? "" : "(away) ")<<voiceNames[c.personality]
               <<"  trust "<<c.regard<<"  confidence "<<c.courage<<"  honesty "<<c.honesty;
            if(isWarden(i)) out<<"  attention "<<c.focus<<"  energy "<<c.energy<<"  mood "<<c.morale<<"  credits "<<c.credits;
            else out<<"  HP "<<p.health<<"  food "<<p.hunger<<"  water "<<p.thirst<<"  sleep "<<p.rest<<"  mood "<<p.mood
                <<"  distress "<<p.distress<<"  credits "<<p.earnings;
            out<<"  stock";
            for(int j=0;j<int(Goods::Count);++j) if(c.possessions[j]>0) out<<" "<<j<<"x"<<c.possessions[j];
            lines.push_back(out.str());
        }
    } else {
        lines.push_back(clock()+"  Wallet "+std::to_string(credits_)+"  Health "+std::to_string(health_)+"  Mood "+std::to_string(mood_)+"  Distress "+std::to_string(shaken_));
        lines.push_back("Prison reserves "+std::to_string(prison_.wallet)+"  Portions stored "+std::to_string(estimateTruth(2))+
            "  Residents "+std::to_string(estimateTruth(0))+"  Wardens "+std::to_string(estimateTruth(1)));
        lines.push_back("Next funding day "+std::to_string(communityState_.nextFundingDay+1)+
            "  Arrivals "+std::to_string(communityState_.arrivals)+"  Departures "+std::to_string(estimateTruth(4))+
            "  Lockdown "+std::string(prison_.lockdown ? "on" : "off"));
    }
    return lines;
}
}
