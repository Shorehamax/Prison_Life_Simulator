#include "sim.hpp"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <random>
#include <set>
#include <stdexcept>

namespace wd {
struct Verification {
    // Put the normal tick at otherwise rare boundaries. Gameplay tests below use only public commands.
    static void nearExpiry(Game& g,int health,bool treatment) {
        g.tick_=stepsPerDay-1;
        g.health_=health;
        g.illness_=9500; g.severe_=true;
        g.needs_.fill(0);
        if(treatment) {
            g.medicalFatigue_=2750;
            g.lastVisit_=g.tick_-10;
            g.visit_={Stage::Treatment,124,{Action::Medical,1},Aid::Water,0};
            g.log(Kind::Assessed,g.visit_.request);
        }
    }
    static void positionEscapeResolution(Game& g,Tick resolution) {
        g.tick_=resolution-1; g.escapeStarted_=resolution-12*g.minuteSteps();
        g.nextPrompt_=g.nextEpisode_=resolution+1000;
    }
    static void voice(Game& g,Need n,int amount) {
        g.needs_[int(n)]=amount; g.giveNeedVoice(int(n));
    }
    static void setNeed(Game& g,Need n,int amount) {g.needs_[int(n)]=amount;}
    static void reserves(Game& g,int bladder,int bowel) {
        g.bladder_=bladder; g.bowel_=bowel;
    }
    static std::bitset<inmateCount> occupiedCells(const Game& g) {
        std::bitset<inmateCount> occupied;
        for(int id=0;id<inmateCount;++id)
            occupied.set(id,g.communityState_.contacts[id].onRoster && g.prison_.people[id].alive());
        return occupied;
    }
    static void setIllness(Game& g,int value) {g.illness_=value;g.severe_=value>=5500;}
    static void impending(Game& g,int health) {
        g.health_=health;
        g.illness_=9900;
        g.severe_=true;
        for(auto n:{Need::Food,Need::Hydration,Need::Warmth,Need::Sleep})
            g.needs_[static_cast<unsigned>(n)]=0;
    }
    static void preserveBody(Game& g) {g.needs_.fill(7650);g.health_=10000;g.illness_=0;g.bladder_=1400;g.bowel_=900;}
    static void mentalCrisis(Game& g,int duration) {
        g.needs_.fill(700);
        for(auto need:{Need::Hydration,Need::Food,Need::Sleep,Need::Warmth}) g.needs_[int(need)]=8000;
        g.mood_=900;g.shaken_=9500;g.crisisMinutes_=duration;
    }
    static void medicalStage(Game& g,Stage stage) {
        g.visit_={stage,0,{Action::Medical,1},Aid::Bedding,0};
        g.log(Kind::Called,g.visit_.request);
        if(stage!=Stage::Approaching) g.log(Kind::Arrived,g.visit_.request);
        if(stage==Stage::Treatment || stage==Stage::Leaving) g.log(Kind::Assessed,g.visit_.request);
        if(stage==Stage::Leaving) g.log(Kind::Treated,g.visit_.request,static_cast<int>(Aid::Bedding));
    }
};
}
namespace {
using namespace wd;
using A=Action;
using K=Kind;
using N=Need;
void expect(bool value,const char* description) {
    if(!value) throw std::runtime_error(description);
}
bool seen(const Game& g,K kind,A action=A::Count) {
    return std::any_of(g.events().begin(),g.events().end(),[&](const Event& e){
        return e.kind==kind && (action==A::Count || action==e.action);
    });
}
int count(const Game& g,K kind) {
    return static_cast<int>(std::count_if(g.events().begin(),g.events().end(),[&](const Event& e){return e.kind==kind;}));
}
void basicCare(Game& g,bool doctor) {
    const auto need=[&](N n){return g.needs()[static_cast<unsigned>(n)];};
    while(g.phase()==Phase::Playing) {
        if(!g.current().request.id) {
            if(doctor && g.illness()>5400 && g.visit().stage==Stage::Idle) g.request(A::Medical);
            else if(need(N::Hydration)<6900) g.request(A::Water);
            else if(need(N::Food)<6910) g.request(A::Meal);
            else if(need(N::Sleep)<6560) g.request(A::Sleep);
            else if(need(N::Warmth)<5900 && g.windowOpen()) g.request(A::WindowClose);
            else if(need(N::Warmth)<6800 && !g.blanketOn()) g.request(A::Blanket);
            else if(need(N::Ventilation)<6050 && !g.windowOpen() && need(N::Warmth)>6300) g.request(A::WindowOpen);
            else if(need(N::Posture)<3700) g.request(A::Stretch);
            else if(need(N::Privacy)<4400 || need(N::Autonomy)<4400) g.request(A::Alone);
            else if(need(N::Movement)<4600) g.request(A::Walk);
        }
        g.advance(20);
    }
}
void physics() {
    auto box=roomPhysics();
    for(int i=0;i<75;++i) box.step(fixedStep);
    expect(box.bodies[0].asleep && std::abs(box.bodies[0].center.y-cupRest.y)<.002f,"Cup did not settle on the shelf.");
    box.bodies.push_back({{.4f,1.7f,1.7f},{.07f,.07f,.07f},{.35f,0,0},1,.55f,.34f,Prop,
        Structure|Furnishing|Prop,Shape::Sphere});
    for(int i=0;i<135;++i) box.step(fixedStep);
    const auto& dropped=box.bodies.back();
    expect(dropped.asleep && dropped.center.x>.45f && std::abs(dropped.center.y-.07f)<.001f,
        "Dropped sphere did not settle on the floor.");
    box.bodies.push_back({{-.2f,1.4f,1.9f},{.09f,.08f,.07f},{0,0,0},1,.8f,.2f,Prop,
        Structure|Furnishing|Prop,Shape::Box});
    for(int i=0;i<110;++i) box.step(fixedStep);
    expect(box.bodies.back().asleep && std::abs(box.bodies.back().center.y-.08f)<.001f,"Box did not settle on the floor.");
    Hinge h;
    for(int i=0;i<125;++i) {
        h.step(4,fixedStep);
        expect(h.angle<=h.maximum && h.angle>=h.minimum,"Sash crossed its open hinge limit.");
    }
    expect(h.angle==h.maximum,"Sash did not stop at the open limit.");
    for(int i=0;i<125;++i) h.step(-2,fixedStep);
    expect(h.angle==h.minimum,"Sash did not stop at the closed limit.");
    const Vec start{-.93f,0,-.74f},end{-2.79f,0,-.65f};
    expect(!clearWalk(start,end),"Controller did not detect the bed.");
    const auto route=walkingRoute(start,end);
    expect(route.size()>1 && length(route.back()-end)<1e-5f,"No route around the bed.");
    Vec position=start;
    for(auto goal:route) while(length(position-goal)>.0001f) {
        const auto next=walkStep(position,goal,1.25f*fixedStep);
        expect(clearWalk(position,next),"Character controller clipped the bed.");
        position=next;
    }
    std::cout<<"PASS  Cup and dropped props settle, hinge limits hold, walking avoids the bed.\n";
}
void replay(const std::shared_ptr<Writing>& writing,const std::filesystem::path& saves) {
    Game start(writing,12,3,true);
    start.advance(50);
    expect(start.tick()==0 && start.phase()==Phase::Ready,"Ready time moved.");
    start.begin();
    start.request(A::Water);
    start.advance(80);
    const auto v=start.visual();
    expect(v.rightContact && v.held==Held::Cup,"The cup did not stay in the hand.");
    const auto expectedGrip=v.cup+pitch({-.104f,.005f,0},v.cupTip);
    expect(length(expectedGrip-v.hand)<.001f,"The hand slid on the cup.");
    const auto rim=v.cup+pitch({0,.113f,-.053f},v.cupTip);
    expect(length(rim-v.mouth)<.002f,"The drinking rim missed the mouth.");
    start.save(saves);
    auto copy=Game::load(writing,saves);
    expect(copy.digest()==start.digest() && copy.recent()==start.recent() &&
           length(copy.visual().cup-start.visual().cup)<1e-6f,"Mid-drink save could not reconstruct state.");
    for(auto g:{&start,&copy}) {
        g->request(A::Meal);
        g->advance(56);
        g->request(A::Medical);
        g->advance(189);
    }
    expect(start.visit().stage==Stage::Assessment,"Expected a bedside assessment in progress.");
    start.save(saves);
    auto visit=Game::load(writing,saves);
    expect(start.digest()==visit.digest() && length(start.visual().staff-visit.visual().staff)<1e-6f,
        "Mid-visit save or repeated save changed state.");
    start.advance(350); copy.advance(350); visit.advance(350);
    expect(start.digest()==copy.digest() && start.digest()==visit.digest() && start.visitsCompleted()==1,
        "Continuing a saved visit changed or duplicated the event stream.");
    Game settings(writing,62,3,true);
    settings.begin();
    settings.request(A::WindowOpen); settings.advance(85);
    settings.request(A::LampOn); settings.advance(85);
    settings.request(A::RadioOn); settings.advance(85);
    settings.advance(1250);
    expect(settings.windowOpen() && settings.lampOn() && settings.radioOn(),"Room settings did not persist.");
    settings.save(saves);
    settings=Game::load(writing,saves);
    expect(settings.windowOpen() && settings.lampOn() && settings.radioOn(),"Save did not persist room settings.");
    settings.request(A::WindowClose); settings.advance(105);
    settings.request(A::LampOff); settings.advance(85);
    settings.request(A::RadioOff); settings.advance(85);
    expect(!settings.windowOpen() && !settings.lampOn() && !settings.radioOn(),"Room toggles did not reverse.");
    std::cout<<"PASS  Seeded replay, hand/rim contact, mid-drink and mid-assessment saves, all room switches.\n";
}
void allActions(const std::shared_ptr<Writing>& writing) {
    for(unsigned i=0;i<32;++i) {
        const auto action=static_cast<A>(i);
        Game game(writing,80,1,true);
        game.begin();
        std::optional<A> prerequisite;
        if(action==A::WindowClose) prerequisite=A::WindowOpen;
        if(action==A::LampOff) prerequisite=A::LampOn;
        if(action==A::RadioOff) prerequisite=A::RadioOn;
        if(prerequisite) { game.request(*prerequisite); game.advance(90); }
        game.request(action);
        game.advance(1100);
        if(!seen(game,K::Requested,action) || !seen(game,K::Accepted,action) || !seen(game,K::Completed,action))
            throw std::runtime_error("Action did not finish through its normal entry point: "+std::string(info(action).label));
    }
    std::cout<<"PASS  All 32 distinct actions finish through the normal command entry point.\n";
}
void survival(const std::shared_ptr<Writing>& writing,const std::filesystem::path& saves) {
    bool recovered=false, severeRecovered=false, severePersisted=false;
    for(const int days:{1,3,7}) {
        Game game(writing,12,days,true);
        game.begin();
        basicCare(game,true);
        expect(game.phase()==Phase::Released && game.tick()==days*stepsPerDay,"Cared-for sentence did not release at expiry.");
        expect(game.report().find("CLOSING REPORT")!=std::string::npos && seen(game,K::Completed,A::Water),
            "Closing report lost completed care or release.");
    }
    for(unsigned s=1;s<=20;++s) {
        Game cared(writing,s,1,true);
        cared.begin(); basicCare(cared,false);
        recovered|=seen(cared,K::MildOnset) && seen(cared,K::Recovered) && !seen(cared,K::Treated);
        severeRecovered|=seen(cared,K::SevereOnset) && seen(cared,K::Recovered);
        Game neglected(writing,s,1,true);
        neglected.begin(); neglected.advance(stepsPerDay);
        severePersisted|=seen(neglected,K::SevereOnset) && neglected.phase()==Phase::Dead && neglected.illness()>5700;
    }
    expect(recovered && severeRecovered && severePersisted,"Illness balance lacks tested ordinary recovery or severe variability.");

    Game pre(writing,12,1,true);
    pre.begin();
    while(pre.tick()<stepsPerDay-1) {
        if(!pre.current().request.id) {
            const auto needs=pre.needs();
            if(needs[static_cast<unsigned>(N::Hydration)]<6800) pre.request(A::Water);
            else if(needs[static_cast<unsigned>(N::Food)]<6800) pre.request(A::Meal);
            else if(needs[static_cast<unsigned>(N::Sleep)]<6100) pre.request(A::Sleep);
        }
        pre.advance(std::min<Tick>(9,stepsPerDay-1-pre.tick()));
        expect(pre.phase()==Phase::Playing,"Pre-ending scenario did not survive.");
    }
    pre.save(saves);
    auto after=Game::load(writing,saves);
    pre.step(); after.step();
    expect(pre.phase()==Phase::Released && pre.digest()==after.digest() && count(after,K::Released)==1,
        "Saving one tick before release duplicated or changed the ending.");
    std::cout<<"PASS  One-, three- and seven-day release, mild recovery, severe recovery and severe fatal illness.\n";
}
void medicine(const std::shared_ptr<Writing>& writing) {
    Game fatigue(writing,7,7,true);
    fatigue.begin();
    fatigue.request(A::Medical); fatigue.advance(411);
    const int first=fatigue.visit().benefit;
    fatigue.advance(129);
    fatigue.request(A::Medical); fatigue.advance(411);
    const int second=fatigue.visit().benefit;
    fatigue.advance(129);
    for(int i=0;i<5;++i) {
        fatigue.request(i%2==0 ? A::Water : A::Meal);
        fatigue.advance(510);
    }
    fatigue.request(A::Medical); fatigue.advance(411);
    expect(first>second && fatigue.visit().benefit>second && fatigue.visitsCompleted()==3,
        "Repeated visits did not diminish or regain benefit.");
    Game repeats(writing,13,3,true);
    repeats.begin();
    while(repeats.phase()==Phase::Playing) {
        repeats.request(A::Medical);
        repeats.advance(535);
    }
    expect(repeats.phase()==Phase::Dead && repeats.visitsCompleted()>=3,"Repeated medical calls provided guaranteed rescue.");
    for(auto stage:{Stage::Approaching,Stage::Assessment,Stage::Treatment,Stage::Leaving}) {
        Game dying(writing,8,1,true);
        dying.begin();
        Verification::medicalStage(dying,stage);
        Verification::impending(dying,1);
        dying.advance(5);
        expect(dying.phase()==Phase::Dead,"Staff presence prevented death.");
        const auto report=dying.report();
        if(stage==Stage::Approaching)
            expect(dying.finalState().death==Death::Approaching && report.find("duty log")!=std::string::npos,
                "Approaching help was reported as bedside care.");
        if(stage==Stage::Assessment)
            expect(report.find("Assessment interrupted.")!=std::string::npos && !seen(dying,K::Assessed),"Interrupted assessment was treated as completed.");
        if(stage==Stage::Treatment)
            expect(report.find("Planned care interrupted.")!=std::string::npos && report.find(aidWords(Aid::Bedding))==std::string::npos,
                "Report invented aid after interrupted treatment.");
        if(stage==Stage::Leaving)
            expect(report.find("I adjusted his bedding")!=std::string::npos || report.find("and adjusted his bedding")!=std::string::npos,
                "Doctor omitted completed treatment.");
    }
    Game fatal(writing,2,1,true);
    fatal.begin(); Verification::nearExpiry(fatal,1,true); fatal.step();
    expect(fatal.phase()==Phase::Dead && seen(fatal,K::Treated) && fatal.events().back().kind==K::Died &&
        !seen(fatal,K::Released),"Treatment/death/release tie was resolved incorrectly.");
    const auto treatment=std::find_if(fatal.events().begin(),fatal.events().end(),[](const Event& e){return e.kind==K::Treated;});
    expect(treatment->tick==fatal.events().back().tick,"Tie fixture did not use the same tick.");
    Game alive(writing,2,1,true);
    alive.begin(); Verification::nearExpiry(alive,420,true); alive.step();
    expect(alive.phase()==Phase::Released && alive.events()[alive.events().size()-4].kind==K::Treated,
        "Expiry did not follow sustained life and completed treatment.");
    std::cout<<"PASS  Medical visit stages, diminishing and recovering benefits, death despite calls, same-tick ordering.\n";
}
void narrative(const std::shared_ptr<Writing>& writing) {
    Game meals(writing,49,1,true);
    meals.begin();
    meals.request(A::Meal); meals.advance(175);
    meals.request(A::Meal);
    expect(seen(meals,K::Declined,A::Meal) && count(meals,K::Completed)==1 &&
           meals.report().find("Meal eaten. (1)")!=std::string::npos,"A declined meal was counted as eaten.");
    Game letter(writing,6,1,true);
    letter.begin(); letter.request(A::Family);
    while(letter.visual().held!=Held::Letter && letter.tick()<550) letter.step();
    expect(letter.visual().held==Held::Letter,"He never picked up the letter.");
    const auto position=letter.visual().resident;
    Verification::impending(letter,1); letter.advance(5);
    expect(letter.phase()==Phase::Dead && letter.finalState().death==Death::Alone &&
        letter.finalState().visual.held==Held::Letter && length(position-letter.finalState().visual.resident)<.002f,
        "Death lost the character location or held letter.");
    const auto final=letter.digest();
    letter.advance(700);
    expect(letter.digest()==final && letter.report().find("duty log")!=std::string::npos,"The death snapshot moved or invented a doctor's observation.");
    Game sleep(writing,9,1,true);
    sleep.begin(); sleep.request(A::Sleep);
    while(sleep.visual().restBlend<.8f && sleep.tick()<450) sleep.step();
    expect(sleep.visual().restBlend>=.8f,"Resting pose never reached the bed.");
    Verification::impending(sleep,1); sleep.advance(5);
    expect(sleep.phase()==Phase::Dead && sleep.finalState().death==Death::Resting,"Death while resting was misclassified.");
    std::cout<<"PASS  Declined meals, report sources, letter continuity, resting death, frozen ending.\n";
}
void modern(const std::shared_ptr<Writing>& writing,const std::filesystem::path& save) {
    std::set<std::string> speech, reports;
    for(int n=0;n<int(Need::Count);++n) for(int grade=0;grade<4;++grade)
        for(int context=0;context<int(writing->contexts.size());++context) for(int request=0;request<2;++request)
            speech.insert(writing->needSpeech(n,grade,context,request));
    const std::array domains{A::Meal,A::Water,A::Nap,A::Clothes,A::Letter};
    for(int profile=0;profile<1024;++profile) {
        std::vector<Event> evidence;
        for(int d=0;d<5;++d) {
            int state=(profile>>(d*2))&3;
            if(state) evidence.push_back({0,K::Requested,domains[d]});
            for(int times=1;times<state;++times) evidence.push_back({0,K::Completed,domains[d]});
        }
        reports.insert(writing->evidence(evidence));
    }
    expect(speech.size()==4032 && reports.size()==1024,"Dynamic content cardinality or facts regressed.");
    std::cout<<"PASS  "<<speech.size()<<" unique need conversations and "<<reports.size()<<" distinct evidence-based report profiles.\n";

    // Every action starts from admission, including actions that require packing an item.
    const std::array items{A::Photo,A::Draw,A::Puzzle,A::Study,A::Music,A::Mend,A::Comb,A::Count,A::Tea,A::SkinCare,A::Fruit,A::Oats};
    for(int i=0;i<int(A::Archive);++i) {
        Game g(writing,17,19,false,true,true);
        A action=A(i);
        for(int j=0;j<int(items.size());++j) if(items[j]==action) g.setProperty(1u<<j);
        g.begin();
        if(action==A::WindowClose || action==A::RadioOff || action==A::LampOff)
            g.switchRoom(action==A::WindowClose ? 0 : action==A::RadioOff ? 1 : 2);
        g.request(action); g.advance(g.duration(action)+1000);
        if(!seen(g,K::Completed,action)) throw std::runtime_error("Modern action did not complete: "+std::string(info(action).label));
    }
    Game g(writing,126,17,false,true,true);
    bool rejected=false;
    try {g.setProperty(31);} catch(const std::invalid_argument&) {rejected=true;}
    expect(rejected,"Intake accepted five packed items.");
    g.setProperty((1<<7)|(1<<8)|(1<<10)|(1<<11));g.begin();
    auto finish=[&](A a){g.request(a);g.advance(g.duration(a)+200);};
    finish(A::Comb);expect(seen(g,K::Declined,A::Comb),"Missing comb was usable.");
    finish(A::Toilet);finish(A::Toilet);
    expect(g.report().find("without passing urine or stool")!=std::string::npos,"Empty toilet visit invented a result.");
    finish(A::Water);g.advance(g.minuteSteps()*110);finish(A::Toilet);
    expect(g.report().find("Passed urine.")!=std::string::npos,"Drinking failed to fill the bladder.");
    finish(A::Clothes);expect(g.visual().outfit==1,"Blue outfit missing.");
    finish(A::Clothes);expect(g.visual().outfit==2,"Packed overshirt never worn.");
    finish(A::Tea);finish(A::Fruit);finish(A::Oats);
    expect(g.stock(8)==1 && g.stock(10)==1 && g.stock(11)==1,"Consumables were not spent.");
    const auto shortNap=g.duration(A::Nap)/g.minuteSteps(), longSleep=g.duration(A::Sleep)/g.minuteSteps();
    expect(shortNap>=8 && shortNap<=32 && longSleep>=60 && longSleep<=540 && longSleep>shortNap,"Rest lengths invalid.");
    g.request(A::Sleep);g.advance(600);g.stopActivity();
    expect(seen(g,K::Rested,A::Sleep) && seen(g,K::Interrupted,A::Sleep),"Interrupted rest lost actual minutes.");
    for(int bits=0;bits<4;++bits) {
        Game elimination(writing,17,3,false,true,true); elimination.begin();
        Verification::reserves(elimination,bits&1 ? 3500 : 150,bits&2 ? 6500 : 240);
        elimination.request(A::Toilet); elimination.advance(420);
        const auto result=std::find_if(elimination.events().begin(),elimination.events().end(),[](auto e){return e.kind==K::ToiletResult;});
        expect(result!=elimination.events().end() && result->detail==bits,"Elimination reported the wrong bodily outcome.");
    }
    Game cycle(writing,77,9,false,true,true);cycle.begin();
    auto nailStart=cycle.needs()[int(N::Nails)]; auto sleepStart=cycle.duration(A::Sleep);
    cycle.advance(600*cycle.minuteSteps());
    expect(cycle.duration(A::Sleep)>sleepStart && cycle.needs()[int(N::Nails)]>nailStart-500,"Sleep debt or weekly need rate is inconsistent.");
    Game full(writing,23,3,false,true,true); full.begin(); full.request(A::Water); full.advance(45);
    auto picture=full.visual();
    expect(length(picture.hand-(picture.cup+pitch(Vec{.104f,.005f,0}*picture.cupScale,picture.cupTip)))<.002f &&
           length(picture.mouth-(picture.cup+pitch(Vec{0,.113f,-.053f}*picture.cupScale,picture.cupTip)))<.002f,
           "Modern cup lost physical contact at the lip or handle.");
    Game ration(writing,3,4,false,true,true);ration.begin();
    for(int i=0;i<3;++i) {
        ration.request(A::Meal);ration.advance(ration.duration(A::Meal)+5);
        if(i!=2) ration.advance(265*ration.minuteSteps());
    }
    expect(ration.mealsAvailable()==0,"Three meals failed to consume the basic ration.");
    ration.request(A::Meal);expect(seen(ration,K::Declined,A::Meal),"Extra ration was served for free.");
    ration.advance(430*ration.minuteSteps());
    expect(ration.mealsAvailable()==3,"Midnight failed to replenish the kitchen.");
    std::cout<<"PASS  All "<<int(A::Archive)<<" legacy action identifiers, typed multi-day sentences, garment and property changes, intake, elimination, partial sleep and daily rations.\n";

    for(A job:jobs) {
        Game shift(writing,10,3,false,true,true);shift.begin();shift.request(job);
        int stamina=shift.needs()[int(N::Stamina)];
        expect(shift.shift().stage==ShiftStage::Departing && shift.workedToday(),"Shift did not book the date.");
        shift.workChoice(0);expect(shift.shift().round==0 && shift.input().size()==1,"Work input was accepted in transit.");
        shift.advance(51);shift.save(save);
        auto transit=Game::load(writing,save);
        expect(transit.digest()==shift.digest() && transit.shift().stage==ShiftStage::Departing,"Departure replay changed the work booking.");
        shift.advance(shiftTravelSteps);
        for(int moved=0;shift.shift().round!=3 && moved<40;++moved) {
            auto state=shift.shift();
            int choice=0;
            if(job==A::Print) choice=state.value==0 ? 2 : state.value>0 ? 0 : 1;
            if(job==A::Sort) choice=state.target%3;
            if(job==A::Grow) choice=state.value<state.target ? 0 : 2;
            if(job==A::Bind) choice=(state.step+3-(state.pattern>>16)%3)%3;
            if(jobIndex(job)>=4) choice=(state.target%3+3-(state.pattern>>18)%3)%3;
            shift.workChoice(choice);
            if(moved==1) {
                shift.save(save);auto copy=Game::load(writing,save);
                expect(copy.digest()==shift.digest(),"Mid-game work replay lost a move.");
                shift=std::move(copy);
            }
        }
        expect(shift.shift().round==3 && shift.credits()==0,"Payout applied before shift end.");
        shift.advance(shift.duration(job)+shiftTravelSteps);expect(shift.credits()>=6 && shift.needs()[int(N::Stamina)]<stamina,"Work had no cost or pay.");
        const auto pay=shift.credits();shift.buy(6);shift.buy(6);
        expect(shift.stock(6)==1 && shift.credits()==pay-properties[6].price,"Canteen double-charged or lost property.");
        shift.save(save);auto copy=Game::load(writing,save);
        expect(copy.digest()==shift.digest() && count(copy,K::ShiftPay)==1,"Work payout was duplicated on load.");
        Game cut(writing,10,3,false,true,true);cut.begin();cut.request(job);cut.advance(shiftTravelSteps+10);cut.stopActivity();cut.advance(shiftTravelSteps+1);
        expect(cut.shift().job==A::Count && seen(cut,K::ShiftStopped) && seen(cut,K::ShiftReturn),"Early stop skipped the return.");
        cut.request(job);
        expect(cut.shift().job==A::Count && seen(cut,K::Declined,job),"An early stop freed that day's work slot.");
        expect(cut.credits()==0 && !seen(cut,K::ShiftPay),"Abandoned shift earned pay.");
    }
    // Genuine pre-expansion save fixture.
    {std::ofstream old(save);old<<"WINDOW-DIARY 1\n12 3 80 1 1\n0 water\n";}
    auto legacy=Game::load(writing,save);expect(legacy.classic() && legacy.visual().rightContact,"Legacy mid-drink save failed.");
    std::cout<<"PASS  Ten minigames, travel, exact settlement, exhaustion, purchases, interrupted work and old-format save.\n";
    for(int days:{1,3,7,14}) {
        Game life(writing,12,days,false,true,true);life.begin();
        while(life.phase()==Phase::Playing) {
            if(!life.current().request.id) {
                auto n=[&](N need){return life.needs()[int(need)];};
                if(life.illness()>5000 && life.visit().stage==Stage::Idle) life.request(A::Medical);
                else if(n(N::Hydration)<5700) life.request(A::Water);
                else if(n(N::Food)<5900 && life.mealsAvailable()>0) life.request(A::Meal);
                else if(n(N::Sleep)<3600) life.request(A::Sleep);
                else if(n(N::Warmth)<5300 && !life.blanketOn()) life.request(A::Blanket);
            }
            life.advance(40);
        }
        expect(life.phase()==Phase::Released && life.tick()==life.sentenceSteps(),"Sustained ordinary care failed to reach release.");
    }
    std::cout<<"PASS  Modern 1-, 3-, 7- and 14-day cared-for releases.\n";
}
void dailyVariety(const std::shared_ptr<Writing>& writing,const std::filesystem::path& save) {
    Game g(writing,47,3,false,true,true);g.begin();
    std::set<std::string> thirst;
    for(int i=0;i<8;++i) {Verification::voice(g,N::Hydration,4100);thirst.insert(g.subtitle().words);}
    expect(thirst.size()==8,"A fixed hydration level reused the same spoken sentence.");
    std::set<std::string> wholeLines;
    for(auto& need:writing->needVoices) for(auto& line:need) wholeLines.insert(line);
    expect(wholeLines.size()==432,"Expanded voices contain duplicates or are incomplete.");
    Game offers(writing,14,5,false,true,true);offers.begin();
    std::set<std::string> acknowledgements;
    for(int i=0;i<6;++i) {
        Verification::setNeed(offers,N::Hydration,4750);
        offers.request(A::Water);acknowledgements.insert(offers.subtitle().words);
        offers.advance(offers.duration(A::Water)+120);
    }
    expect(acknowledgements.size()==6,"Repeated water servings did not rotate their full responses.");
    Game natural(writing,73,5,false,true,true);natural.begin();
    std::string previous;
    std::set<std::string> naturalThirst;
    for(int i=0;i<60;++i) {
        natural.advance(60);
        if(natural.subtitle().id!=previous && natural.subtitle().id.starts_with("life1_")) naturalThirst.insert(natural.subtitle().words);
        previous=natural.subtitle().id;
    }
    expect(naturalThirst.size()>=3,"Normal play did not rotate sustained thirst dialogue.");
    natural.save(save);auto resumed=Game::load(writing,save);
    natural.advance(1500);resumed.advance(1500);
    expect(natural.digest()==resumed.digest() && natural.subtitle().words==resumed.subtitle().words,"Reload reset dialogue rotation.");

    Game rested(writing,54,2,false,true,true);rested.begin();
    Verification::setNeed(rested,N::Sleep,9600);
    auto shortRest=rested.duration(A::Sleep);
    rested.request(A::Sleep);rested.advance(shortRest+200);
    expect(seen(rested,K::AwakeRest) && !seen(rested,K::Rested,A::Sleep),"An alert character received sleep credit.");
    Verification::setNeed(rested,N::Sleep,2700);
    expect(rested.duration(A::Sleep)>shortRest*5,"Sleep did not respond to the amount of fatigue.");
    Verification::setNeed(rested,N::Food,9900);Verification::setNeed(rested,N::Hydration,9900);
    rested.request(A::Meal);rested.request(A::Water);
    expect(seen(rested,K::Declined,A::Meal) && seen(rested,K::Declined,A::Water),"A full resident accepted food or drink.");
    const auto sip=rested.duration(A::Water), smallMeal=rested.duration(A::Meal);
    Verification::setNeed(rested,N::Food,2200);Verification::setNeed(rested,N::Hydration,1800);
    expect(rested.duration(A::Water)>sip && rested.duration(A::Meal)>smallMeal,"Care estimates ignored appetite or thirst.");
    Verification::setNeed(rested,N::Movement,10000);rested.request(A::Walk);rested.advance(900);
    expect(seen(rested,K::Completed,A::Walk),"Satisfied movement blocked a voluntary walk.");

    Game room(writing,19,4,false,true,true);room.begin();
    for(int i=0;i<int(roomSwitchNames.size());++i) {room.switchRoom(i);expect(room.switchOn(i),"Room switch failed to switch on.");}
    room.save(save);auto switches=Game::load(writing,save);
    expect(switches.digest()==room.digest(),"Room switches were lost on load.");
    for(int i=0;i<int(roomSwitchNames.size());++i) {switches.switchRoom(i);expect(!switches.switchOn(i),"Room switch failed to switch off.");}
    std::cout<<"PASS  432 full need lines, natural dialogue rotation and replay, variable care, awake rests, voluntary walks and eight room switches.\n";
}
void workEmergencies(const std::shared_ptr<Writing>& writing,const std::filesystem::path& save) {
    Game g(writing,12,3,false,true,true);g.begin();g.request(A::Kitchen);g.advance(shiftTravelSteps+50);
    g.request(A::Medical);g.advance(190);
    expect(g.atWork() && g.visit().worksite==A::Kitchen && g.visit().stage==Stage::Assessment && g.visual().staffVisible,
           "Emergency doctor failed to assess at the workplace.");
    g.save(save);auto resumed=Game::load(writing,save);
    resumed.advance(500);g.advance(500);
    expect(g.digest()==resumed.digest() && g.visitsCompleted()==1 && seen(g,K::ShiftReturn) && !seen(g,K::ShiftPay),
           "Workplace treatment or return changed on save.");
    expect(g.report().find("medical staff called to the kitchen")!=std::string::npos &&
           g.report().find("ended early for emergency care")!=std::string::npos,"Report omitted workplace emergency facts.");
    Game dying(writing,83,3,false,true,true);dying.begin();dying.request(A::Stockroom);dying.advance(shiftTravelSteps+5);
    Verification::impending(dying,1);dying.advance(dying.minuteSteps());
    expect(dying.phase()==Phase::Dead && dying.atWork() && seen(dying,K::WorkDeath) && !seen(dying,K::ShiftPay) &&
           dying.report().find("Workplace: stockroom")!=std::string::npos,"Death at work lost the worksite or paid for unfinished work.");
    Game tired(writing,10,4,false,true,true);tired.begin();tired.request(A::YardWork);tired.advance(shiftTravelSteps+5);
    Verification::setNeed(tired,N::Stamina,380);tired.advance(shiftTravelSteps+100);
    expect(tired.phase()==Phase::Playing && seen(tired,K::ShiftStopped) && tired.workedToday(),"Exhaustion did not stop work.");
    Game limit(writing,27,4,false,true,true);limit.begin();limit.request(A::Bind);limit.advance(shiftTravelSteps+5);
    limit.stopActivity();limit.advance(shiftTravelSteps+10);
    limit.advance(960*limit.minuteSteps()-limit.tick()-1);
    expect(limit.workedToday(),"Work slots refreshed before midnight.");
    limit.step();expect(!limit.workedToday(),"Work slot did not refresh at midnight.");
    limit.request(A::Dispatch);expect(limit.shift().job==A::Dispatch,"A new calendar day did not allow another shift.");
    std::cout<<"PASS  Workplace assessment and treatment, replay during emergency, death at work, exhaustion and midnight shift reset.\n";
}

void stagedCare(const std::shared_ptr<Writing>& writing,const std::filesystem::path& save) {
    const auto reach=[](Game& game,A activity,float progress) {
        for(int i=0;i<1200 && game.current().request.action==activity && game.visual().care.progress<progress;++i) game.step();
        expect(game.current().request.action==activity && game.visual().care.progress>=progress,"Activity failed to reach its staged pose.");
    };
    Game locations(writing,39,3,false,true,true);locations.setProperty(1u<<7);locations.begin();
    Vec from=residentHome;
    for(A a:{A::Meal,A::Wash,A::Toilet,A::Clothes}) {
        locations.request(a);
        const auto station=stationFor(a);
        expect(!locations.current().route.empty(),"Activity did not produce a route.");
        for(const auto& point:locations.current().route) {
            expect(clearWalk(from,point,true),"Care route crossed furniture.");
            from=point;
        }
        reach(locations,a,.45f);
        const auto pose=locations.visual();
        expect(length(pose.resident-station.approach)<.01f && pose.care.fixture==station.fixture && seen(locations,K::CareArrival,a),
            "Activity started at the wrong fixture.");
        if(a==A::Meal)
            expect(pose.care.sit>.9f && pose.care.propVisible && length(pose.care.object-pose.care.rightHand)<.003f,
                "Meal lost spoon-to-hand contact or seating.");
        if(a==A::Wash) {
            expect(pose.care.water>.8f && seen(locations,K::TapOpened),"Wash did not open and run the tap.");
            reach(locations,a,.79f);
            const auto& dried=locations.visual().care;
            expect(dried.water==0 && dried.propVisible && length(dried.object-dried.rightHand)<.003f,
                "The towel phase did not follow the wash with the tap closed.");
        }
        if(a==A::Toilet)
            expect(pose.care.sit>.9f && seen(locations,K::ToiletSeated),"Toilet activity skipped sitting down.");
        if(a==A::Clothes) {
            expect(locations.outfit()==0 && pose.care.propVisible && seen(locations,K::ShirtFetched),"Outfit changed before Eli put the clean shirt on.");
            reach(locations,a,.76f);
            expect(locations.outfit()==1 && !seen(locations,K::ShirtStowed),"Shirt change and hamper stages were conflated.");
        }
        locations.save(save);
        auto replay=Game::load(writing,save);
        expect(replay.digest()==locations.digest() && length(replay.visual().care.rightHand-locations.visual().care.rightHand)<.003f,
            "Loading changed the stage, prop contact or intake state.");
        locations.advance(locations.duration(a)+100);
        expect(seen(locations,K::Completed,a),"Activity did not finish through its normal entry point.");
        from=locations.visual().resident;
    }
    expect(locations.trayBites()==4 && locations.hamperShirt()==0 &&
           seen(locations,K::TowelUsed) && seen(locations,K::ToiletFlushed) && seen(locations,K::ShirtStowed),
        "Prop or outcome state did not persist after finishing.");
    expect(locations.report().find("Activity details")!=std::string::npos,"New report omitted activity evidence.");

    for(float time:{.035f,.16f,.435f,.83f}) {
        Game meals(writing,17,2,false,true,true);meals.begin();meals.request(A::Meal);reach(meals,A::Meal,time);
        const int bites=meals.trayBites();
        meals.stopActivity();
        meals.advance(100);
        expect(!seen(meals,K::Completed,A::Meal) && count(meals,K::MealBite)==bites,
            "Stopping a meal credited future bites.");
        expect(meals.mealsAvailable()==(time<.075f ? 3 : 2),"An interrupted tray charged the ration at the wrong step.");
        auto report=meals.report();
        auto found=[&](int fact){return std::any_of(writing->careNotes[fact].begin(),writing->careNotes[fact].end(),
            [&](const auto& wording){return report.find(wording)!=std::string::npos;});};
        expect(found(1)==(time>=.075f && bites==0) && found(2)==(bites>0 && bites<4) && found(3)==(bites==4),
            "Interrupted tray status was reported inaccurately.");
    }
    for(bool after:{false,true}) {
        Game toilet(writing,61,3,false,true,true);toilet.begin();Verification::reserves(toilet,3500,150);
        toilet.request(A::Toilet);reach(toilet,A::Toilet,after ? .61f : .36f);toilet.stopActivity();
        expect(seen(toilet,K::ToiletResult)==after && !seen(toilet,K::ToiletFlushed),"Interrupted toilet credited events that had not happened.");
        Game shirt(writing,61,3,false,true,true);shirt.begin();shirt.request(A::Clothes);
        reach(shirt,A::Clothes,after ? .76f : .44f);shirt.stopActivity();
        expect(shirt.outfit()==int(after) && !seen(shirt,K::ShirtStowed),"Interrupted change credited an unfinished action.");
    }
    {std::ofstream legacy(save);legacy<<"WINDOW-DIARY 4\n0 0 0 1\n12 3 170 1 1\n0 meal 0 0\n";}
    auto old=Game::load(writing,save);
    expect(old.expanded() && !old.choreography() && old.current().request.action==A::Meal &&
           old.visual().care.fixture==Fixture::None,"An older replay acquired the new timeline.");
    std::cout<<"PASS  Four staged care routes, prop contact, meal portions, interruption boundaries, mid-activity saves and version 4 replay.\n";
}
void progressionAndEnvironment(const std::shared_ptr<Writing>& writing,const std::filesystem::path& save) {
    Game starter(writing,93,4);
    expect(activitySupply(A::Toilet)==Supply::None && activitySupply(A::Clothes)==Supply::None &&
        activitySupply(A::Brush)==Supply::Toothpaste,"An unrelated activity was billed for supplies.");
    expect(starter.progressive() && starter.progressLevel()==0 && starter.packLimit()==2 && starter.canPack(10) && !starter.canPack(3),
        "Intake did not restrict the starting catalogue.");
    bool blocked=false;
    try {starter.setProperty(1u<<3);} catch(const std::invalid_argument&) {blocked=true;}
    expect(blocked,"A locked intake item bypassed the selector.");
    starter.setProperty((1u<<0)|(1u<<6));
    starter.begin();
    expect(starter.catalogueShows(A::Read) && !starter.catalogueShows(A::Exercise) && !starter.catalogueShows(A::Bind),
        "The opening catalogue has the wrong availability.");
    starter.request(A::Exercise);
    expect(!starter.current().request.id && seen(starter,K::Declined,A::Exercise),"Locked activity was accepted.");
    const auto before=starter.roomDescription();
    const int soap=starter.supplyStock(int(Supply::Soap));
    for(auto action:{A::Wash,A::Water,A::Read}) {
        starter.request(action);starter.advance(starter.duration(action)+230);
    }
    expect(starter.supplyStock(int(Supply::Soap))==soap-1 && seen(starter,K::SupplyUsed,A::Wash),
        "Washing did not debit its supply at the point of use.");
    expect(starter.progressLevel()>=1 && seen(starter,K::TierUnlocked) && starter.catalogueShows(A::Exercise),
        "Progress did not unlock its first set of activities.");
    starter.switchRoom(1);starter.switchRoom(0);
    std::set<std::string> atmosphere{before};
    for(int i=0;i<6;++i) {atmosphere.insert(starter.roomDescription());starter.advance(16*starter.minuteSteps());}
    expect(atmosphere.size()>=4,"Environmental captions repeat across time and room changes.");
    starter.save(save);auto resumed=Game::load(writing,save);
    expect(resumed.digest()==starter.digest() && resumed.progressLevel()==starter.progressLevel() &&
        resumed.roomDescription()==starter.roomDescription(),"Progress or atmosphere changed across save/load.");
    Game second(writing,22,3,false,true,true,true,starter.progressLevel());
    expect(second.canPack(1) && second.packLimit()>=3,"A returning admission did not use the earned tier.");
    Game suppliesFixture(writing,34,4,false,true,true,true,4);
    suppliesFixture.begin();suppliesFixture.request(A::Bind);suppliesFixture.advance(shiftTravelSteps+1);
    while(suppliesFixture.shift().round<3) {
        const auto& shift=suppliesFixture.shift();
        suppliesFixture.workChoice((shift.step+3-(shift.pattern>>16)%3)%3);
    }
    suppliesFixture.advance(suppliesFixture.duration(A::Bind)+shiftTravelSteps+6);
    const int stock=suppliesFixture.supplyStock(int(Supply::Paper)), credits=suppliesFixture.credits();
    suppliesFixture.buySupply(int(Supply::Paper));
    expect(suppliesFixture.supplyStock(int(Supply::Paper))==stock+2 && suppliesFixture.credits()==credits-supplies[int(Supply::Paper)].price,
        "Supply purchase was not reflected in stock and pay.");
    suppliesFixture.save(save);expect(Game::load(writing,save).digest()==suppliesFixture.digest(),"Restocking was not replayed.");
    const auto soapBeforeMidnight=suppliesFixture.supplyStock(int(Supply::Soap));
    suppliesFixture.advance(960*suppliesFixture.minuteSteps()-suppliesFixture.tick()+1);
    expect(suppliesFixture.supplyStock(int(Supply::Soap))>soapBeforeMidnight,"Midnight did not replenish essential supplies.");
    std::cout<<"PASS  Limited intake, unlocks, inventory consumption, replenishment paths, restocking, environmental text and progression replay.\n";
}
void renovations(const std::shared_ptr<Writing>& writing,const std::filesystem::path& save) {
    using U=CellUpgrade;
    Game game(writing,12,6,false,true,true,true,4,true);
    expect(game.canPack(4) && game.progressLevel()==0,"A returning admission skipped time-based activities.");
    game.setProperty(1u<<4);
    game.begin();
    expect(game.unavailable(A::Music).empty() && !game.catalogueShows(A::Bind),"Packed gear did not open independently.");
    expect(game.canBuyProperty(3) && !game.unavailable(A::Study).empty(),"Canteen and intake locks were conflated.");
    const auto use=[&](A action) {
        game.request(action);
        game.advance(game.duration(action)+260);
    };
    use(A::Water);use(A::Wash);use(A::Read);
    expect(game.progressLevel()==0,"Repetition advanced the timed schedule before its opening.");
    game.advance(90*game.minuteSteps()-game.tick()-1);
    expect(!game.catalogueShows(A::Bind),"The first work slot opened too early.");
    game.step();
    expect(game.catalogueShows(A::Bind) && game.unavailable(A::Bind).empty(),"Ordinary time did not open the work slot.");
    expect(game.unavailable(A::Exercise).find("Training mat")!=std::string::npos &&
           game.unavailable(A::Puzzle).find("Puzzle book")!=std::string::npos,"Paid activities did not explain their lock.");
    const auto install=[&](U upgrade) { game.installUpgrade(int(upgrade)); };
    install(U::Training);
    expect(!game.installed(U::Training) && !seen(game,K::CellImproved),"A fitting installed without wages.");
    const auto shift=[&](A job) {
        game.request(job);game.advance(shiftTravelSteps+1);
        expect(game.atWork(),"Expected workshop was unavailable.");
        for(int i=0;i<40 && game.shift().round<3;++i) {
            const auto& s=game.shift();
            if(job==A::Bind) game.workChoice((s.step+3-(s.pattern>>16)%3)%3);
            else game.workChoice(s.value==s.target ? 2 : s.target-s.value>=3 ? 1 : 0);
        }
        game.advance(game.duration(job)+shiftTravelSteps+3);
        expect(game.shift().job==A::Count && game.workedToday(),"Shift did not return with pay.");
    };
    shift(A::Bind);
    expect(game.credits()==9 && game.unavailable(A::Draw).empty(),"Earned property did not open an activity.");
    game.buy(2);
    expect(game.credits()==5 && game.unavailable(A::Puzzle).empty(),"Purchased property did not open Puzzle.");
    game.request(A::Water);install(U::Training);
    expect(!game.installed(U::Training),"Installation overlapped an activity.");
    game.stopActivity();install(U::Training);install(U::Training);
    expect(game.credits()==0 && game.unavailable(A::Exercise).empty() && game.unavailable(A::Balance).empty() &&
           count(game,K::CellImproved)==1,"The training mat did not unlock both activities exactly once.");
    const auto before=game.needs()[int(N::Stamina)];
    use(A::Exercise);
    expect(seen(game,K::RoutineDone,A::Exercise) && game.needs()[int(N::Stamina)]<before,"The upgraded training routine lacked exertion.");
    for(int i=0;i<3;++i) {
        const Tick morning=(i+1)*1440*game.minuteSteps();
        while(game.tick()<morning && game.phase()==Phase::Playing) {
            const auto& n=game.needs();
            if(n[int(N::Hydration)]<6500) use(A::Water);
            else if(n[int(N::Food)]<6300 && game.mealsAvailable()>0) use(A::Meal);
            else if(n[int(N::Sleep)]<5500) use(A::Sleep);
            else if(n[int(N::Toileting)]<4700 || n[int(N::Bowels)]<4700) use(A::Toilet);
            else game.advance(30*game.minuteSteps());
        }
        shift(A::Grow);
    }
    for(const auto upgrade:{U::Mattress,U::Desk,U::Shower,U::Phone}) install(upgrade);
    for(const auto action:{A::Nap,A::RestLegs,A::CopyPoem,A::StoryDraft,A::Shower,A::FootSoak,A::CallHome})
        expect(game.unavailable(action).empty(),"An installed fixture did not open all of its activities.");
    expect(game.progressLevel()==4 && count(game,K::CellImproved)==5 && game.report().find("Case notes")!=std::string::npos,
        "Natural openings, installed fittings or the dynamic casebook were missing.");
    game.save(save);
    const auto loaded=Game::load(writing,save);
    expect(loaded.digest()==game.digest() && loaded.report()==game.report() &&
        loaded.roomDescription()==game.roomDescription(),"Installed fixtures or new writing changed on replay.");
    Game voices(writing,14,1,false,true,true,true,0,true);
    for(auto need:{N::Hydration,N::Food,N::Sleep}) for(int band=0;band<3;++band) {
        std::set<std::string> spoken;
        for(int i=0;i<8;++i) {
            Verification::voice(voices,need,7000-band*2500);
            spoken.insert(voices.subtitle().words);
        }
        expect(spoken.size()==8,"An urgency pool repeated before using its eight lines.");
    }
    std::cout<<"PASS  Time-only scheduler, bought and earned property, five paid fittings, severity dialogue and v7 replay.\n";
}

void medicalReports(const std::shared_ptr<Writing>& writing,const std::filesystem::path& save) {
    Game g(writing,12,4,false,true,true,true,0,true,true);
    g.begin();
    expect(!g.hasMedicalReport(),"A health report appeared before a call.");
    g.request(A::Medical);g.request(A::Medical);
    expect(g.hasMedicalReport() && seen(g,K::Called) && count(g,K::Called)==1 &&
           g.medicalReport().find("The assessment is pending")!=std::string::npos &&
           g.medicalReport().find("Choose Drink Water")!=std::string::npos,
           "The report did not distinguish the pending exam from a live care hint.");
    g.advance(280);
    expect(g.medicalReport().find("Care planned / Help with drinking water")!=std::string::npos &&
           g.medicalReport().find("Care provided")==std::string::npos,
           "The in-progress report presented care as finished.");
    g.advance(125);
    const int first=g.visit().benefit;
    expect(first==2400 && g.medicalReport().find("Treatment strength / 100%")!=std::string::npos,
           "The report omitted the first treatment outcome.");
    g.advance(125);
    g.request(A::Medical);g.advance(405);
    const int second=g.visit().benefit;
    g.advance(125);g.request(A::Medical);g.advance(405);
    const int third=g.visit().benefit;
    expect(first>second && second>third && g.medicalReport().find("reduced the effect")!=std::string::npos,
           "Closely spaced visits did not show diminishing treatment.");
    g.save(save);auto resumed=Game::load(writing,save);
    expect(resumed.balanced() && resumed.digest()==g.digest() && resumed.medicalReport()==g.medicalReport() &&
           g.report().find("Visit 1 / ")!=std::string::npos && g.report().find("Visit 3 / ")!=std::string::npos,
           "Visit snapshots or treatment effectiveness changed on replay.");
    g.advance(140*g.minuteSteps());g.request(A::Medical);g.advance(405);
    expect(g.visit().benefit==first,"Spacing calls out failed to restore treatment strength.");

    Game priorities(writing,15,2,false,true,true,true,0,true,true);priorities.begin();
    Verification::setNeed(priorities,N::Hydration,6500);
    Verification::setNeed(priorities,N::Food,1900);
    Verification::setNeed(priorities,N::Warmth,2800);
    priorities.request(A::Medical);priorities.advance(280);
    expect(priorities.visit().aid==Aid::Food && priorities.visit().secondary==Aid::Bedding,
           "The doctor did not select the two most urgent needs.");
    const auto before=priorities.needs();priorities.advance(125);
    expect(priorities.needs()[int(N::Food)]>before[int(N::Food)] &&
           priorities.needs()[int(N::Warmth)]>before[int(N::Warmth)] && priorities.blanketOn(),
           "The two selected forms of care did not produce actual effects.");
    Game interrupted(writing,12,4,false,true,true,true,0,true,true);
    interrupted.begin();interrupted.request(A::Medical);interrupted.advance(300);
    Verification::impending(interrupted,1);interrupted.advance(interrupted.minuteSteps());
    expect(interrupted.phase()==Phase::Dead && interrupted.medicalReport().find("Planned care was interrupted")!=std::string::npos &&
           interrupted.medicalReport().find("Care provided")==std::string::npos,
           "Interrupted care was recorded as administered.");
    std::cout<<"PASS  Live health guidance, assessed and treated snapshots, urgent needs, diminishing benefit, and medical replay.\n";
}

void balancedWorkAndCare(const std::shared_ptr<Writing>& writing,const std::filesystem::path& save) {
    Game soup(writing,12,3,false,true,true,true,0,true,true);soup.begin();
    soup.advance(91*soup.minuteSteps());
    const auto before=soup.needs();
    soup.request(A::Soup);soup.advance(soup.duration(A::Soup)+220);
    const auto after=soup.needs();
    expect(after[int(N::Food)]>before[int(N::Food)] && after[int(N::Hydration)]>before[int(N::Hydration)] &&
           after[int(N::Warmth)]>before[int(N::Warmth)] && soup.activityEffects(A::Soup).find("light meal")!=std::string::npos,
           "Soup did not improve all three stated needs.");

    Game job(writing,12,3,false,true,true,true,0,true,true);
    job.begin();job.advance(90*job.minuteSteps());
    job.request(A::Bind);job.advance(shiftTravelSteps+1);
    const auto correct=[&]{return (job.shift().step+3-(job.shift().pattern>>16)%3)%3;};
    job.workChoice((correct()+1)%3);job.workChoice(correct());job.workChoice(correct());
    expect(completedWorkUnits(job.shift())==2 && job.shift().errors==1,"The shift failed to count accepted subunits and corrections.");
    job.advance(job.duration(A::Bind)+shiftTravelSteps+4);
    expect(job.credits()==1 && count(job,K::ShiftPay)==1 && !job.stock(1) &&
           job.report().find("2 of 9 work units with 1 correction")!=std::string::npos,
           "Finishing a shift with partial work settled the wrong amount.");
    job.save(save);
    const auto replay=Game::load(writing,save);
    expect(replay.digest()==job.digest() && replay.report()==job.report(),"Pay or output changed on replay.");

    Game stopped(writing,22,3,false,true,true,true,0,true,true);
    stopped.begin();stopped.advance(91*stopped.minuteSteps());stopped.request(A::Bind);stopped.advance(shiftTravelSteps+1);
    stopped.workChoice((3-(stopped.shift().pattern>>16)%3)%3);
    stopped.stopActivity();stopped.advance(shiftTravelSteps+5);
    expect(stopped.credits()==1 && count(stopped,K::ShiftPay)==1,"Leaving early did not settle completed work exactly once.");
    expect(outsideDaylight(12.f)>.8f && outsideDaylight(22.f)==0.f,"The workshop daylight calculation was not time dependent.");
    std::cout<<"PASS  Multi-need activities, partial and corrected work, early settlement, and workshop time of day.\n";
}

void expandedEconomy(const std::shared_ptr<Writing>& writing,const std::filesystem::path& save) {
    Game g(writing,12,14,false,true,true,true,0,true,true,true);
    expect(g.shopSchedule().find("Week 1")!=std::string::npos && g.shopSchedule().find("Closed")!=std::string::npos &&
        (g.shopHours(0).open!=g.shopHours(7).open || g.shopHours(0).close!=g.shopHours(7).close),
        "The shop did not post a varied weekly schedule.");
    g.begin();
    g.visitShop(true);
    expect(g.marketStage()==MarketStage::Away && !g.shopBarrier().empty(),"The closed shop accepted entry.");
    g.advance(90*g.minuteSteps());g.request(A::Bind);g.advance(shiftTravelSteps+2);
    expect(g.atWork() && g.workLoot()==5,"The workshop did not offer a real item from its stock.");
    g.beginTheft();
    expect(g.theft().item==5,"The theft puzzle did not begin.");
    g.chooseTheft(0);
    expect(g.theft().entered==0 && g.theft().mistakes==0,"The reveal accepted input early.");
    g.advance(g.theft().reveal-g.tick());
    g.save(save);
    auto paused=Game::load(writing,save);
    expect(paused.theft().item==5 && paused.theft().sequence==g.theft().sequence,"The puzzle changed on replay.");
    while(g.theft().item>=0) g.chooseTheft(g.theft().sequence[g.theft().entered]);
    expect(g.tradeStock(5)==1 && seen(g,K::TheftTaken) && g.workLoot()<0,"A solved puzzle did not award its listed item.");
    while(g.shift().round<3) {
        const auto& s=g.shift();
        g.workChoice((s.step+3-(s.pattern>>16)%3)%3);
    }
    g.advance(g.duration(A::Bind)+shiftTravelSteps+3);
    expect(g.credits()==9 && g.shiftsLeft()==0 && g.shopOpen(),"The shop was unavailable after the first shift.");
    g.installUpgrade(int(CellUpgrade::Hooks));
    expect(!g.installed(CellUpgrade::Hooks),"Installation accepted a transaction from the cell.");
    g.visitShop(true);g.advance(91);
    expect(g.shopping(),"The usual entry command missed the canteen.");
    g.acquireQuota(1);g.installUpgrade(int(CellUpgrade::Hooks));g.buyTradeItem(0);
    expect(g.shiftsLeft()==1 && !g.tradeStock(5) && g.installed(CellUpgrade::Hooks) &&
        g.licensed(A::Archive) && g.credits()==0,"Property, fitting and quota purchases did not reconcile.");
    g.visitShop(false);g.advance(91);
    g.advance(std::max<Tick>(0,360*g.minuteSteps()-g.tick()));
    g.request(A::Archive);g.advance(shiftTravelSteps+4);
    expect(g.atWork() && g.shiftsLeft()==0,"A paid specialist shift failed to use the extra quota.");
    const auto& shift=g.shift();
    while(shift.round<3) g.workChoice((shift.target%3+3-(shift.pattern>>18)%3)%3);
    g.advance(g.duration(A::Archive)+shiftTravelSteps+3);
    expect(g.credits()==18 && seen(g,K::ShiftPay,A::Archive),"Specialist wages did not settle at their higher rate.");
    g.save(save);
    const auto replay=Game::load(writing,save);
    expect(replay.digest()==g.digest() && replay.installed(CellUpgrade::Hooks) && replay.enterprise(),"Economy replay changed the result.");

    Game failed(writing,41,14,false,true,true,true,0,true,true,true);
    failed.begin();failed.advance(361*failed.minuteSteps());failed.request(A::Print);failed.advance(shiftTravelSteps+3);
    failed.beginTheft();failed.advance(failed.theft().deadline-failed.tick()+1);
    expect(seen(failed,K::TheftCaught) && !failed.tradeStock(3) && (seen(failed,K::Fine) || seen(failed,K::ShoppingBan) ||
        seen(failed,K::RationsLost) || seen(failed,K::Isolation)),"Failed theft granted an item or skipped discipline.");
    bool booth=false;
    for(unsigned seed=1;seed<=10;++seed) {
        Game penalty(writing,seed,5,false,true,true,true,0,true,true,true);penalty.begin();
        penalty.advance(721*penalty.minuteSteps());Verification::preserveBody(penalty);
        penalty.request(A::Stockroom);penalty.advance(shiftTravelSteps+4);
        penalty.beginTheft();
        if(penalty.theft().item<0) continue;
        penalty.advance(penalty.theft().deadline-penalty.tick()+1);
        if(penalty.confined()) {
            expect(!penalty.unavailable(A::Chess).empty() && penalty.unavailable(A::Water).empty() &&
                !penalty.shopBarrier().empty(),"The booth permitted ordinary activities or blocked water.");
            const auto end=penalty.confinementEnd();
            penalty.advance(end-penalty.tick());
            expect(!penalty.confined() && seen(penalty,K::IsolationEnded),"Confinement did not expire.");
            booth=true;break;
        }
    }
    expect(booth,"No severe theft outcome reached the holding booth.");
    std::cout<<"PASS  Weekly hours, shop travel, stock restrictions, upgrades, extra quotas, specialist pay, theft timeout, and economy save replay.\n";
}

void communalPrison(const std::shared_ptr<Writing>& writing,const std::filesystem::path& save) {
    const auto create=[&](unsigned seed){return Game(writing,seed,12,false,true,true,true,0,true,true,true,true);};
    const auto advanceTo=[](Game& g,Tick day,int minute) {
        g.advance(std::max<Tick>(0,(day*1440+minute-480)*g.minuteSteps()-g.tick()));
    };
    const auto enter=[&](Game& g,PublicPlace place,int minute) {
        advanceTo(g,0,minute);g.visitPublic(place);
        expect(g.publicPlace()==place,"An open venue rejected a valid visit.");
    };
    const auto hydrate=[](Game& game) {
        game.request(A::Water);game.advance(200);
    };
    const auto eatAt=[&](Game& game,Tick day,TimeWindow window) {
        advanceTo(game,day,window.open);game.visitPublic(PublicPlace::Dining);
        game.choosePublicFood(0,5);game.advance(20*game.minuteSteps());
        for(int id:{game.visibleMenu()[0],game.visibleMenu()[2]}) {
            game.choosePublicFood(id,0);game.advance(490);
        }
        game.visitPublic(PublicPlace::Cell);
    };
    std::set<std::string> notices;
    int ordinaryShops=0,ordinaryCommon=0;
    for(unsigned seed=1;seed<=8;++seed) {
        const auto game=create(seed);
        for(int week=1;week<=128;++week) {
            int shops=0,common=0;
            for(int weekday=0;weekday<7;++weekday) {
                const int day=week*7+weekday;
                const auto plan=game.dailyPlan(day);
                shops+=bool(plan.shop);common+=bool(plan.common);
                const auto notice=game.dailyNotice(day);
                const auto start=notice.find('\n')+1;
                notices.insert(notice.substr(start,notice.find('\n',start)-start));
            }
            ordinaryShops+=shops>=3 && shops<=5;ordinaryCommon+=common>=3 && common<=4;
        }
    }
    expect(notices.size()>=1000,"The announcement body does not offer 1,000 distinct variations.");
    expect(ordinaryShops>900 && ordinaryCommon>900,"Most weeks did not have the specified venue frequencies.");

    auto g=create(12);g.begin();
    const auto plan=g.dailyPlan(0);
    expect(g.communal() && !g.unavailable(A::Meal).empty() && !g.unavailable(A::Soup).empty(),
        "Free food was still available in the cell.");
    g.request(A::Bind);
    expect(!g.current().request.id && !g.booked(0),"A shift could start without a reservation.");
    enter(g,PublicPlace::Dining,plan.meals[0].open);
    expect(g.crowdCount()>8 && g.sceneLoot(0).type==LootType::Food,"Dining hall was missing its crowd or visible food stock.");
    const auto menu=g.visibleMenu();
    expect(menu[0]!=menu[1] && foods.at(menu[0]).kind==FoodKind::Meal && foods.at(menu[2]).kind==FoodKind::Soup,
        "The service lacked a choice of meals and soup.");
    expect(!g.foodBarrier(menu[0],0).empty(),"A free meal bypassed the queue.");
    g.choosePublicFood(0,5);g.advance(g.minuteSteps());g.save(save);
    auto restored=Game::load(writing,save);
    expect(g.mealQueued() && restored.digest()==g.digest(),"The waiting line or food stock did not survive save replay.");
    g.advance(26*g.minuteSteps());
    expect(g.mealReady() && g.foodBarrier(menu[0],0).empty(),"Arriving at opening did not secure a free meal.");
    const auto energy=g.needs()[int(N::Food)];
    g.choosePublicFood(menu[0],0);
    g.visitPublic(PublicPlace::Cell);
    expect(g.publicPlace()==PublicPlace::Dining && g.diningPlate()==menu[0],"A free plate left the dining hall.");
    g.advance(560);
    expect(g.needs()[int(N::Food)]>energy && g.diningPlate()<0 && !g.foodBarrier(menu[1],0).empty(),
        "The plate failed to feed Eli or allowed a second free meal.");
    g.visitPublic(PublicPlace::Cell);
    expect(!g.shopBarrier().empty(),"The shop accepted a visitor outside opening hours.");

    int caughtUpfront=0, solved=0, exhausted=0;
    for(unsigned seed=1;seed<=20;++seed) {
        auto publicStock=create(seed);publicStock.begin();
        const auto lunch=publicStock.dailyPlan(0).meals[1];
        enter(publicStock,PublicPlace::Dining,lunch.open);
        expect(publicStock.mayTake(0),"The dining hall had no interactive exposed item.");
        const auto item=publicStock.sceneLoot(0).item;
        publicStock.beginTheft(0);
        if(publicStock.theft().item<0) {
            expect(seen(publicStock,K::TheftCaught) && publicStock.packedFood(item)==0,"An initial catch awarded loot.");
            ++caughtUpfront;
        } else {
            expect(publicStock.theft().length>=7,"Public food theft was not a high-risk puzzle.");
            publicStock.advance(publicStock.theft().reveal-publicStock.tick());
            for(int i=0;i<8 && publicStock.theft().item>=0;++i) {
                const auto& puzzle=publicStock.theft();
                const int symbol=puzzle.sequence[puzzle.length-i-1];
                publicStock.chooseTheft((symbol+1)%4);
            }
            expect(publicStock.packedFood(item)==1 && !publicStock.sceneLoot(0),"Taking the displayed food did not remove it from the scene.");
            ++solved;
        }

        auto late=create(seed);late.begin();
        enter(late,PublicPlace::Dining,lunch.close-12);
        late.choosePublicFood(0,5);late.advance(10*late.minuteSteps());
        const auto dish=late.visibleMenu()[0];
        if(dish>=0 && late.mealReady() && late.foodBarrier(dish,0).find("run out")!=std::string::npos) ++exhausted;
    }
    expect(caughtUpfront>0 && solved>0 && exhausted>0,"The public counter lacked immediate catches, successful theft, or competing diners.");

    hydrate(g);
    eatAt(g,0,plan.meals[1]);
    hydrate(g);
    advanceTo(g,0,plan.common.open);
    g.visitPublic(PublicPlace::Common);
    expect(g.publicPlace()==PublicPlace::Common && !g.nearbyPrisoners().empty(),"The common area lacked residents.");
    const auto companion=g.nearbyPrisoners()[0].id;
    g.interactPublic(companion,1);
    expect(g.socialPartner()==companion && g.playingSport(),"Common-area sport did not use a selected partner.");
    g.advance(191);
    g.visitPublic(PublicPlace::Cell);

    hydrate(g);
    eatAt(g,0,plan.meals[2]);
    hydrate(g);
    const auto post=g.nextNoticeTick();
    g.advance(post-g.tick()-1);
    expect(!g.bookingBarrier(0).empty(),"Tomorrow's booking could be confirmed before the evening notice.");
    g.step();
    expect(g.planPosted()==1 && seen(g,K::DailyNotice) && g.bookingBarrier(0).empty(),"The evening posting failed.");
    g.bookWork(0);g.bookWork(0);g.bookWork(1);
    g.request(A::Sleep);
    expect(g.booked(0) && !g.booked(1) && count(g,K::ShiftBooked)==1,"Bookings were mutable or ignored the quota.");
    g.save(save);
    restored=Game::load(writing,save);
    expect(restored.digest()==g.digest(),"A confirmed booking or resident state was lost in replay.");
    const auto hour=g.dailyPlan(1).work[0].start;
    for(auto* sentence:{&g,&restored}) {
        const auto breakfast=sentence->dailyPlan(1).meals[0];
        advanceTo(*sentence,1,breakfast.open-13);
        hydrate(*sentence);
        eatAt(*sentence,1,breakfast);
        hydrate(*sentence);
        advanceTo(*sentence,1,hour);
    }
    expect(g.booked(0,false) && g.shift().stage==ShiftStage::Departing && g.digest()==restored.digest(),
        "A reserved shift did not depart at the fixed start time.");
    g.advance(shiftTravelSteps+1);
    expect(g.atWork() && g.sceneLoot(0),"The reserved job did not show its exposed stock.");

    bool closed=false;
    for(unsigned seed=1;seed<=400 && !closed;++seed) {
        auto emergency=create(seed);emergency.begin();
        const auto rota=emergency.dailyPlan(2);
        if(rota.emergency<0) continue;
        Verification::preserveBody(emergency);
        while(emergency.calendarDay()<2 && emergency.phase()==Phase::Playing) {
            emergency.advance(180*emergency.minuteSteps());Verification::preserveBody(emergency);
        }
        advanceTo(emergency,2,rota.emergency+1);
        expect(seen(emergency,K::FacilityClosed) && !emergency.facilityOpen(PublicPlace::Dining) &&
            !emergency.facilityOpen(PublicPlace::Shop) && !emergency.facilityOpen(PublicPlace::Common),
            "An emergency did not suspend all shared venues.");
        closed=true;
    }
    expect(closed,"No emergency was observed across the test seeds.");
    std::cout<<"PASS  "<<notices.size()<<" announcement bodies, rotating opening days, competitive servings, public theft, social play, fixed booking, lockdown and save replay.\n";
}

void communityPrison(const std::shared_ptr<Writing>& writing,const std::filesystem::path& save) {
    using C=CommunityAction;
    using D=DevAction;
    auto create=[&](unsigned seed) {return Game(writing,seed,21,false,true,true,true,0,true,true,true,true,true);};
    const auto reach=[](Game& g,Tick day,int minute) {
        g.advance(std::max<Tick>(0,(day*1440+minute-480)*g.minuteSteps()-g.tick()));
    };
    const auto goDining=[&](Game& g,int service=0) {
        reach(g,0,g.dailyPlan(0).meals[service].open);
        g.visitPublic(PublicPlace::Dining);
        expect(g.publicPlace()==PublicPlace::Dining && g.hasCompany(),"The canteen refused access at the start of service.");
    };
    auto g=create(12);
    expect(!g.dailyPlan(0).shop && !g.dailyPlan(0).meals[0] && g.scenePeople().empty(),
        "Intake generated the venue timetable before the sentence started.");
    g.begin();
    expect(g.dailyPlan(0).meals[0] && g.dailyPlan(0).shop,"Starting the sentence did not produce the first timetable.");
    std::array<int,4> services{};
    for(int day=1;day<=500;++day) {
        const auto plan=g.dailyPlan(day);
        const int count=int(std::count_if(plan.meals.begin(),plan.meals.end(),[](TimeWindow w){return bool(w);}));
        ++services[count];
    }
    expect(services[2]>120 && services[3]>200 && services[1]>3 && services[1]<services[2],
        "Meal schedules did not alternate between frequent two and three and occasional one service.");
    g.developer(D::Credits,0,29);
    g.developer(D::Item,0,2);
    g.interact(C::SellCell,0,1);
    auto sale=std::find_if(g.events().begin(),g.events().end(),[](auto e){return e.kind==K::PersonalExchange;});
    expect((sale!=g.events().end() && g.credits()==30 && g.stock(0)==1) ||
        (sale==g.events().end() && g.credits()==29 && g.stock(0)==2),
        "Cell sales accepted payment without property transfer or removed an unsold belonging.");
    goDining(g);
    auto actors=g.scenePeople();
    expect(std::any_of(actors.begin(),actors.end(),[](int i){return i<inmateCount;}),"Public space had no resident actors.");
    const int guest=actors.front();
    g.developer(D::Trust,guest,95);
    const int startCredits=g.credits();
    g.interact(C::AskInfo,guest,16+5);
    expect(g.credits()==startCredits-5 && seen(g,K::HeardInformation),"Paid information did not settle its price or leave a record.");
    g.advance(24);
    g.developer(D::Food,26,1);
    g.interact(C::Offer,guest,0);
    g.advance(24);
    for(int attempt=0;attempt<4 && !g.inCorner();++attempt) {
        g.interact(C::Invite,guest,1);g.advance(24);
    }
    expect(g.inCorner() && g.cornerGuest()==guest,"A trusted contact did not accept a private meeting.");
    g.save(save);
    const auto meta=Game::inspectSave(save);
    expect(meta.day==1 && meta.phase==int(Phase::Playing),"The save browser could not read a new session.");
    auto restored=Game::load(writing,save);
    expect(restored.digest()==g.digest() && restored.inCorner() && restored.cornerGuest()==guest,
        "The save did not preserve an active meeting, inventory, funds and individual trust.");
    g.developer(D::ActorHealth,guest,300);
    g.interact(C::Confront,guest);
    expect(seen(g,K::SocialConfrontation) && seen(g,K::DisciplinaryExtension) && g.days()>21,
        "A fatal confrontation did not impose the maximum disciplinary bracket.");
    g.save(save);
    restored=Game::load(writing,save);
    expect(restored.digest()==g.digest() && restored.deathSentence()==g.deathSentence() && restored.days()==g.days(),
        "A disciplinary sentence change was not replayable.");
    {std::ofstream extra(save,std::ios::app);extra<<"unexpected\n";}
    bool rejected=false;
    try {(void) Game::load(writing,save);} catch(const std::runtime_error&) {rejected=true;}
    expect(rejected,"A damaged save was accepted.");

    std::set<int> puzzles;
    bool raced=false, completed=false, caught=false;
    for(unsigned seed=1;seed<=120;++seed) {
        auto attempt=create(seed);attempt.begin();goDining(attempt);
        if(!attempt.mayTake(0)) continue;
        const auto item=attempt.sceneLoot(0);
        attempt.beginTheft(0);
        if(attempt.theft().item<0) {caught|=seen(attempt,K::TheftCaught);continue;}
        puzzles.insert(attempt.theft().challenge);
        const auto rivals=attempt.rivals();
        const auto opponent=std::find_if(rivals.begin(),rivals.end(),[&](Rival r){return r.actor>=0 && r.finish<attempt.theft().deadline;});
        if(opponent!=rivals.end() && !raced) {
            attempt.save(save);
            auto replay=Game::load(writing,save);
            expect(replay.digest()==attempt.digest(),"An active theft race was lost in a save.");
            attempt.advance(opponent->finish-attempt.tick());
            raced=seen(attempt,K::RivalTookItem);
            if(raced) expect(!attempt.sceneLoot(0) && attempt.packedFood(item.item)==0,"A forfeited item went to Eli or remained on the shelf.");
        } else {
            attempt.advance(attempt.theft().reveal-attempt.tick());
            for(int i=0;i<9 && attempt.theft().item>=0;++i) {
                while(attempt.theft().item>=0 && attempt.theft().challenge==9 && !attempt.theftBeatOpen()) attempt.step();
                if(attempt.theft().item>=0) attempt.chooseTheft(attempt.theftAnswer());
                attempt.step();
            }
            completed|=seen(attempt,K::TheftTaken);
        }
    }
    expect(puzzles.size()>=8 && raced && completed && caught,"The theft scenarios lacked puzzle variety, a race, a win or an initial catch.");

    auto prison=create(299);prison.begin();
    for(int step=0;step<180 && prison.phase()==Phase::Playing;++step) {
        Verification::preserveBody(prison);prison.advance(85*prison.minuteSteps());
    }
    const auto population=prison.developerStatus("people");
    expect(population.size()==actorCount && prison.calendarDay()>8 && prison.phase()==Phase::Playing,
        "The population and roster failed during a longer running session.");
    prison.developer(D::Kill,63,0);
    prison.developer(D::Hire,0,0);
    prison.developer(D::Hire,inmateCount,0);
    expect(prison.developerStatus("people").size()==actorCount,"Debug roster changes broke the actor list.");
    std::cout<<"PASS  Session-only opening, "<<puzzles.size()<<" theft formats, rival races, two-sided trade, private trust, turnover, console commands and version 11 saves.\n";
}

void morningRegistration(const std::shared_ptr<Writing>& writing,const std::filesystem::path& save) {
    using R=RegistrationStage;
    using H=HomeAction;
    using P=PublicPlace;
    const auto create=[&] {
        Game g(writing,15,4,false,true,true,true,0,true,true,true,true,true,true,true);
        g.begin();g.enableRefinedServices();g.enableRegistrationRounds();return g;
    };
    const auto seek=[](Game& g,RegistrationStage stage,Tick until) {
        while(g.registrationRound().stage!=stage && g.tick()<until && g.phase()==Phase::Playing)
            g.advance(1);
    };
    auto g=create();
    g.advance(g.registrationOpens());
    const auto starts=g.tick(), closes=g.registrationCloses();
    expect(g.registrationIsOpen() && g.registrationRound().stage==R::Idle,
        "Registration did not open a morning route before visiting Eli.");
    seek(g,R::Approaching,closes);
    expect(g.registrationRound().stage==R::Approaching && g.tick()>starts &&
        g.registrationRound().delivered.any(), "The officer did not visit resident cells before Eli.");
    const int officer=g.registrationRound().officer;
    expect(g.actorMovement(officer).activity==ActorRoutine::Registration,
        "The officer was still assigned to a different venue while delivering forms.");
    seek(g,R::Waiting,closes);
    expect(g.registrationRound().stage==R::Waiting && count(g,K::RegistrationVisit)==1,
        "The visit did not wait for Eli to finish the form.");
    const auto ready=g.tick();
    for(const auto& row:g.workEvaluation()) {
        expect(!row.family.empty() && !row.skill.empty() && !row.experience.empty(),"A work family lacks an evaluation.");
        expect(row.skill.find_first_of("0123456789")==row.skill.npos &&
            row.experience.find_first_of("0123456789")==row.experience.npos,"An evaluation exposed a numerical skill score.");
    }
    const auto plan=g.dailyPlan(g.calendarDay()+1);
    int chosen=-1;
    for(int job=0;job<g.workListingCount();++job) {
        if(g.workApplicationBarrier(job,ApplyMode::Standard).empty()) {chosen=job;break;}
    }
    expect(chosen>=0 && !g.workDuty(chosen,plan).empty() && !g.preferredQualification(chosen).empty(),
        "A posted assignment lacked a duty or preferred qualification.");
    g.save(save);
    auto restored=Game::load(writing,save);
    expect(restored.digest()==g.digest() && restored.registrationRound().stage==R::Waiting,
        "A visit waiting on the form did not replay.");
    g.applyForWork(chosen,ApplyMode::Standard);
    g.finishRegistrationVisit(true);
    expect(g.tick()==ready && g.filedForms()==1 && seen(g,K::RegistrationCollected) &&
        g.registrationRound().stage==R::Leaving, "Filing the form consumed time or did not send the officer onward.");
    const auto before=g.registrationRound().delivered.count();
    g.advance(g.minuteSteps()*10);
    expect(g.registrationRound().delivered.count()>before,
        "The officer did not resume the cell rounds after collecting Eli's form.");
    g.advance(closes-g.tick());
    expect(g.registrationRound().delivered==Verification::occupiedCells(g) && count(g,K::RegistrationVisit)==1,
        "The route did not reach the resident wing or repeated Eli's visit.");
    g.save(save);restored=Game::load(writing,save);
    expect(restored.digest()==g.digest() && restored.filedForms()==1,
        "The filed application and visiting route did not survive reload.");

    auto away=create();
    away.homeAction(H::Transfer,int(P::Infirmary));away.advance(240);
    away.advance(away.registrationOpens()-away.tick()+42*away.minuteSteps());
    expect(away.publicPlace()==P::Infirmary && !seen(away,K::RegistrationVisit) && away.registrationRound().eliDue,
        "The officer should finish rounds while Eli is out of his cell.");
    away.homeAction(H::Transfer,int(P::Cell));
    seek(away,R::Waiting,away.registrationCloses());
    expect(away.registrationRound().stage==R::Waiting,"The officer did not return after Eli came back.");
    away.finishRegistrationVisit(false);
    expect(away.filedForms()==0 && seen(away,K::RegistrationPassed),
        "Closing the application filed a job Eli had not chosen.");

    auto closed=create();
    closed.developer(DevAction::Lockdown,0,1);
    closed.advance(closed.registrationOpens()+55*closed.minuteSteps());
    expect(!closed.registrationIsOpen() && closed.registrationRound().stage==R::Idle && !seen(closed,K::RegistrationVisit),
        "A suspension with no work posted still sent the officer.");
    std::cout<<"PASS  Morning cell route, waiting and departure, plain-language work evaluations, missed-round retry and save replay.\n";
}

void refinedServices(const std::shared_ptr<Writing>& writing,const std::filesystem::path& save) {
    using H=HomeAction;
    using P=PublicPlace;
    using D=DevAction;
    const auto create=[&](unsigned seed) {
        Game game(writing,seed,5,false,true,true,true,0,true,true,true,true,true,true,true);
        game.begin();game.enableRefinedServices();return game;
    };
    const auto sustain=[](Game& g,Tick target) {
        while(g.tick()<target && g.phase()==Phase::Playing) {
            for(auto n:{N::Food,N::Hydration,N::Warmth,N::Sleep,N::Stamina})
                g.developer(D::Need,int(n),8200);
            g.developer(D::Distress,0,500);g.developer(D::Mood,0,7800);g.developer(D::Health,0,10000);
            g.advance(std::min(target-g.tick(),85*g.minuteSteps()));
        }
    };
    auto lights=create(15);
    const auto settle=95*lights.minuteSteps();
    sustain(lights,settle);
    auto dark=lights;
    lights.switchRoom(2);
    dark.developer(D::Need,int(N::Sleep),2200);
    lights.developer(D::Need,int(N::Sleep),2200);
    dark.request(A::Sleep);lights.request(A::Sleep);
    dark.advance(45*dark.minuteSteps());lights.advance(45*lights.minuteSteps());
    expect(lights.sleepQuality()<dark.sleepQuality() && lights.needs()[int(N::Sleep)]<dark.needs()[int(N::Sleep)],
        "Lighting the room did not reduce sleep recovery.");
    auto radio=create(15);
    sustain(radio,settle);
    radio.switchRoom(1);
    expect(radio.radioOn() && radio.radioReaction().find("fresh")!=std::string_view::npos,"The radio did not begin fresh.");
    sustain(radio,radio.tick()+85*radio.minuteSteps());
    expect(radio.radioReaction().find("repeats")!=std::string_view::npos,"Continuous listening did not lose novelty.");
    radio.switchRoom(1);
    sustain(radio,radio.tick()+125*radio.minuteSteps());
    expect(radio.radioReaction().find("fresh")!=std::string_view::npos,"A radio break did not restore its novelty.");

    auto meal=create(15);
    const auto breakfast=meal.dailyPlan(0).meals[0];
    expect(breakfast.close-breakfast.open>=83,"The canteen did not extend eating hours.");
    meal.advance(std::max<Tick>(0,(breakfast.open-480)*meal.minuteSteps()));
    meal.homeAction(H::Transfer,int(P::Dining));meal.advance(215);
    meal.developer(D::Credits,0,25);
    meal.choosePublicFood(0,5);
    expect(meal.mealQueued() && meal.canStopActivity() && meal.mealLineProgress()<1,
        "Joining the meal line skipped the walking action.");
    meal.stopActivity();
    expect(!meal.mealQueued() && seen(meal,K::QueueLeft),"Leaving the meal line left Eli in the queue.");
    meal.choosePublicFood(0,5);
    for(int i=0;i<28 && !meal.awaitingDiningTray();++i) meal.advance(meal.minuteSteps());
    expect(meal.awaitingDiningTray(),"The meal line never called Eli to the counter.");
    std::array<int,3> tray{-1,-1,-1};
    for(int i=0;i<3;++i) {
        const auto offered=meal.canteenDishes(i,false);
        if(!offered.empty()) tray[i]=offered.back();
    }
    expect(tray[0]>=0 && tray[1]>=0 && tray[2]>=0,"The test service lacked a three-course meal.");
    meal.collectTray(tray);
    expect(meal.needsDiningTable() && meal.diningTray().dishes==tray && meal.diningPlate()<0,
        "The courses did not stay together while choosing a table.");
    meal.chooseDiningTable(5);
    expect(meal.diningTray().table==5 && meal.diningTray().seatedAt>meal.tick(),
        "Selecting a table did not start the tray walk.");
    meal.save(save);
    auto restored=Game::load(writing,save);
    expect(restored.digest()==meal.digest() && restored.diningTray().dishes==tray,
        "Saving while carrying the tray lost a course or the table.");
    meal.advance(35*meal.minuteSteps());
    expect(meal.diningTray().finished && meal.diningPlate()<0,"Three courses did not complete within the extended service.");
    const auto extras=meal.canteenDishes(1,true);
    expect(!extras.empty(),"The stocked canteen did not offer takeaway soup.");
    meal.choosePublicFood(extras.front(),2);
    expect(meal.packedFood(extras.front())==1,"A paid takeaway dish did not go to the locker.");

    bool refused=false, escorted=false;
    for(unsigned seed=1;seed<30 && !(refused && escorted);++seed) {
        auto g=create(seed);
        sustain(g,g.registrationOpens());
        const auto job=0;
        const auto tomorrow=g.dailyPlan(1);
        const auto first=std::ranges::find_if(tomorrow.meals,[](TimeWindow w){return bool(w);});
        expect(first==tomorrow.meals.end() || tomorrow.work[jobIndex(A::Canteen)].end<first->open,
            "Canteen restocking was not scheduled before the first meal.");
        if(!g.workApplicationBarrier(job,ApplyMode::Standard).empty()) continue;
        g.applyForWork(job,ApplyMode::Standard);
        sustain(g,g.minuteSteps()*958);
        if(!g.booked(job,true)) continue;
        const auto jobStart=(1440+tomorrow.work[job].start-480)*g.minuteSteps();
        sustain(g,jobStart);
        if(g.workCall().job!=job) continue;
        expect(g.shift().job==A::Count && seen(g,K::WorkCalled),"Eli entered the workroom before the officer arrived.");
        if(!refused) {
            g.refuseWorkCall();
            expect(g.workCall().job<0 && seen(g,K::WorkDiscipline),"Refusing a pickup did not incur work discipline.");
            sustain(g,std::max(g.registrationOpens(),g.tick()));
            expect(g.formAllowance()==1,"Work refusal did not restrict applications.");
            refused=true;
        } else {
            g.advance(146);
            expect(g.shift().job==A::Bind && g.shiftEscort()>=inmateCount,
                "A mandatory call did not take Eli to the shift automatically.");
            g.advance(130);g.stopActivity();
            expect(seen(g,K::WorkDiscipline),"Leaving the approved shift early had no penalty.");
            g.save(save);restored=Game::load(writing,save);
            expect(restored.digest()==g.digest(),"An escort or early departure did not replay.");
            escorted=true;
        }
    }
    expect(refused && escorted,"No seeded shift exercised both refusal and the automatic escort.");
    std::cout<<"PASS  Dark-room sleep, radio cooldown, multi-course canteen tray, table and takeaway, work pickup and discipline.\n";
}

void queuedActivities(const std::shared_ptr<Writing>& writing,const std::filesystem::path& save) {
    using T=ActivityType;
    using H=HomeAction;
    using P=PublicPlace;
    const auto routine=[](A action){return ActivityOrder{T::Routine,int(action)};};
    const auto make=[&](bool demand=true) {
        Game g(writing,15,4,false,true,true,true,0,true,true,true,true,true,true,demand);
        g.begin();return g;
    };
    auto g=make();
    expect(g.submitActivity(routine(A::Wash),false).empty() && g.current().request.action==A::Wash,
        "The first activity did not start immediately.");
    expect(g.submitActivity(routine(A::Walk),false).empty() &&
        g.submitActivity(routine(A::Hands),false).empty() &&
        g.submitActivity(routine(A::Brush),false).empty(), "Activities could not be queued behind the current action.");
    expect(g.actionQueue().size()==3 && g.current().request.action==A::Wash,
        "A new selection replaced the active action or its queue.");
    const auto middle=g.actionQueue()[1].id;
    expect(g.removeQueuedActivity(middle) && !g.removeQueuedActivity(middle) && g.actionQueue().size()==2,
        "Removing a queue row did not remove just the chosen activity.");
    g.save(save);auto loaded=Game::load(writing,save);
    expect(loaded.digest()==g.digest() && loaded.actionQueue().size()==2 &&
        loaded.actionQueue().back().order.value==int(A::Brush), "Queued actions did not replay in order.");
    g.stopActivity();
    expect(!g.current().request.id && g.actionQueue().size()==2,"Stopping the current action discarded queued choices.");
    g.advance(1);
    expect(g.current().request.action==A::Walk && g.actionQueue().size()==1,"The next queued activity did not start.");
    const auto history=g.input().size();
    for(int step=0;g.current().request.action==A::Walk && step<1500;++step) g.advance(1);
    g.advance(1);
    expect(g.current().request.action==A::Brush && g.input().size()==history &&
        !seen(g,K::Accepted,A::Hands),"FIFO completion skipped, replayed or started the removed action.");
    g.save(save);loaded=Game::load(writing,save);
    expect(loaded.digest()==g.digest(),"The automatic schedule was not deterministic after an action completed.");

    auto waiting=make();
    expect(waiting.submitActivity(routine(A::Brush),true).empty() && !waiting.current().request.id,
        "Planning while paused started the action immediately.");
    expect(waiting.submitActivity(routine(A::Walk),true).empty(),"A second paused action was lost.");
    waiting.developer(DevAction::Supply,int(Supply::Toothpaste),-99);
    waiting.advance(2);
    expect(seen(waiting,K::QueueSkipped) && waiting.current().request.action==A::Walk &&
        waiting.supplyStock(int(Supply::Toothpaste))==0,"A stale queue entry blocked the rest or consumed unavailable stock.");

    auto visits=make(false);
    expect(visits.submitActivity(routine(A::Walk),true).empty(),"A previous prison ruleset could not use the queue.");
    visits.homeAction(H::Transfer,int(P::Infirmary));visits.advance(215);
    expect(visits.publicPlace()==P::Infirmary && visits.actionQueue().size()==1 && !visits.current().request.id,
        "A cell activity ran in the infirmary or was dropped in transit.");
    visits.homeAction(H::Clinic,int(ClinicCare::Exam));visits.advance(20);
    visits.stopActivity();
    expect(visits.visit().stage==Stage::Idle && visits.actionQueue().size()==1 && seen(visits,K::VisitInterrupted),
        "Stopping an examination did not leave the queue intact.");
    visits.homeAction(H::Transfer,int(P::Cell));visits.advance(105);
    expect(visits.current().request.action==A::Walk && visits.actionQueue().empty(),
        "Returning to the cell did not resume its waiting queue.");
    visits.save(save);loaded=Game::load(writing,save);
    expect(!loaded.dailyFormLimits() && loaded.digest()==visits.digest(),
        "Saving a queue with older registration rules changed those rules.");

    auto counter=make();
    const auto hours=counter.dailyPlan(0).meals[0];
    counter.developer(DevAction::Credits,0,25);
    const auto open=Tick(hours.open-480)*counter.minuteSteps();
    counter.advance(std::max<Tick>(0,open));
    counter.homeAction(H::Transfer,int(P::Dining));counter.advance(200);
    expect(counter.publicPlace()==P::Dining,"The queued meal test did not reach the canteen.");
    counter.developer(DevAction::Need,int(N::Food),1800);
    const auto dishes=counter.visibleMenu();
    const ActivityOrder first{T::CounterMeal,64+dishes[0]},second{T::CounterMeal,64+dishes[2]};
    expect(counter.submitActivity(first,false).empty() && counter.diningPlate()==dishes[0],
        "The counter did not serve the selected meal.");
    const auto funds=counter.credits();
    expect(counter.submitActivity(second,false).empty() && counter.credits()==funds,
        "The counter charged for a dish before it reached the front of the queue.");
    counter.stopActivity();
    expect(counter.diningPlate()<0 && seen(counter,K::DiningStopped),"Stopping the current plate did not end the meal.");
    counter.homeAction(H::Transfer,int(P::Cell));counter.advance(200);
    expect(counter.credits()==funds && counter.actionQueue().empty() && seen(counter,K::QueueSkipped),
        "Leaving the dining hall allowed a queued purchase to charge after departure.");
    std::cout<<"PASS  FIFO action queue, individual removal, stop and resume, stale supplies, scene expiry and save replay.\n";
}

void optionalShowerSupplies(const std::shared_ptr<Writing>& writing,const std::filesystem::path& save) {
    using H=HomeAction;
    Game g(writing,15,4,false,true,true,true,0,true,true,true,true,true,true,true);
    g.begin();g.developer(DevAction::Upgrade,int(CellUpgrade::Shower),1);
    const int soap=g.hygieneStock(1);
    g.developer(DevAction::Need,int(N::Washing),500);
    g.homeAction(H::TakeShower,0);g.advance(330);
    const int plain=g.needs()[int(N::Washing)];
    expect(g.hygieneStock(1)==soap && seen(g,K::Completed,A::Shower),"Water-only shower consumed a product or did not complete.");
    g.developer(DevAction::Need,int(N::Washing),500);
    g.homeAction(H::TakeShower,1);g.advance(70);
    g.save(save);
    auto loaded=Game::load(writing,save);
    expect(loaded.digest()==g.digest() && loaded.hygieneStock(1)==soap-1,"Shower supply choice was not retained on reload.");
    g.advance(260);
    expect(g.hygieneStock(1)==soap-1 && g.needs()[int(N::Washing)]>plain,"Soap did not cost a single portion and give stronger cleaning.");
    expect(!g.homeBarrier(H::TakeShower,3).empty(),"A shower could use shampoo Eli did not own.");
    std::cout<<"PASS  Explicit shower supplies, water-only care, single consumption and save during use.\n";
}

void dailyApplications(const std::shared_ptr<Writing>& writing,const std::filesystem::path& save) {
    bool two=false,three=false;
    for(unsigned seed=1;seed<=60 && !(two && three);++seed) {
        Game g(writing,seed,4,false,true,true,true,0,true,true,true,true,true,true,true);
        g.begin();g.advance(g.registrationOpens());
        if(!g.applicationsPosted()) continue;
        const int allowed=g.formAllowance();
        if(allowed==2) two=true;
        if(allowed==3) three=true;
        expect(allowed>=1 && allowed<=3,"A work desk posted an out-of-range application allowance.");
        int eligible=0;
        for(int job=0;job<10;++job) {
            if(g.workCrew(job,true).seats<=0) continue;
            ++eligible;
            if(eligible<=allowed) g.applyForWork(job,ApplyMode::Standard);
            else {
                expect(!g.workApplicationBarrier(job,ApplyMode::Standard).empty(),"Eli could file beyond the work limit.");
                g.applyForWork(job,ApplyMode::Standard);
            }
        }
        expect(g.filedForms()==std::min(eligible,allowed),"The work desk counted new forms incorrectly.");
        const auto closes=g.registrationCloses();
        g.advance(closes-g.tick()-1);
        for(int resident=0;resident<inmateCount;++resident) {
            int filed=0;
            for(int job=0;job<serviceJobs;++job) filed+=g.workCrew(job,true).applicants[resident];
            expect(filed<=allowed,"A resident could file beyond the shared limit.");
        }
        if(two && three) {
            g.save(save);
            auto loaded=Game::load(writing,save);
            expect(loaded.digest()==g.digest() && loaded.dailyFormLimits() && loaded.filedForms()==g.filedForms(),
                "The save did not replay the forms and allowance.");
        }
    }
    expect(two && three,"The sampled prison workload did not produce both two- and three-form days.");
    std::cout<<"PASS  Demand-based work allowances, resident and Eli caps, version 13 application replay.\n";
}

void clinicAndTravel(const std::shared_ptr<Writing>& writing,const std::filesystem::path& save) {
    using H=HomeAction;
    using P=PublicPlace;
    using C=ClinicCare;
    auto make=[&] {Game g(writing,15,4,false,true,true,true,0,true,true,true,true,true,true);g.begin();return g;};
    auto g=make();
    g.developer(DevAction::Credits,0,20);
    const auto credits=g.credits();
    g.homeAction(H::FieldCall,0);
    g.advance(500);
    expect(seen(g,K::FalseEmergency) && g.credits()==credits-2,
        "A false emergency call did not produce the expected fine.");
    expect(g.readLockerNote(g.lockerNotes().back()).find("no urgent reason")!=std::string::npos,
        "A false emergency was not recorded in the stored report.");
    g.homeAction(H::Transfer,int(P::Infirmary));g.advance(35);
    expect(g.travelDestination()==P::Infirmary && g.exitSceneProgress()<1,
        "The trip omitted its corridor travel.");
    g.save(save);
    auto replay=Game::load(writing,save);
    expect(replay.digest()==g.digest(),"Save could not resume an active corridor trip.");
    g.advance(180);
    expect(g.publicPlace()==P::Infirmary && g.clinicBarrier(C::Exam).empty(),
        "The trip did not deliver Eli to the infirmary.");
    expect(!g.clinicBarrier(C::Support).empty() && !g.clinicBarrier(C::Surgery).empty(),
        "The clinic offered treatment before an exam.");
    g.homeAction(H::Clinic,int(C::Exam));
    g.advance(130);g.save(save);
    replay=Game::load(writing,save);
    expect(replay.digest()==g.digest() && replay.visit().clinic==C::Exam,
        "Save could not resume a clinic exam in progress.");
    g.advance(240);
    const auto note=g.readLockerNote(g.lockerNotes().back());
    expect(note.find("Infirmary")!=note.npos && note.find("findings")!=note.npos && note.find('%')==note.npos,
        "The clinic exam did not file a qualitative report.");
    expect(!g.clinicBarrier(C::Injection).empty() && !g.clinicBarrier(C::Surgery).empty(),
        "Healthy Eli was offered an injection or surgery.");
    Verification::setIllness(g,3300);
    g.homeAction(H::Clinic,int(C::Injection));
    g.advance(650);
    expect(g.illness()<2300 && seen(g,K::Treated,A::Medical),"An indicated injection did not reduce illness.");
    Verification::preserveBody(g);Verification::setIllness(g,6700);
    g.developer(DevAction::Health,0,3400);
    expect(g.clinicBarrier(C::Surgery).empty(),"A severe case was incorrectly excluded from surgery.");
    g.homeAction(H::Clinic,int(C::Surgery));
    const auto before=g.tick();
    g.homeAction(H::Transfer,int(P::Cell));
    expect(g.publicPlace()==P::Infirmary && g.visit().clinic==C::Surgery && g.tick()==before,
        "The exit interrupted an in-progress surgery.");
    g.advance(1050);
    expect(g.illness()<6700 && g.health()>3400,"Surgical care did not stabilize Eli.");
    g.homeAction(H::Transfer,int(P::Cell));g.advance(120);
    expect(g.publicPlace()==P::Cell,"Eli could not leave after being discharged.");
    auto urgent=make();
    urgent.developer(DevAction::Health,0,5200);urgent.homeAction(H::FieldCall,0);urgent.advance(510);
    expect(seen(urgent,K::Treated,A::Medical) && !seen(urgent,K::FalseEmergency),
        "The duty desk penalized a genuine emergency.");
    std::cout<<"PASS  Corridor travel and replay, stored infirmary assessments, injection and surgery, fair emergency response.\n";
}

void prisonServices(const std::shared_ptr<Writing>& writing,const std::filesystem::path& save) {
    using H=HomeAction;
    using D=DevAction;
    const auto create=[&](unsigned seed){return Game(writing,seed,17,false,true,true,true,0,true,true,true,true,true,true);};
    const auto startTick=[](const Game& g,Tick day,int minute){return (day*1440+minute-480)*g.minuteSteps();};
    const auto tendUntil=[](Game& g,Tick until) {
        while(g.tick()<until && g.phase()==Phase::Playing) {
            for(auto need:{N::Food,N::Hydration,N::Sleep,N::Warmth,N::Stamina}) g.developer(D::Need,int(need),8350);
            g.developer(D::Mood,0,7200);g.developer(D::Distress,0,450);g.developer(D::Health,0,10000);
            g.advance(std::min(until-g.tick(),g.minuteSteps()*130));
        }
    };
    auto g=create(12);g.begin();
    expect(g.operations() && g.dailyPlan(0).meals[0].close-g.dailyPlan(0).meals[0].open>=65,"New meal periods were too short.");
    expect(g.wornGarment(0)==0 && g.wornGarment(1)==6 && g.wornGarment(2)==12,"Admission did not include a complete issue outfit.");
    g.homeAction(H::Wear,1);g.advance(g.current().duration+420);
    expect(g.wornGarment(0)==1 && g.garment(0).soil>0,"The clothes animation did not commit the wardrobe change.");
    g.homeAction(H::Laundry,0);
    expect(g.garment(0).state==GarmentState::Queued,"A removed shirt did not enter the laundry bucket.");
    g.developer(D::Item,10,2);g.request(A::Fruit);g.advance(g.current().duration+420);
    expect(g.wasteCount(0)>0,"An eaten apple did not leave waste.");
    g.homeAction(H::BinWaste);
    expect(g.wasteCount(0)==0 && g.wasteCount(1)>0,"Waste did not move from surfaces into the bin.");
    g.save(save);auto replay=Game::load(writing,save);
    expect(replay.digest()==g.digest(),"Version 12 did not preserve the wardrobe and collected waste.");
    const auto posted=g.registrationOpens();
    tendUntil(g,posted);
    const auto plan=g.dailyPlan(1);
    expect(g.registrationCloses()>g.tick() && plan.work[1].start>=0 && plan.work[16].start>=0,"The rota missed queued laundry or waste.");
    if(plan.shop) expect(plan.work[7].start<=plan.shop.open || plan.shop.close>plan.work[7].start,"Shop work was scheduled outside a useful window.");
    else expect(plan.work[7].start<0,"The prison requested a restock when the shop was closed.");
    const auto prep=plan.work[4];
    const auto first=std::find_if(plan.meals.begin(),plan.meals.end(),[](TimeWindow window){return bool(window);});
    if(first!=plan.meals.end()) expect(prep.start>=0 && prep.end<=first->open,"The kitchen was scheduled after the first serving.");
    g.applyForWork(1,ApplyMode::Standard);
    g.applyForWork(16,ApplyMode::Standard);
    expect(g.workCrew(1,true).eliApplied && !g.booked(1) && !g.applicationsDecided(),
        "The duty desk exposed a result before applications were processed.");
    tendUntil(g,startTick(g,0,1436));
    expect(g.applicationsDecided(),"The duty desk did not process the pool before midnight.");
    const bool eliLaundry=g.booked(1);
    const auto range=std::max(plan.work[1].end,plan.work[16].end);
    tendUntil(g,startTick(g,1,range+12));
    expect(g.garment(0).state==GarmentState::InLocker && g.garment(0).soil==0 && seen(g,K::LaundryBack),
        "Clean clothing failed to return after the crew completed laundry.");
    expect(g.wasteCount(1)==0 && g.binInCell() && seen(g,K::RubbishBack),"Waste collection did not empty and return the bin.");
    expect(!eliLaundry || seen(g,K::JobPractice) || seen(g,K::ShiftMissed),"An approved shift never had an outcome.");

    for(int week=1;week<=12;++week) {
        int wash=0;
        for(int day=week*7;day<(week+1)*7;++day) wash+=bool(g.dailyPlan(day).shower);
        expect(wash>=2 && wash<=3,"The shower rota should open two or three times per week.");
    }
    auto bathing=create(15);bathing.begin();
    int washDay=1;
    while(washDay<8 && !bathing.dailyPlan(washDay).shower) ++washDay;
    auto hours=bathing.dailyPlan(washDay).shower;
    expect(bool(hours),"No scheduled shower was found.");
    tendUntil(bathing,startTick(bathing,washDay,hours.open));
    expect(bathing.phase()==Phase::Playing && bathing.facilityOpen(PublicPlace::Showers),"The scheduled shower room stayed closed.");
    bathing.visitPublic(PublicPlace::Showers);
    const int soap=bathing.hygieneStock(1);
    bathing.homeAction(H::TakeShower,1);
    bathing.advance(bathing.current().duration+10);
    expect(bathing.hygieneStock(1)==soap-1 && seen(bathing,K::Completed,A::Shower),
        "One shower should use one requested product and complete normally.");
    tendUntil(bathing,startTick(bathing,washDay,hours.close));
    expect(bathing.publicPlace()==PublicPlace::Cell && bathing.exitSceneProgress()<1.f,"Closing the shower block skipped the trip back.");

    auto accident=create(41);accident.begin();
    Verification::reserves(accident,10000,300);
    accident.advance(13*accident.minuteSteps());
    expect(accident.wetFloor() && seen(accident,K::BladderAccident),"Holding a full bladder did not leave a cleanable spill in the cell.");
    accident.homeAction(H::CleanSpill);
    accident.advance(accident.current().duration+420);
    expect(!accident.wetFloor() && seen(accident,K::FloorCleaned),"Cleaning did not remove the spill.");
    accident.request(A::Medical);accident.advance(940);
    expect(accident.hasMedicalReport() && accident.medicalReport().find('%')==std::string::npos,
        "A new medical report exposed numerical health readings.");
    const auto notes=accident.lockerNotes();
    expect(!notes.empty() && !accident.readLockerNote(notes.front()).empty(),"A doctor visit was not stored in the locker.");
    accident.homeAction(H::DiscardNote,notes.front());
    expect(accident.lockerNotes().empty() && !accident.canReadMedicalReport(),"A discarded note remained in the locker.");

    bool trained=false;
    for(unsigned seed=1;seed<15 && !trained;++seed) {
        auto cook=create(seed);cook.begin();cook.developer(D::Credits,0,12);
        tendUntil(cook,cook.registrationOpens());
        const auto job=cook.dailyPlan(1).work[4];
        if(job.start<0) continue;
        cook.applyForWork(4,ApplyMode::Payment);
        expect(!cook.booked(4),"An offer returned a premature decision.");
        tendUntil(cook,startTick(cook,0,1436));
        if(!cook.booked(4)) continue;
        tendUntil(cook,startTick(cook,1,job.start-45));cook.request(A::Toilet);cook.advance(cook.current().duration+80);
        tendUntil(cook,startTick(cook,1,job.start)+shiftTravelSteps+2);
        if(!cook.atWork() || cook.shift().stage!=ShiftStage::Working) continue;
        for(int n=0;n<3;++n) {
            const auto& s=cook.shift();
            cook.workChoice((s.target%3+3-(s.pattern>>18)%3)%3);
        }
        expect(cook.shift().round==3,"The kitchen did not accept correctly sorted trays.");
        tendUntil(cook,startTick(cook,1,job.end+3));
        trained=seen(cook,K::JobPractice,A::Kitchen) && seen(cook,K::ServicePerk,A::Kitchen) &&
            std::any_of(cook.events().begin(),cook.events().end(),[](auto e){return e.kind==K::ServicePerk && e.action==A::Kitchen && e.detail>0;});
        cook.save(save);
        expect(Game::load(writing,save).digest()==cook.digest(),"A work application, kitchen batch or training outcome failed to replay.");
    }
    expect(trained,"An approved kitchen assignment did not produce a completed skill outcome and packed soup.");
    std::cout<<"PASS  Chronological service quotas, work applications, complete outfits, laundry, bin collection, showers, accidents, qualitative notes and version 12 replay.\n";
}

void tougherSurvival(const std::shared_ptr<Writing>& writing) {
    Game g(writing,46,15,false,true,true,true,0,true,true,true);
    Game old(writing,46,15,false,true,true,true,0,true,true);
    g.begin();old.begin();
    for(auto p:{&g,&old}) for(auto n:{N::Food,N::Hydration,N::Sleep,N::Warmth}) Verification::setNeed(*p,n,0);
    g.advance(g.minuteSteps()*20);old.advance(old.minuteSteps()*20);
    expect(g.health()<old.health()-500,"Multiple severe needs did not increase health loss substantially.");
    g.advance(2400*g.minuteSteps());
    expect(g.phase()==Phase::Dead && g.report().find("DOCTOR'S DEATH REPORT")!=std::string::npos &&
        g.report().find("water deficit")!=std::string::npos && g.report().find("overlapped")!=std::string::npos,
        "The doctor's report omitted the main recorded contributing needs.");

    Game help(writing,2,15,false,true,true,true,0,true,true,true);
    help.begin();Verification::mentalCrisis(help,18);
    help.advance(2*help.minuteSteps());
    expect(seen(help,K::Crisis) && help.crisisWarning(),"A sustained crisis failed to give an early warning.");
    help.request(A::Medical);help.advance(405);
    expect(seen(help,K::CrisisEased) && !help.crisisWarning(),"Medical presence did not ease the immediate crisis.");
    bool outcome=false;
    for(unsigned seed=1;seed<30;++seed) {
        Game dying(writing,seed,15,false,true,true,true,0,true,true,true);
        dying.begin();Verification::mentalCrisis(dying,75);
        dying.advance(160*dying.minuteSteps());
        if(dying.phase()==Phase::Dead && dying.finalState().death==Death::MentalCrisis) {
            expect(dying.report().find("psychological")!=std::string::npos || dying.report().find("suicide")!=std::string::npos,
                "The death report omitted the mental-health cause.");
            outcome=true;break;
        }
    }
    expect(outcome,"The sustained extreme-risk outcome could not be reached.");
    std::cout<<"PASS  Stronger stacked neglect, doctor evidence, calibrated offscreen crisis, and medical support.\n";
}

void newRoutines(const std::shared_ptr<Writing>& writing,const std::filesystem::path& save) {
    const std::array items{A::Photo,A::Draw,A::Puzzle,A::Study,A::Music,A::Mend,A::Comb,A::Count,A::Tea,A::SkinCare,A::Fruit,A::Oats};
    unsigned tested=0;
    for(int i=0;i<int(A::Archive);++i) {
        const A a=A(i);
        const auto& entry=routine(a);
        if(entry.site==Site::None) continue;
        ++tested;
        Game game(writing,17,4,false,true,true,true,4);
        for(int p=0;p<int(items.size());++p) if(items[p]==a) game.setProperty(1u<<p);
        game.begin();
        if(a==A::WarmHands) game.switchRoom(6);
        game.request(a);
        if(game.current().request.action!=a) throw std::runtime_error(std::string("Routine could not start: ")+info(a).label);
        const auto& path=game.current().route;
        expect(!path.empty(),"Routine had no path.");
        Vec from=residentHome;
        for(Vec next:path) {
            if(!clearWalk(from,next,true)) throw std::runtime_error(std::string("Invalid routine route for ")+info(a).label);
            from=next;
        }
        auto duration=game.current().duration;
        for(int n=0;n<1000 && game.visual().routine.blend<.5f;++n) game.step();
        if(game.visual().routine.motion!=entry.motion || game.visual().routine.object!=entry.object)
            throw std::runtime_error(std::string("Routine had the wrong pose or object: ")+info(a).label);
        if(a!=A::Walk) expect(length(game.visual().resident-location(entry.site).feet)<.018f,"Routine started away from its station.");
        if(a==A::Read || a==A::Sleep || a==A::Exercise) {
            game.save(save);auto replay=Game::load(writing,save);
            expect(replay.digest()==game.digest() && replay.visual().routine.object==game.visual().routine.object,
                "Routine replay lost the object or phase.");
        }
        game.advance(duration+320);
        if(!seen(game,K::RoutineDone,a)) throw std::runtime_error(std::string("Routine did not log completion: ")+info(a).label);
    }
    expect(tested==71,"The activity choreography catalogue is incomplete.");
    std::set<int> tools;
    for(auto job:jobs) {
        auto pose=workPose(job,2.f,2,.5f);
        expect(pose.motion==Motion::Shift && pose.rightContact>.85f && length(pose.prop-pose.right)<.56f,"Work object lost hand contact.");
        tools.insert(int(pose.object));
    }
    expect(tools.size()==jobs.size(),"Two workshops used the same work prop.");
    std::cout<<"PASS  "<<tested<<" bespoke routes and activity motions, three mid-routine replays, and ten workshop prop tracks.\n";
}
void escapeScenarios(const std::shared_ptr<Writing>& writing,const std::filesystem::path& save) {
    bool officer=false, fatal=false, extension=false, won=false;
    for(int route=0;route<3;++route) {
        int wins=0;
        for(unsigned seed=1;seed<=512;++seed) {
            Game g(writing,seed,3,false,true,true);g.begin();g.attemptEscape(route);
            expect(g.escapeRoute()==route,"Escape did not start.");
            g.advance(60);
            if(seed==1) {
                g.save(save);auto resumed=Game::load(writing,save);
                expect(resumed.digest()==g.digest() && resumed.escapeDecision()<0,"Mid-escape decision lost on load.");
            }
            g.decideEscape(seed%2); g.advance(180);
            if(g.phase()==Phase::Escaped) {
                ++wins;
                if(!won) {
                    won=true;auto digest=g.digest();g.advance(100);
                    expect(g.digest()==digest && !seen(g,K::Released) && g.report().find("Eli escaped custody")!=std::string::npos,"Escape victory was not frozen and reported.");
                    g.save(save);expect(Game::load(writing,save).digest()==digest,"Escaped ending could not resume.");
                }
            } else if(g.phase()==Phase::Dead) {
                fatal=true;expect(seen(g,K::PoliceForce) && seen(g,K::EscapeDeath),"Escape death lacked its cause.");
            } else {
                expect(g.days()>3 && g.days()<=13 && seen(g,K::Extension) && !g.escapeBarrier().empty(),"Failed escape lost extension or cooldown.");
                if(!extension) {
                    extension=true;g.save(save);expect(Game::load(writing,save).digest()==g.digest(),"Extension reapplied on load.");
                }
            }
            if(seen(g,K::OfficerDied)) {officer=true;expect(route==2 && seed%2==1,"Officer died outside a voluntary violent clash.");}
        }
        expect(wins>0 && wins<65,"Escape odds are unreachable or too generous.");
        std::cout<<"PASS  "<<escapeNames[route]<<": "<<wins<<" victories in 512 seeded attempts.\n";
    }
    expect(officer && fatal && extension && won,"A requested escape consequence was unreachable.");
    Game back(writing,11,1,false,true,true);back.begin();back.attemptEscape(2);back.decideEscape(2);
    expect(back.phase()==Phase::Playing && back.days()==1 && seen(back,K::Withdrew),"Surrender did not end the bid.");
}

void deathSentences(const std::shared_ptr<Writing>& writing,const std::filesystem::path& save) {
    Game sentenced(writing,12,1,false,true,true);sentenced.setDeathSentence(true);sentenced.begin();
    const auto deadline=sentenced.sentenceSteps();
    expect(seen(sentenced,K::ExecutionScheduled) && sentenced.report().find("Day 2  08:00")!=std::string::npos,"Execution date was not recorded on admission.");
    sentenced.advance(deadline-1);
    expect(sentenced.phase()==Phase::Playing && count(sentenced,K::DeadlineNotice)==2,"Capital deadline or its warnings fired at the wrong time.");
    sentenced.save(save);
    Game resumed=Game::load(writing,save);expect(resumed.deathSentence() && resumed.digest()==sentenced.digest(),"Sentence type did not survive a pre-deadline save.");
    resumed.step();sentenced.step();
    expect(resumed.phase()==Phase::Executed && resumed.health()==0 && resumed.digest()==sentenced.digest() &&
        count(resumed,K::Executed)==1 && !seen(resumed,K::Released) && resumed.report().find("EXECUTION REPORT")!=std::string::npos,"A resident in custody at the deadline was released or lost the execution report.");
    resumed.save(save);auto ended=Game::load(writing,save);ended.advance(999);
    expect(ended.digest()==resumed.digest(),"Execution duplicated or unfroze on load.");
    Game early(writing,14,1,false,true,true);early.setDeathSentence(true);early.begin();
    early.attemptEscape(2);early.decideEscape(1);early.advance(deadline);
    expect(early.phase()==Phase::Escaped && !seen(early,K::Executed) && !seen(early,K::Released),"A prisoner escaping before execution did not win.");
    Game failed(writing,12,2,false,true,true);failed.setDeathSentence(true);failed.begin();failed.attemptEscape(0);failed.decideEscape(0);failed.advance(240);
    expect(failed.phase()==Phase::Playing && failed.days()==2 && seen(failed,K::EscapeReturned) && !seen(failed,K::Extension),"A failed bid moved the execution deadline.");
    bool boundaryWin=false;
    for(unsigned seed=1;seed<500 && !boundaryWin;++seed) {
        Game before(writing,seed,1,false,true,true);before.setDeathSentence(true);before.begin();before.attemptEscape(0);before.decideEscape(0);
        auto same=before;
        Verification::positionEscapeResolution(before,deadline-1);
        Verification::positionEscapeResolution(same,deadline);
        before.step();same.step();
        boundaryWin=before.phase()==Phase::Escaped;
        expect(same.phase()==Phase::Executed && !seen(same,K::Escaped),"An escape completing on the execution tick wrongly won.");
    }
    expect(boundaryWin,"An escape could not succeed one tick before execution.");
    {std::ofstream old(save);old<<"WINDOW-DIARY 2\n0 0\n12 1 0 1 0\n";}
    auto prior=Game::load(writing,save);
    expect(!prior.deathSentence() && !prior.classic() && prior.phase()==Phase::Playing,"Version 2 save became a capital sentence.");
    std::cout<<"PASS  Death sentence admission, announcements, fixed deadline, failed bid, successful early escape, one-tick boundary, pre-deadline and terminal save/load.\n";
}

}

int main(int argc,char** argv) try {
    if(argc<3) {
        std::cout<<"Usage: diary_headless --test DIALOGUE | --replay DIALOGUE SAVE\n";
        return 2;
    }
    auto writing=std::make_shared<Writing>(argv[2]);
    if(std::string_view(argv[1])=="--replay" && argc==4) {
        auto game=Game::load(writing,argv[3]);
        std::cout<<game.report()<<"\nChronological log\n";
        for(const auto& e:game.events()) std::cout<<timestamp(e.tick,game.minuteSteps())<<"  "<<game.eventText(e)<<'\n';
        std::cout<<"Replay digest: "<<game.digest()<<'\n';
        return 0;
    }
    if(std::string_view(argv[1])!="--test") throw std::runtime_error("Unknown command.");
    const auto saves=std::filesystem::temp_directory_path()/
        ("window-diary-test-"+std::to_string(std::random_device{}())+".wd");
    struct Cleanup { std::filesystem::path path; ~Cleanup() {
        std::error_code ec; std::filesystem::remove(path,ec);
        std::filesystem::remove(path.concat(".tmp"),ec);
    }} cleanup{saves};
    std::cout<<"PASS  Validated "<<writing->lines().size()<<" distinct authored lines and report fragments.\n";
    physics(); replay(writing,saves); allActions(writing); survival(writing,saves); medicine(writing); narrative(writing);
    modern(writing,saves); dailyVariety(writing,saves); workEmergencies(writing,saves); stagedCare(writing,saves); progressionAndEnvironment(writing,saves); renovations(writing,saves); medicalReports(writing,saves); balancedWorkAndCare(writing,saves); expandedEconomy(writing,saves); communalPrison(writing,saves); communityPrison(writing,saves); prisonServices(writing,saves); clinicAndTravel(writing,saves); dailyApplications(writing,saves); optionalShowerSupplies(writing,saves); queuedActivities(writing,saves); refinedServices(writing,saves); morningRegistration(writing,saves); tougherSurvival(writing); newRoutines(writing,saves); escapeScenarios(writing,saves); deathSentences(writing,saves);
    return 0;
} catch(const std::exception& e) {
    std::cerr<<"FAIL  "<<e.what()<<'\n';
    return 1;
}
