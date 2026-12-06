#include "sim.hpp"
#include <bit>
#include <sstream>
#include <stdexcept>

namespace wd {
using A=Action;
using N=Need;
const std::array<Property,12> properties={{
    {"Family photo","Revisit a family memory",5,false},{"Pocket sketchbook","Draw postcards",4,false},
    {"Puzzle book","Solve word puzzles",4,false},{"Study primer","Study a chapter",6,false},
    {"Harmonica","Practice music",8,false},{"Sewing kit","Mend a seam",5,false},
    {"Pocket comb","Groom hair",2,false},{"Spare overshirt","Third change of clothes",6,false},
    {"Tea sachets","Brew two cups",2,true},{"Hand balm","Two applications",2,true},
    {"Apples","Two fresh snacks",3,true},{"Rolled oats","Two extra servings",3,true}
}};
const std::array<A,10> jobs{A::Bind,A::Sort,A::Grow,A::Print,A::Kitchen,A::Tailor,A::Dispatch,A::Stockroom,A::Repair,A::YardWork};
const std::array<A,6> premiumJobs{A::Archive,A::Lab,A::Canteen,A::Electronics,A::Upholstery,A::Quality};
int jobIndex(A a) {
    if(a==A::WasteCollection) return facilityJobs;
    const auto it=std::find(jobs.begin(),jobs.end(),a);
    if(it!=jobs.end()) return int(it-jobs.begin());
    const auto premium=std::find(premiumJobs.begin(),premiumJobs.end(),a);
    return premium==premiumJobs.end() ? -1 : int(jobs.size()+premium-premiumJobs.begin());
}
bool isJob(A a) { return jobIndex(a)>=0; }
const JobInfo& jobInfo(A a) {
    static constexpr std::array<JobInfo,jobCount> details{{
        {"bindery",3,1,17},{"laundry",2,9,32},{"greenhouse",4,10,32},{"print room",2,11,17},
        {"kitchen",3,11,24},{"sewing room",3,9,14},{"mailroom",2,1,13},{"stockroom",4,10,29},
        {"maintenance bench",3,8,19},{"grounds shed",4,10,34},
        {"archive",6,1,17},{"sample laboratory",8,10,21},{"canteen office",10,8,19},
        {"audio bench",13,2,26},{"upholstery room",15,5,35},{"certification room",18,3,29},{"waste transfer yard",3,-1,32}
    }};
    return details.at(jobIndex(a));
}
bool isSwitchAction(A a) {
    return (a>=A::WindowOpen && a<=A::LampOff) || a==A::Blanket || (a>=A::BlanketOff && a<=A::CeilingOff);
}
bool Game::switchOn(int i) const {
    if(i<4) return std::array{window_,radio_,lamp_,blanket_}.at(i);
    return roomSettings_.at(i-4);
}

void Game::setProperty(unsigned mask) {
    if(phase_!=Phase::Ready || (mask>>properties.size()) || std::popcount(mask)>packLimit())
        throw std::invalid_argument("The number of packed items exceeds the intake limit.");
    for(int i=0;i<int(properties.size());++i) if((mask&(1u<<i)) && !canPack(i)) throw std::invalid_argument("A packed item is still locked.");
    packed_=mask; inventory_.fill(0);
    for(unsigned i=0;i<properties.size();++i)
        if(mask&(1u<<i)) inventory_[i]=properties[i].consumed ? 2 : 1;
}
void Game::switchRoom(int i) {
    if(phase_!=Phase::Playing || i<0 || i>=int(roomSwitchNames.size()) || escapeRoute_>=0 ||
        (expanded_ && shift_.job!=A::Count) || (progressive_ && roomSwitchLevel(i)>progressLevel_) || (!expanded_ && i>2)) return;
    static constexpr A on[]={A::WindowOpen,A::RadioOn,A::LampOn,A::Blanket,A::CurtainOn,A::FanOn,A::HeaterOn,A::CeilingOn};
    static constexpr A off[]={A::WindowClose,A::RadioOff,A::LampOff,A::BlanketOff,A::CurtainOff,A::FanOff,A::HeaterOff,A::CeilingOff};
    Request r{switchOn(i) ? off[i] : on[i],++serial_};
    input_.push_back({tick_,A::Count,5,i});
    log(Kind::Requested,r);log(Kind::Accepted,r);complete(r);
}
void Game::buy(int item) {
    if(phase_!=Phase::Playing || escapeRoute_>=0 || (expanded_ && shift_.job!=A::Count) || item<0 || item>=int(properties.size())) return;
    if(!canBuyProperty(item) || !tradeBarrier().empty()) return;
    const auto& p=properties[item];
    if(!vendorAvailable(0,item) || credits_<p.price || (inventory_[item] && !p.consumed)) return;
    input_.push_back({tick_,A::Count,2,item});
    credits_-=p.price; inventory_[item]+=p.consumed ? 2 : 1;
    if(communal_) {--prison_.property[item];prison_.wallet+=p.price;}
    log(Kind::Purchase,{},item);
}
std::string Game::unavailable(A a) const {
    if(!operations_ && a==A::WasteCollection) return "Start a new sentence for the waste crew.";
    if(communal_) {
        if(a==A::Soup || (a==A::Meal && prison_.selectedFood<0)) return "Eat at the dining hall, or choose food from Pantry.";
        if(a==A::Letter && credits_<1) return "Postage costs one credit.";
    }
    if(classic_) return a>=A::Nap ? "Start a new sentence to use this activity." : "";
    if(!expanded_ && a>A::Print) return "Start a new sentence to use this activity.";
    if(enterprise_ && confined() && a!=A::Medical && a!=A::Water && a!=A::Meal && a!=A::Sleep && a!=A::Toilet && a!=A::Alone)
        return "Only essentials are available in the holding booth.";
    if(const auto access=activityAccess(a);!access.empty()) return access;
    if(progressive_ && a==A::WarmHands && !switchOn(6)) return "Turn on the heater first.";
    const auto supply=activitySupply(a);
    if(progressive_ && supply!=Supply::None && supplyStock(int(supply))==0)
        return "Out of "+std::string(supplies[int(supply)].name)+". Check Supplies.";
    if(expanded_ && isJob(a) && shiftsLeft()==0) return enterprise_ ?
        "No shifts left today. Get another quota at the canteen or wait until midnight." :
        "One shift per day. Another assignment opens at midnight.";
    if(!communal_ && (a==A::Meal || a==A::Soup) && mealsAvailable()==0)
        return enterprise_ && rationDay_==calendarDay() ? "Meal issue is restricted until midnight." : "Today's three meal portions have been served.";
    if(isJob(a) && need(N::Stamina)<2200) return "I need to recover my strength before another shift.";
    const int item=activityProperty(a);
    if(!renovations_ && item>=0 && !stock(item)) return std::string("Needs ")+properties[item].name+".";
    return {};
}
bool Game::likelyAwake(A a) const {
    if(!expanded_ || (a!=A::Nap && a!=A::Sleep)) return false;
    const int obstruction=refinedServices() ? (100-sleepQuality())*18+(need(N::Quiet)<2600 ? 350 : 0) :
        (radio_ ? 480 : 0)+(lamp_ || roomSettings_[3] ? 260 : 0)+(need(N::Quiet)<2600 ? 350 : 0);
    const int enough=a==A::Nap ? 8300 : 7900;
    return need(N::Sleep)>=enough-obstruction;
}
Tick Game::duration(A a) const {
    if(classic_) return info(a).duration;
    if(a==A::Sleep || a==A::Nap) {
        const int debt=10000-need(N::Sleep);
        const auto hour=(480+tick_/minuteSteps())/60%24;
        if(!expanded_) {
            const int minutes=a==A::Nap ? std::clamp(8+debt/370,8,32) :
                std::clamp(45+debt/17+((hour>=20 || hour<5) ? 62 : 0),60,540);
            return minutes*minuteSteps();
        }
        const bool night=hour>=20 || hour<5;
        if(a==A::Nap) return (likelyAwake(a) ? 6 : std::clamp(debt/320,9,33))*minuteSteps();
        if(likelyAwake(a)) return (night ? 18 : 11)*minuteSteps();
        return std::clamp((debt-1000)/(night ? 19 : 23),30,540)*minuteSteps();
    }
    if(expanded_) {
        const int hunger=10000-need(N::Food), thirst=10000-need(N::Hydration);
        switch(a) {
            case A::Meal: return std::clamp(8+hunger/340,12,35)*minuteSteps();
            case A::Soup: return std::clamp(6+std::max(hunger,thirst)/720,8,20)*minuteSteps();
            case A::Water: return std::clamp(2+thirst/2500,2,6)*minuteSteps();
            case A::Tea: return (7+thirst/1700)*minuteSteps();
            case A::Fruit: return (4+hunger/1700)*minuteSteps();
            case A::Oats: return (11+hunger/1300)*minuteSteps();
            case A::Toilet: return (bowel_>=5100 ? 9 : bladder_>=2050 ? 4 : choreography_ ? 3 : 2)*minuteSteps();
            case A::Wash: if(choreography_) return 5*minuteSteps(); break;
            case A::Hands: if(choreography_) return 4*minuteSteps(); break;
            case A::Clothes: if(choreography_) return 7*minuteSteps(); break;
            case A::RestLegs: return (6+(10000-need(N::Stamina))/370)*minuteSteps();
            case A::Laundry: return (16+(10000-need(N::Clothing))/330)*minuteSteps();
            case A::Organize: return (5+(10000-need(N::Tidiness))/620)*minuteSteps();
            default: break;
        }
    }
    constexpr int minutes[]={20,12,4,12,0,6,3,3,5,2,2,24,1,1,1,1,1,1,6,10,25,8,35,12,25,1,10,18,18,20,5,0};
    return static_cast<int>(a)<32 ? minutes[static_cast<int>(a)]*minuteSteps() : info(a).duration;
}
bool Game::canStopConsultation() const {
    return visit_.clinic!=ClinicCare::None && visit_.stage!=Stage::Idle && visit_.stage!=Stage::Leaving;
}
bool Game::canStopActivity() const {
    return phase_==Phase::Playing && (task_.request.id || (operations_ && prison_.plate>=0) || canStopConsultation() ||
        (refinedServices() && (prison_.queued || awaitingDiningTray() || needsDiningTable())));
}
void Game::stopActivity() {
    if(phase_!=Phase::Playing || (!canStopActivity() && !pending_)) return;
    input_.push_back({tick_,A::Count,3,0});
    if(refinedServices() && workCall().job<0 && shift_.job!=A::Count &&
        (shift_.stage==ShiftStage::Departing || (shift_.stage==ShiftStage::Working && shift_.round<3)) &&
        service_.shiftEscort>=0)
        recordWorkDiscipline(shift_.job,service_.shiftEscort,false);
    if(refinedServices() && (prison_.queued || awaitingDiningTray() || needsDiningTable() || prison_.plate>=0)) {
        cancelDiningAction();
    } else if(operations_ && prison_.plate>=0) {
        log(Kind::DiningStopped,{},prison_.plate);
        prison_.plate=-1;prison_.plateEnd=tick_;
    }
    if(canStopConsultation()) {
        log(Kind::VisitInterrupted,visit_.request,int(visit_.stage));
        log(Kind::Interrupted,visit_.request);
        visit_={};
    }
    if(pending_) {log(Kind::Interrupted,*pending_,1);pending_.reset();}
    const auto a=task_.request.action;
    std::string_view reaction;
    if(choreography_ && task_.elapsed>0) {
        const float progress=float(task_.elapsed)/task_.duration;
        if(tableMeal(a) && progress>=.075f && trayBites_>0 && trayBites_<bitesPerMeal) reaction="meal_left";
        if(a==A::Wash && progress>.17f && progress<.54f) reaction="wash_stopped";
        if(a==A::Clothes && progress>.29f && outfit_!=task_.plannedOutfit) reaction="shirt_stopped";
    }
    cutTask();
    if(!reaction.empty()) careReaction(reaction);
}
void Game::dailyMetabolism(bool resting) {
    const auto elapsed=tick_/minuteSteps();
    constexpr std::array<int,36> dailyLoss{
        10300,10700,10400,6000,4500,3500,2500,4800,3800,2750,1700,2800,
        3000,4200,0,9400,3200,5300,4800,3600,4200,3600,1450,3200,
        2200,0,4100,1050,1800,4300,2200,1800,3400,2000,3200,3100
    };
    for(unsigned i=0;i<dailyLoss.size();++i) {
        int rate=dailyLoss[i];
        if(resting && (i==unsigned(N::Food) || i==unsigned(N::Hydration))) rate=rate*2/3;
        const int loss=static_cast<int>((elapsed%1440)*rate/1440-((elapsed%1440+1439)%1440)*rate/1440);
        relief(static_cast<N>(i),-(loss<0 ? loss+rate : loss));
    }
    if(resting) {
        const int quality=sleepQuality();
        relief(N::Sleep,26*quality/100); relief(N::Stamina,20*quality/100); relief(N::Eyes,10*quality/100);
    } else if(!task_.request.id || task_.request.action==A::RestLegs) relief(N::Stamina,5);
    const bool working=shift_.job!=A::Count && (!expanded_ || (shift_.stage==ShiftStage::Working && !shift_.waitingForDoctor));
    if(working || task_.request.action==A::Exercise) {
        const bool heavy=shift_.job==A::Grow || shift_.job==A::Sort || task_.request.action==A::Exercise;
        const int effort=expanded_ && working ? jobInfo(shift_.job).exertion : heavy ? 32 : 17;
        relief(N::Stamina,-effort);
        relief(N::Hydration,-(effort>=25 ? 13 : 5));
        relief(N::Food,-(effort>=25 ? 11 : 5));
        relief(N::Sleep,-3);
    }
    const int excreted=std::min(fluid_,22), digested=std::min(foodTransit_,5);
    fluid_-=excreted; foodTransit_-=digested;
    bladder_=std::min(10000,bladder_+(resting ? 3 : 6)+excreted);
    bowel_=std::min(10000,bowel_+1+digested);
    needs_[unsigned(N::Toileting)]=10000-bladder_;
    needs_[unsigned(N::Bowels)]=10000-bowel_;
    if((elapsed+480)%1440==0) {
        freeMeals_=0;
        if(progressive_) for(unsigned i=0;i<supplies_.size();++i) {
            supplies_[i]+=std::min(supplies[i].daily,std::max(0,supplies[i].admission*2-supplies_[i]));
        }
    }
}

namespace {
constexpr std::array<const char*,6> laundry{"a wool scarf","a white cotton sheet","a blue uniform","a wool blanket","a white pillowcase","a green shirt"};
constexpr std::array<const char*,6> plants{"basil","parsley","chives","dill","mint","sage"};
void nextRound(Shift& s) {
    s.pattern=s.pattern*1664525u+1013904223u;
    s.cursor=0; s.step=0;
    if(s.job==A::Bind) s.target=1+int((s.pattern>>9)%8)*3;
    if(s.job==A::Sort) s.target=int((s.pattern>>9)%laundry.size());
    if(s.job==A::Grow) s.target=3+int((s.pattern>>9)%5);
    if(jobIndex(s.job)>=4) s.target=int((s.pattern>>8)%9);
    s.value=s.job==A::Print ? ((s.pattern&1) ? -1 : 1)*(1+int((s.pattern>>9)%3)) : 0;
}
}
void Game::startWork(A a) {
    shift_={};storage_.activeAssignment=-1;
    shift_.job=a; shift_.pattern=random(0xfffffffeu); nextRound(shift_);
    if(expanded_) {
        if(enterprise_) { if(!workedToday()) shiftsUsed_=0; ++shiftsUsed_; theftUsed_=false; }
        lastShiftDay_=calendarDay();
        shift_.stage=ShiftStage::Departing; shift_.stageSince=tick_;
        shift_.doorStart=resident_;
        shift_.path=walkingRoute(resident_,exitDoor,choreography_);
        log(Kind::ShiftDeparture,task_.request);
    }
}
float Game::shiftTravel(float alpha) const {
    return saturate((float(tick_-shift_.stageSince)+alpha)/shiftTravelSteps);
}
bool Game::atWork() const {
    if(shift_.job==A::Count) return false;
    if(!expanded_) return true;
    if(shift_.stage==ShiftStage::Working) return true;
    if(shift_.stage==ShiftStage::Departing) return shiftTravel()>=.70f;
    return shift_.stage==ShiftStage::Returning && shiftTravel()<=.30f;
}
void Game::startReturn() {
    shift_.stage=ShiftStage::Returning; shift_.stageSince=tick_;
    shift_.waitingForDoctor=false;
    shift_.doorStart=exitDoor;
    shift_.path=walkingRoute(exitDoor,residentHome,choreography_);
}
void Game::updateShift() {
    const float p=shiftTravel();
    const bool departing=shift_.stage==ShiftStage::Departing;
    const float local=departing ? saturate(p/.34f) : saturate((p-.66f)/.34f);
    float dist=0;
    Vec from=shift_.doorStart;
    for(Vec point:shift_.path) { dist+=length(point-from); from=point; }
    float remaining=local*dist;
    from=shift_.doorStart;
    for(Vec point:shift_.path) {
        const float segment=length(point-from);
        if(remaining<=segment && segment>.0001f) {
            resident_=lerp(from,point,remaining/segment);
            facing_=angleLerp(facing_,std::atan2(point.x-from.x,point.z-from.z),.22f);
            break;
        }
        remaining-=segment; from=point; resident_=point;
    }
    if(p<1) return;
    if(departing) {
        shift_.stage=ShiftStage::Working; shift_.stageSince=tick_;
        task_.route.clear(); task_.next=0;
        log(Kind::ShiftArrival,task_.request);
        speak("scene","shift_arrive","any","Eli",true);
    } else {
        log(Kind::ShiftReturn,{shift_.job,0});
        if(subtitle_.expires<tick_+95) speak("scene","shift_home","any","Eli",true);
        shift_={};storage_.activeAssignment=-1;service_.shiftEscort=-1;
    }
}
namespace {
// Three observations per answer. Reports, props and prompts share the task's state.
constexpr std::array<std::array<const char*,9>,12> workItems{{
    {{"vegetable soup","rolled oats","sliced apples","bean stew","rice porridge","fruit wedges","carrot soup","hot cereal","pear slices"}},
    {{"a torn cuff","a split knee","a missing button","a loose sleeve","a ripped trouser leg","a missing fastener","a torn sleeve hem","a worn knee","a loose button"}},
    {{"an outgoing letter","a request for the clinic","a book return","a stamped postcard","a note to the nurse","a loan slip","a sealed family letter","a medical form","a reserved book"}},
    {{"twelve pencils where twelve are listed","seven cups where nine are listed","nine towels where six are listed","five bowls where five are listed","one blanket where four are listed","eight combs where three are listed","four books where four are listed","two spoons where ten are listed","six shirts where five are listed"}},
    {{"a steady warm light","a lamp with a cracked cover","a loose paper label","a lamp that runs steadily","a shattered shade","a smudged inventory number","a steady white light","a bent frame","a missing tag"}},
    {{"fresh leaf clippings","empty glass jars","cardboard cartons","dried grass","washed bottles","paper seed packets","trimmed stems","glass pots","folded paper trays"}},
    {{"a docket with clean margins","a torn register","a file with a wrong date","a clean signed record","a split folder","an entry with no date","an intact ledger","a damp cover","two records with one number"}},
    {{"a clear sample","a cloudy sample","an empty test vial","a transparent reading","a turbid reading","an unreadable marker","a clean reference","a hazy reference","a vial without a sample"}},
    {{"a correctly settled receipt","an unpaid purchase","an overpayment","a receipt with exact change","an outstanding invoice","a duplicate payment","a balanced receipt","a payment short by two","an amount paid twice"}},
    {{"a clear tone","intermittent crackle","no signal","a steady reference note","a springy distorted note","a silent return","a clean output","a buzzing output","a disconnected reading"}},
    {{"a flat cushion","a torn seam","collapsed padding","a firm seat","a split edge","an empty cushion","a sound backrest","a ripped cover","a compressed insert"}},
    {{"a complete delivery","a cosmetic flaw","a missing component","an intact batch","an uneven finish","a broken component","a verified parcel","a nicked surface","an incomplete manifest"}}
}};
// Choices and observations are ordered by the answer they represent within each work order.
constexpr std::array<std::array<const char*,3>,7> newBins{{
    {"Wall rails","Shelf brackets","Cabinet doors"},
    {"Dust the shelves","Mop the floor","Wipe the counter"},
    {"Wash tools","Sanitize surfaces","Clear drain"},
    {"Match","Short delivery","Surplus"},
    {"In tolerance","Adjust","Service"},
    {"File","Request payment","Flag duplicate"},
    {"Accept this section","Send back the part","Stop for inspection"}
}};
constexpr std::array<std::array<const char*,9>,7> newObservations{{
    {"The upright track is loose.","A shelf pitches forward.","A cabinet hinge catches.",
     "A wall track came away from its anchors.","A shelf support is missing.","A cabinet door sticks at the edge.",
     "A mounting rail flexes against the wall.","A shelf pin has slipped out.","A cabinet latch won't close."},
    {"Dust has settled on the display ledge.","Wet footprints cross the aisle.","A label left glue on the till.",
     "The highest display has a film of dust.","A bottle has leaked onto the floor.","There is a ring from a cup by the till.",
     "Loose paper lint covers the display.","Muddy prints lead to the door.","The checkout worktop feels sticky."},
    {"The serving tongs still have food on them.","A sauce spill covers the prep bench.","Wash water is pooling around the grate.",
     "The ladle needs scrubbing.","A tray left grease on the worktop.","A scrap has collected below the drain basket.",
     "There are crumbs on the slicer blade.","The cold counter needs disinfecting.","The floor grate has stopped draining."},
    {"Count 24 towels. The slip lists 24.","Count 19 boxes. The slip lists 22.","Count 17 bundles. The slip lists 14.",
     "Count 12 cups. The slip lists 12.","Count 7 mats. The slip lists 10.","Count 36 notebooks. The slip lists 34.",
     "Count 48 bolts. The slip lists 48.","Count 10 bowls. The slip lists 13.","Count 21 brushes. The slip lists 16."},
    {"The reference reading holds steady on its mark.","The reading stays one mark above the reference.","The reading drops to zero when touched.",
     "The test tone reaches the indicated setting.","The tone drifts slightly high.","The indicator fails to light.",
     "All the readings match the reference sheet.","The needle settles just below tolerance.","A connector has worked out of its housing."},
    {"The signed receipt matches the account total.","The invoice is due and has no receipt.","The same payment appears twice.",
     "The cash entry matches the original receipt.","The supplier statement still shows a balance.","Two rows carry an identical receipt number.",
     "The correct amount was paid and signed for.","A dated invoice still has an empty paid box.","A receipt is filed under two purchase orders."},
    {"All survey marks and the inspection card match the drawing.","The label on the delivered panel belongs to another room.","A support has shifted since its last inspection.",
     "A supervisor signed this section off against the updated plan.","The delivered door frame has the wrong inventory number.","Part of the marked worksite is no longer stable.",
     "The signed checks and the finished section match.","A replacement bracket arrived marked for the wrong bay.","The gauge shows movement in an already signed-off section."}
}};
constexpr std::array<std::array<const char*,3>,12> workBins{{
    {{"Soup bowl","Cereal bowl","Fruit dish"}},{{"Sleeve patch","Knee patch","Button kit"}},
    {{"Outgoing post","Clinic tray","Library tray"}},{{"Matches ledger","Short","Surplus"}},
    {{"Ready rack","Repair rack","Relabel rack"}},{{"Compost","Glass return","Paper recycling"}},
    {{"Archive","Mend","Verify"}},{{"Clear","Cloudy","Discard"}},{{"Settled","Outstanding","Credit"}},
    {{"Pass","Repair","Retest"}},{{"Ready","Stitch","Repad"}},{{"Certify","Rework","Reject"}}
}};
}
std::array<std::string,3> workOptions(const Shift& s) {
    if(s.assignment>=originalServiceJobs) {
        const auto& bins=newBins.at(s.assignment-originalServiceJobs);
        const auto first=(s.pattern>>18)%3;
        return {bins[first],bins[(first+1)%3],bins[(first+2)%3]};
    }
    if(s.canteenStock) {
        constexpr std::array checks{"Matches manifest","Short delivery","Surplus"};
        const unsigned rotation=(s.pattern>>18)%3;
        return {checks[rotation],checks[(rotation+1)%3],checks[(rotation+2)%3]};
    }
    if(s.showerMaintenance) {
        constexpr std::array parts{"Drain basket","Water fitting","Stall hardware"};
        const auto rotation=(s.pattern>>18)%3;
        return {parts[rotation],parts[(rotation+1)%3],parts[(rotation+2)%3]};
    }
    if(s.job==A::Bind) {
        int rotation=(s.pattern>>16)%3;
        return {std::to_string(s.target+rotation),std::to_string(s.target+(rotation+1)%3),std::to_string(s.target+(rotation+2)%3)};
    }
    if(s.job==A::WasteCollection) {
        constexpr std::array labels{"Compost","Dry salvage","General waste"};
        const auto rotation=(s.pattern>>18)%3;
        return {labels[rotation],labels[(rotation+1)%3],labels[(rotation+2)%3]};
    }
    if(s.job==A::Sort) return {"Delicates","Whites","Colours"};
    if(s.job==A::Grow) return {"+1 measure","+3 measures","Pour"};
    if(s.job==A::Print) return {"Move left","Move right","Pull proof"};
    const auto& bins=workBins.at(jobIndex(s.job)-4);
    const unsigned rotation=(s.pattern>>18)%3;
    return {bins[rotation],bins[(rotation+1)%3],bins[(rotation+2)%3]};
}
std::string workPrompt(const Shift& s) {
    if(s.round==3) return "Batch complete. Eli is finishing the shift.";
    if(s.assignment>=originalServiceJobs) return newObservations.at(s.assignment-originalServiceJobs).at(s.target);
    if(s.canteenStock) {
        constexpr std::array deliveries{"12 loaves for 12 portions","8 apples where 12 are listed","14 soup jars for 12 places",
            "6 custards for 6 places","4 bowls where 8 are listed","10 bags of oats for 8 portions",
            "16 carrots where 16 are listed","3 rice packs for 6 marked places","9 tins of beans for 7 marked places"};
        return std::string("Check the delivery against the manifest. ")+deliveries.at(s.target)+".";
    }
    if(s.showerMaintenance) {
        constexpr std::array checks{"Water pools around the grate.", "A joint below the tap is dripping.", "The curtain rail wobbles.",
            "A clump has caught in the trap.", "One shower head has an uneven flow.", "A partition latch will not catch.",
            "Rinse water is backing up through the floor.", "The shutoff is leaking when closed.", "One curtain hook has come loose."};
        return std::string("Choose what to service. ")+checks.at(s.target);
    }
    if(s.job==A::Bind) return "Collate the signatures in order. Next folio: "+std::to_string(s.target+s.step)+".";
    if(s.job==A::WasteCollection) {
        constexpr std::array discards{"vegetable trimmings","a clean cardboard sleeve","a used tissue","an apple core","a clean can","a stained food wrapper","wilted greens","a dry newspaper","soiled packing paper"};
        constexpr std::array steps{"Wing pickup. Route ", "Transfer bay. Process ", "Final load. Dump "};
        return std::string(steps[s.round])+discards[s.target]+" with the correct load.";
    }
    if(s.job==A::Sort) return std::string("Choose a wash cart for ")+laundry[s.target]+".";
    if(s.job==A::Grow) return std::string("Water the ")+plants[(s.pattern>>6)%6]+". Measure "+std::to_string(s.target)+" scoops. Can: "+std::to_string(s.value)+".";
    if(s.job==A::Print) return "Centre the plate, then pull a proof. Offset: "+std::to_string(s.value)+".";
    constexpr const char* instructions[]={"Choose a dish for ", "Pick the repair for ", "Choose a destination for ",
        "Check the inventory: ", "Choose where to send ", "Pick the right bin for ",
        "File ", "Grade ", "Reconcile ", "Classify ", "Inspect ", "Sign off on "};
    const auto i=jobIndex(s.job)-4;
    return std::string(instructions[i])+workItems.at(i).at(s.target)+".";
}
void Game::workChoice(int choice) {
    if(phase_!=Phase::Playing || theft_.item>=0 || shift_.job==A::Count || (expanded_ && (shift_.stage!=ShiftStage::Working || shift_.waitingForDoctor)) || shift_.round==3 || choice<0 || choice>2) return;
    input_.push_back({tick_,A::Count,1,choice});
    shift_.gestureAt=tick_; shift_.lastChoice=choice;
    shift_.lastResult=0;
    const auto correction=[&]{++shift_.errors;shift_.lastResult=-1;};
    bool correct=false;
    if(shift_.job==A::Bind) {
        if(((shift_.pattern>>16)%3+choice)%3!=unsigned(shift_.step)) { correction(); shift_.step=0; return; }
        correct=++shift_.step==3;
        if(!correct) {shift_.lastResult=1; return;}
    } else if(shift_.job==A::Sort) correct=choice==shift_.target%3;
    else if(shift_.job==A::Grow) {
        if(choice<2) {
            shift_.value+=choice==0 ? 1 : 3;
            if(shift_.value>shift_.target) {shift_.value=0; correction();}
            return;
        }
        correct=shift_.value==shift_.target;
        if(!correct) shift_.value=0;
    } else if(shift_.job==A::Print) {
        if(choice<2) {shift_.value=std::clamp(shift_.value+(choice==0 ? -1 : 1),-4,4);return;}
        correct=shift_.value==0;
    } else correct=(choice+(shift_.pattern>>18)%3)%3==unsigned(shift_.target%3);
    if(!correct) {correction(); return;}
    shift_.lastResult=1;
    if(++shift_.round<3) nextRound(shift_);
}
int unitsPerBatch(A a) { return a==A::Bind ? 3 : 1; }
int completedWorkUnits(const Shift& shift) {
    return shift.round*unitsPerBatch(shift.job)+(shift.job==A::Bind && shift.round<3 ? shift.step : 0);
}
void Game::payWork(Request request) {
    settleWork(request);
    if(expanded_) startReturn();
    else shift_={};
}
void Game::settleWork(Request request) {
    const auto& job=jobInfo(shift_.job);
    const int rate=storageEnabled() ? assignmentRate(activeWorkAssignment()) : job.rate;
    int amount=shift_.round ? std::max(1,rate*shift_.round-std::min(shift_.round,shift_.errors)) : 0;
    if(balanced_) {
        const int units=completedWorkUnits(shift_);
        const int gross=rate*units/unitsPerBatch(shift_.job);
        amount=gross-std::min(shift_.errors,(gross+1)/2);
        log(Kind::ShiftQuality,request,units*1000+std::min(999,shift_.errors));
    }
    if(operations_) settleServiceWork(request.action,shift_.round==3);
    if(communal_ && amount>prison_.wallet) {
        if(request.action==A::WasteCollection) service_.payHeld+=amount-prison_.wallet;
        else prison_.payHeld[jobIndex(request.action)]+=amount-prison_.wallet;
        log(Kind::WagesOwed,request,amount-prison_.wallet);
        amount=prison_.wallet;
    }
    if(communal_) prison_.wallet-=amount;
    credits_+=amount;
    const bool service=operations_ && (request.action==A::Sort || request.action==A::Stockroom || request.action==A::Kitchen || request.action==A::WasteCollection);
    const int reward=!service && shift_.round==3 ? job.reward : -1;
    if(!service && enterprise_ && shift_.round==3 && (jobIndex(shift_.job)>=10 || shift_.errors==0) && tradeStock_[9]<9)
        ++tradeStock_[9];
    if(reward>=0) {if(properties[reward].consumed) ++inventory_[reward]; else inventory_[reward]=1;}
    log(Kind::ShiftPay,request,amount*16+reward+1);
    relief(N::Confidence,shift_.round*650); relief(N::Purpose,shift_.round*900);
}
std::string Game::propertySummary() const {
    std::ostringstream out;
    out<<"On admission";
    if(!packed_) out<<", he brought no personal items.";
    else {
        bool first=true;
        for(unsigned i=0;i<properties.size();++i) if(packed_&(1u<<i)) {
            out<<(first ? ", he brought " : ", ")<<properties[i].name; first=false;
        }
        out<<'.';
    }
    out<<" His account holds "<<credits_<<" credits.";
    for(auto& e:events_) if(e.kind==Kind::ShiftQuality || e.kind==Kind::ShiftPay || e.kind==Kind::Purchase || e.kind==Kind::ToiletResult ||
        e.kind==Kind::Rested || e.kind==Kind::Garment) out<<"\n"<<timestamp(e.tick,minuteSteps())<<"  "<<eventText(e);
    return out.str();
}
}
