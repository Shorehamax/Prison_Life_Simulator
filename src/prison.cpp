#include "sim.hpp"
#include <sstream>

namespace wd {
using A=Action;
using N=Need;
const std::array<Food,foodCount> foods{{
    {"Porridge, pear and toast",FoodKind::Meal,4,2800,670,{0,8,1}},
    {"Egg, beans and toast",FoodKind::Meal,5,3300,350,{2,4,1}},
    {"Lentil stew and brown rice",FoodKind::Meal,5,3400,690,{4,0,6}},
    {"Chicken, carrots and potatoes",FoodKind::Meal,6,3700,390,{3,6,7}},
    {"Pasta with tomato and cheese",FoodKind::Meal,6,3500,420,{1,5,9}},
    {"Fish, peas and mashed potato",FoodKind::Meal,6,3500,520,{10,6,7}},
    {"Mushroom barley bake and greens",FoodKind::Meal,5,3300,550,{0,6,11}},
    {"Chickpea curry and flatbread",FoodKind::Meal,5,3600,540,{4,1,12}},
    {"Roast vegetables and couscous",FoodKind::Meal,5,3100,590,{6,0,12}},
    {"Beef, cabbage and potatoes",FoodKind::Meal,7,3900,410,{3,6,7}},
    {"Spinach frittata and beans",FoodKind::Meal,5,3250,420,{2,4,6}},
    {"Rice, tofu and peppers",FoodKind::Meal,5,3500,530,{0,4,12}},
    {"Yogurt, oats and berries",FoodKind::Meal,5,2700,720,{9,0,8}},
    {"Tomato and basil soup",FoodKind::Soup,2,1120,1520,{5,6,-1}},
    {"Chicken noodle soup",FoodKind::Soup,3,1420,1470,{3,1,-1}},
    {"Leek and potato soup",FoodKind::Soup,3,1600,1320,{6,7,-1}},
    {"Split pea soup",FoodKind::Soup,3,1550,1410,{4,6,-1}},
    {"Mushroom barley soup",FoodKind::Soup,3,1490,1410,{11,0,-1}},
    {"Carrot and ginger soup",FoodKind::Soup,2,1000,1520,{6,12,-1}},
    {"Minestrone",FoodKind::Soup,3,1650,1490,{5,4,1}},
    {"Rice pudding",FoodKind::Sweet,2,930,240,{0,9,-1}},
    {"Stewed plums",FoodKind::Sweet,2,750,410,{8,-1,-1}},
    {"Oat biscuit",FoodKind::Sweet,2,850,60,{0,1,-1}},
    {"Baked apple with cinnamon",FoodKind::Sweet,2,840,350,{8,12,-1}},
    {"Vanilla custard",FoodKind::Sweet,2,960,200,{9,2,-1}},
    {"Orange wedges",FoodKind::Sweet,2,640,580,{8,-1,-1}},
    {"Apple",FoodKind::Snack,2,1050,390,{8,-1,-1}},
    {"Wholemeal roll",FoodKind::Snack,2,1050,80,{1,-1,-1}},
    {"Crackers and cheese",FoodKind::Snack,3,1630,120,{1,9,-1}},
    {"Dried apricots",FoodKind::Snack,2,1040,130,{8,-1,-1}},
    {"Pear",FoodKind::Snack,2,880,460,{8,-1,-1}},
    {"Yogurt pot",FoodKind::Snack,3,1310,340,{9,-1,-1}}
}};
namespace {
constexpr std::array names{"Micah","Leon","Theo","Luis","Reuben","Dante","Jules","Anton","Isaac","Omar",
    "Milo","Pavel","Andre","Desmond","Simon","Benji","Malik","Drew","Noah","Tariq","Hugo","Rafa","Cal","Toby","Wes","Kofi"};
constexpr std::array tastes{"grains and porridge","bread or pasta","eggs","meat","pulses or tofu","tomato dishes",
    "vegetables","potatoes","fruit","dairy","fish","mushrooms","spiced food"};
constexpr std::array services{"Breakfast","Lunch","Dinner"};
constexpr int workGroup=0, diningGroup=facilityJobs, commonGroup=facilityJobs+1, shopGroup=facilityJobs+2;
unsigned mixed(unsigned value) {
    value^=value>>16;value*=0x7feb352du;value^=value>>15;value*=0x846ca68bu;return value^(value>>16);
}
A assignment(int i) {return i<int(jobs.size()) ? jobs.at(i) : premiumJobs.at(i-jobs.size());}
int hourMinute(Tick tick,Tick scale) { return int((480+tick/scale)%1440); }
std::string hour(int minute) {
    return (minute/60<10 ? "0" : "")+std::to_string(minute/60)+":"+(minute%60<10 ? "0" : "")+std::to_string(minute%60);
}
int mealIndex(const NoticeDay& plan,int minute) {
    for(int s=0;s<3;++s) if(plan.meals[s].contains(minute)) return s;
    return -1;
}
std::string timeRange(TimeWindow w) { return w ? hour(w.open)+" to "+hour(w.close) : "Closed"; }
int means(FoodKind kind) {
    if(kind==FoodKind::Meal) return 0;
    if(kind==FoodKind::Soup) return 1;
    return 2;
}
constexpr std::array<int,facilityJobs> workAssociated{0,4,26,6,27,4,0,7,3,9,0,1,2,8,4,8};
}
std::string_view prisonerName(int i) {return names.at(i);}
std::string_view lootName(Loot loot) {
    switch(loot.type) {
        case LootType::Trade: return tradeItems.at(loot.item).name;
        case LootType::Food: return foods.at(loot.item).name;
        case LootType::Property: return properties.at(loot.item).name;
        default: return "";
    }
}
unsigned Game::prisonRandom(unsigned bound) {
    prison_.rng=prison_.rng*1664525u+1013904223u;
    return (prison_.rng>>8)%bound;
}
NoticeDay Game::dailyPlan(Tick day) const {
    NoticeDay plan;
    if(community_ && phase_==Phase::Ready) return plan;
    if(operations_) {
        if(service_.next.day==day) return service_.next.plan;
        if(service_.today.day==day) return service_.today.plan;
    }
    const auto key=mixed(seed_^unsigned(day)*0x0196671bu);
    const auto week=unsigned(day/7), weekday=unsigned(day%7), weekly=mixed(seed_+week*34141u);
    std::array<unsigned,7> order{};
    for(unsigned i=0;i<7;++i) order[i]=i;
    std::sort(order.begin(),order.end(),[&](unsigned l,unsigned r){return mixed(weekly+l)<mixed(weekly+r);});
    auto position=unsigned(std::find(order.begin(),order.end(),weekday)-order.begin());
    auto shopDays=3u+weekly%3;
    auto commonDays=3u+(weekly>>11)%2;
    if(weekly%23==0) shopDays=2;
    if(weekly%31==0) commonDays=5;
    if(day==0 || position<shopDays) {
        const int start=610+int(key%13)*20;
        plan.shop={start,start+115+int((key>>10)%4)*20};
        if(day==0) plan.shop={640,920};
    }
    if(day==0 || ((position+3)%7)<commonDays) {
        const int start=830+int((key>>8)%16)*18;
        plan.common={start,start+55+int(key%3)*15};
    }
    if(day==0 || key%37!=0) {
        constexpr std::array starts{484,710,1065};
        for(int i=0;i<3;++i) {
            int open=starts[i]+int((key>>(i*6))%7)*5;
            if(day>0 && i==0) open-=58;
            plan.meals[i]={open,open+42+int((key>>(15+i*3))%3)*7+(operations_ ? 23 : 0)+(refinedServices() ? 18 : 0)};
        }
    }
    if(community_ && day>0 && plan.meals[0] && key%100<42) {
        plan.meals[(key>>21)%3]={};
        if(key%100<6) {
            const int other=((key>>21)%3+1)%3;
            plan.meals[other]={};
        }
    }
    const int risk=std::min<Tick>(11,2+day/7);
    if(day>1 && (key>>8)%100<unsigned(risk)) {
        plan.emergency=485+int((key>>15)%690);
        plan.kind=int((key>>18)%3);
    }
    if(day==0) return plan;
    for(int i=0;i<facilityJobs;++i) {
        const auto roll=mixed(key+unsigned(i)*0x9e3779b9u);
        const auto likelihood=i<4 ? 91 : i<10 ? 76 : 63-(i-10)*8;
        if((roll%100)>=unsigned(likelihood) && i!=0) continue;
        const int start=480+int((roll>>8)%43)*15;
        const auto a=assignment(i);
        plan.work[i]={start,start+int(info(a).duration/20)+8};
    }
    return arrangeServices(day,plan,false);
}
Tick Game::nextNoticeTick() const {
    if(!communal_) return -1;
    const Tick day=calendarDay();
    const int minute=1320+int(mixed(seed_+unsigned(day)*5623u)%55);
    return (day*1440+minute-480)*minuteSteps();
}
std::string Game::dailyNotice(Tick day) const {
    const auto plan=dailyPlan(day);
    const auto word=[&](const char* key,int salt)->const std::string& {
        const auto& pool=writing_->enterpriseWords.at(key);
        return pool[mixed(seed_+unsigned(day)*419u+unsigned(salt)*907u)%pool.size()];
    };
    std::ostringstream out;
    if(plan.renovation>=0) out<<"Works notice / "<<planTargets[plan.renovation]<<" passage renovation. Apply for the repair crew. The drawing changes after work is completed.\n";
    out<<"Day "<<day+1<<" / Duty desk\n";
    out<<word(day==0 ? "notice_intake" : "notice_open",1)<<" ";
    const int mealCount=int(std::count_if(plan.meals.begin(),plan.meals.end(),[](TimeWindow w){return bool(w);}));
    if(mealCount==0) out<<word("notice_no_meals",5)<<" ";
    else if(community_ && mealCount<3)
        out<<(mealCount==1 ? "The kitchen has staffing for one meal service. " : "The kitchen is running two services around its staffing rota. ");
    out<<word(plan.shop ? "notice_shop" : "notice_closed",2)<<" "
       <<word(plan.common ? "notice_common" : "notice_inside",3)<<" ";
    if(operations_) out<<"The duty desk reviews the morning forms before midnight. Read the list again after the evening checks.";
    else out<<word("notice_dispatch",4);
    out<<"\n\n";
    for(unsigned i=0;i<plan.meals.size();++i) out<<services[i]<<" / "<<timeRange(plan.meals[i])<<"\n";
    out<<"Shop / "<<timeRange(plan.shop)<<"\nCommon area / "<<timeRange(plan.common)<<"\n";
    if(atlas_.scheduledClinic) out<<"Infirmary / "<<timeRange(infirmaryHours(day))<<"\n";
    if(day==0) out<<(operations_ ? "First work forms go up around nine this morning.\n" : "Intake day. The first work bookings open this evening.\n");
    return out.str();
}
void Game::initPrison() {
    prison_.rng=mixed(seed_^0x4f51e67bu);
    for(int i=0;i<inmateCount;++i) {
        auto& inmate=prison_.people[i];
        inmate={2800+int(prisonRandom(4800)),4100+int(prisonRandom(4600)),5000+int(prisonRandom(4600)),
            4300+int(prisonRandom(4200)),int(prisonRandom(3400)),9500+int(prisonRandom(501)),
            int(prisonRandom(5)),0,0,1+int(prisonRandom(4))};
    }
    prison_.appetite.fill(7400);
    prison_.dishAppeal.fill(7100);
    prison_.plan=dailyPlan(0);
    distributeFunding();
    if(community_) initCommunity();
    if(operations_) initServices();
    refillLoot();
}
TimeWindow Game::infirmaryHours(Tick day) const {
    if(!operations_ || day<0) return {};
    if(!atlas_.scheduledClinic) return clinicHours;
    const auto week=unsigned(day/7),weekday=unsigned(day%7);
    const unsigned rota=mixed(seed_^0xdb61794du^week*9433u);
    const unsigned count=2+(rota%2);
    // Intake has a consultation so short sentences get a chance to see the nurse.
    const unsigned first=week ? (rota>>4)%7 : 0;
    const unsigned stride=2+(rota>>17)%3;
    for(unsigned n=0;n<count;++n) if((first+n*stride)%7==weekday) {
        const auto shift=mixed(rota+weekday*5917u);
        const int opens=600+15*int(shift%7);
        return {opens,opens+105+15*int((shift>>9)%3)};
    }
    return {};
}
bool Game::facilityOpen(PublicPlace place) const {
    if(!communal_ || prison_.lockdown) return false;
    const int minute=hourMinute(tick_,minuteSteps());
    if(place==PublicPlace::Corner) return community_ && communityState_.cornerOrigin!=PublicPlace::Corner &&
        communityState_.cornerOrigin!=PublicPlace::Cell && facilityOpen(communityState_.cornerOrigin);
    if(place==PublicPlace::Infirmary) return infirmaryHours(calendarDay()).contains(minute) ||
        (operations_ && prison_.place==place && visit_.clinic!=ClinicCare::None);
    if(place==PublicPlace::Showers) return operations_ && prison_.plan.shower.contains(minute);
    if(place==PublicPlace::Dining) return mealIndex(prison_.plan,minute)>=0;
    if(place==PublicPlace::Shop) return prison_.plan.shop.contains(minute);
    if(place==PublicPlace::Common || place==PublicPlace::Gym) return prison_.plan.common.contains(minute);
    return true;
}
std::string Game::facilityBarrier(PublicPlace place) const {
    if(!communal_ || phase_!=Phase::Playing) return "Begin a sentence first.";
    if(prison_.lockdown) return "Outside activity is suspended.";
    if(confined()) return "Eli cannot leave the holding booth.";
    if(shift_.job!=A::Count || escapeRoute_>=0 || visit_.stage!=Stage::Idle ||
        task_.request.id || pending_ || marketStage_!=MarketStage::Away || prison_.place!=PublicPlace::Cell)
        return "Eli must be free in his cell.";
    if(!facilityOpen(place)) return "Check the timetable for the next opening.";
    return {};
}
void Game::visitPublic(PublicPlace place) {
    if(phase_!=Phase::Playing || !communal_ || theft_.item>=0) return;
    if(place!=PublicPlace::Cell && place!=PublicPlace::Dining && place!=PublicPlace::Common && place!=PublicPlace::Showers && place!=PublicPlace::Infirmary && place!=PublicPlace::Gym) return;
    if(inCorner()) return;
    if(place==PublicPlace::Cell ? (prison_.place==PublicPlace::Cell || prison_.plate>=0 || (prison_.place==PublicPlace::Infirmary && visit_.stage!=Stage::Idle)) : !facilityBarrier(place).empty()) return;
    input_.push_back({tick_,A::Count,15,int(place)});
    if(place==PublicPlace::Cell) {
        if(operations_ && prison_.place==PublicPlace::Showers && task_.request.id) cutTask();
        beginSceneExit();
    }
    prison_.place=place;prison_.entranceTick=tick_;prison_.queued=false;prison_.mealReady=false;prison_.queueAhead=-1;
    prison_.interaction=-1;prison_.sports=false;prison_.socialUntil=0;
    prison_.theftUsed=false;
    if(place!=PublicPlace::Cell) {
        ++prison_.placeVisit;
        if(place!=PublicPlace::Showers && place!=PublicPlace::Infirmary) log(place==PublicPlace::Dining ? Kind::EnteredDining : Kind::EnteredCommon);
    }
}
int Game::planningSlots() const { return communal_ ? prison_.nextSlots : 1; }
bool Game::booked(int job,bool tomorrow) const {
    if(operations_) return job>=0 && job<serviceJobs && workCrew(job,tomorrow).eli;
    if(job<0 || job>=facilityJobs) return false;
    return (tomorrow ? prison_.tomorrow : prison_.today).test(job);
}
std::string Game::bookingBarrier(int job) const {
    if(operations_) return workApplicationBarrier(job,ApplyMode::Standard);
    if(!communal_ || phase_!=Phase::Playing || job<0 || job>=facilityJobs) return "Booking is unavailable.";
    if(prison_.noticeDay!=calendarDay()+1) return "The duty desk posts tomorrow's shifts late this evening.";
    if(booked(job)) return "This booking is final.";
    if(int(prison_.tomorrow.count())>=planningSlots()) return "Your available slots are already booked.";
    if(!licensed(assignment(job))) return activityAccess(assignment(job));
    const auto plan=dailyPlan(prison_.noticeDay);
    const auto slot=plan.work[job];
    if(slot.start<0) return "This assignment is closed tomorrow.";
    if(activityLevel(assignment(job))>progressLevel_+1) return "More time served is required for this assignment.";
    for(int i=0;i<facilityJobs;++i) if(booked(i)) {
        const auto other=plan.work[i];
        if(slot.start<other.end && other.start<slot.end) return "This overlaps a shift already booked.";
    }
    return {};
}
void Game::bookWork(int job) {
    if(operations_) {applyForWork(job,ApplyMode::Standard);return;}
    if(!bookingBarrier(job).empty()) return;
    input_.push_back({tick_,A::Count,16,job});
    prison_.tomorrow.set(job);log(Kind::ShiftBooked,{assignment(job),0},dailyPlan(prison_.noticeDay).work[job].start);
}
void Game::startBookedShift() {
    const auto minute=hourMinute(tick_,minuteSteps());
    for(int i=0;i<facilityJobs;++i) {
        if(!prison_.uncalled.test(i) || minute<prison_.plan.work[i].start) continue;
        prison_.uncalled.reset(i);
        const auto job=assignment(i);
        if(prison_.lockdown || confined() || shift_.job!=A::Count || theft_.item>=0 || escapeRoute_>=0 ||
            visit_.stage!=Stage::Idle || need(N::Stamina)<1500) {
            log(Kind::ShiftMissed,{job,0});continue;
        }
        prison_.place=PublicPlace::Cell;marketStage_=MarketStage::Away;service_.destination=-1;
        prison_.queued=false;prison_.mealReady=false;prison_.plate=-1;
        if(task_.request.id) cutTask();
        if(pending_) {log(Kind::Interrupted,*pending_,1);pending_.reset();}
        const Request r{job,++serial_};log(Kind::Requested,r);accept(r);
        speak("scene","shift_depart","any","Eli",true);
    }
}
void Game::distributeFunding() {
    if(prison_.day==0 || prison_.day%4==0) {
        prison_.wallet+=220+int(prisonRandom(180));
        for(std::size_t i=0;i<prison_.foodStock.size();++i)
            prison_.foodStock[i]=std::min(250,prison_.foodStock[i]+70+int(prisonRandom(85)));
        for(auto& stock:prison_.goods) stock=3+int(prisonRandom(6));
        for(auto& stock:prison_.property) stock=2+int(prisonRandom(7));
        for(auto& stock:prison_.materials) stock=8+int(prisonRandom(9));
    } else {
        for(auto& stock:prison_.foodStock) stock=std::min(250,stock+9+int(prisonRandom(16)));
    }
    for(int i=0;i<facilityJobs;++i) if(prison_.payHeld[i] && prison_.wallet) {
        const int payment=std::min(prison_.payHeld[i],prison_.wallet);
        prison_.payHeld[i]-=payment;prison_.wallet-=payment;credits_+=payment;
        log(Kind::WagesPaid,{assignment(i),0},payment);
    }
}
void Game::refillLoot() {
    for(int site=workGroup;site<int(prison_.exposed.size());++site) {
        auto& shelf=prison_.exposed[site];
        shelf={};
        for(int i=0;i<int(shelf.size());++i) {
            const auto roll=prisonRandom(100);
            if(i>0 && roll<(i==1 ? 28u : 62u)) continue;
            Loot item;
            if(site==diningGroup || (site<facilityJobs && (site==4 || site==12))) {
                item={LootType::Food,int(roll%foodCount),site==diningGroup ? 4 : 1};
            } else if(site==commonGroup) {
                item=roll%2 ? Loot{LootType::Food,26+int(roll%6),2} : Loot{LootType::Property,int(roll%8),3};
            } else if(site==shopGroup) {
                item=roll%4==0 ? Loot{LootType::Trade,int(roll%10),5} :
                    roll%4==1 ? Loot{LootType::Food,26+int(roll%6),4} : Loot{LootType::Property,int(roll%12),5};
            } else {
                const int base=workAssociated[site];
                if(base>=26) item={LootType::Food,base,1};
                else {
                    const auto type=i==0 ? base : (roll%3==0 ? base : 5+int(roll%2));
                    item={LootType::Trade,type,tradeItems[type].risk};
                }
            }
            const bool hasInventory=item.type==LootType::Trade ? prison_.goods[item.item]>0 :
                item.type==LootType::Food ? prison_.foodStock[item.item]>0 : prison_.property[item.item]>0;
            if(hasInventory && std::none_of(shelf.begin(),shelf.end(),[&](Loot other){
                return other.type==item.type && other.item==item.item;
            })) shelf[i]=item;
        }
    }
}
Loot Game::sceneLoot(int slot) const {
    if(!communal_ || inCorner() || slot<0 || slot>=3) return {};
    const int job=shift_.job==A::WasteCollection ? jobIndex(A::YardWork) : jobIndex(shift_.job);
    const int site=shopping() ? shopGroup : prison_.place==PublicPlace::Dining ? diningGroup :
        prison_.place==PublicPlace::Common ? commonGroup : atWork() ? job : -1;
    return site<0 ? Loot{} : prison_.exposed[site][slot];
}
bool Game::mayTake(int slot) const {
    if(!communal_ || phase_!=Phase::Playing || prison_.lockdown || theft_.item>=0 || confined() ||
        prison_.theftUsed || prison_.plate>=0 || prison_.socialUntil>tick_ || (prison_.place==PublicPlace::Cell && !shopping() &&
        (theftUsed_ || shift_.stage!=ShiftStage::Working || shift_.waitingForDoctor))) return false;
    const auto item=sceneLoot(slot);
    if(!item) return false;
    if(item.type==LootType::Food) return prison_.foodStock[item.item]>0 && prison_.pantry[item.item]<99;
    if(item.type==LootType::Property) return prison_.property[item.item]>0 && inventory_[item.item]<(properties[item.item].consumed ? 99 : 1);
    return prison_.goods[item.item]>0 && tradeStock_[item.item]<(item.item<5 || item.item==8 ? 1 : 9);
}
void Game::preparePublicTheft(int slot) {
    if(!mayTake(slot)) return;
    const auto item=sceneLoot(slot);
    const bool publicArea=shopping() || prison_.place!=PublicPlace::Cell;
    const int site=shopping() ? shopGroup : prison_.place==PublicPlace::Dining ? diningGroup :
        prison_.place==PublicPlace::Common ? commonGroup : jobIndex(shift_.job==A::WasteCollection ? A::YardWork : shift_.job);
    input_.push_back({tick_,A::Count,13,slot});
    prison_.theftReward=item;prison_.lootSlot=slot;prison_.lootPlace=site;
    if(publicArea) prison_.theftUsed=true;
    else theftUsed_=true;
    const int rank=item.risk;
    theft_={item.item,0,0,tick_,tick_+28+rank*8,tick_+168-rank*7};
    theft_.length=std::min(9,3+rank);theft_.rank=rank;theft_.source=site;
    log(Kind::TheftStarted,{shift_.job,0},item.item+32*int(item.type)+128);
    const int initialRisk=site==shopGroup ? 38 : site==diningGroup ? 29 : site==commonGroup ? 16 : 3+rank;
    int watchRisk=0;
    if(community_) {
        communityState_.rivals={};
        for(int actor:scenePeople()) watchRisk+=isWarden(actor) ? 8+communityState_.contacts[actor].focus/8 : 1;
        theft_.rank=std::min(6,rank+countWatching());
        theft_.length=std::min(9,3+theft_.rank);
        theft_.deadline-=countWatching()*7;
        if(tick_<communityState_.forewarnedUntil) watchRisk=std::max(0,watchRisk-6);
    }
    if(prisonRandom(100)<unsigned(std::min(86,initialRisk+watchRisk))) {
        resolvePublicTheft(false);return;
    }
    if(community_) setupTheftChallenge(theft_.rank);
    else for(int i=0;i<theft_.length;++i) theft_.sequence[i]=int(prisonRandom(4));
}
std::string_view Game::theftItemName() const {
    return theft_.item<0 ? "" : communal_ ? lootName(prison_.theftReward) : tradeItems.at(theft_.item).name;
}
void Game::resolvePublicTheft(bool success) {
    const auto loot=prison_.theftReward;
    const int detail=loot.item+32*int(loot.type)+128;
    theft_={};prison_.theftReward={};
    if(community_) communityState_.rivals={};
    if(success) {
        prison_.exposed[prison_.lootPlace][prison_.lootSlot]={};
        switch(loot.type) {
            case LootType::Trade: ++tradeStock_[loot.item]; --prison_.goods[loot.item]; break;
            case LootType::Food: ++prison_.pantry[loot.item]; --prison_.foodStock[loot.item]; break;
            case LootType::Property: ++inventory_[loot.item]; --prison_.property[loot.item]; break;
            default: break;
        }
        log(Kind::TheftTaken,{shift_.job,0},detail);enterpriseSpeech("theft_good");
    } else {
        markCaught(-1);
        log(Kind::TheftCaught,{shift_.job,0},detail);
        prison_.place=PublicPlace::Cell;marketStage_=MarketStage::Away;prison_.queued=false;prison_.mealReady=false;
        applySanction(loot.risk);
        enterpriseSpeech("theft_bad");
    }
}
void Game::openMeal(int service) {
    prison_.mealService=service;prison_.queueAhead=-1;prison_.queued=false;
    prison_.mealReady=false;prison_.freeClaimed=0;prison_.serverCursor=0;
    prison_.servedResidents.reset();
    for(auto& tray:residentTrays_) tray.fill(-1);
    if(refinedServices() && prison_.plate<0 && !needsDiningTable()) service_.tray={};
    if(service<0) return;
    int meal=service==0 ? int(prisonRandom(3)) : 2+int(prisonRandom(11));
    auto second=(meal+1+int(prisonRandom(11)))%13;
    const int soup=13+int(prisonRandom(7)), sweet=20+int(prisonRandom(6));
    prison_.mealMenu={meal,second,soup,sweet,26+int(prisonRandom(6))};
    prison_.portions={12+int(prisonRandom(12)),14+int(prisonRandom(12)),prisonRandom(10)<8 ? 12+int(prisonRandom(13)) : 0};
    if(prison_.portions[2]==0) prison_.mealMenu[3]=-1;
    if(refinedServices()) service_.additionalDishes={
        (meal+1+(second==((meal+1)%13)))%13,
        13+(soup-13+2+service)%7,
        prison_.portions[2]>0 ? 20+(sweet-20+3)%6 : -1
    };
    if(operations_) {
        prison_.portions[0]+=service_.prepMeals;
        prison_.portions[1]+=service_.prepMeals;
    }
}
std::array<int,5> Game::visibleMenu() const {
    if(prison_.mealService<0) return {-1,-1,-1,-1,-1};
    return prison_.mealMenu;
}
std::string Game::foodBarrier(int id,int mode,bool planning) const {
    if(!communal_ || phase_!=Phase::Playing || id<0 || id>=foodCount || mode<0 || mode>4 ||
        theft_.item>=0) return "Food is unavailable.";
    if(mode==3) {
        if(prison_.place!=PublicPlace::Cell || marketStage_!=MarketStage::Away || shift_.job!=A::Count ||
            (!planning && (task_.request.id || pending_ || visit_.stage!=Stage::Idle)) || escapeRoute_>=0) return "Eat packed food when Eli is free in the cell.";
        if(prison_.pantry[id]<=0) return "None left in the pantry.";
        if(!planning && need(N::Food)>=9100 && need(N::Hydration)>=8300) return "Eli feels full.";
        return {};
    }
    if((mode==2 || mode==4) && prison_.pantry[id]>=99) return "There is no room for more of this dish.";
    if(mode==4) {
        if(shopping() && foods[id].kind==FoodKind::Snack && credits_>=foods[id].price && prison_.foodStock[id]>0) return {};
        return "This snack is unavailable at the shop.";
    }
    if(prison_.place!=PublicPlace::Dining || !facilityOpen(PublicPlace::Dining) || prison_.mealService<0)
        return "Service has ended.";
    if(refinedServices()) {
        if(mode!=2) return "Choose dishes together from the serving menu.";
        if(!service_.tray.finished) return "Finish a tray before buying extras to take back.";
    }
    if(mode==0) {
        if(id==prison_.mealMenu[4]) return "This is a paid snack.";
        const int kind=means(foods[id].kind);
        if(rationDay_==calendarDay() && (rationLimit_==0 || (rationLimit_==1 && prison_.mealService!=1)))
            return "Free food is restricted today.";
        if(!prison_.mealReady) return "Join the line first.";
        if(prison_.freeClaimed&(1<<kind)) return "Already served in this category.";
        if(prison_.portions[kind]<=0) return "This free option has run out.";
    } else if(credits_<foods[id].price) return "You need more credits.";
    const bool listed=std::ranges::find(prison_.mealMenu,id)!=prison_.mealMenu.end() ||
        (refinedServices() && std::ranges::find(service_.additionalDishes,id)!=service_.additionalDishes.end());
    if(!listed || prison_.foodStock[id]<=0)
        return "This dish is off the counter.";
    if(!planning && mode!=2 && prison_.plate>=0) return "Finish the current plate first.";
    if(!planning && mode!=2 && need(N::Food)>9400 && (foods[id].kind!=FoodKind::Soup || need(N::Hydration)>8700))
        return "Eli feels too full to start another plate.";
    return {};
}
void Game::choosePublicFood(int id,int mode) {choosePublicFood(id,mode,true);}
void Game::choosePublicFood(int id,int mode,bool record) {
    if(mode==5) {
        if(!communal_ || phase_!=Phase::Playing || prison_.place!=PublicPlace::Dining ||
           !facilityOpen(PublicPlace::Dining) || prison_.mealReady || prison_.queued || theft_.item>=0 ||
           prison_.mealService<0 || (refinedServices() && (service_.tray.served || workCall().job>=0 || publicArrival()<1.f))) return;
        input_.push_back({tick_,A::Count,17,5*64});
        prison_.queued=true;
        prison_.queueAhead=std::max(1,crowdCount()/2);
        prison_.readyAt=tick_+(refinedServices() ? 100 : 42);
        if(refinedServices()) service_.tray.lineSince=tick_;
        log(Kind::QueuedMeal);return;
    }
    if(!foodBarrier(id,mode).empty()) return;
    if(record) input_.push_back({tick_,A::Count,17,id+mode*64});
    if(mode==3) {
        prison_.selectedFood=id;
        const Request r{A::Meal,++serial_};
        log(Kind::Requested,r);accept(r);
        prison_.selectedFood=-1;return;
    }
    if(mode==0) {
        const int kind=means(foods[id].kind);
        --prison_.portions[kind];prison_.freeClaimed|=1<<kind;
    } else {
        credits_-=foods[id].price;prison_.wallet+=foods[id].price;
    }
    --prison_.foodStock[id];
    if(mode==2 || mode==4) {
        ++prison_.pantry[id];log(Kind::FoodBought,{},id);return;
    }
    prison_.plate=id;prison_.plateBites=0;prison_.plateSince=tick_;prison_.plateEnd=tick_+148+foods[id].hunger/12;
    log(Kind::FoodServed,{},id);
}
float Game::publicArrival(float alpha) const {
    return saturate((float(tick_-prison_.entranceTick)+alpha)/95.f);
}
void Game::pickPrisonFood(int id,bool addFlavour) {
    if(!addFlavour) return;
    const auto& food=foods[id];
    int satisfaction=0, ingredients=0;
    for(auto flavour:food.flavours) if(flavour>=0) {
        ++ingredients; satisfaction+=prison_.appetite[flavour]-5000;
        prison_.appetite[flavour]=std::max(600,prison_.appetite[flavour]-1450);
    }
    const int response=(satisfaction/std::max(1,ingredients)*2+prison_.dishAppeal[id]-5000)/3;
    prison_.dishAppeal[id]=std::max(300,prison_.dishAppeal[id]-1780);
    mood_=std::clamp(mood_+response/4,0,10000);
    relief(N::Novelty,response/3);
    prison_.latestFood=id;
    log(Kind::AteFood,{},id);
    prison_.dietBalance=std::clamp(prison_.dietBalance+response/2,0,10000);
    const bool fresh=std::any_of(food.flavours.begin(),food.flavours.end(),[](int f){return f==6 || f==8;});
    if(fresh) prison_.freshFood=std::min(10000,prison_.freshFood+(food.kind==FoodKind::Meal ? 940 : 560));
    if(prison_.place==PublicPlace::Dining) prison_.sharedTime=std::min(10000,prison_.sharedTime+260);
    if(response<-650 || response>2600) foodThought(id,response<0);
}
void Game::foodThought(int id,bool tiredOfIt) {
    enterpriseSpeech(tiredOfIt ? "diet_repeated" : "diet_welcome");
    subtitle_.id.clear();
    subtitle_.words+=" "+std::string(tastes[foods[id].flavours[0]])+".";
}
void Game::consumePackedBite(int id,bool first) {
    const auto& food=foods.at(id);
    relief(N::Food,food.hunger/bitesPerMeal);relief(N::Hydration,food.hydration/bitesPerMeal);
    foodTransit_+=food.hunger/(2*bitesPerMeal);fluid_+=food.hydration/(2*bitesPerMeal);
    if(food.kind==FoodKind::Soup) relief(N::Warmth,245);
    pickPrisonFood(id,first);
    if(operations_ && first && prison_.place==PublicPlace::Cell) produceWaste(food.kind==FoodKind::Snack ? Waste::Food : Waste::Wrapper);
}
float Game::diningProgress(float alpha) const {
    if(prison_.plate<0) return 0;
    return saturate((float(tick_-prison_.plateSince)+alpha)/std::max<Tick>(1,prison_.plateEnd-prison_.plateSince));
}
int Game::crowdCount() const {
    if(!communal_ || prison_.place==PublicPlace::Cell) return 0;
    const auto alive=int(std::count_if(prison_.people.begin(),prison_.people.end(),[](auto p){return p.alive() && !p.penalty;}));
    if(prison_.place==PublicPlace::Common) return std::min(alive,10+int((seed_+prison_.day)%7));
    if(prison_.mealService<0) return 0;
    const auto minute=hourMinute(tick_,minuteSteps())-prison_.plan.meals[prison_.mealService].open;
    return std::min(alive,std::clamp(17-minute/3+prison_.queueAhead,4,26));
}
std::vector<PrisonerView> Game::nearbyPrisoners() const {
    std::vector<PrisonerView> people;
    if(prison_.place==PublicPlace::Cell) return people;
    for(int i=0;i<inmateCount && people.size()<6;++i) {
        const int id=int((i+prison_.day*3+prison_.placeVisit*5)%inmateCount);
        const auto& resident=prison_.people[id];
        if(resident.alive() && !resident.penalty) people.push_back({id,names[id]});
    }
    return people;
}
std::string Game::socialBarrier(int person,int action) const {
    if(!communal_ || phase_!=Phase::Playing || prison_.place==PublicPlace::Cell ||
       action<0 || action>3 || person<0 || person>=inmateCount ||
       theft_.item>=0 || prison_.socialUntil>tick_ || prison_.plateEnd>tick_)
        return "Eli needs a free moment.";
    if(action==1 && prison_.place!=PublicPlace::Common) return "Sports take place in the common area.";
    const auto nearby=nearbyPrisoners();
    if(std::none_of(nearby.begin(),nearby.end(),[&](auto p){return p.id==person;})) return "That person has left.";
    return {};
}
float Game::socialProgress(float alpha) const {
    return prison_.socialUntil>tick_ ? 1.f-saturate((float(prison_.socialUntil-tick_)-alpha)/185.f) : 0.f;
}
void Game::reportPublicIncident(int person,int kind) {
    prison_.incident=person;prison_.incidentKind=kind;
    log(Kind::SocialIncident,{},person+kind*(community_ ? 64 : 32));
}
void Game::interactPublic(int person,int action) {
    if(!socialBarrier(person,action).empty()) return;
    input_.push_back({tick_,A::Count,18,person+64*action});
    auto& other=prison_.people[person];
    prison_.interaction=person;prison_.socialUntil=tick_+185;prison_.sports=action==1;
    const auto roll=prisonRandom(100);
    if(action==3) {
        if(roll<15+unsigned(other.temperament)*13 || !other.supplies || prison_.pantry[26+person%6]>=99) {
            if(!incidentOpen()) reportPublicIncident(person,3);
            shaken_=std::min(10000,shaken_+890);other.rapport-=2;
        } else {
            --other.supplies;++prison_.pantry[26+person%6];
            log(Kind::Social,{},person+3*32);
            enterpriseSpeech("peer_took");
        }
        return;
    }
    if(!incidentOpen() && roll<unsigned(other.temperament==4 ? 7 : 2) && other.distress>2400) {
        publicConflict(person,prisonRandom(8)<2 ? 0 : 1);
        return;
    }
    if(!incidentOpen() && roll==97 && other.temperament>=2) {
        publicConflict(person,2);
        return;
    }
    prison_.sharedTime=std::min(10000,prison_.sharedTime+(action==1 ? 1350 : 940));
    prison_.senseOfSafety=std::min(10000,prison_.senseOfSafety+385);
    other.rapport=std::min(20,other.rapport+1);
    other.mood=std::min(10000,other.mood+650);
    other.distress=std::max(0,other.distress-430);
    relief(N::Companionship,action==1 ? 2100 : 1550);
    relief(N::Expression,770);
    if(action==1) {relief(N::Movement,2450);relief(N::Hydration,-580);relief(N::Stamina,-640);}
    if(action==2) {
        static constexpr std::array tips{"Drink early on long shift days. The lunch queue can get ahead of you.",
            "The counter has more variety at the start of a meal. I check the evening notice before making plans.",
            "Some job notices need a permit. The shop counter usually knows which one.",
            "I get there before the line has started moving. After that it depends what the kitchen has left.",
            "Watch the dates on the notice. This week's shop hours aren't the same as last week's."};
        subtitle_={"",std::string(names[person]),tips[person%tips.size()],tick_+235};
    } else enterpriseSpeech(action==1 ? "sport" : other.temperament<3 ? "social_warm" : "social_neutral",names[person]);
    mood_=std::min(10000,mood_+520);shaken_=std::max(0,shaken_-(action==1 ? 950 : 630));
    log(Kind::Social,{},person+action*32);
}
void Game::publicConflict(int person,int kind) {
    if(kind==2) {
        auto food=std::find_if(prison_.pantry.begin(),prison_.pantry.end(),[](int n){return n>0;});
        auto item=std::find_if(tradeStock_.begin()+5,tradeStock_.end(),[](int n){return n>0;});
        if(food!=prison_.pantry.end()) {--*food;prison_.recoveredFood=int(food-prison_.pantry.begin());}
        else if(item!=tradeStock_.end()) {--*item;prison_.recoveredTrade=int(item-tradeStock_.begin());}
    }
    if(kind==0) {
        const int injury=650+int(prisonRandom(680));
        health_=std::max(0,health_-injury);
        if(!health_) decisiveDamage_=injury;
    }
    mood_=std::max(0,mood_-(kind==0 ? 1200 : 750));
    shaken_=std::min(10000,shaken_+1200);
    prison_.senseOfSafety=std::max(0,prison_.senseOfSafety-(kind==0 ? 2900 : 1450));
    reportPublicIncident(person,kind);
    enterpriseSpeech(std::array{"peer_hurt","peer_abuse","peer_theft"}.at(kind));
}
void Game::reportIncident() {
    if(!communal_ || phase_!=Phase::Playing || !incidentOpen() || theft_.item>=0) return;
    input_.push_back({tick_,A::Count,19,0});
    const int person=prison_.incident;
    const int threshold=prison_.incidentKind==0 ? 85 : prison_.incidentKind==1 ? 60 : 70;
    const bool accepted=prisonRandom(100)<unsigned(threshold);
    if(accepted) {
        if(person<inmateCount) {
            auto& inmate=prison_.people[person];
            inmate.penalty=75+int(prisonRandom(141));inmate.distress=std::min(10000,inmate.distress+510);
        } else {
            auto& officer=communityState_.contacts[person];
            officer.morale=std::max(0,officer.morale-22);officer.energy=std::max(0,officer.energy-32);
        }
        if(community_) setContactRegard(person,-18);
        prison_.senseOfSafety=std::min(10000,prison_.senseOfSafety+520);
        if(prison_.incidentKind==2) {
            if(prison_.recoveredFood>=0) ++prison_.pantry[prison_.recoveredFood];
            if(prison_.recoveredTrade>=0) ++tradeStock_[prison_.recoveredTrade];
        }
    }
    prison_.incident=-1;prison_.recoveredFood=-1;prison_.recoveredTrade=-1;
    log(Kind::SocialReport,{},person+(accepted ? (community_ ? 64 : 32) : 0));
}
void Game::updatePrisoners(int minute) {
    for(int id=0;id<inmateCount;++id) {
        auto& p=prison_.people[id];
        if(!p.alive()) continue;
        p.hunger=std::max(0,p.hunger-5);p.thirst=std::max(0,p.thirst-7);
        p.rest=std::clamp(p.rest+(minute<415 ? 18 : -6),0,10000);
        if(p.penalty) --p.penalty;
        if(minute%45==0) p.thirst=std::min(10000,p.thirst+230+int(prisonRandom(730)));
        if(p.hunger<2000 && p.thirst<2800) p.health=std::max(0,p.health-9);
        else if(p.hunger>4500) p.health=std::min(10000,p.health+2);
        if(p.hunger<2700 || p.thirst<2700 || p.penalty) {
            p.mood=std::max(0,p.mood-5);p.distress=std::min(10000,p.distress+4);
        } else {
            const int furnished=storageEnabled() && minute<415 ? storage_.residentFittings[id] : 0;
            p.mood=std::min(10000,p.mood+2+furnished);p.distress=std::max(0,p.distress-1);
        }
        if(minute%60==0 && p.mood<350 && p.distress>9200 && prisonRandom(1000)<13) p.health=0;
    }
    if(!storageEnabled() && minute==1055 && !prison_.lockdown) {
        // Resident workgroups use the same payroll reserve as Eli's assignments.
        for(int i=0;i<inmateCount;++i) {
            auto& resident=prison_.people[i];
            const auto rotation=(i+prison_.day*3)%5;
            const int wage=4+i%6;
            if(rotation<2 && resident.alive() && !resident.penalty && resident.rest>2200 && prison_.wallet>=wage) {
                resident.earnings=std::min(70,resident.earnings+wage);
                prison_.wallet-=wage;
                resident.rest=std::max(0,resident.rest-1050);
                resident.hunger=std::max(0,resident.hunger-790);
            }
        }
    }
    if(prison_.mealService<0 || minute%2!=0) return;
    // The same serving pool feeds Eli and residents who reach the counter ahead of him.
    const int id=(prison_.serverCursor++ + int(prison_.day*3) + prison_.mealService*7)%inmateCount;
    auto& person=prison_.people[id];
    const bool serves=person.alive() && !person.penalty && (!operations_ || actorMovement(id).activity!=ActorRoutine::Working) && !prison_.servedResidents.test(id) && (person.hunger<8100 || person.thirst<6200);
    if(serves && !operations_) prison_.servedResidents.set(id);
    bool fed=false;
    if(serves) for(int category=0;category<3;++category) if(prison_.portions[category]>0) {
        int food=prison_.mealMenu[category==0 ? (id%2) : category+1];
        if(prison_.foodStock[food]<=0 && category==0) food=prison_.mealMenu[1-id%2];
        if(prison_.foodStock[food]<=0) continue;
        residentTrays_[id][category]=food;
        --prison_.foodStock[food];--prison_.portions[category];fed=true;
        person.hunger=std::min(10000,person.hunger+foods[food].hunger);
        person.thirst=std::min(10000,person.thirst+foods[food].hydration);
    }
    if(serves && person.hunger<3900) {
        const auto main=prison_.mealMenu[id%2];
        const auto& dish=foods[main];
        if(person.earnings>=dish.price && prison_.foodStock[main]>0) {
            residentTrays_[id][0]=main;
            person.earnings-=dish.price;prison_.wallet+=dish.price;--prison_.foodStock[main];fed=true;
            person.hunger=std::min(10000,person.hunger+dish.hunger);
            person.thirst=std::min(10000,person.thirst+dish.hydration);
        }
    }
    if(operations_ && fed) {
        prison_.servedResidents.set(id);
        service_.mealsServedAt[id]=tick_;++service_.residentBins[id];
    }
    if(prison_.queued && prison_.queueAhead>0) --prison_.queueAhead;
}
bool Game::vendorAvailable(int category,int item) const {
    if(!communal_) return true;
    if(category==0) return prison_.property.at(item)>0;
    if(category==1) return prison_.materials.at(item)>0;
    return prison_.goods.at(item)>0;
}
void Game::updatePrison() {
    if(refinedServices()) updateDiningTray();
    else if(prison_.queued && prison_.queueAhead<=0 && tick_>=prison_.readyAt) {
        prison_.queued=false;prison_.mealReady=true;
    }
    if((!refinedServices() || service_.tray.table<0) && prison_.plate>=0 && tick_>=prison_.plateSince+((prison_.plateEnd-prison_.plateSince)*(prison_.plateBites+1))/bitesPerMeal) {
        consumePackedBite(prison_.plate,prison_.plateBites==0);
        if(++prison_.plateBites>=bitesPerMeal) {
            prison_.plate=-1;
            if(refinedServices() && service_.tray.served) service_.tray.finished=true;
        }
    }
    if(prison_.socialUntil && tick_>=prison_.socialUntil) {
        prison_.socialUntil=0;prison_.interaction=-1;prison_.sports=false;
    }
    if(tick_%minuteSteps()!=0) return;
    const Tick day=calendarDay();
    const int minute=hourMinute(tick_,minuteSteps());
    if(day!=prison_.day) {
        prison_.day=day;prison_.plan=dailyPlan(day);prison_.today=prison_.tomorrow;prison_.uncalled=prison_.today;
        prison_.tomorrow.reset();prison_.nextSlots=1;prison_.lockdown=false;
        if(community_) {refreshCommunityRoster();fundCommunity();}
        else distributeFunding();
        if(operations_) openWorkDay(day);
        refillLoot();
    }
    if(tick_==nextNoticeTick()) {
        prison_.noticeDay=day+1;
        if(operations_ && service_.next.day!=day+1 && phase_==Phase::Playing) postWorkDesk(day+1);
        log(Kind::DailyNotice,{},int(day+1));
    }
    if(minute==prison_.plan.emergency && !prison_.lockdown) {
        prison_.lockdown=true;log(Kind::FacilityClosed,{},prison_.plan.kind);
        theft_={};prison_.theftReward={};
        if(shift_.job!=A::Count && task_.request.id) cutTask();
        if(refinedServices() && prison_.place==PublicPlace::Dining) cancelDiningAction();
        if(prison_.place==PublicPlace::Infirmary) beginSceneExit(true);
        else if(prison_.place!=PublicPlace::Cell || shopping()) beginSceneExit();
        prison_.place=PublicPlace::Cell;marketStage_=MarketStage::Away;
        prison_.senseOfSafety=std::max(0,prison_.senseOfSafety-2100);
        prison_.queued=false;prison_.mealReady=false;prison_.plate=-1;
        enterpriseSpeech(std::array{"emergency_fire","emergency_riot","emergency_building"}.at(prison_.plan.kind),"Duty desk");
    }
    if(community_) {
        if(!inCorner() && communityState_.cornerGuest>=0) communityState_.cornerGuest=-1;
        updateCommunity(minute);
    }
    if(atlas_.room<0 && prison_.place!=PublicPlace::Cell && !facilityOpen(prison_.place) && prison_.plate<0 && !needsDiningTable()) {
        if(operations_) {
            if(prison_.place==PublicPlace::Showers && task_.request.id) cutTask();
            beginSceneExit();serviceSpeech("venue_close","Duty desk");
        }
        prison_.place=PublicPlace::Cell;
        if(theft_.item>=0) resolvePublicTheft(false);
        prison_.queued=false;prison_.mealReady=false;prison_.interaction=-1;
    }
    const int service=prison_.lockdown ? -1 : mealIndex(prison_.plan,minute);
    if(service!=prison_.mealService) openMeal(service);
    updatePrisoners(minute);
    for(auto& appetite:prison_.appetite) appetite=std::min(10000,appetite+3);
    for(auto& appeal:prison_.dishAppeal) appeal=std::min(10000,appeal+2);
    if(prison_.dietBalance<6500) ++prison_.dietBalance;
    prison_.freshFood=std::max(0,prison_.freshFood-3);
    prison_.sharedTime=std::max(0,prison_.sharedTime-3);
    prison_.senseOfSafety=std::min(10000,prison_.senseOfSafety+2);
    if(minute%15==0) {
        if(prison_.dietBalance<3600) relief(N::Novelty,-75);
        if(prison_.freshFood<3100) mood_=std::max(0,mood_-45);
        if(prison_.sharedTime<2800) relief(N::Companionship,-100);
        if(prison_.senseOfSafety<4100) shaken_=std::min(10000,shaken_+105);
    }
    if(minute%23==0 && prison_.place!=PublicPlace::Cell && !inCorner() && prison_.socialUntil==0 &&
        prison_.plate<0 && !incidentOpen() && theft_.item<0 && prisonRandom(1000)<18) {
        const auto people=nearbyPrisoners();
        if(!people.empty()) {
            const auto roll=prisonRandom(20);
            publicConflict(people[prisonRandom(unsigned(people.size()))].id,roll==0 ? 0 : roll<5 ? 2 : 1);
        }
    }
    if(minute%160==0 && subtitle_.expires<=tick_) {
        if(prison_.latestFood>=0 && (prison_.appetite[foods[prison_.latestFood].flavours[0]]<3800 ||
           prison_.dishAppeal[prison_.latestFood]<3500))
            foodThought(prison_.latestFood,true);
        else if(prison_.freshFood<2800) enterpriseSpeech("need_fresh");
        else if(prison_.sharedTime<2400) enterpriseSpeech("need_company");
        else if(prison_.senseOfSafety<3600) enterpriseSpeech("need_safety");
    }
    if(operations_) updateServices(minute);
    else startBookedShift();
}
}
