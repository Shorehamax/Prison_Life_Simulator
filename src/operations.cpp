#include "sim.hpp"
#include <algorithm>
#include <numeric>
#include <sstream>

namespace wd {
using A=Action;
using N=Need;
using Gm=GarmentKind;
using GS=GarmentState;
const std::array<Garment,garmentCount> garments{{
    {"Issue shirt","Plain prison cotton. Fine for everyday wear while clean.",Gm::Top,2,0,{.44f,.253f,.100f}},
    {"Spare issue shirt","A basic shirt to change into while the other is away.",Gm::Top,2,0,{.40f,.42f,.33f}},
    {"Work overshirt","Sturdy enough for a dusty bench and repeated washing.",Gm::Top,5,1,{.22f,.35f,.33f}},
    {"Brushed cotton shirt","The fabric feels softer. People who notice clothes may take a second look.",Gm::Top,9,2,{.32f,.42f,.54f}},
    {"Pressed denim jacket","Better cut than the standard issue. Helps Eli feel put together.",Gm::Top,16,3,{.20f,.30f,.42f}},
    {"Wool cardigan","A comfortable garment whose finish stands out to some residents.",Gm::Top,27,4,{.55f,.24f,.18f}},
    {"Issue trousers","Hard-wearing work trousers with an ordinary cut.",Gm::Trousers,3,0,{.20f,.27f,.29f}},
    {"Spare issue trousers","A clean set can cover a laundry day.",Gm::Trousers,3,0,{.32f,.32f,.27f}},
    {"Canvas trousers","The heavier weave holds up well during workshop shifts.",Gm::Trousers,6,1,{.33f,.28f,.21f}},
    {"Twilled trousers","An easier fit with a neatly finished seam.",Gm::Trousers,11,2,{.24f,.35f,.33f}},
    {"Dark fitted trousers","A smart cut that some people read as confidence.",Gm::Trousers,18,3,{.18f,.23f,.33f}},
    {"Fine wool trousers","A comfortable finish that makes daily wear feel less institutional.",Gm::Trousers,30,4,{.20f,.20f,.25f}},
    {"Issue shoes","Sturdy plain shoes. The uppers pick up dirt on busy days.",Gm::Shoes,3,0,{.105f,.099f,.082f}},
    {"Spare canvas shoes","A basic pair for use while the issue shoes are being cleaned.",Gm::Shoes,3,0,{.29f,.28f,.24f}},
    {"Work trainers","A supportive sole for standing through long shifts.",Gm::Shoes,7,1,{.24f,.28f,.28f}},
    {"Court trainers","A cleaner line and a springier fit for moving around.",Gm::Shoes,12,2,{.42f,.41f,.34f}},
    {"Laced leather shoes","A brushed finish that can make a good first impression.",Gm::Shoes,20,3,{.29f,.19f,.10f}},
    {"Stitched leather boots","A careful finish and comfortable fit. Keep them clean.",Gm::Shoes,32,4,{.17f,.12f,.09f}}
}};
namespace {
constexpr int laundryJob=1,kitchenJob=4,shopJob=7,wasteJob=16,binCapacity=8;
constexpr int applicantId=inmateCount;
constexpr std::array families{WorkFamily::Finishing,WorkFamily::Supply,WorkFamily::Grounds,WorkFamily::Finishing,
    WorkFamily::Food,WorkFamily::Finishing,WorkFamily::Supply,WorkFamily::Supply,WorkFamily::Technical,
    WorkFamily::Grounds,WorkFamily::Finishing,WorkFamily::Technical,WorkFamily::Supply,WorkFamily::Technical,
    WorkFamily::Finishing,WorkFamily::Technical,WorkFamily::Grounds,
    WorkFamily::Technical,WorkFamily::Grounds,WorkFamily::Food,WorkFamily::Supply,WorkFamily::Technical,WorkFamily::Finishing,WorkFamily::Technical};
constexpr std::array targetSkill{0,0,100,150,100,305,0,175,325,130,630,720,760,890,960,1070,0,290,125,210,850,1050,1160,1010};
constexpr std::array extraWork{A::Repair,A::Stockroom,A::Canteen,A::Stockroom,A::Electronics,A::Archive,A::Repair};
constexpr std::array extraTitles{"Install cell fittings","Clean the shop floor","Sanitise the canteen","Audit shop inventory","Calibrate workshop equipment","Reconcile accounts","Build an annex"};
constexpr std::array extraRates{11,7,8,21,27,32,39};
constexpr std::array openings{0,0,0,3,5,7};
bool overlap(WorkSlot a,WorkSlot b) {return a.start>=0 && b.start>=0 && a.start<b.end && b.start<a.end;}
int tally(const std::array<int,int(Waste::Count)>& pieces) {return std::accumulate(pieces.begin(),pieces.end(),0);}
int seatsUsed(const AssignedCrew& crew) {return int(crew.residents.count())+int(crew.eli);}
int workMinutes(Action job) {return int(info(job).duration/20);}
}
unsigned Game::serviceRandom(unsigned bound) {
    auto& value=service_.rng;
    value=value*1664525u+1013904223u;
    return (value>>8)%bound;
}
Action Game::jobAt(int index) const {
    if(index<0 || index>=workListingCount()) return A::Count;
    if(index==wasteJob) return A::WasteCollection;
    if(index>=originalServiceJobs) return extraWork[index-originalServiceJobs];
    return index<int(jobs.size()) ? jobs[index] : premiumJobs[index-jobs.size()];
}
int Game::activeWorkAssignment() const {
    return storage_.activeAssignment>=0 ? storage_.activeAssignment : jobIndex(shift_.job);
}
int Game::assignmentRate(int job) const {
    return job>=originalServiceJobs ? extraRates.at(job-originalServiceJobs) : jobInfo(jobAt(job)).rate;
}
bool Game::essentialAssignment(int job,const NoticeDay& plan) const {
    return job==laundryJob || job==kitchenJob || job==shopJob || job==wasteJob ||
        job==jobIndex(A::Canteen) || job==shopCleaningJob || job==kitchenSanitationJob ||
        (job==jobIndex(A::Repair) && plan.shower && plan.work[job].end<plan.shower.open);
}
bool Game::laterAssignment(int job) const {return job>=inventoryAuditJob;}
bool Game::shopCleaning() const {return activeWorkAssignment()==shopCleaningJob;}
const AssignedCrew& Game::workCrew(int index,bool tomorrow) const {
    return (tomorrow ? service_.next : service_.today).crews.at(index);
}
NoticeDay Game::arrangeServices(Tick day,NoticeDay plan,bool live) const {
    if(!operations_ || day==0) return plan;
    const auto roll=unsigned(day)*2654435761u+seed_*11743u;
    const auto week=unsigned(day/7);
    const unsigned position=(unsigned(day%7)*3+seed_+week*2)%7;
    if(position<(2+(seed_+week)%2)) {
        const int start=850+int((roll>>12)%6)*21;
        plan.shower={start,start+78};
    }
    const auto schedule=[&](int job,int start) {
        start=std::clamp(start,300,1258);
        plan.work[job]={start,start+workMinutes(jobAt(job))+12};
    };
    for(int i=0;i<facilityJobs;++i) if(plan.work[i].start>=0) plan.work[i].end=plan.work[i].start+workMinutes(jobAt(i))+12;
    const bool laundryReady=live && std::any_of(service_.wardrobe.begin(),service_.wardrobe.end(),
        [](GarmentRecord r){return r.state==GS::Queued || r.state==GS::InWash;});
    if(laundryReady || day%3==1 || (live && day-service_.lastWash>=4)) schedule(laundryJob,510+int(roll%5)*10);
    else plan.work[laundryJob]={};
    if(day%3==1 || (live && tally(service_.bin)>=binCapacity-2) || (live && day-service_.lastRubbish>=4))
        schedule(wasteJob,402+int((roll>>7)%5)*12);
    if(plan.shop) {
        const int stock=std::accumulate(prison_.property.begin(),prison_.property.end(),0);
        const bool extra=(roll>>16)%17==0 && (!live || stock<45);
        schedule(shopJob,extra ? plan.shop.open+12 : plan.shop.open-workMinutes(A::Stockroom)-19);
    } else plan.work[shopJob]={};
    auto first=std::find_if(plan.meals.begin(),plan.meals.end(),[](TimeWindow window){return bool(window);});
    if(first!=plan.meals.end()) schedule(kitchenJob,first->open-workMinutes(A::Kitchen)-20);
    else plan.work[kitchenJob]={};
    if(plan.shower && (roll>>10)%3==0) schedule(8,plan.shower.open-workMinutes(A::Repair)-20);
    if(refinedServices()) {
        const auto meal=std::ranges::find_if(plan.meals,[](TimeWindow window){return bool(window);});
        if(meal!=plan.meals.end()) {
            const int stock=jobIndex(A::Canteen);
            const int end=meal->open-12;
            plan.work[stock]={std::max(255,end-workMinutes(A::Canteen)-12),end};
        }
    }
    plan.renovation=renovationDistrict(day);
    if(plan.renovation>=0) schedule(8,780);
    if(storageEnabled()) {
        // Only put installation personnel on the rota when there are paid orders.
        if(installationPending()) schedule(installationJob,805+int(roll%5)*12);
        if(plan.shop) schedule(shopCleaningJob,plan.shop.close+8);
        const auto last=std::find_if(plan.meals.rbegin(),plan.meals.rend(),[](TimeWindow window){return bool(window);});
        if(last!=plan.meals.rend()) schedule(kitchenSanitationJob,last->close+7);
        if(day>=openings[3] && plan.shop && roll%3!=0 && prison_.wallet>80) schedule(inventoryAuditJob,plan.shop.open+24);
        if(day>=openings[4] && (roll>>12)%3==0 && prison_.wallet>110) schedule(equipmentCalibrationJob,860);
        if(day>=openings[5] && (roll>>21)%4==0 && prison_.wallet>150) schedule(ledgerReconciliationJob,1115);
        if(atlas_.enabled && day>=8 && (day+seed_)%4==0 && prison_.wallet>135) {
            schedule(constructionJob,620+int(roll%4)*12);
            plan.work[constructionJob].end+=46;
        }
        for(int j=10;j<facilityJobs;++j) if(day<2+(j-10)/2) plan.work[j]={};
    }
    return plan;
}
std::string_view Game::assignmentReason(int job,const NoticeDay& plan) const {
    if(job>=originalServiceJobs) {
        constexpr std::array duties{
            "Fit shelves, storage rails and paid cell orders. Check each fitting before sign-off.",
            "Wipe the counter and clear the shop aisle after trade closes.",
            "Wash the serving area and check the equipment after the last meal.",
            "Recount stock, compare inventory slips, and mark discrepancies before sign-off.",
            "Run reference checks and correct settings before releasing the equipment.",
            "Match receipts to the accounts and identify any unpaid or duplicate entries.",
            "Build an additional room. Read survey marks, check components against the drawing, and report work that fails inspection."
        };
        return duties.at(job-originalServiceJobs);
    }
    if(job==8 && plan.renovation>=0) return "Renovate the marked passage. Finish the repair assignment to receive the amended floor plan.";
    if(job==laundryJob) return "Collect the bags, run the loads, and return clean clothes to the cells.";
    if(job==kitchenJob) return "Prepare the day's meal service. Finishing a shift can earn a packed soup.";
    if(refinedServices() && jobAt(job)==A::Canteen) return "Count and route the provisions before the first meal service.";
    if(job==shopJob) return plan.shop && plan.work[job].start>=plan.shop.open ?
        "Top up shelves during trading. A complete restock may earn a small item." :
        "Count stock and fill the shelves before customers arrive.";
    if(job==8 && plan.shower && plan.work[job].end<plan.shower.open)
        return "Check fixtures and clear the drains before the shared showers open.";
    if(job==wasteJob) return "Collect cell bins, sort the loads, and return empty bins from the yard.";
    return {};
}
WorkFamily Game::workFamily(int job) const {return families.at(job);}
std::string_view Game::preferredQualification(int job) const {
    const int preferred=targetSkill.at(job);
    if(preferred==0) return "Suitable for a first shift.";
    if(preferred<180) return "Basic familiarity with this work preferred.";
    if(preferred<500) return "Some practice and related shifts preferred.";
    if(preferred<900) return "Proficient practice and regular related shifts preferred.";
    return "Advanced practice and extensive related work preferred.";
}
std::array<WorkEvaluation,int(WorkFamily::Count)> Game::workEvaluation() const {
    constexpr std::array names{"Finishing and records","Stock and dispatch","Grounds and waste","Food service","Technical and maintenance"};
    std::array<WorkEvaluation,int(WorkFamily::Count)> result;
    for(std::size_t i=0;i<result.size();++i) {
        const auto& level=service_.training[applicantId][i];
        result[i]={names[i],level.skill<140 ? "Learning the basics" : level.skill<360 ? "Developing" :
            level.skill<660 ? "Competent" : level.skill<970 ? "Proficient" : "Advanced",
            level.experience==0 ? "No completed shifts" : level.experience<300 ? "New to this work" :
            level.experience<750 ? "Some related shifts" : level.experience<1350 ? "Regular crew experience" : "Extensive service"};
    }
    return result;
}
std::string_view Game::workDuty(int job,const NoticeDay& plan) const {
    if(const auto special=assignmentReason(job,plan);!special.empty()) return special;
    constexpr std::array duties{
        "Collate signatures, bind the folios, and check their order.",
        "Sort the wash and return the clean bundles.",
        "Water the greenhouse beds using the marked measures.",
        "Centre the printing plate, pull proofs, and inspect the impressions.",
        "Portion the prepared food and set it out for serving.",
        "Match each repair to its garment and finish the seam.",
        "Sort outgoing letters and route requests to their desks.",
        "Count deliveries and record differences against the manifest.",
        "Check the fittings and route defective pieces for repair.",
        "Clear the grounds and sort salvage and garden waste.",
        "File intact records and flag damaged or misdated papers.",
        "Classify samples against the reference standards.",
        "Check the canteen supplies against the delivery sheets.",
        "Test audio equipment and set aside faulty units.",
        "Inspect padding and seams and send each piece for the right repair.",
        "Check finished batches before certifying them for dispatch.",
        "Collect and sort the wing's waste."
    };
    return duties.at(job);
}
std::string_view Game::assignmentTitle(int job,const NoticeDay& plan) const {
    const auto action=jobAt(job);
    if(job>=originalServiceJobs) return extraTitles.at(job-originalServiceJobs);
    if(refinedServices() && action==A::Canteen) return "Stock the canteen";
    if(action==A::Repair && plan.renovation>=0) return "Passage renovation";
    if(action==A::Repair && plan.shower && plan.work[job].end<plan.shower.open) return "Service shower stalls";
    return info(action).label;
}
std::string_view Game::trainingHint(int job) const {
    const auto& p=service_.training[applicantId][int(families.at(job))];
    if(p.experience>=1200 && p.skill>=850) return "Experienced and current";
    if(p.experience>=380 && p.skill<140) return "Experience on record, practice overdue";
    if(p.experience>=400 || p.skill>=400) return "Related work on record";
    return "Learning the role";
}
void Game::serviceSpeech(std::string_view topic,std::string_view speaker,std::string detail) {
    const auto& lines=writing_->serviceWords.at(std::string(topic));
    auto& uses=sceneVoiceUses_["service_"+std::string(topic)];
    std::string words=lines[(seed_+uses++)%lines.size()];
    if(!detail.empty()) words+=" "+detail;
    subtitle_={"",std::string(speaker),std::move(words),tick_+265};
}
void Game::initServices() {
    service_.rng=seed_^0xe442218bu;
    service_.today.day=0;service_.today.plan=prison_.plan;
    service_.mealsServedAt.fill(-10000);
    service_.residentHygiene.fill(6600);
    service_.ownedNotes.fill(-1);service_.borrowedNotes.fill(-1);
    service_.impressions.fill(-1);
    for(int i=0;i<garmentCount;++i) {
        if(i%6<2 || (i==2 && inventory_[7])) service_.wardrobe[i].state=GS::InLocker;
        service_.shopClothes[i]=i%6<3 ? 3 : 1+int(serviceRandom(3));
    }
    for(int id=0;id<inmateCount;++id) for(int family=0;family<int(WorkFamily::Count);++family) {
        auto& skill=service_.training[id][family];
        const bool speciality=family==(id+int(seed_%17))%int(WorkFamily::Count);
        skill.skill=speciality ? 190+int(serviceRandom(485)) : int(serviceRandom(240));
        skill.experience=speciality ? 230+int(serviceRandom(1080)) : int(serviceRandom(470));
    }
    for(auto& skill:service_.training[applicantId]) skill.skill=130;
    collectActorNotes();
}
Tick Game::registrationOpens() const {
    const Tick day=calendarDay();
    const int at=540+int((seed_*11u+unsigned(day)*37u)%19);
    return (day*1440+at-480)*minuteSteps();
}
void Game::postWorkDesk(Tick day) {
    service_.next={};
    auto& desk=service_.next;
    auto plan=dailyPlan(day);
    if(storageEnabled()) for(int id=0;id<inmateCount;++id) {
        auto& person=prison_.people[id];
        if(!person.alive() || person.penalty || storage_.residentOrders[id] || storage_.residentFittings[id]>=3) continue;
        const int price=8+storage_.residentFittings[id]*5;
        if(person.earnings>=price+3 && person.mood<6600 &&
            (seed_+unsigned(day)*17+unsigned(id)*13)%100<16) {
            person.earnings-=price;prison_.wallet+=price;storage_.residentOrders[id]=1;
        }
    }
    desk.day=day;desk.plan=arrangeServices(day,std::move(plan),true);
    if(registrationRounds() && prison_.lockdown && prison_.plan.kind==0) desk.plan.work.fill({});
    desk.opensAt=tick_;
    desk.closesAt=((day-1)*1440+704+int((seed_+unsigned(day)*5)%17)-480)*minuteSteps();
    desk.decideAt=((day-1)*1440+1414+int((seed_+unsigned(day)*7)%20)-480)*minuteSteps();
    for(int job=0;job<serviceJobs;++job) {
        auto& crew=desk.crews[job];
        if(desk.plan.work[job].start<0) continue;
        const bool staffed=job==laundryJob || job==kitchenJob || job==shopJob || job==wasteJob;
        crew.seats=staffed ? 3+int(serviceRandom(3)) : job<10 ? 2+int(serviceRandom(3)) : 1+int(serviceRandom(2));
        const int wardens=int(serviceRandom(guardCount));
        for(int i=0;i<guardCount;++i) {
            const int id=inmateCount+(i+wardens)%guardCount;
            if(communityState_.contacts[id].onRoster) {crew.officer=id;break;}
        }
        crew.reserved=crew.officer>=0 && (job>=10 || serviceRandom(100)<25) ? 1 : 0;
        if(crew.reserved==crew.seats && job<10) --crew.reserved;
    }
}
int Game::formAllowance(bool eli) const {
    if(eli && refinedServices() && calendarDay()<service_.formsRestrictedUntil && applicationsPosted()) return 1;
    const auto& crews=service_.next.crews;
    const int postings=int(std::count_if(crews.begin(),crews.end(),[](const auto& crew){return crew.seats>0;}));
    const int places=std::accumulate(crews.begin(),crews.end(),0,[](int sum,const auto& crew){return sum+crew.seats;});
    if(postings<=1) return postings;
    return postings>=12 || places>=37 ? 3 : 2;
}
int Game::filedForms() const {
    const auto& crews=service_.next.crews;
    return int(std::count_if(crews.begin(),crews.end(),[](const auto& crew){return crew.eliApplied;}));
}
std::string Game::workApplicationBarrier(int job,ApplyMode mode) const {
    if(!operations_ || phase_!=Phase::Playing || job<0 || job>=serviceJobs || mode<ApplyMode::Standard || mode>=ApplyMode::Count)
        return "The duty desk cannot take this application.";
    if(!applicationsPosted() || tick_>=service_.next.closesAt || (registrationRounds() && !registrationIsOpen()))
        return "The registration desk takes tomorrow's forms from around nine until noon.";
    const auto& crew=service_.next.crews[job];
    if(!crew.seats) return "The duty office has not requested this assignment.";
    if(crew.eliApplied) return "Your form is already with the duty desk.";
    if((dailyFormLimits_ || refinedServices()) && filedForms()>=formAllowance()) return "Eli has used all the applications allowed for this rota.";
    if(mode==ApplyMode::Payment && credits_<5 && service_.priorityChits==0) return "Five credits or a priority chit are required to make that offer.";
    if(job<originalServiceJobs && !licensed(jobAt(job))) return activityAccess(jobAt(job));
    return {};
}
void Game::applyForWork(int job,ApplyMode mode) {
    if(!workApplicationBarrier(job,mode).empty()) return;
    input_.push_back({tick_,A::Count,22,job*4+int(mode)});
    auto& crew=service_.next.crews[job];
    crew.eliApplied=true;
    crew.method=mode;
    log(Kind::WorkSubmitted,{jobAt(job),0},int(mode));
    serviceSpeech("work_received","Duty desk",info(jobAt(job)).label);
}
void Game::decideApplications() {
    auto& desk=service_.next;
    if(desk.decided) return;
    desk.decided=true;
    std::array<int,serviceJobs> order{};
    std::iota(order.begin(),order.end(),0);
    std::stable_sort(order.begin(),order.end(),[&](int a,int b){
        if(storageEnabled() && essentialAssignment(a,desk.plan)!=essentialAssignment(b,desk.plan)) return essentialAssignment(a,desk.plan);
        return desk.plan.work[a].start<desk.plan.work[b].start;
    });
    for(int job:order) {
        auto& crew=desk.crews[job];
        if(!crew.seats) continue;
        const auto skillGroup=int(families[job]);
        const int officer=crew.officer;
        const int regard=officer>=0 ? communityState_.contacts[officer].regard : 0;
        const bool hostile=officer>=0 && regard< -37;
        const auto schedule=desk.plan.work[job];
        const auto overlaps=[&](int id) {
            for(int other:order) if(other!=job && overlap(schedule,desk.plan.work[other])) {
                if(id==applicantId ? desk.crews[other].eli : desk.crews[other].residents[id]) return true;
            }
            return false;
        };
        const auto merit=[&](int id){
            const auto& person=service_.training[id][skillGroup];
            const int managerView=id==applicantId ? regard*5 : int((seed_+unsigned(id)*37u+unsigned(job)*11u)%270)-130;
            return person.skill*2+std::min(1300,person.experience)/2+managerView+int(serviceRandom(650));
        };
        std::vector<std::pair<int,int>> pool;
        for(int id=0;id<inmateCount;++id)
            if(crew.applicants[id] && prison_.people[id].alive() && !prison_.people[id].penalty && !overlaps(id) &&
                (!laterAssignment(job) || (service_.training[id][skillGroup].skill>=targetSkill[job]-260 &&
                    service_.training[id][skillGroup].experience>=390)))
                pool.emplace_back(merit(id),id);
        bool possibleBuy=false;
        if(crew.eliApplied && !overlaps(applicantId) &&
            (!laterAssignment(job) || (service_.training[applicantId][skillGroup].skill>=targetSkill[job]-260 &&
                service_.training[applicantId][skillGroup].experience>=390))) {
            const auto method=crew.method;
            if(!hostile || method==ApplyMode::Standard) {
                possibleBuy=method==ApplyMode::Payment && officer>=0 && !refusesPayment(officer) && (credits_>=5 || service_.priorityChits);
                const int sponsor=possibleBuy ? 1350 : method==ApplyMode::Favour ? std::max(0,regard)*15 :
                    0;
                // New workers still enter the pool. An open seat can go to a learner.
                const int experienceGate=std::max(0,targetSkill[job]-service_.training[applicantId][skillGroup].skill);
                const int trainee=targetSkill[job]<175 && service_.training[applicantId][skillGroup].experience<130 ? 410 : 0;
                pool.emplace_back(merit(applicantId)+sponsor+trainee-experienceGate/3,applicantId);
            }
        }
        std::stable_sort(pool.begin(),pool.end(),[](auto a,auto b){return a.first>b.first;});
        const auto approve=[&](int id) {
            if(id==applicantId) crew.eli=true;
            else crew.residents.set(id);
        };
        for(int seat=0;seat<crew.reserved && !pool.empty();++seat) {
            const auto sponsor=std::find_if(pool.begin(),pool.end(),[&](auto candidate){
                if(candidate.second==applicantId)
                    return possibleBuy || (crew.method==ApplyMode::Favour && regard>18);
                return crew.officialBriefing[candidate.second] && (candidate.second+job)%4==0;
            });
            if(sponsor==pool.end()) break;
            approve(sponsor->second);pool.erase(sponsor);
        }
        const int selected=std::min(crew.seats-seatsUsed(crew),int(pool.size()));
        for(int i=0;i<selected;++i) approve(pool[i].second);
        if(crew.eli && possibleBuy) {
            if(service_.priorityChits) --service_.priorityChits;
            else {credits_-=5;communityState_.contacts[officer].credits+=5;}
        }
        if(crew.eliApplied) {
            if(crew.eli) log(Kind::ShiftBooked,{jobAt(job),0},desk.plan.work[job].start);
            else log(Kind::WorkDeclined,{jobAt(job),0},int(crew.method));
            serviceSpeech(crew.eli ? "work_accept" : hostile ? "work_hostile" : "work_refused",
                officer>=0 ? personName(officer) : "Duty desk",info(jobAt(job)).label);
        }
    }
}
void Game::askWorkInformation(int actor,int job,int offer) {
    auto& desk=service_.next;
    auto& crew=desk.crews[job];
    const auto& contact=communityState_.contacts[actor];
    if(offer>credits_) {serviceSpeech("quota_refuse",personName(actor));return;}
    const int names=int(crew.applicants.count())+int(crew.eliApplied);
    int applications=names, places=crew.seats;
    if(isWarden(actor)) {
        const int chance=28+contact.regard/2+offer*8;
        if(serviceRandom(100)>=unsigned(std::clamp(chance,7,95))) {
            serviceSpeech("quota_refuse",personName(actor));return;
        }
    } else {
        if(!crew.officialBriefing[actor] || (offer==0 && contact.regard<8 && serviceRandom(100)<47)) {
            serviceSpeech("quota_hearsay",personName(actor));return;
        }
        applications=crew.knownApplicationCount[actor];
        if(offer==0 && serviceRandom(100)<26) applications=std::max(0,applications+int(serviceRandom(5))-2);
    }
    if(offer>0) {
        credits_-=offer;
        (isWarden(actor) ? communityState_.contacts[actor].credits : prison_.people[actor].earnings)+=offer;
    }
    const auto statement=std::string(info(jobAt(job)).label)+" has "+std::to_string(places)+" place(s). I last heard about "+
        std::to_string(applications)+" application(s).";
    serviceSpeech(isWarden(actor) ? "quota_desk" : "quota_rumour",personName(actor),statement);
    log(Kind::WorkInformation,{jobAt(job),0},actor);
}
void Game::openWorkDay(Tick day) {
    if(service_.next.day==day) service_.today=std::move(service_.next);
    else {service_.today={};service_.today.day=day;service_.today.plan=prison_.plan;}
    service_.next={};
    service_.prepMeals=0;
    service_.showered.reset();
    for(auto& clean:service_.residentHygiene) clean=std::max(0,clean-1050);
    if(service_.payHeld && prison_.wallet>0) {
        const int paid=std::min(service_.payHeld,prison_.wallet);
        service_.payHeld-=paid;prison_.wallet-=paid;credits_+=paid;
        log(Kind::WagesPaid,{A::WasteCollection,0},paid);
    }
    collectActorNotes();
}
void Game::beginBookedService(int job,int end) {
    const auto task=jobAt(job);
    if(confined() || shift_.job!=A::Count || theft_.item>=0 || escapeRoute_>=0 ||
        visit_.stage!=Stage::Idle || need(N::Stamina)<1500) {
        log(Kind::ShiftMissed,{task,0});return;
    }
    if(refinedServices()) cancelDiningAction();
    prison_.place=PublicPlace::Cell;marketStage_=MarketStage::Away;service_.destination=-1;
    prison_.queued=false;prison_.mealReady=false;prison_.plate=-1;
    if(task_.request.id) cutTask();
    if(pending_) {log(Kind::Interrupted,*pending_,1);pending_.reset();}
    const Request r{task,++serial_};log(Kind::Requested,r);accept(r);
    if(storageEnabled()) {storage_.activeAssignment=job;shift_.assignment=job;}
    const auto shower=service_.today.plan.shower;
    shift_.showerMaintenance=job==jobIndex(A::Repair) && service_.today.plan.renovation<0 && shower && end<shower.open;
    shift_.canteenStock=refinedServices() && job==jobIndex(A::Canteen);
    const auto clockEnd=(calendarDay()*1440+end-480)*minuteSteps();
    task_.duration=std::max<Tick>(minuteSteps(),clockEnd-tick_-2*shiftTravelSteps);
    speak("scene","shift_depart","any","Eli",true);
}
void Game::coverShift(int job,int minute) {
    auto& crew=service_.today.crews[job];
    const auto work=service_.today.plan.work[job];
    if(work.start<0 || minute<work.start || crew.completed) return;
    if(!crew.started) {
        crew.started=true;
        if(crew.eli && refinedServices()) {
            const bool unavailable=atlas_.outside || atlas_.room>=0 || confined() || shift_.job!=A::Count || theft_.item>=0 || escapeRoute_>=0 ||
                visit_.stage!=Stage::Idle || need(N::Stamina)<1500 || service_.workCall.job>=0;
            if(unavailable) log(Kind::ShiftMissed,{jobAt(job),0});
            else {
                int officer=crew.officer;
                if(officer<0 || !communityState_.contacts[officer].onRoster)
                    for(int id=inmateCount;id<actorCount;++id) if(communityState_.contacts[id].onRoster) {officer=id;break;}
                service_.workCall={job,officer,tick_,tick_+145};
                log(Kind::WorkCalled,{jobAt(job),0},officer);
                subtitle_={"",officer>=0 ? personName(officer) : "Duty desk",
                    "Eli Mercer. It is time for your shift. Come with me.",tick_+190};
            }
        } else if(crew.eli) beginBookedService(job,work.end);
        if(job==laundryJob) {
            int loads=0;
            for(auto& record:service_.wardrobe) if(record.state==GS::Queued) {record.state=GS::InWash;++loads;}
            if(loads) log(Kind::LaundryOut,{},loads);
        }
        if(job==wasteJob) {
            service_.binAway=true;
            service_.inTransit=service_.bin;
            service_.bin.fill(0);
            if(tally(service_.inTransit)) log(Kind::RubbishTaken,{},tally(service_.inTransit));
        }
    }
    if(minute<work.end-5) return;
    crew.completed=true;
    if(!atlas_.enabled && job==8 && service_.today.plan.renovation>=0) renovateDistrict(service_.today.plan.renovation,crew.eliWorked);
    int finished=0;
    for(int id=0;id<inmateCount;++id) if(crew.residents[id] && prison_.people[id].alive() && !prison_.people[id].penalty) {
        auto& p=prison_.people[id];
        auto& skill=service_.training[id][int(families[job])];
        const int chance=74+(skill.skill-targetSkill[job])/45+std::min(16,skill.experience/95);
        const bool done=serviceRandom(100)<unsigned(std::clamp(chance,24,98));
        if(done) {skill.experience+=67;skill.skill=std::min(1500,skill.skill+43);++finished;}
        else skill.skill=std::max(0,skill.skill-23);
        const int pay=std::min(prison_.wallet,done ? assignmentRate(job)*2 : 1);
        prison_.wallet-=pay;p.earnings=std::min(100,p.earnings+pay);
        p.rest=std::max(0,p.rest-950);p.hunger=std::max(0,p.hunger-600);
    }
    const bool provided=finished>0 || crew.eliWorked || (crew.eli && activeWorkAssignment()==job && shift_.round==3);
    if(!storageEnabled()) {
        if(!provided) {
            const int cost=10+jobInfo(jobAt(job)).rate;
            prison_.wallet=std::max(0,prison_.wallet-cost);
            log(Kind::WorkCovered,{jobAt(job),0},cost);
        }
    } else if(!provided) {
        const bool staffingGap=seatsUsed(crew)==0 ||
            (crew.residents.none() && crew.eli && activeWorkAssignment()!=job);
        const bool officerAvailable=std::any_of(communityState_.contacts.begin()+inmateCount,
            communityState_.contacts.end(),[](const auto& officer){return officer.onRoster;});
        if(!essentialAssignment(job,service_.today.plan) || !staffingGap || !officerAvailable) {
            if(job==laundryJob) for(auto& cloth:service_.wardrobe)
                if(cloth.state==GS::InWash) cloth.state=GS::Queued;
            if(job==wasteJob) {
                for(unsigned i=0;i<service_.bin.size();++i) {service_.bin[i]+=service_.inTransit[i];service_.inTransit[i]=0;}
                service_.binAway=false;
            }
            return;
        }
        const int cost=16+assignmentRate(job)*4;
        prison_.wallet=std::max(0,prison_.wallet-cost);
        log(Kind::WorkCovered,{jobAt(job),0},cost);
    }
    if(job==installationJob) finishInstallations();
    if(atlas_.enabled && job==8 && service_.today.plan.renovation>=0) mapConstruction(crew.eliWorked);
    if(job==constructionJob) mapConstruction(crew.eliWorked,true);
    if(atlas_.enabled && (job==shopJob || job==kitchenJob)) {
        const int room=mapWorkRoom(job,calendarDay());
        if(room>=0) atlas_.rooms[room].stock=std::min(5,atlas_.rooms[room].stock+2);
    }
    if(refinedServices() && job==jobIndex(A::Canteen)) {
        for(int id=0;id<foodCount;++id) prison_.foodStock[id]=std::min(250,prison_.foodStock[id]+(id<26 ? 10 : 5));
        service_.prepMeals+=3+finished;
        log(Kind::ServicePerk,{A::Canteen,0},0);
    }
    if(job==laundryJob) {
        int loads=0;
        for(auto& record:service_.wardrobe) if(record.state==GS::InWash) {record={GS::InLocker,0};++loads;}
        service_.lastWash=int(calendarDay());
        if(loads) {log(Kind::LaundryBack,{},loads);serviceSpeech("laundry_return","Duty desk");}
    } else if(job==wasteJob) {
        const int load=tally(service_.inTransit)+std::accumulate(service_.residentBins.begin(),service_.residentBins.end(),0);
        service_.residentBins.fill(0);service_.inTransit.fill(0);service_.binAway=false;service_.lastRubbish=int(calendarDay());
        log(Kind::RubbishBack,{},load);
        serviceSpeech("rubbish_return","Duty desk");
    } else if(job==shopJob) {
        for(auto& item:prison_.goods) item=std::min(12,item+2);
        for(auto& item:prison_.property) item=std::min(14,item+2+int(serviceRandom(3)));
        for(auto& item:prison_.materials) item=std::min(22,item+3);
        for(auto& item:service_.shopWash) item=std::min(9,item+2);
        for(unsigned item=0;item<service_.shopClothes.size();++item)
            if(service_.shopClothes[item]<4 && (item%6<3 || serviceRandom(4)==0)) ++service_.shopClothes[item];
        log(Kind::ServicePerk,{A::Stockroom,0},0);
    } else if(job==kitchenJob) {
        for(int i=0;i<20;++i) prison_.foodStock[i]=std::min(250,prison_.foodStock[i]+13);
        service_.prepMeals=(refinedServices() ? service_.prepMeals : 0)+3+finished;
        log(Kind::ServicePerk,{A::Kitchen,0},0);
    } else if(job==jobIndex(A::Repair) && service_.today.plan.shower && work.end<service_.today.plan.shower.open) {
        log(Kind::ServicePerk,{A::Repair,0},0);
    }
}
void Game::settleServiceWork(Action job,bool completed) {
    if(!operations_ || !isJob(job)) return;
    const int i=storageEnabled() ? activeWorkAssignment() : jobIndex(job);
    auto& record=service_.training[applicantId][int(families[i])];
    if(completed) {
        record.experience+=105;
        record.skill=std::min(1700,record.skill+85);
        service_.today.crews[i].eliWorked=true;
        if(i==installationJob) finishInstallations();
        if(i==8 && service_.today.plan.renovation>=0) renovateDistrict(service_.today.plan.renovation,true);
        if(i==constructionJob) mapConstruction(true,true);
        if(i==kitchenJob) {
            const int dish=13+int(serviceRandom(7));
            prison_.pantry[dish]=std::min(99,prison_.pantry[dish]+1);
            log(Kind::ServicePerk,{job,0},dish+1);
        } else if(i==shopJob && serviceRandom(100)<72) {
            const int item=8+int(serviceRandom(2));
            inventory_[item]=std::min(99,inventory_[item]+1);
            log(Kind::ServicePerk,{job,0},item+1);
        }
    } else {
        record.skill=std::max(0,record.skill-44+shift_.round*7);
    }
    log(Kind::JobPractice,{job,0},int(completed));
}
void Game::updateServices(int minute) {
    if(tick_==registrationOpens() && calendarDay()+1<days_+1) {
        postWorkDesk(calendarDay()+1);
        if(!registrationRounds()) serviceSpeech("work_forms","Duty desk");
    }
    auto& desk=service_.next;
    if(desk.day==calendarDay()+1 && tick_>desk.opensAt && tick_<=desk.closesAt) {
        const bool limited=dailyFormLimits_ || refinedServices();
        const int allowance=limited ? formAllowance(false) : 0;
        for(int j=0;j<serviceJobs;++j) {
            auto& crew=desk.crews[j];
            if(!crew.seats || serviceRandom(100)>=unsigned(j<3 || j>=12 ? 26 : 14)) continue;
            const int id=int(serviceRandom(inmateCount));
            const auto& person=prison_.people[id];
            if(!person.alive() || person.penalty || person.rest<2200) continue;
            if(registrationRounds() && service_.registration.day==calendarDay() &&
                !service_.registration.delivered.test(id)) continue;
            if(crew.officer>=0 && !crew.officialBriefing[id]) {
                const auto& applicant=communityState_.contacts[id];
                const bool paid=person.earnings>2 && serviceRandom(100)<19;
                if(paid || serviceRandom(100)<unsigned(applicant.personality==0 ? 61 : 34)) {
                    crew.officialBriefing.set(id);
                    crew.knownApplicationCount[id]=int(crew.applicants.count())+int(crew.eliApplied);
                    if(paid) {--prison_.people[id].earnings;++communityState_.contacts[crew.officer].credits;}
                }
            }
            const auto forms=std::count_if(desk.crews.begin(),desk.crews.end(),[&](const AssignedCrew& f){return f.applicants[id];});
            if(forms>=(limited ? allowance : 2+(id%4==0))) continue;
            const int interest=(j<3 || j>=12 ? 63 : 41)+(crew.officialBriefing[id] ? 12 : 0)+
                (storageEnabled() && j==installationJob ? 17 : 0);
            if(serviceRandom(100)<unsigned(interest)) crew.applicants.set(id);
        }
    }
    if(desk.day==calendarDay()+1 && tick_>=desk.decideAt && !desk.decided) decideApplications();
    if(prison_.lockdown) {
        for(auto& g:service_.wardrobe) if(g.state==GS::InWash) g.state=GS::Queued;
        for(unsigned i=0;i<service_.bin.size();++i) service_.bin[i]+=service_.inTransit[i];
        service_.inTransit.fill(0);service_.binAway=false;
    } else {
        for(int j=0;j<serviceJobs;++j) if(service_.today.crews[j].seats) coverShift(j,minute);
    }
    if(prison_.plan.shower.contains(minute) && !prison_.lockdown && minute%3==0) {
        const int id=(minute/3+int(calendarDay()*7))%inmateCount;
        if(prison_.people[id].alive() && !prison_.people[id].penalty && !service_.showered[id] && service_.residentHygiene[id]<7600) {
            service_.showered.set(id);service_.residentHygiene[id]=9400;
            prison_.people[id].mood=std::min(10000,prison_.people[id].mood+620);
        }
    }
    updateWardrobe();
    updateBladderAccident();
    const int rubbish=tally(service_.floor);
    if(rubbish || service_.wetFloor) {
        shaken_=std::min(10000,shaken_+std::min(26,rubbish)+(service_.wetFloor ? 8 : 0));
        mood_=std::max(0,mood_-std::min(20,rubbish)-(service_.wetFloor ? 6 : 0));
    }
    if(minute%47==0 && subtitle_.expires<=tick_ && prison_.place==PublicPlace::Cell && shift_.job==A::Count) {
        if(service_.wetFloor || rubbish>=3) serviceSpeech("mess_hint");
        else if(tally(service_.bin)>=binCapacity) serviceSpeech("bin_hint");
        else if(std::any_of(service_.worn.begin(),service_.worn.end(),[&](int id){return service_.wardrobe[id].soil>2100;}))
            serviceSpeech("clothes_hint");
    }
}
void Game::updateWardrobe() {
    const bool heavy=atWork() && jobInfo(shift_.job).exertion>22;
    const bool outdoors=prison_.place==PublicPlace::Common || escapeRoute_>=0;
    for(int id:service_.worn) {
        auto& piece=service_.wardrobe[id];
        const int rate=1+int(heavy)*3+int(outdoors && garments[id].kind==Gm::Shoes)*3;
        piece.soil=std::min(10000,piece.soil+rate);
    }
    const int soil=std::accumulate(service_.worn.begin(),service_.worn.end(),0,[&](int sum,int id){return sum+service_.wardrobe[id].soil;})/3;
    auto& clothing=needs_[int(N::Clothing)];
    clothing=std::clamp(8700-soil*4/5,1000,9200);
}
std::string Game::garmentCondition(int id) const {
    const auto& item=service_.wardrobe.at(id);
    if(item.state==GS::Queued) return "In the laundry bucket";
    if(item.state==GS::InWash) return "Away in the laundry";
    if(item.state==GS::Missing) return "At the shop";
    const bool wearing=service_.worn[int(garments[id].kind)]==id;
    std::string result=wearing ? "Wearing / " : "";
    result+=clothingCondition(item.soil);
    return result;
}
int Game::wasteCount(int category) const {
    if(category==0) return tally(service_.loose);
    if(category==1) return tally(service_.bin)+tally(service_.inTransit);
    return tally(service_.floor);
}
std::string Game::homeBarrier(HomeAction action,int value,bool planning) const {
    if(!operations_ || phase_!=Phase::Playing || theft_.item>=0 || int(action)<0 || action>=HomeAction::Count)
        return "This interaction is unavailable.";
    if(action==HomeAction::Clinic) return clinicBarrier(ClinicCare(value));
    if(action==HomeAction::Transfer) {
        if(atlas_.room>=0) return "Go back through the unescorted corridor.";
        if(value<int(PublicPlace::Cell) || value>int(PublicPlace::Gym) || value==int(PublicPlace::Corner))
            return "That destination is unavailable.";
        const auto destination=PublicPlace(value);
        const auto here=shopping() ? PublicPlace::Shop : publicPlace();
        if(encounters_.trainingEnd) return "Leave the training station before walking out.";
        if(destination==here) return "Eli is already there.";
        if(confined() || inCorner() || shift_.job!=A::Count || escapeRoute_>=0 ||
            (marketStage_!=MarketStage::Away && !shopping()) || exitSceneProgress()<1.f ||
            (here!=PublicPlace::Cell && here!=PublicPlace::Shop && publicArrival()<1.f))
            return "Eli cannot leave yet.";
        if(visit_.stage!=Stage::Idle || pending_ || task_.request.id || prison_.plate>=0 ||
            (refinedServices() && (prison_.queued || awaitingDiningTray() || needsDiningTable() || workCall().job>=0)))
            return "Finish the current activity before leaving.";
        if(destination==PublicPlace::Cell) return {};
        if(!facilityOpen(destination)) return "The destination is closed. Check the wall timetable.";
        if(destination==PublicPlace::Shop && tick_<banUntil_) return "Eli is currently barred from the shop.";
        return {};
    }
    if(action==HomeAction::FieldCall) {
        if(prison_.place==PublicPlace::Infirmary || prison_.place==PublicPlace::Corner ||
            visit_.stage!=Stage::Idle || exitSceneProgress()<1.f || escapeRoute_>=0 ||
            (marketStage_!=MarketStage::Away && !shopping()) || (shift_.job!=A::Count && !atWork()))
            return "Medical staff are unavailable here.";
        if(prison_.plate>=0) return "Finish eating before requesting an escort.";
        return {};
    }
    if(action==HomeAction::TakeShower) {
        const bool shared=prison_.place==PublicPlace::Showers;
        const bool inCell=dailyFormLimits_ && prison_.place==PublicPlace::Cell && installed(CellUpgrade::Shower) &&
            shift_.job==A::Count && marketStage_==MarketStage::Away && !confined() && escapeRoute_<0 && exitSceneProgress()>=1.f;
        if(value<0 || value>3 || (!shared && !inCell) || (!planning && (task_.request.id || visit_.stage!=Stage::Idle)))
            return "Wait until a shower is available and Eli is free.";
        if(value && !hygieneStock(value)) return "Eli has run out of that wash product.";
        if(shared) {
            if(!facilityOpen(PublicPlace::Showers) || (dailyFormLimits_ && publicArrival()<1.f))
                return "Wait until Eli reaches the open shower stalls.";
            const int minute=int((480+tick_/minuteSteps())%1440);
            if(prison_.plan.shower.close-minute<11) return "The officer has stopped admitting people to the stalls.";
        }
        return {};
    }
    if(action==HomeAction::BuyWash) {
        if(value<0 || value>=int(service_.shopWash.size()) || !shopping() || !tradeBarrier().empty())
            return "Buy wash products from the shop.";
        if(!service_.shopWash[value]) return "This product is sold out.";
        return credits_<3+value ? "Eli needs more credits." : "";
    }
    if(action==HomeAction::AskWork) {
        const int actor=value/512, job=(value%512)/16;
        if(value<0 || actor>=actorCount || job>=serviceJobs || !contactPresent(actor))
            return "Choose someone nearby and an assignment on tomorrow's paper.";
        if(!applicationsPosted() || !service_.next.crews[job].seats) return "The desk has no current form to ask about.";
        return {};
    }
    if(action==HomeAction::AskNote) {
        const int actor=value/16;
        if(value<0 || actor>=actorCount || !contactPresent(actor)) return "Choose someone nearby first.";
        return {};
    }
    if(action==HomeAction::DiscardNote)
        return noteTitle(value).empty() ? "That report is unavailable." : "";
    if(action==HomeAction::BuyGarment) {
        if(value<0 || value>=garmentCount || !shopping() || !tradeBarrier().empty()) return "Buy clothes while the shop is open.";
        if(!stockedGarment(value)) return "This piece is sold out.";
        if(garment(value).state!=GS::Missing) return "Eli already owns this garment.";
        return credits_<garments[value].price ? "Eli needs more credits." : "";
    }
    if(prison_.place!=PublicPlace::Cell || shift_.job!=A::Count || marketStage_!=MarketStage::Away ||
        (!planning && (visit_.stage!=Stage::Idle || task_.request.id || pending_)) || confined() || escapeRoute_>=0)
        return "Wait until Eli is free in his cell.";
    if(action==HomeAction::Wear || action==HomeAction::Laundry) {
        if(value<0 || value>=garmentCount || garment(value).state!=GS::InLocker) return "That garment is unavailable.";
        if(service_.worn[int(garments[value].kind)]==value) return "Change out of that garment first.";
    }
    if(action==HomeAction::BinWaste) {
        if(!wasteCount(0)) return "Nothing is waiting to be thrown away.";
        if(service_.binAway) return "Collectors have taken the bin.";
        if(wasteCount(1)>=binCapacity) return "The bin is full. Keep the rest until collection or put it on the floor.";
    }
    if(action==HomeAction::DropWaste && !wasteCount(0)) return "Nothing is waiting to be thrown away.";
    if(action==HomeAction::CleanSpill && !service_.wetFloor && !wasteCount(2)) return "The floor is clear.";
    return {};
}
void Game::homeAction(HomeAction action,int value) {homeAction(action,value,true);}
void Game::homeAction(HomeAction action,int value,bool record) {
    if(!homeBarrier(action,value).empty()) return;
    if(record) input_.push_back({tick_,A::Count,23,int(action)*65536+value});
    service_.sceneGesture=tick_;
    switch(action) {
        case HomeAction::Transfer:
            prison_.place=PublicPlace::Cell; marketStage_=MarketStage::Away;
            prison_.queued=false;prison_.mealReady=false;prison_.queueAhead=-1;
            prison_.interaction=-1;prison_.sports=false;prison_.socialUntil=0;
            beginSceneExit();service_.destination=value;
            break;
        case HomeAction::Clinic: {
            Request r{A::Medical,++serial_};
            visit_={Stage::Approaching,0,r,Aid::None,0};
            visit_.clinic=ClinicCare(value);
            log(Kind::Requested,r);log(Kind::Accepted,r);log(Kind::Called,r);
            break;
        }
        case HomeAction::FieldCall: {
            if(prison_.place!=PublicPlace::Cell || shopping()) {
                prison_.place=PublicPlace::Cell;marketStage_=MarketStage::Away;
                prison_.queued=false;prison_.mealReady=false;prison_.queueAhead=-1;
                prison_.interaction=-1;prison_.sports=false;
                if(task_.request.id) cutTask();
                beginSceneExit();
            }
            Request r{A::Medical,++serial_};
            visit_={Stage::Approaching,0,r,Aid::None,0};
            visit_.emergency=true;
            if(atWork()) {
                visit_.worksite=shift_.job;
                if(task_.request.id) cutTask();
                shift_.stage=ShiftStage::Working;shift_.waitingForDoctor=true;
            }
            log(Kind::Requested,r);log(Kind::Accepted,r);
            log(Kind::Called,r,visit_.worksite==A::Count ? 0 : int(visit_.worksite)+1);
            speak("offer","medical","receptive","Eli",true);
            break;
        }
        case HomeAction::Wear: {
            service_.pendingGarment=value;
            Request r{A::Clothes,++serial_};
            log(Kind::Requested,r);accept(r);break;
        }
        case HomeAction::Laundry:
            service_.wardrobe[value].state=GS::Queued;
            serviceSpeech("laundry_bucket","Eli",garments[value].name);
            break;
        case HomeAction::BuyGarment:
            credits_-=garments[value].price;prison_.wallet+=garments[value].price;
            --service_.shopClothes[value];service_.wardrobe[value]={GS::InLocker,0};
            log(Kind::ClothesBought,{},value);break;
        case HomeAction::BinWaste:
            for(unsigned i=0;i<service_.bin.size();++i) {
                const int amount=std::min(service_.loose[i],binCapacity-tally(service_.bin));
                service_.loose[i]-=amount;service_.bin[i]+=amount;
            }
            serviceSpeech("bin_drop");break;
        case HomeAction::DropWaste:
            for(unsigned i=0;i<service_.floor.size();++i) service_.floor[i]+=service_.loose[i];
            service_.loose.fill(0);log(Kind::WasteLoose);serviceSpeech("mess_hint");break;
        case HomeAction::CleanSpill: {
            Request r{A::ScrubFloor,++serial_};
            log(Kind::Requested,r);accept(r);break;
        }
        case HomeAction::DiscardNote:
            if(value<32768) service_.discardedVisits.push_back(unsigned(value));
            else service_.copies.at(value-32768).discarded=true;
            produceWaste(Waste::Paper);log(Kind::NoteDiscarded);break;
        case HomeAction::AskNote: offerClinicCopy(value/16,value%16);break;
        case HomeAction::AskWork: askWorkInformation(value/512,(value%512)/16,value%16);break;
        case HomeAction::BuyWash:
            --service_.shopWash[value];service_.washSupplies[value]+=2;credits_-=3+value;prison_.wallet+=3+value;
            break;
        case HomeAction::TakeShower: {
            service_.showerProduct=value;service_.explicitShower=dailyFormLimits_;
            if(value==1) --supplies_[int(Supply::Soap)];
            else if(value>1) --service_.washSupplies[value-2];
            Request r{A::Shower,++serial_};log(Kind::Requested,r);accept(r);
            task_.duration=10*minuteSteps();
            if(prison_.place==PublicPlace::Showers) {task_.route.clear();task_.next=0;}
            if(value==1 && dailyFormLimits_) log(Kind::SupplyUsed,r,int(Supply::Soap));
            break;
        }
        default: break;
    }
}
void Game::wearFromLocker(Request r) {
    const int id=service_.pendingGarment;
    if(id<0) return;
    service_.worn[int(garments[id].kind)]=id;
    service_.pendingGarment=-1;
    log(Kind::Garment,r,id);
    serviceSpeech("change_garment","Eli",garments[id].name);
}
void Game::produceWaste(Waste type) {
    if(operations_) {
        auto& loose=service_.loose[int(type)];
        if(tally(service_.loose)<14) ++loose;
        else ++service_.floor[int(type)];
    }
}
void Game::giveClothingImpression(int actor) {
    if(!operations_ || !contactPresent(actor)) return;
    const auto& contact=communityState_.contacts[actor];
    if(service_.impressions[actor]==contact.generation) return;
    service_.impressions[actor]=contact.generation;
    int style=0;
    for(int id:service_.worn) if(service_.wardrobe[id].soil<1900) style+=garments[id].style;
    if(style>=4 && (contact.personality==1 || contact.personality==4)) {
        setContactRegard(actor,std::min(12,style+2));
        serviceSpeech("clothing_notice",personName(actor));
    }
}
int Game::hygieneStock(int product) const {
    if(product==1) return supplies_[int(Supply::Soap)];
    if(product==2 || product==3) return service_.washSupplies[product-2];
    return 0;
}
std::string Game::operationsHint() const {
    if(!operations_) return {};
    if(service_.wetFloor) return "The spill needs cleaning.";
    if(service_.binAway) return "The collectors have taken the bin.";
    if(wasteCount(1)>=binCapacity) return "The bin is full.";
    if(wasteCount(0)) return "There is rubbish waiting to be put away.";
    return {};
}
}

namespace wd {
void Game::collectActorNotes() {
    for(int id=0;id<actorCount;++id) {
        const auto& c=communityState_.contacts[id];
        if(!c.onRoster || (id<inmateCount && !prison_.people[id].alive())) continue;
        const int owned=service_.ownedNotes[id];
        if(owned>=0 && service_.copies[owned].generation!=c.generation) service_.ownedNotes[id]=-1;
        if(service_.noteDue[id]>calendarDay() || serviceRandom(100)>=unsigned(calendarDay()==0 ? 52 : 29)) continue;
        int type=0;
        if(id<inmateCount) {
            const auto& person=prison_.people[id];
            if(person.health<6500 || person.hunger<4300) type=1;
            else if(person.thirst<5700) type=2;
            else if(person.rest<6300) type=3;
            else if(person.mood<4600) type=4;
        } else if(c.energy<64) type=3;
        else if(c.morale<51) type=4;
        constexpr std::array topic{"clinic_stable","clinic_food","clinic_water","clinic_rest","clinic_mood"};
        const auto& variants=writing_->serviceWords.at(topic[type]);
        const auto patient=personName(id);
        const auto text=variants[serviceRandom(unsigned(variants.size()))];
        const int index=int(service_.copies.size());
        if(index>=32000) break;
        service_.copies.push_back({patient,text,int(calendarDay()),id,c.generation});
        service_.ownedNotes[id]=index;service_.noteDue[id]=int(calendarDay())+4+int(serviceRandom(7));
        if(c.personality==0 && serviceRandom(100)<26) {
            const int friendId=(id*7+3)%actorCount;
            if(communityState_.contacts[friendId].onRoster) service_.borrowedNotes[friendId]=index;
        }
    }
}
void Game::offerClinicCopy(int actor,int offer) {
    const auto& contact=communityState_.contacts[actor];
    const int own=service_.ownedNotes[actor], other=service_.borrowedNotes[actor];
    const int chosen=other>=0 && serviceRandom(100)<42 ? other : own;
    if(chosen<0 || service_.copies[chosen].discarded) {serviceSpeech("clinic_missing",personName(actor));return;}
    const bool privacy=contact.personality==2 || contact.personality==5;
    const bool consent=chosen==other || (!privacy || contact.regard>60);
    const int chance=(privacy ? 14 : 39)+contact.regard/2+std::min(23,offer*4);
    if(!consent || offer>credits_ || serviceRandom(100)>=unsigned(std::clamp(chance,4,95))) {
        serviceSpeech("clinic_private",personName(actor));return;
    }
    const int source=chosen;
    const auto exists=std::find_if(service_.copies.begin(),service_.copies.end(),[&](const ClinicCopy& copy){
        const auto& original=service_.copies[source];
        return copy.actor==-1-original.actor && copy.generation==original.generation && copy.day==original.day && !copy.discarded;
    });
    if(exists!=service_.copies.end()) {serviceSpeech("clinic_duplicate",personName(actor));return;}
    credits_-=offer;
    if(isWarden(actor)) communityState_.contacts[actor].credits+=offer;else prison_.people[actor].earnings+=offer;
    auto paperwork=service_.copies.at(chosen);
    paperwork.actor=-1-paperwork.actor;
    if(service_.copies.size()>=32768) return;
    service_.copies.push_back(std::move(paperwork));
    log(Kind::ClinicShared,{},actor);
    serviceSpeech("clinic_share",personName(actor));
}
std::vector<int> Game::lockerNotes() const {
    std::vector<int> notes;
    for(unsigned i=0;i<medicalRecords_.size() && i<32768;++i)
        if(std::find(service_.discardedVisits.begin(),service_.discardedVisits.end(),i)==service_.discardedVisits.end())
            notes.push_back(int(i));
    for(unsigned i=0;i<service_.copies.size();++i)
        if(service_.copies[i].actor<0 && !service_.copies[i].discarded) notes.push_back(32768+int(i));
    return notes;
}
std::string Game::noteTitle(int id) const {
    if(id>=32768) {
        const int index=id-32768;
        if(index>=int(service_.copies.size()) || service_.copies[index].actor>=0 || service_.copies[index].discarded) return {};
        return service_.copies[index].patient+" / Clinic copy";
    }
    if(id<0 || id>=int(medicalRecords_.size()) ||
        std::find(service_.discardedVisits.begin(),service_.discardedVisits.end(),unsigned(id))!=service_.discardedVisits.end()) return {};
    return "Eli Mercer / Visit "+std::to_string(id+1);
}
std::string Game::readLockerNote(int id) const {
    auto title=noteTitle(id);
    if(title.empty()) return {};
    std::ostringstream report;
    report<<title<<"\n\n";
    if(id>=32768) {
        const auto& saved=service_.copies[id-32768];
        report<<"Clinic note filed on Day "<<saved.day+1<<".\n\n"<<saved.text;
    } else writeMedicalVisit(report,medicalRecords_[id]);
    return report.str();
}
ActorMovement Game::actorMovement(int id,float alpha) const {
    if(id<0 || id>=actorCount || !operations_) return {id,ActorRoutine::Away,0};
    const int minute=int((480+tick_/minuteSteps())%1440);
    const auto& person=communityState_.contacts[id];
    if(!person.onRoster) return {id,ActorRoutine::Away,0};
    if(isWarden(id)) {
        if(officerOnRegistrationRound(id)) return {id,ActorRoutine::Registration,0};
        const int start=(id-inmateCount)%3*240+325;
        const bool duty=minute>=start && minute<start+580;
        return {id,duty ? ActorRoutine::Patrol : ActorRoutine::Away,
            float((minute+id*11)%65)/65.f};
    }
    if(!prison_.people[id].alive() || prison_.people[id].penalty) return {id,ActorRoutine::Away,0};
    for(int j=0;j<serviceJobs;++j) {
        const auto& work=service_.today.plan.work[j];
        if(!prison_.lockdown && service_.today.crews[j].residents[id] && minute>=work.start && minute<work.end)
            return {id,ActorRoutine::Working,saturate(float(minute-work.start)/std::max(1,work.end-work.start))};
    }
    if(prison_.mealService>=0) {
        if(prison_.servedResidents[id]) {
            const float age=(float(tick_-service_.mealsServedAt[id])+alpha)/float(minuteSteps());
            if(age<4.f) return {id,ActorRoutine::ToTable,saturate(age/4.f)};
            if(age<22.f) return {id,ActorRoutine::AtTable,saturate((age-4.f)/18.f)};
        } else if(prison_.people[id].hunger<8200 || prison_.people[id].thirst<6600)
            return {id,ActorRoutine::Waiting,float((id*5+minute)%21)/21.f};
    }
    if(prison_.plan.shower.contains(minute) && !service_.showered[id] &&
       service_.residentHygiene[id]<7400 && (minute+id*11)%17<9)
        return {id,ActorRoutine::Shower,float((minute+id*11)%17)/17.f};
    if(prison_.plan.common.contains(minute) && prison_.people[id].rest>2800 && ((id*3+calendarDay())%9)<6)
        return {id,ActorRoutine::Leisure,float((minute*3+id*13)%77)/77.f};
    if(prison_.plan.shop.contains(minute) && prison_.people[id].earnings>=3 && (minute+id*31)%77<13)
        return {id,ActorRoutine::AtCounter,float((minute+id*31)%77)/13.f};
    return {id,ActorRoutine::Away,0};
}
std::vector<int> Game::crewOnSite() const {
    std::vector<int> crew;
    if(!operations_ || !atWork()) return crew;
    const int j=activeWorkAssignment();
    if(j<0) return crew;
    const auto& staff=service_.today.crews[j];
    for(int id=0;id<inmateCount;++id) if(staff.residents[id] && prison_.people[id].alive() && !prison_.people[id].penalty)
        crew.push_back(id);
    const int minute=int((480+tick_/minuteSteps())%1440);
    if(staff.officer>=0 && communityState_.contacts[staff.officer].onRoster && !officerOnRegistrationRound(staff.officer) &&
       (crew.empty() || (minute+staff.officer*11)%69<17)) crew.push_back(staff.officer);
    return crew;
}
void Game::markCaught(int actor) {
    if(!operations_) return;
    int officer=-1;
    for(int person:scenePeople()) if(isWarden(person)) {officer=person;break;}
    if(officer<0) for(int i=inmateCount;i<actorCount;++i) if(communityState_.contacts[i].onRoster) {officer=i;break;}
    const auto witnessed=shopping() ? PublicPlace::Shop : atWork() ? PublicPlace::Corner : prison_.place;
    service_.caught={actor,officer,witnessed,tick_};
    if(actor>=0) log(Kind::CustodyObserved,{},actor);
}
void Game::updateTravel() {
    if(service_.destination<0 || exitSceneProgress()<1.f) return;
    const auto destination=travelDestination();
    service_.destination=-1;
    if(destination==PublicPlace::Cell || !facilityOpen(destination) || confined() || shift_.job!=A::Count || escapeRoute_>=0)
        return;
    if(destination==PublicPlace::Shop) {
        if(tick_<banUntil_) return;
        marketStage_=MarketStage::Inside;marketSince_=tick_;
        log(Kind::ShopEntered);
    } else {
        prison_.place=destination;prison_.entranceTick=tick_;++prison_.placeVisit;
        if(destination==PublicPlace::Dining || destination==PublicPlace::Common)
            log(destination==PublicPlace::Dining ? Kind::EnteredDining : Kind::EnteredCommon);
    }
    prison_.theftUsed=false;
}
void Game::beginSceneExit(bool escort) {
    if(!operations_) return;
    service_.exitSince=tick_;
    service_.destination=-1;
    service_.escortedExit=escort;
    if(escort) {
        if(task_.request.id) cutTask();
        if(pending_) {log(Kind::Interrupted,*pending_,1);pending_.reset();}
        if(visit_.stage!=Stage::Idle) {
            log(Kind::VisitInterrupted,visit_.request,int(visit_.stage));
            visit_={};
        }
        serviceSpeech("escorted","Duty desk");
    }
}
float Game::exitSceneProgress(float alpha) const {
    if(!operations_ || phase_!=Phase::Playing || atWork() || shopping()) return 1.f;
    return saturate((float(tick_-service_.exitSince)+alpha)/(service_.escortedExit ? 132.f : 92.f));
}
void Game::updateBladderAccident() {
    if(bladder_<9850) {service_.bladderMinutes=0;return;}
    if(++service_.bladderMinutes<11) return;
    service_.bladderMinutes=0;bladder_=420;needs_[int(N::Toileting)]=9580;
    for(unsigned part=1;part<3;++part) {
        auto& soiled=service_.wardrobe[service_.worn[part]];
        soiled.soil=std::min(10000,soiled.soil+5300);
    }
    const bool publicPlace=prison_.place!=PublicPlace::Cell || shopping() || atWork() || escapeRoute_>=0;
    log(Kind::BladderAccident,{},int(publicPlace));
    mood_=std::max(0,mood_-(publicPlace ? 1350 : 660));
    shaken_=std::min(10000,shaken_+(publicPlace ? 1550 : 690));
    if(publicPlace) {
        const int fine=std::min(2,credits_);
        credits_-=fine;prison_.wallet+=fine;
        log(Kind::Fine,{},fine);
        serviceSpeech("spill_public","Duty desk");
    } else {
        service_.wetFloor=true;serviceSpeech("spill_cell");
    }
}
}
