#include "sim.hpp"
#include <sstream>

namespace wd {
using A=Action;
using N=Need;
using U=CellUpgrade;
const std::array<TradeItem,10> tradeItems{{
    {"Indexing manual","Qualifies Eli for the archive and the order desk.",7,0},
    {"Sample kit","Required for the greenhouse lab.",11,0},
    {"Account card","Canteen ledger training.",12,0},
    {"Test badge","Required by the audio bench. Workshop stock only.",-1,2},
    {"Upholstery pattern","Required for the upholstery workshop.",16,1},
    {"Shift voucher","Trade for an additional shift today.",6,0},
    {"Supply stamp","Trade with credits for an extra shift.",4,0},
    {"Restricted board","Trade for a voucher or retain as contraband. Workshop stock only.",-1,3},
    {"Master docket","Order certification credential. Workshop stock only.",-1,4},
    {"Workshop token","Earned through work or found on stock shelves.",-1,1}
}};
const std::array<Licence,6> licences{{{0,0},{1,8},{2,15},{3,6},{4,14},{-1,29}}};
namespace {
constexpr Tick travelTicks=88;
unsigned mixSeed(unsigned n) {
    n^=n>>16;n*=0x7feb352du;n^=n>>15;n*=0x846ca68bu;return n^(n>>16);
}
std::string hours(int minutes) {
    const int hour=minutes/60, minute=minutes%60;
    return (hour<10 ? "0" : "")+std::to_string(hour)+":"+(minute<10 ? "0" : "")+std::to_string(minute);
}
constexpr auto marks=std::array{"Circle","Diamond","Bar","Cross"};
constexpr std::array lethalNeeds{N::Hydration,N::Food,N::Sleep,N::Warmth};
constexpr std::array limits{3390,2420,1770,1800};
constexpr std::array causes{"water deficit","lack of food","prolonged sleep loss","prolonged cold","illness"};
}
ShopHours Game::shopHours(Tick day) const {
    if(communal_) {const auto hours=dailyPlan(day).shop;return {hours.open,hours.close};}
    const auto week=unsigned(day/7), weekday=unsigned(day%7);
    const auto pattern=mixSeed(seed_+week*7919u+weekday*173u);
    if(day==0) return {630,960};
    if(weekday==((week+5)%7) || (weekday!=0 && pattern%7==0)) return {};
    const int open=540+int((pattern>>8)%10)*30;
    return {open,open+120+int((pattern>>16)%5)*30};
}
bool Game::shopOpen() const {
    if(communal_) return facilityOpen(PublicPlace::Shop);
    const auto schedule=shopHours(calendarDay());
    const int minute=int((480+tick_/minuteSteps())%1440);
    return schedule.open>=0 && minute>=schedule.open && minute<schedule.close;
}
std::string Game::shopSchedule() const {
    std::ostringstream text;
    const Tick current=calendarDay(), first=current-current%7;
    text<<"Canteen timetable / Week "<<(first/7+1)<<"\n";
    for(Tick d=first;d<first+7;++d) {
        const auto schedule=shopHours(d);
        text<<"Day "<<d+1<<"  /  "<<(schedule.open<0 ? std::string("Closed") : hours(schedule.open)+" to "+hours(schedule.close));
        if(d==current) text<<"  /  Today";
        text<<"\n";
    }
    return text.str();
}
std::string Game::shopBarrier() const {
    if(!enterprise_ || phase_!=Phase::Playing) return "Begin a sentence to visit the shop.";
    if(communal_) {if(const auto reason=facilityBarrier(PublicPlace::Shop);!reason.empty()) return reason;}
    if(confined()) return "Canteen visits are suspended during confinement.";
    if(tick_<banUntil_) return "Shopping suspended until "+timestamp(banUntil_,minuteSteps())+".";
    if(!shopOpen()) return "The counter is closed. Check the weekly timetable.";
    if(escapeRoute_>=0 || isJob(shift_.job) || visit_.stage!=Stage::Idle || task_.request.id || pending_)
        return "Visit when Eli is free in the cell.";
    return {};
}
std::string Game::tradeBarrier() const {
    if(!enterprise_) return {};
    if(!shopping() || !shopOpen() || tick_<banUntil_) return communal_ ? "Visit the shop while the counter is open." : "Visit the canteen while the counter is open.";
    return {};
}
float Game::marketGesture(float alpha) const { return saturate((float(tick_-tradedAt_)+alpha)/51.f); }
float Game::marketTravel(float alpha) const { return saturate((float(tick_-marketSince_)+alpha)/travelTicks); }
void Game::visitShop(bool enter) {
    if(phase_!=Phase::Playing || !enterprise_ ||
        (enter ? marketStage_!=MarketStage::Away || !shopBarrier().empty() : !shopping())) return;
    input_.push_back({tick_,A::Count,9,int(enter)});
    marketStage_=enter ? MarketStage::Entering : MarketStage::Leaving;
    marketSince_=tick_;
}
void Game::buyTradeItem(int item) {
    if(!enterprise_ || phase_!=Phase::Playing || !tradeBarrier().empty() || item<0 || item>=int(tradeItems.size())) return;
    const auto& good=tradeItems[item];
    if(!vendorAvailable(2,item) || good.price<0 || credits_<good.price || (item<5 && tradeStock_[item]) || tradeStock_[item]>=9) return;
    input_.push_back({tick_,A::Count,10,item}); credits_-=good.price; ++tradeStock_[item];
    if(communal_) {--prison_.goods[item];prison_.wallet+=good.price;}
    log(Kind::TradeItem,{},item);
}
bool Game::licensed(A job) const {
    const int i=jobIndex(job)-int(jobs.size());
    if(i<0 || job==A::WasteCollection) return true;
    const auto& req=licences.at(i);
    const bool hasGear=req.item<0 || tradeStock_[req.item]>0;
    const bool hasPermit=req.fee==0 || licences_.test(i) || (job==A::Quality && tradeStock_[8]>0);
    return enterprise_ && hasGear && hasPermit;
}
std::string Game::licenceBarrier(A job) const {
    const int i=jobIndex(job)-int(jobs.size());
    if(i<0 || !enterprise_) return "This assignment is unavailable.";
    if(licensed(job)) return "Assignment unlocked.";
    const auto& req=licences.at(i);
    if(req.item>=0 && !tradeStock_[req.item]) return std::string("Requires ")+tradeItems[req.item].name+".";
    if(!tradeBarrier().empty()) return tradeBarrier();
    if(credits_<req.fee) return "The permit costs "+std::to_string(req.fee)+" credits.";
    return {};
}
void Game::buyLicence(int job) {
    if(job<0 || job>=int(premiumJobs.size()) || !licenceBarrier(premiumJobs[job]).empty() || !shopping()) return;
    input_.push_back({tick_,A::Count,11,job}); credits_-=licences[job].fee; licences_.set(job);
    log(Kind::Permit,{premiumJobs[job],0},licences[job].fee);
}
int Game::shiftsLeft() const {
    return enterprise_ ? std::max(0,1+extraQuotas_-(workedToday() ? shiftsUsed_ : 0)) : int(!workedToday());
}
std::string Game::quotaBarrier(int offer) const {
    if(!enterprise_ || offer<0 || offer>3 || phase_!=Phase::Playing) return "This offer is unavailable.";
    if(!tradeBarrier().empty()) return tradeBarrier();
    if(operations_ ? service_.priorityChits>=3 : communal_ ? prison_.nextSlots>=3 : extraQuotas_>=2) return "The extra-shift limit has been reached.";
    if(offer==0 && credits_<7) return "Requires seven credits.";
    if(offer==1 && !tradeStock_[5] && !tradeStock_[9]) return "Requires a Shift voucher or Workshop token.";
    if(offer==2 && (credits_<3 || !tradeStock_[6])) return "Requires three credits and a Supply stamp.";
    if(offer==3 && !tradeStock_[7]) return "Requires a Restricted board.";
    return {};
}
void Game::acquireQuota(int offer) {
    if(!quotaBarrier(offer).empty()) return;
    input_.push_back({tick_,A::Count,12,offer});
    if(offer==0) credits_-=7;
    if(offer==1) --tradeStock_[tradeStock_[5] ? 5 : 9];
    if(offer==2) {credits_-=3;--tradeStock_[6];}
    if(offer==3) --tradeStock_[7];
    if(operations_) ++service_.priorityChits;
    else if(communal_) ++prison_.nextSlots; else ++extraQuotas_;
    log(Kind::Quota,{},offer);
}
int Game::workLoot() const {
    if(!enterprise_ || phase_!=Phase::Playing || shift_.stage!=ShiftStage::Working || shift_.waitingForDoctor ||
        theftUsed_ || !task_.request.id) return -1;
    constexpr std::array loot{5,6,1,3,2,4,0,7,3,9,0,7,6,8,4,8};
    const auto item=loot.at(jobIndex(shift_.job));
    return tradeStock_[item]<(item<5 || item==8 ? 1 : 9) ? item : -1;
}
void Game::beginTheft(int slot) {
    if(communal_) {preparePublicTheft(slot);return;}
    const int item=workLoot();
    if(item<0) return;
    input_.push_back({tick_,A::Count,13,0});
    theftUsed_=true;
    const int rank=tradeItems[item].risk;
    theft_={item,0,0,tick_,tick_+32+rank*7,tick_+179-rank*10};
    theft_.length=3+rank;
    for(int i=0;i<theft_.length;++i) theft_.sequence[i]=int(random(marks.size()));
    log(Kind::TheftStarted,{shift_.job,0},item);
}
void Game::chooseTheft(int symbol) {
    if(phase_!=Phase::Playing || theft_.item<0 || tick_<theft_.reveal || symbol<0 || symbol>=int(marks.size())) return;
    input_.push_back({tick_,A::Count,14,symbol});
    const auto rank=communal_ ? theft_.rank : tradeItems[theft_.item].risk;
    if(symbol==theftAnswer() && (theft_.challenge!=9 || theftBeatOpen())) {
        if(theft_.challenge==9) theft_.lastBeat=int((tick_-theft_.reveal)/16);
        if(++theft_.entered==theft_.length) finishTheft(true);
    } else if(++theft_.mistakes>(rank<2 ? 1 : 0)) finishTheft(false);
}
void Game::finishTheft(bool success) {
    if(communal_) {resolvePublicTheft(success);return;}
    const int item=theft_.item;
    if(item<0) return;
    theft_={};
    if(success) {
        ++tradeStock_[item];log(Kind::TheftTaken,{shift_.job,0},item);
        enterpriseSpeech("theft_good"); return;
    }
    log(Kind::TheftCaught,{shift_.job,0},item);
    applySanction(tradeItems[item].risk);
    enterpriseSpeech("theft_bad");
}
void Game::applySanction(int severity) {
    const int swing=int(random(19))-9;
    const int category=std::clamp(severity-1+int(random(3)),0,4);
    if(task_.request.id) cutTask();
    switch(Sanction(category)) {
        case Sanction::Fine: {
            const int debit=std::min(credits_,4+severity*3+std::max(0,swing/3));
            credits_-=debit;log(Kind::Fine,{},debit);break;
        }
        case Sanction::Shopping:
            banUntil_=std::max(banUntil_,tick_+(120+severity*115+swing*5)*minuteSteps());
            log(Kind::ShoppingBan,{},int((banUntil_-tick_)/minuteSteps()));break;
        case Sanction::Meals:
            rationDay_=calendarDay();rationLimit_=severity>=3 ? 0 : 1;
            log(Kind::RationsLost,{},rationLimit_);break;
        case Sanction::Injury: {
            const int injury=620+severity*470+swing*25;
            health_=std::max(0,health_-injury); if(health_==0) decisiveDamage_=injury;
            log(Kind::Fine,{},-injury);break;
        }
        case Sanction::Booth:
            isolationUntil_=tick_+(105+severity*55+swing*6)*minuteSteps();
            shift_={}; resident_=residentHome; facing_=.18f;
            log(Kind::Isolation,{},int((isolationUntil_-tick_)/minuteSteps()));break;
    }
    shaken_=std::min(10000,shaken_+650+severity*260);
}
void Game::updateEnterprise() {
    if(tick_%minuteSteps()==0) {
        const Tick day=calendarDay();
        const auto minute=(480+tick_/minuteSteps())%1440;
        if(minute==0) {
            extraQuotas_=0;
            if(!communal_ && day%7==0) {log(Kind::ShopSchedule,{},int(day/7));enterpriseSpeech("schedule","Duty desk");}
        }
    }
    if((marketStage_==MarketStage::Entering || marketStage_==MarketStage::Leaving) && tick_-marketSince_>=travelTicks) {
        marketStage_=marketStage_==MarketStage::Entering && shopOpen() ? MarketStage::Inside : MarketStage::Away;
        if(shopping()) {log(Kind::ShopEntered);if(communal_) prison_.theftUsed=false;}
    }
    if(shopping() && !shopOpen() && atlas_.room<0) {
        if(operations_) serviceSpeech("venue_close","Duty desk");
        marketStage_=MarketStage::Leaving;marketSince_=tick_;
    }
    if(theft_.item>=0 && community_) rivalWon();
    if(theft_.item>=0 && (tick_>=theft_.deadline ||
        (communal_ ? (theft_.source<facilityJobs && shift_.stage!=ShiftStage::Working) ||
            (theft_.source==facilityJobs+2 && !shopping()) : shift_.stage!=ShiftStage::Working))) finishTheft(false);
    if(isolationUntil_==tick_) {log(Kind::IsolationEnded);
        if(operations_) beginSceneExit(true); else enterpriseSpeech("return");
    }
}
bool Game::wants(N need) const {
    switch(need) {
        case N::Novelty: case N::Companionship: case N::Autonomy: case N::Quiet: case N::Purpose:
        case N::Expression: case N::Focus: case N::Confidence: case N::Learning: case N::Outdoors: return true;
        default: return false;
    }
}
int Game::expectations() const {
    return enterprise_ ? std::min<Tick>(7,1+tick_/(1440*minuteSteps())/2) : 0;
}
void Game::updateWellbeing(int critical,int care,bool resting) {
    for(unsigned i=0;i<lethalNeeds.size();++i) if(need(lethalNeeds[i])<limits[i]) ++criticalMinutes_[i];
    if(illness_>5200) ++criticalMinutes_.back();
    if(critical>=2) ++neglectedMinutes_;
    if(confined()) {
        for(auto n:{N::Novelty,N::Autonomy,N::Companionship,N::Privacy}) relief(n,-23);
        shaken_=std::min(10000,shaken_+26);
    } else if(shift_.job==A::Count && marketStage_==MarketStage::Away && !resting) {
        for(auto n:{N::Novelty,N::Autonomy,N::Purpose,N::Expression,N::Focus}) relief(n,-expectations()*2);
        for(const auto& [u,n]:{std::pair{U::Hooks,N::Tidiness},{U::Stool,N::Posture},{U::Tray,N::Rhythm},
            {U::Rug,N::Warmth},{U::Plant,N::Outdoors},{U::Bookshelf,N::Learning},{U::AirFilter,N::Ventilation},
            {U::Armchair,N::Bedding},{U::Soundproof,N::Quiet}}) if(installed(u)) relief(n,n==N::Quiet ? 13 : 9);
        if(installed(U::Television) || installed(U::Tape) || installed(U::Records)) relief(N::Novelty,4);
    }
    if(mood_<3800 && (care<5700 || need(N::Companionship)<3800 || confined()))
        shaken_=std::min(10000,shaken_+9+(3800-mood_)/230);
    if(visit_.stage==Stage::Assessment || visit_.stage==Stage::Treatment || visit_.stage==Stage::Leaving) {
        shaken_=std::max(0,shaken_-40);
        if(crisisMinutes_>=20) {crisisMinutes_=8;log(Kind::CrisisEased);}
    }
    const bool vulnerable=(mood_<2250 && shaken_>6750) && !resting &&
        visit_.stage!=Stage::Assessment && visit_.stage!=Stage::Treatment && visit_.stage!=Stage::Leaving;
    if(!vulnerable) {
        crisisMinutes_=std::max(0,crisisMinutes_-3);
        return;
    }
    ++crisisMinutes_;
    if(crisisMinutes_==20 || crisisMinutes_==50) {log(Kind::Crisis);enterpriseSpeech("crisis");}
    if(health_>0 && escapeRoute_<0 && crisisMinutes_>=80 && crisisMinutes_%10==0 &&
       random(1000)<unsigned(std::clamp((2250-mood_)/16+(shaken_-6750)/36,15,220))) {
        crisisDeath_=true;health_=0;
    }
}
void Game::enterpriseSpeech(std::string_view topic,std::string_view speaker) {
    std::string key(topic);
    if(topic=="happy" || topic=="low" || topic=="crisis") {
        const auto through=sceneVoiceUses_[key+"-rotation"]++%5;
        if(through) key+=std::to_string(through+1);
    }
    const auto& words=writing_->enterpriseWords.at(key);
    auto& used=sceneVoiceUses_[key];
    const auto selection=(seed_+used++)%words.size();
    subtitle_={"e9_"+key+"_"+std::to_string(selection),std::string(speaker),words[selection],tick_+std::max<Tick>(145,words[selection].size()*2)};
}
std::string Game::doctorSummary() const {
    const auto phrase=[&](const char* key,unsigned salt)->const std::string& {
        const auto& pool=writing_->enterpriseWords.at(key);
        return pool[mixSeed(seed_+unsigned(tick_/minuteSteps())+salt*173u)%pool.size()];
    };
    std::ostringstream out;
    out<<(phase_==Phase::Executed ? "EXECUTION REPORT" : "DOCTOR'S DEATH REPORT")<<"\nEli Mercer / "<<clock()<<"\n\n";
    out<<phrase("doctor_open",1)<<"\n\n";
    if(phase_==Phase::Executed) out<<phrase("doctor_execution",2);
    else if(crisisDeath_) out<<phrase("doctor_crisis",3);
    else if(escapeRoute_>=0) out<<phrase("doctor_incident",4);
    else if(decisiveDamage_>0 && health_==0 && !neglectedMinutes_) out<<phrase("doctor_injury",5);
    else if(neglectedMinutes_) out<<phrase("doctor_compound",6);
    else if(illness_>5200) out<<phrase("doctor_illness",7);
    else out<<phrase("doctor_decline",8);
    out<<"\n\n";
    if(shift_.job!=A::Count) out<<"I recorded the workplace as "<<jobInfo(shift_.job).room<<".\n";
    else if(communal_ && phase_==Phase::Dead && escapeRoute_<0) {
        if(prison_.place==PublicPlace::Dining) out<<"I recorded the dining hall as his last location.\n";
        else if(prison_.place==PublicPlace::Common) out<<"I recorded the recreation court as his last location.\n";
        else if(inCorner()) out<<"I recorded the recess beside the shared rooms as his last location.\n";
        else if(shopping()) out<<"I recorded the shop counter as his last location.\n";
        if(prison_.incident>=0 && prison_.incidentKind==0 && decisiveDamage_>0)
            out<<"The duty record describes an injury involving "<<personName(prison_.incident)<<".\n";
    }
    if(field_.clock.motion.enabled && phase_==Phase::Dead) {
        const std::string_view note=escapeRoute_>=0 && plan_.runs>0 ? "gallery_doctor_incident" :
            need(N::Stamina)<2400 && !crisisDeath_ ? "gallery_doctor_fatigue" : "";
        if(!note.empty()) {
            const auto pool=writing_->communityWords.find(std::string(note));
            if(pool!=writing_->communityWords.end()) {
                const auto& lines=pool->second;
                out<<lines[(seed_+unsigned(tick_/minuteSteps()))%lines.size()]<<"\n\n";
            }
        }
    }
    if(phase_==Phase::Dead && escapeRoute_<0) {
        std::array<unsigned,5> order{0,1,2,3,4};
        std::stable_sort(order.begin(),order.end(),[&](auto a,auto b){return criticalMinutes_[a]>criticalMinutes_[b];});
        if(community_) {
            const auto recent=std::find_if(events_.rbegin(),events_.rend(),[&](const Event& e){
                return e.kind==Kind::SocialConfrontation && tick_-e.tick<minuteSteps()*180;
            });
            if(recent!=events_.rend()) {
                const auto& notes=writing_->communityWords.at("doctor_pressure");
                out<<notes[(seed_+recent->tick)%notes.size()]<<"\n";
            }
        }
        out<<phrase("doctor_evidence",9)<<"\n";
        for(auto i:order) if(criticalMinutes_[i]>0) out<<"   "<<causes[i]<<" / "<<criticalMinutes_[i]<<" accumulated game minutes\n";
        if(neglectedMinutes_) out<<"   Two or more severe readings overlapped for "<<neglectedMinutes_<<" game minutes.\n";
        if(!operations_) out<<"At the last check I recorded health at "<<health_/100<<"%, hydration at "<<need(N::Hydration)/100
           <<"%, food at "<<need(N::Food)/100<<"% and sleep at "<<need(N::Sleep)/100<<"%.\n";
        if(operations_ && crisisDeath_) out<<"The record describes sustained emotional distress and repeated crisis warnings.\n";
        else if(crisisDeath_) out<<"The record showed mood at "<<mood_/100<<"%, distress at "<<shaken_/100
           <<"%, and a prolonged stretch of crisis warnings before the outcome.\n";
        if(hasMedicalReport()) {out<<"\nLatest medical visit\n";writeMedicalVisit(out,medicalRecords_.back());}
        else out<<phrase("doctor_no_visit",10)<<"\n";
        out<<"\n"<<phrase(crisisDeath_ ? "doctor_crisis_followup" : "doctor_followup",11)<<"\n";
        if(!crisisDeath_ && criticalMinutes_[order[0]]>0) {
            constexpr std::array focus{"Start with regular water breaks and check Eli's response after a cup.",
                "Plan food breaks and check the portion count before a long shift.",
                "Protect time for sleep, with the lamp and radio off when they interfere.",
                "Close a cold draft and use bedding or heat when you can.",
                "Use medical care when symptoms begin to worsen, and space repeat calls when ordinary care is enough."};
            out<<focus[order[0]]<<"\n";
        }
    }
    return out.str();
}
}
