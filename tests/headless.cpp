#include "sim.hpp"
#include "score.hpp"
#include "foley.hpp"
#include <cmath>
#include <algorithm>
#include <fstream>
#include <iostream>
#include <random>
#include <queue>
#include <set>
#include <stdexcept>

namespace wd {
struct Verification {
    static void holdInBooth(Game& g,Tick minutes) {g.isolationUntil_=g.tick_+minutes*g.minuteSteps();}
    static void mapAt(Game& g,int room) {g.mapSetPosition(room);g.atlas_.safeUntil=g.tick_+100;}
    static int mapFindAt(Game& g) {
        auto& map=g.atlas_;
        map.finds.push_back({map.position,map.floor,0,int(g.calendarDay()),false});
        return int(map.finds.size())-1;
    }
    static void mapDeath(Game& g) {g.finish(Phase::Dead);}
    static void mapTripAlarm(Game& g) {
        auto& map=g.atlas_;
        map.traps.push_back({map.position,map.floor,MapTrap::AlarmPlate,0});
        map.safeUntil=0;
    }
    static void mapRecoveryCrew(Game& g,int id,int room) {
        for(int officer=inmateCount;officer<actorCount;++officer) g.developer(DevAction::Release,officer,0);
        auto& map=g.atlas_;const auto& where=map.rooms[room];
        const auto generation=g.communityState_.contacts[id].generation;
        map.operation=2;map.deployed.set(id);map.monitored.set(id);
        g.encounters_.crew[id]=generation+1;
        auto& assignment=g.plan_.members[id];
        assignment.role=int(Duty::Recover);assignment.state=Inside;assignment.kit[4]=1;
        auto& walker=map.actors[id];
        walker={};walker.generation=generation;walker.floor=where.floor;walker.node=where.node;
        walker.position=walker.previous=where.door;walker.outside=true;
    }
    static void boardResident(Game& g,int id) {
        g.encounters_.crew[id]=g.communityState_.contacts[id].generation+1;
        g.communityState_.contacts[id].regard=100;
    }
    static void boardSurvey(Game& g,int id) {
        const auto& room=g.atlas_.rooms[id];
        g.surveyPrisonFloor(room.floor,room.door,4000);
    }
    static void boardStore(Game& g,int item) {g.stowItem(StorageSite::Team,{item,1});}
    static void boardSkipSweep(Game& g) {g.nextEscape_=0;}
    static void boardAvailableTomorrow(Game& g) {g.atlas_.board.eliSneakDay=-1;}
    static void boardRemovePatrol(Game& g) {
        for(int i=inmateCount;i<actorCount;++i) g.developer(DevAction::Release,i,0);
    }
    static void mapBuilding(Game& g,bool worked=true) {g.mapConstruction(worked,true);}
    static int treasury(const Game& g) {return g.prison_.wallet;}
    static void stockTakeaway(Game& g,int meal) {
        g.prison_.place=PublicPlace::Dining;g.prison_.plan.meals[0]={480,900};
        g.prison_.mealService=0;g.prison_.mealMenu[0]=meal;g.prison_.foodStock[meal]=20;
        g.service_.tray.finished=true;
    }
    static void fillCarry(Game& g,int id,int count) {
        for(int i=0;i<count;++i) g.storage_.carry.push_back({id});
    }
    static void putInLocker(Game& g,int id,int count) {
        for(int i=0;i<count;++i) g.stowItem(StorageSite::Cell,{id});
    }
    static void completeInstallation(Game& g) {
        g.storage_.activeAssignment=installationJob;
        g.settleServiceWork(Action::Repair,true);
        g.storage_.activeAssignment=-1;
    }
    static void emptyShift(Game& g,int job) {
        g.service_.today.plan.work[job]={480,490};
        g.service_.today.crews[job].seats=1;
        g.coverShift(job,490);
    }
    static NoticeDay postNextDesk(Game& g) {
        g.postWorkDesk(g.calendarDay()+2);
        return g.service_.next.plan;
    }
    static void stageApplicants(Game& g,int job,bool qualified) {
        auto& desk=g.service_.next;
        desk={};desk.plan.work[job]={500,600};
        desk.crews[job].seats=1;desk.crews[job].eliApplied=true;
        if(qualified) g.service_.training[inmateCount][int(g.workFamily(job))]={1500,1800};
        g.decideApplications();
    }
    static void galleryTrainingEquipment(Game& g) {g.encounters_.cellEquipment=3;}
    static void galleryFood(Game& g,Goods good,int count) {
        for(int i=0;i<count;++i) g.changePersonalGood(good,1);
    }
    static void galleryTake(Game& g,int actor=eliSlot) {g.mapDiscovery(g.encounters_.cell,actor);}
    static void putGalleryFinds(Game& g,int actor,int item,int count) {
        auto& motion=g.field_.clock.motion;
        (actor==eliSlot ? motion.eli : motion.crew[actor]).pack.finds[item]=count;
        g.totalGalleryFinds(false);
    }
    static void shapeGalleryTrack(Game& g) {
        auto& p=g.plan_;
        for(int x=1;x<p.width-1;++x) for(int y=1;y<=2;++y) p.tiles[y*p.width+x]='.';
        for(auto& officer:g.encounters_.guards) officer.actor=-1;
    }
    static void addGalleryLeader(Game& g,int id) {
        auto& p=g.plan_;
        p.leader=id;
        p.members[id].cell=g.encounters_.cell;
        g.spawnGalleryBodies();
    }
    static void galleryClosing(Game& g,int close) {g.prison_.plan.common={480,close};}
    static void galleryPass(Game& g,int k) {
        (k==0 ? g.prison_.plan.common : g.prison_.plan.shop)={480,1000};
        g.prison_.lockdown=false;
    }
    static void galleryTile(Game& g,char tile) {g.plan_.tiles[g.encounters_.cell]=tile;}
    static void stagePatrol(Game& g) {
        auto& e=g.encounters_;e.guards[0].cell=e.cell;e.guards[0].waiting=0;
    }
    static void shortEncounter(Game& g,bool win) {
        if(win) g.encounters_.rivalHP=1;else g.health_=800;
    }
    static void finishPassage(Game& g,int day,bool worked) {
        auto paper=g.dailyPlan(day);
        g.tick_=(day*1440+780-480)*g.minuteSteps();
        g.service_.today.day=day;g.service_.today.plan=paper;
        g.service_.today.crews[8].officer=inmateCount;
        if(worked) g.settleServiceWork(Action::Repair,true);
        else g.coverShift(8,paper.work[8].end);
    }
    static std::string readCrewSketch(Game& g,int district) {
        int id=inmateCount;
        g.communityState_.contacts[id].regard=35;
        return g.shareSketch(id,district,false);
    }
    static void prepareBidNeeds(Game& g,int actor,int hunger,bool stocked) {
        auto& p=g.prison_.people[actor];
        p.hunger=hunger;p.thirst=8000;p.mood=8000;p.health=10000;p.earnings=20;
        g.service_.residentHygiene[actor]=8000;
        auto& stock=g.communityState_.contacts[actor].possessions;
        stock.fill(0);
        if(stocked) stock[int(Goods::Bread)]=3;
    }
    static bool draftBid(Game& g,int actor) {return g.draftBid(actor);}
    static void prepareTrade(Game& g,int actor,int soil) {
        auto& c=g.communityState_.contacts[actor];
        c.personality=2;c.regard=0;c.possessions[int(Goods::Apple)]=1;
        g.prison_.people[actor].hunger=1500;
        g.prison_.people[actor].earnings=50;
        g.service_.wardrobe[5]={GarmentState::InLocker,soil};
        g.field_.gifts[actor].clothes[5]={};
        g.field_.gifts[actor].objects[0]=1;g.field_.gifts[actor].condition.pieces[0]={2};
    }
    static void bundleStock(Game& g,int actor) {
        auto& c=g.communityState_.contacts[actor];c.personality=2;c.regard=0;c.possessions[int(Goods::Paper)]=3;
        auto& gift=g.field_.gifts[actor];gift.clothes[4]={GarmentState::InLocker,220};gift.clothes[5]={};
        g.service_.wardrobe[5]={GarmentState::InLocker,410};g.service_.wardrobe[4]={};
        g.field_.collectibles[0]=2;g.field_.carriedCondition.pieces[0]={0,1};
        gift.objects[0]=2;gift.condition.pieces[0]={2,2};g.prison_.people[actor].earnings=30;
        g.credits_=100;
    }
    static void prepareTradeSameStyle(Game& g) {g.service_.wardrobe[5]={GarmentState::InLocker,3400};}
    static int regard(const Game& g,int actor){return g.communityState_.contacts[actor].regard;}
    static void personality(Game& g,int actor,int temperament){
        auto& c=g.communityState_.contacts[actor];c.personality=temperament;c.regard=1;c.courage=92;
    }
    static void supplyBid(Game& g) {
        const auto& s=g.socialLife_;const int id=s.requested;
        if(id<g.exchangeClothes && !g.personalStock(Goods(id))) g.changePersonalGood(Goods(id),1);
        if(id>=g.exchangeClothes && id<g.exchangeFinds) {
            int n=id-g.exchangeClothes;
            g.service_.wardrobe[n]={GarmentState::InLocker,300};g.service_.pendingGarment=-1;
        }
        if(id>=g.exchangeFinds) g.field_.collectibles[id-g.exchangeFinds]=1;
        for(int n=0;n<g.exchangeEmpty;++n) if(s.bid.want[n]) {
            if(n<g.exchangeClothes && g.personalStock(Goods(n))>=g.personalLimit(Goods(n))) g.changePersonalGood(Goods(n),-1);
            if(n>=g.exchangeClothes && n<g.exchangeFinds) g.service_.wardrobe[n-g.exchangeClothes]={};
        }
    }
    static int roomCheck(const Game& g,int actor) {return g.inspectionMinute(actor);}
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
void wingEncounters(const std::shared_ptr<Writing>& writing,const std::filesystem::path& save) {
    const auto make=[&](unsigned seed) {
        Game g(writing,seed,7,false,true,true,true,0,true,true,true,true,true,true,true);
        g.begin();g.encounter(encounterCode(EncounterAction::Enable));return g;
    };
    const auto roundTrip=[&](const Game& g) {
        g.save(save);expect(Game::inspectSave(save).phase==int(g.phase()),"Slot browser rejected an encounter save.");
        expect(Game::load(writing,save).digest()==g.digest(),"An encounter save did not reproduce its state.");
    };
    for(int route=0;route<3;++route) {
        auto g=make(7);
        g.attemptEscape(route);g.encounter(encounterCode(EncounterAction::StartMaze));
        constexpr std::array<int,4> steps{-mazeWidth,1,mazeWidth,-1};
        const int start=g.encounters().cell;
        for(int d=0;d<4;++d) if(g.mazeTile(start+steps[d])=='#') {
            g.encounter(encounterCode(EncounterAction::Move,d));expect(g.encounters().turn==0,"Moved through an arcade wall.");
        }
        g.advance(36);expect(g.encounters().turn==1,"The patrol did not move on its own.");
        roundTrip(g);
        for(char goal:std::string("123X")) {
            int pathEnd=-1;const int from=g.encounters().cell;
            std::array<int,mazeWidth*mazeHeight> via;via.fill(-1);
            std::queue<int> queue;queue.push(from);via[from]=4;
            while(!queue.empty()) {
                int cell=queue.front();queue.pop();
                if(g.mazeTile(cell)==goal) {pathEnd=cell;break;}
                for(int i=0;i<4;++i) {
                    int next=cell+steps[i];if(g.mazeTile(next)=='#' || via[next]>=0) continue;
                    via[next]=i;queue.push(next);
                }
            }
            expect(pathEnd>=0,"A route has an unreachable seal or exit.");
            std::vector<int> moves;
            for(int to=pathEnd;to!=from;to-=steps[via[to]]) moves.push_back(via[to]);
            for(auto d=moves.rbegin();d!=moves.rend();++d) {
                g.encounter(encounterCode(EncounterAction::Move,*d));
                if(g.encounters().duel>=0) {
                    roundTrip(g);
                    while(g.encounters().duel>=0 && g.phase()==Phase::Playing) {
                        g.developer(DevAction::Health,0,10000);
                        g.encounter(encounterCode(EncounterAction::Round,0));
                    }
                }
            }
        }
        expect(g.phase()==Phase::Escaped,"The three seals and exit did not end the sentence.");
        roundTrip(g);
    }
    auto gym=make(15);
    gym.developer(DevAction::Upgrade,int(CellUpgrade::Training),1);
    gym.encounter(encounterCode(EncounterAction::Train,0));expect(gym.encounters().trainingEnd>gym.tick(),"Cell training failed.");
    gym.advance(6);roundTrip(gym);
    gym.encounter(encounterCode(EncounterAction::StopTraining));expect(gym.encounters().strength==0,"An unfinished set awarded strength.");
    gym.encounter(encounterCode(EncounterAction::Train));gym.advance(gym.encounters().trainingEnd-gym.tick());
    expect(gym.encounters().strength==1,"Completing training did not build strength.");
    bool testedGym=false,testedTrade=false,testedCrew=false;
    for(unsigned seed=1;seed<100 && !(testedGym && testedTrade && testedCrew);++seed) {
        auto g=make(seed);auto opening=g.dailyPlan(0).common;
        if(!opening || opening.open<480) continue;
        g.advance((opening.open-480)*g.minuteSteps());
        g.homeAction(HomeAction::Transfer,int(PublicPlace::Gym));g.advance(160);
        if(g.publicPlace()!=PublicPlace::Gym) continue;
        expect(g.facilityOpen(PublicPlace::Common),"The gym opened outside recreation hours.");
        g.encounter(encounterCode(EncounterAction::Train,2));expect(g.encounters().trainingEnd>g.tick(),"Gym station rejected a set.");
        g.advance(g.encounters().trainingEnd-g.tick());testedGym=g.encounters().strength>=3;
        for(auto id:g.scenePeople()) {
            if(!Game::isWarden(id)) {
                g.developer(DevAction::Trust,id,90);
                g.encounter(encounterCode(EncounterAction::Invite,id));
                testedCrew|=g.crewCount()>0;
            }
            for(int i=0;i<int(arenaGear.size());++i) if(g.gearAvailable(id,i)>0) {
                int before=g.gearAvailable(id,i);g.developer(DevAction::Credits,0,100);
                g.encounter(encounterCode(EncounterAction::BuyGear,id*64+i));
                expect(g.encounters().gear[i]>0 && g.gearAvailable(id,i)==before-1,"Gear exchange failed to transfer stock.");
                testedTrade=true;break;
            }
        }
        roundTrip(g);
    }
    expect(testedGym && testedTrade && testedCrew,"Gym, gear or crew fixture was unreachable.");
    std::cout<<"PASS  Arcade patrols, all route exits, encounters, equipment, crew, gym queues and save restoration.\n";
}
void plannedOperations(const std::shared_ptr<Writing>& writing,const std::filesystem::path& save) {
    auto make=[&](unsigned seed) {
        Game g(writing,seed,7,false,true,true,true,0,true,true,true,true,true,true,true);
        g.begin();g.encounter(encounterCode(EncounterAction::Enable));g.planAction(planCode(PlanAction::Enable));return g;
    };
    std::set<std::vector<char>> maps;
    std::set<int> sizes;
    for(unsigned seed=1;seed<=12;++seed) {
        auto g=make(seed);
        const int kind=(seed-1)%3;
        g.planAction(planCode(PlanAction::Target,eliSlot,kind));
        if(kind==2) {
            g.attemptEscape(0);expect(g.escapeRoute()<0,"The vault accepted an empty entry kit.");
            bool loud=seed%2;
            g.planAction(planCode(PlanAction::Entry,eliSlot,loud));
            int item=loud ? 5 : 4;
            g.developer(DevAction::Token,loud ? 7 : 8,1);
            g.planAction(planCode(PlanAction::Deposit,eliSlot,item));
            g.planAction(planCode(PlanAction::Assign,eliSlot,item));
            expect(g.plan().members[eliSlot].kit[item]==1 && g.carriedKit(item)==0 && !g.plan().shared[item],"Issuing entry kit did not move one real item.");
        }
        g.attemptEscape(0);g.encounter(encounterCode(EncounterAction::StartMaze));
        auto& p=g.plan();
        expect(p.live && p.width>mazeWidth && p.height>mazeHeight && p.runs==1,"An operation did not open the generated board.");
        expect(maps.insert(p.tiles).second,"Two generated layouts were identical.");sizes.insert(p.width*p.height);
        expect(std::ranges::count(p.seen,1)>0 && std::ranges::count(p.seen,0)>100 && p.seen==p.visible,"Starting fog was missing.");
        if(kind==2) expect(!p.members[eliSlot].kit[p.loud ? 5 : 4] && (!p.loud || g.encounters().guards[0].alert>0),"Vault entry or immediate alarm was skipped.");
        const int startingCredits=g.credits();
        int startingFood=0;for(int i=26;i<32;++i) startingFood+=g.packedFood(i);
        const std::array steps{-p.width,1,p.width,-1};
        for(char goal:std::string("123X")) {
            auto from=g.encounters().cell;
            std::vector<int> dir(p.tiles.size(),-1);dir[from]=4;
            std::queue<int> q;q.push(from);int end=-1;
            while(!q.empty() && end<0) {
                int at=q.front();q.pop();
                if(g.mazeTile(at)==goal) {end=at;break;}
                for(int d=0;d<4;++d) {
                    int n=at+steps[d];if(g.mazeTile(n)=='#' || dir[n]>=0) continue;
                    dir[n]=d;q.push(n);
                }
            }
            expect(end>=0,"A generated objective was unreachable.");
            std::vector<int> route;
            for(int n=end;n!=from;n-=steps[dir[n]]) route.push_back(dir[n]);
            for(auto it=route.rbegin();it!=route.rend();++it) {
                g.developer(DevAction::Health,0,10000);
                g.encounter(encounterCode(EncounterAction::Move,*it));
                while(g.encounters().duel>=0 && g.phase()==Phase::Playing) {
                    g.developer(DevAction::Health,0,10000);g.encounter(encounterCode(EncounterAction::Round,0));
                }
                if(!p.live) break;
            }
            if(goal=='1') {
                g.save(save);auto again=Game::load(writing,save);
                expect(again.digest()==g.digest() && again.plan().seen==p.seen && again.plan().tiles==p.tiles,"Reload changed the generated maze or fog.");
                expect(std::ranges::count(p.seen,1)>std::ranges::count(p.visible,1),"Explored squares did not enter memory.");
            }
            if(!p.live) break;
        }
        expect(!p.live && (kind==0 ? g.phase()==Phase::Escaped : g.phase()==Phase::Playing),"Returning from the board gave the wrong outcome.");
        if(kind==2) expect(g.credits()>startingCredits,"A vault haul paid nothing.");
        if(kind==1) {int after=0;for(int i=26;i<32;++i) after+=g.packedFood(i);expect(after>startingFood,"A shop haul returned no stock.");}
    }
    expect(sizes.size()>2,"Operations never varied in size.");
    bool testedCrew=false,testedLeader=false;
    for(unsigned seed=1;seed<80 && !(testedCrew && testedLeader);++seed) {
        auto g=make(seed);auto opening=g.dailyPlan(0).common;
        if(!opening || opening.open<480) continue;
        g.advance((opening.open-480)*g.minuteSteps());
        g.homeAction(HomeAction::Transfer,int(PublicPlace::Common));g.advance(160);
        if(g.publicPlace()!=PublicPlace::Common) continue;
        int recruit=-1;
        for(int id:g.scenePeople()) {
            if(g.isWarden(id)) continue;
            g.developer(DevAction::Trust,id,90);
            if(testedCrew && !g.proposesEscape(id)) continue;
            g.encounter(encounterCode(EncounterAction::Invite,id));
            if(g.crewCount()) {recruit=id;break;}
        }
        if(recruit<0) continue;
        auto& p=g.plan();
        g.developer(DevAction::Food,26,2);
        g.planAction(planCode(PlanAction::Deposit,eliSlot,0));
        expect(p.shared[0]==1,"The common-area locker refused a deposit.");
        if(p.leader>=0) {
            g.planAction(planCode(PlanAction::Assign,eliSlot,0));
            expect(p.shared[0]==1 && p.assignedTask>0,"An NPC leader did not control the crew or assign Eli a task.");
            g.planAction(planCode(PlanAction::Request,eliSlot,0));
            expect(p.nextPetition>g.tick(),"A withdrawal from an NPC-led team bypassed the leader.");testedLeader=true;
        } else {
            g.planAction(planCode(PlanAction::Assign,recruit,0));g.planAction(planCode(PlanAction::Duty,recruit,int(Duty::Scout)));
            expect(p.members[recruit].kit[0]==1 && p.members[recruit].pendingRole==int(Duty::Scout),"The crew orders did not reach the resident.");
            g.advance(25*g.minuteSteps());
            expect(!p.members[recruit].update.empty(),"Crew orders did not update in the background.");
            g.planAction(planCode(PlanAction::Method,eliSlot,1));testedCrew=true;
        }
        for(int wait=0;wait<240 && g.publicPlace()!=PublicPlace::Cell && !g.homeBarrier(HomeAction::Transfer,int(PublicPlace::Cell)).empty();++wait) g.advance(1);
        if(g.publicPlace()!=PublicPlace::Cell) {g.homeAction(HomeAction::Transfer,int(PublicPlace::Cell));g.advance(220);}
        g.attemptEscape(1);g.encounter(encounterCode(EncounterAction::StartMaze));
        if(!p.live || p.members[recruit].cell<0) throw std::runtime_error("Crew launch, seed "+std::to_string(seed)+" place "+std::to_string(int(g.publicPlace()))+" crew "+std::to_string(g.crewCount())+" reason "+g.escapeBarrier()+" "+g.planBarrier(1));
        const int days=g.days();
        g.encounter(encounterCode(EncounterAction::Withdraw));
        expect(!p.live && p.members[recruit].state==2 && g.days()>days && p.runs==1,"Abandoning a group failed to resolve custody and security.");
        g.save(save);expect(Game::load(writing,save).digest()==g.digest(),"Captured crew or restrictions were lost on load.");
    }
    expect(testedCrew && testedLeader,"Could not exercise both kinds of crew leadership.");
    auto repeat=make(11);
    repeat.attemptEscape(0);repeat.encounter(encounterCode(EncounterAction::StartMaze));
    const auto firstLayout=repeat.plan().tiles;
    repeat.encounter(encounterCode(EncounterAction::Withdraw));
    for(int block=0;block<24;++block) {
        for(int n=0;n<int(Need::Count);++n) repeat.developer(DevAction::Need,n,9000);
        repeat.developer(DevAction::Health,0,10000);repeat.advance(60*repeat.minuteSteps());
    }
    repeat.attemptEscape(0);repeat.encounter(encounterCode(EncounterAction::StartMaze));
    expect(repeat.plan().runs==2 && repeat.plan().tiles!=firstLayout,"Retrying a failed operation repeated its map or lost security.");
    auto g=make(4);Score score;
    auto sampleEnergy=[&](int n){float total=0;for(int i=0;i<n;++i) total+=std::abs(score.sample());return total;};
    score.arrange(g,false,false);expect(sampleEnergy(22050)>1,"Music rendered silence.");
    score.arrange(g,false,true);sampleEnergy(22050);expect(sampleEnergy(2048)<.001f,"Music did not fade to silence.");
    score.arrange(g,true,false);expect(sampleEnergy(22050)>1,"Music failed to resume in the tutorial.");
    std::cout<<"PASS  Twelve generated operations, fog, entry checks, inventory, loot, save replay and score mute.\n";
}
void fieldSessions(const std::shared_ptr<Writing>& writing,const std::filesystem::path& save) {
    using F=FieldAction;
    auto make=[&](unsigned seed) {
        Game g(writing,seed,8,false,true,true,true,0,true,true,true,true,true,true,true);
        g.begin();g.encounter(encounterCode(EncounterAction::Enable));g.planAction(planCode(PlanAction::Enable));g.fieldAction(fieldCode(F::Enable));return g;
    };
    auto replay=[&](Game& g) {
        g.save(save);auto restored=Game::load(writing,save);expect(g.digest()==restored.digest(),"Field notebook or team ledger diverged on reload.");
    };
    auto g=make(11);g.fieldAction(fieldCode(F::Survey));
    auto& f=g.field();auto& p=g.plan();
    expect(f.survey && p.live && p.width>=51 && p.height>=33,"New survey did not open a large persistent map.");
    auto floor=f.maps[0].floor;
    g.fieldAction(fieldCode(F::Mark));g.fieldAction(fieldCode(F::ComeHome));
    expect(!f.survey && !p.live && !f.heat,"A clean survey return raised security.");
    g.fieldAction(fieldCode(F::Survey));expect(f.maps[0].floor==floor,"Returning changed the walls.");
    int start=g.encounters().cell;
    std::vector<int> dir(floor.size(),-1);dir[start]=4;std::queue<int> q;q.push(start);
    const std::array steps{-p.width,1,p.width,-1};int cache=-1;
    while(!q.empty() && cache<0) {
        int n=q.front();q.pop();if(p.tiles[n]>='e' && p.tiles[n]<'a'+cashFind) {cache=n;break;}
        for(int d=0;d<4;++d) {int next=n+steps[d];if(g.mazeTile(next)!='#' && dir[next]<0) {dir[next]=d;q.push(next);}}
    }
    expect(cache>=0,"There were no collectible caches.");
    std::vector<int> route;for(int n=cache;n!=start;n-=steps[dir[n]]) route.push_back(dir[n]);
    auto step=[&](int d) {
        g.developer(DevAction::Health,0,10000);g.encounter(encounterCode(EncounterAction::Move,d));
        while(g.encounters().duel>=0 && g.phase()==Phase::Playing) {
            g.developer(DevAction::Health,0,10000);g.encounter(encounterCode(EncounterAction::Round,0));
        }
    };
    for(auto it=route.rbegin();it!=route.rend();++it) step(*it);
    const int item=floor[cache]-'a';
    expect(f.haul[item]>0 && f.maps[0].spent[cache],"Picking up a cache did not consume it.");
    g.fieldAction(fieldCode(F::Mark));auto chart=f.maps[0].chart;replay(g);
    for(int d:route) step((d+2)%4);
    g.fieldAction(fieldCode(F::ComeHome));expect(f.payout,"Returning with goods skipped the settlement.");replay(g);
    g.fieldAction(fieldCode(F::Pay,eliSlot,item));expect(f.collectibles[item-4]==1,"Giving a find to Eli failed.");
    if(f.payout) g.fieldAction(fieldCode(F::Honor));
    g.fieldAction(fieldCode(F::Use,eliSlot,item-4));expect(f.collectibles[item-4]==0,"Using a collectible did not consume it.");
    g.attemptEscape(0);g.encounter(encounterCode(EncounterAction::StartMaze));
    expect(p.live && !f.survey && f.maps[0].floor==floor && p.seen[cache] && p.tiles[cache]=='.',"The final operation lost the survey chart or respawned a find.");
    const auto oldHeat=f.heat;const auto oldTiles=p.tiles;
    g.encounter(encounterCode(EncounterAction::Withdraw));
    expect(f.heat==oldHeat+1,"A captured expedition did not reinforce the grounds.");
    g.fieldAction(fieldCode(F::Survey));expect(f.survey && f.maps[0].floor==floor && p.tiles!=oldTiles && f.maps[0].chart==chart,"Reinforcements changed terrain or failed to replace hazards.");
    auto other=make(12);other.fieldAction(fieldCode(F::Survey));expect(other.field().maps[0].floor!=floor,"Different sentences shared the same map.");
    replay(g);
    bool inspection=false;
    for(unsigned seed=1;seed<70 && !inspection;++seed) {
        auto overnight=make(seed);int due=Verification::roomCheck(overnight,eliSlot);
        if(due<482 || due>900) continue;
        overnight.advance((due-481)*overnight.minuteSteps());
        overnight.fieldAction(fieldCode(F::Survey));if(!overnight.field().survey) continue;
        overnight.advance(overnight.minuteSteps());
        expect(overnight.field().noticed && overnight.field().lastCheck==overnight.tick(),"An absent resident's scheduled room check did not raise the alarm.");
        replay(overnight);inspection=true;
    }
    expect(inspection,"No scheduled room-check fixture was exercised.");
    bool social=false;
    for(unsigned seed=1;seed<=45 && !social;++seed) {
        auto game=make(seed);auto& book=game.field();
        game.developer(DevAction::Credits,0,10);game.fieldAction(fieldCode(F::CashIn,eliSlot,5));
        expect(!book.fund,"The closed ledger accepted cash.");
        game.fieldAction(fieldCode(F::Ledger,eliSlot,1));game.fieldAction(fieldCode(F::CashIn,eliSlot,5));game.fieldAction(fieldCode(F::Ledger));
        game.fieldAction(fieldCode(F::Ledger,eliSlot,1));expect(book.fund==5 && !book.ledgerOpen,"The daily ledger opened twice.");
        auto hours=game.dailyPlan(0).common;if(!hours || hours.open<480) continue;
        game.advance((hours.open-480)*game.minuteSteps());
        game.homeAction(HomeAction::Transfer,int(PublicPlace::Common));game.advance(260);
        if(game.publicPlace()!=PublicPlace::Common) continue;
        for(int actor:game.scenePeople()) {
            if(game.isWarden(actor) || game.proposesEscape(actor)) continue;
            game.developer(DevAction::Trust,actor,90);game.encounter(encounterCode(EncounterAction::Invite,actor));
            if(!game.crewCount() || game.plan().leader>=0) continue;
            const auto gifts=game.giftOptions(actor);int ng=int(Goods::Count);
            auto gift=std::ranges::find_if(gifts,[&](int n){return n>=ng && n<ng+garmentCount;});expect(gift!=gifts.end(),"Spare issue clothing was absent from gifts.");
            int garment=*gift-ng,soil=game.garment(garment).soil;
            game.fieldAction(fieldCode(F::Gift,actor,*gift));
            expect(game.garment(garment).state==GarmentState::Missing && game.personalGifts(actor)->clothes[garment].state==GarmentState::InLocker && game.personalGifts(actor)->clothes[garment].soil==soil,"A clothing gift failed to transfer ownership and condition.");
            game.fieldAction(fieldCode(F::Call));expect(book.meeting && game.briefable(actor),"A nearby crew member missed the whistle.");
            game.fieldAction(fieldCode(F::Agenda,eliSlot,1));game.fieldAction(fieldCode(F::Cut,actor,2));
            expect(book.members[actor].briefed!=book.revision,"Draft changes silently informed the crew.");
            game.fieldAction(fieldCode(F::Dispatch,actor,1));game.fieldAction(fieldCode(F::Brief));
            expect(book.members[actor].briefed==book.revision && book.members[actor].reportAt>game.tick(),"Reading the draft did not convey the task.");
            game.fieldAction(fieldCode(F::CloseMeeting));replay(game);
            game.fieldAction(fieldCode(F::Dismiss,actor));expect(!game.crewCount(),"In-person dismissal failed.");social=true;break;
        }
    }
    expect(social,"The live social fixture was unavailable.");
    std::cout<<"PASS  Persistent grounds, clean return, security changes, pins, finite caches, loot, daily ledger, crew briefings and garment gifts.\n";
}

void liveGalleries(const std::shared_ptr<Writing>& writing,const std::filesystem::path& save) {
    Game base(writing,12,14,false,true,true,true,0,true,true,true,true,true,true,true);
    base.begin();base.encounter(encounterCode(EncounterAction::Enable));base.planAction(planCode(PlanAction::Enable));
    base.fieldAction(fieldCode(FieldAction::Enable));base.fieldAction(fieldCode(FieldAction::LiveClock));
    for(int k=0;k<3;++k) {
        auto g=base;g.fieldAction(fieldCode(FieldAction::Survey,eliSlot,k));
        const auto& map=g.field().maps[k];
        expect(g.plan().kind==k && g.plan().live && map.width>=std::array{95,71,81}[k] && map.height>=std::array{61,45,53}[k],"The selected gallery did not open at full size.");
        const int start=g.encounters().cell;
        const int dir=g.mazeTile(start+1)=='#' ? 2 : 1;
        g.encounter(encounterCode(EncounterAction::Move,dir));
        expect(g.encounters().cell==start,"A key press advanced the maze clock.");
        g.advance(Game::mazeStride);
        expect(g.encounters().cell!=start,"Held direction did not advance Eli.");
        g.encounter(encounterCode(EncounterAction::Move,4));
        const int stationary=g.encounters().cell,turn=g.encounters().turn;
        const auto guards=g.encounters().guards;g.advance(9*Game::mazeStride);
        bool moved=false;for(int i=0;i<guardCount;++i) moved|=guards[i].actor>=0 && guards[i].cell!=g.encounters().guards[i].cell;
        expect(g.encounters().cell==stationary && g.encounters().turn>turn && moved,"Waiting froze gallery patrols or moved Eli.");
        g.fieldAction(fieldCode(FieldAction::Mark));g.save(save);
        auto restored=Game::load(writing,save);
        expect(restored.digest()==g.digest() && restored.field().maps[k].pins[stationary],"A saved live gallery lost its chart or clock.");
    }
    for(int k=0;k<2;++k) {
        auto g=base;Verification::galleryPass(g,k);g.fieldAction(fieldCode(FieldAction::Survey,eliSlot,k));
        expect(g.lawfulSurvey(),"The posted public hours did not admit visitors.");
        Verification::galleryTile(g,'~');Verification::stagePatrol(g);const int shields=g.encounters().shields;
        g.advance(3*Game::mazeStride);
        expect(g.lawfulSurvey() && g.encounters().shields==shields && g.encounters().duel<0,"A public hazard or patrol targeted a lawful visitor.");
        Verification::galleryTile(g,'e');g.advance(Game::mazeStride);
        expect(!g.field().haul[4],"Walking on stock stole it without player input.");
        auto thief=g;thief.fieldAction(fieldCode(FieldAction::Gather));
        expect(thief.field().haul[4]==1 && !thief.lawfulSurvey(),"Taking stock did not end lawful visitor status.");
        Verification::stagePatrol(g);g.fieldAction(fieldCode(FieldAction::Challenge));
        expect(g.encounters().duel>=0 && g.field().clock.reported,"Challenging an officer did not register an incident.");
        auto loser=g;Verification::shortEncounter(loser,false);loser.advance(50);
        expect(!loser.plan().live && loser.days()>base.days() && loser.health()>0,"Defeat by a patrol did not return Eli for a ruling.");
        Verification::shortEncounter(g,true);g.encounter(encounterCode(EncounterAction::Round,0));
        expect(g.encounters().duel<0 && g.field().clock.reported,"Winning erased the officer report.");
        g.fieldAction(fieldCode(FieldAction::ComeHome));
        expect(g.days()>base.days() && seen(g,Kind::DisciplinaryExtension),"A patrol assault on a completed survey was never ruled on.");
    }
    auto foreman=base;int day=3;while(day<14 && foreman.renovationDistrict(day)<0) ++day;
    const int k=foreman.renovationDistrict(day);
    expect(k>=0 && foreman.assignmentTitle(8,foreman.dailyPlan(day))=="Passage renovation","Registration omitted the renovation shift.");
    const auto before=foreman.field().maps[k].floor;
    Verification::finishPassage(foreman,day,false);
    const auto& clock=foreman.field().clock;const auto& map=foreman.field().maps[k];
    expect(!clock.changes[k].empty() && before!=map.floor && clock.edition[k]==1,"The completed repair did not amend the district.");
    for(int cell:clock.changes[k]) expect(!map.chart[cell],"A nonparticipant automatically learned the renovation.");
    Verification::readCrewSketch(foreman,k);
    expect(std::ranges::any_of(clock.changes[k],[&](int cell){return map.chart[cell]!=0;}),"A crew member could not pass on the revised sketch.");
    Verification::finishPassage(foreman,day,true);
    for(int cell:clock.changes[k]) expect(map.chart[cell]!=0,"A participating resident missed a revised passage.");
    expect(clock.edition[k]==1,"Finishing the same assignment twice rebuilt the district again.");
    std::cout<<"PASS  Live gallery controls, stationary patrols, three persistent charts, lawful hours, explicit theft, patrol rulings, completed renovations and crew sketches.\n";
}

void freeGalleryMovement(const std::shared_ptr<Writing>& writing,const std::filesystem::path& save) {
    Game base(writing,12,14,false,true,true,true,0,true,true,true,true,true,true,true);
    base.begin();base.encounter(encounterCode(EncounterAction::Enable));base.planAction(planCode(PlanAction::Enable));
    base.fieldAction(fieldCode(FieldAction::Enable));base.fieldAction(fieldCode(FieldAction::LiveClock));
    base.fieldAction(fieldCode(FieldAction::FreeMotion));
    auto steer=[](Game& g,int input){g.encounter(encounterCode(EncounterAction::Steer,input));};

    auto replay=base;replay.fieldAction(fieldCode(FieldAction::Survey));
    const int cell=replay.encounters().cell;
    const int input=replay.mazeTile(cell+1)=='#' ? galleryDown : galleryRight;
    steer(replay,input);replay.advance(3);
    const auto& recorded=replay.field().clock.motion.eli;
    expect(replay.encounters().cell==cell && (recorded.x%galleryUnit!=galleryUnit/2 || recorded.y%galleryUnit!=galleryUnit/2),
        "Free steering failed to move within the starting square.");
    replay.save(save);
    auto restored=Game::load(writing,save);
    expect(restored.field().clock.motion.eli.x==recorded.x && restored.field().clock.motion.eli.y==recorded.y &&
        restored.digest()==replay.digest(),"A mid-stride reload changed the running state or position.");
    steer(replay,0);replay.advance(5);
    const auto stopped=recorded;
    replay.advance(6);
    expect(recorded.x==stopped.x && recorded.y==stopped.y,"Releasing the movement key kept Eli moving.");

    auto track=base;Verification::galleryPass(track,0);track.fieldAction(fieldCode(FieldAction::Survey));
    Verification::shapeGalleryTrack(track);
    auto diagonal=track;steer(diagonal,galleryRight|galleryDown);diagonal.advance(8);
    const auto& cross=diagonal.field().clock.motion.eli;
    const auto& start=track.field().clock.motion.eli;
    expect(cross.x>start.x && cross.y>start.y,"Two held directions did not produce a diagonal.");
    steer(diagonal,galleryUp);diagonal.advance(65);
    expect(diagonal.field().clock.motion.eli.y>=galleryUnit+galleryUnit*21/100,"Continuous movement passed through a wall.");

    auto walk=track,run=track;
    steer(walk,galleryRight);steer(run,galleryRight|gallerySprint);
    walk.advance(30);run.advance(30);
    const auto& fast=run.field().clock.motion.eli;
    expect(fast.running && fast.x>walk.field().clock.motion.eli.x &&
        fast.breath<walk.field().clock.motion.eli.breath && run.needs()[int(N::Stamina)]<walk.needs()[int(N::Stamina)],
        "Sprinting did not trade stamina for speed.");
    run.advance(12);
    steer(run,0);run.advance(27);const int breath=fast.breath;run.advance(30);
    expect(fast.breath>breath && !fast.running,"Resting did not recover sprint stamina.");

    auto paced=track;
    Verification::addGalleryLeader(paced,0);
    steer(paced,galleryRight|gallerySprint);paced.advance(20);
    const auto& leader=paced.field().clock.motion.crew[0];
    expect(paced.plan().leader==0 && leader.x>start.x && leader.breath<10000,
        "A resident-led crew failed to move with Eli's sprint signal.");

    Verification::galleryClosing(track,493);
    expect(track.lawfulSurvey() && track.galleryMinutesLeft()==13,"Public hours showed the wrong time to close.");
    track.advance(2*track.minuteSteps());
    expect(track.lawfulSurvey() && track.galleryMinutesLeft()==11,"Last-call warning did not follow the clock.");
    track.advance(11*track.minuteSteps());
    expect(!track.lawfulSurvey() && track.galleryMinutesLeft()==0,"The pass stayed lawful after closure.");

    auto supply=base;
    Verification::galleryFood(supply,Goods::Apple,2);
    const int apples=supply.personalStock(Goods::Apple);
    supply.fieldAction(fieldCode(FieldAction::Provision,eliSlot,1));
    supply.fieldAction(fieldCode(FieldAction::Provision,eliSlot,1));
    expect(supply.packWeight(eliSlot)==2*rationWeight[0],"Packing food did not count toward the load.");
    supply.fieldAction(fieldCode(FieldAction::Survey));
    expect(supply.galleryPack(eliSlot).rations[0]==2 && supply.personalStock(Goods::Apple)==apples-2,
        "Departing did not move the food out of personal stock.");
    supply.fieldAction(fieldCode(FieldAction::EatRation,eliSlot,0));
    expect(supply.galleryPack(eliSlot).rations[0]==1 && supply.personalStock(Goods::Apple)==apples-2,
        "Eating a ration did not consume it from the pack.");
    supply.fieldAction(fieldCode(FieldAction::ComeHome));
    expect(supply.personalStock(Goods::Apple)==apples-1,"An unused ration did not return correctly.");

    auto loads=base;loads.fieldAction(fieldCode(FieldAction::Survey));
    Verification::addGalleryLeader(loads,0);
    const int finds=loads.packCapacity(eliSlot)/findWeight[11];
    Verification::putGalleryFinds(loads,eliSlot,11,finds);
    Verification::galleryTile(loads,'l');Verification::galleryTake(loads);
    expect(loads.galleryPack(eliSlot).finds[11]==finds && loads.mazeTile(loads.encounters().cell)=='l',
        "A full pack swallowed a find instead of leaving it on the map.");
    Verification::galleryTake(loads,0);
    expect(loads.galleryPack(0).finds[11]==1 && loads.packWeight(0)==findWeight[11],
        "The leader could not carry a find in their own pack.");
    loads.fieldAction(fieldCode(FieldAction::DiscardFind,eliSlot,11));
    expect(loads.galleryPack(eliSlot).finds[11]==finds-1 && loads.galleryPack(0).finds[11]==1,
        "Discarding a find changed another person's inventory.");
    loads.fieldAction(fieldCode(FieldAction::ComeHome));
    expect(!loads.plan().live && !loads.galleryPack(0).finds[11],
        "Returning left a second copy of the finds in the expedition pack.");

    const int available=base.galleryBreathLimit(),loadLimit=base.packCapacity(eliSlot);
    Verification::galleryTrainingEquipment(base);
    base.encounter(encounterCode(EncounterAction::Train,0));
    base.advance(9*base.minuteSteps());
    expect(base.field().clock.motion.recovery>0 && base.galleryBreathLimit()>available && base.packCapacity(eliSlot)>loadLimit,
        "Cell training did not improve endurance, recovery and carrying capacity.");
    std::cout<<"PASS  Free movement, diagonal input, wall collision, sprint stamina, NPC-led crew, training, visiting hours, individual pack limits and mid-stride replay.\n";
}

void sharedStorageAndOrders(const std::shared_ptr<Writing>& writing,const std::filesystem::path& save) {
    using O=StorageAction;using S=StorageSite;using Item=StorageKind;
    Game g(writing,12,14,false,true,true,true,0,true,true,true,true,true,true,true);
    g.setProperty(1<<10);g.begin();
    g.encounter(encounterCode(EncounterAction::Enable));g.planAction(planCode(PlanAction::Enable));
    g.fieldAction(fieldCode(FieldAction::Enable));g.fieldAction(fieldCode(FieldAction::LiveClock));
    g.fieldAction(fieldCode(FieldAction::FreeMotion));g.storageAction(storageCommand(O::Enable));
    const int apple=storageId(Item::Property,10),bread=storageId(Item::Food,27);
    const auto move=[&](Game& game,int id,S from,S to,bool stack=false) {
        return game.storageAction(storageCommand(stack ? O::MoveStack : O::Move,id,3*int(from)+int(to)));
    };
    expect(g.storedCount(S::Cell,apple)==2,"The initial storage ledger omitted intake items.");
    move(g,apple,S::Cell,S::Carry);
    expect(g.storedCount(S::Carry,apple)==1 && g.storedCount(S::Cell,apple)==1 &&
        g.storageWeight(S::Carry)==g.itemWeight(apple),"Dragging one item changed the wrong stock or weight.");
    move(g,apple,S::Cell,S::Carry,true);
    expect(g.storedCount(S::Carry,apple)==2 && g.storedCount(S::Cell,apple)==0,"Stack transfer failed.");
    g.fieldAction(fieldCode(FieldAction::Ledger,eliSlot,1));
    move(g,apple,S::Carry,S::Team);
    move(g,apple,S::Team,S::Carry);
    expect(g.storedCount(S::Carry,apple)==2 && g.storedCount(S::Team,apple)==0,"Team storage lost or duplicated private stock.");
    g.fieldAction(fieldCode(FieldAction::Ledger));
    g.save(save);expect(Game::load(writing,save).digest()==g.digest(),"Storage transfer replay lost an item.");

    auto full=g;
    Verification::fillCarry(full,storageId(Item::Food,0),9);
    Verification::putInLocker(full,bread,2);
    move(full,bread,S::Cell,S::Carry);
    expect(full.storedCount(S::Carry,bread)==0 && full.storedCount(S::Cell,bread)==2,
        "An overweight transfer removed the source item.");

    g.developer(DevAction::Credits,0,95);
    const auto open=g.dailyPlan(0).shop.open;
    g.advance((open-480)*g.minuteSteps());
    g.homeAction(HomeAction::Transfer,int(PublicPlace::Shop));g.advance(200);
    expect(g.shopping(),"The storage test could not reach the shop checkout.");
    const int soap=storageId(Item::Supply,int(Supply::Soap)),thread=storageId(Item::Supply,int(Supply::Thread));
    const int soapLeft=g.storedCount(S::Cell,soap),threadLeft=g.storedCount(S::Cell,thread);
    const int before=g.credits();
    g.storageAction(storageCommand(O::Purchase,soap,int(S::Carry)));
    g.storageAction(storageCommand(O::Purchase,thread,int(S::Cell)));
    expect(g.storedCount(S::Carry,soap)==2 && g.storedCount(S::Cell,soap)==soapLeft &&
        g.storedCount(S::Cell,thread)==threadLeft+2 && g.credits()==before-supplies[int(Supply::Soap)].price-supplies[int(Supply::Thread)].price,
        "The destinations did not match the paid shop receipt.");
    const int wash=storageId(Item::Wash,0),washLeft=g.storedCount(S::Cell,wash);
    g.storageAction(storageCommand(O::Purchase,wash,int(S::Carry)));
    expect(g.storedCount(S::Carry,wash)==2 && g.storedCount(S::Cell,wash)==washLeft,
        "A carried wash product was split between destinations.");
    auto noRoom=g;
    Verification::fillCarry(noRoom,storageId(Item::Food,0),9);
    const int balance=noRoom.credits(),vendor=noRoom.vendorAvailable(1,int(Supply::Soap));
    noRoom.storageAction(storageCommand(O::Purchase,soap,int(S::Carry)));
    expect(noRoom.credits()==balance && noRoom.vendorAvailable(1,int(Supply::Soap))==vendor &&
        noRoom.storedCount(S::Carry,soap)==2,"A rejected purchase changed stock or credits.");
    const int fitting=int(CellUpgrade::Hooks),room=g.storageCapacity(S::Cell),shared=g.storageCapacity(S::Team);
    g.installUpgrade(fitting);
    g.storageAction(storageCommand(O::OrderCapacity,0,int(S::Cell)));
    g.storageAction(storageCommand(O::OrderCapacity,0,int(S::Team)));
    expect(g.hasFittingOrder(fitting) && !g.installed(CellUpgrade(fitting)) && g.storageCapacity(S::Cell)==room &&
        g.storageCapacity(S::Team)==shared,"An upgrade became active before it was installed.");
    g.save(save);expect(Game::load(writing,save).digest()==g.digest(),"Paid orders or carried purchases were lost on reload.");
    auto desk=g;
    expect(Verification::postNextDesk(desk).work[installationJob].start>=0,"Paid orders failed to create installation work on the next form.");
    Verification::completeInstallation(g);
    expect(g.installed(CellUpgrade(fitting)) && !g.hasFittingOrder(fitting) &&
        g.storageCapacity(S::Cell)>room && g.storageCapacity(S::Team)>shared,"Finishing installation did not activate the upgrades.");

    auto lunch=g;
    Verification::stockTakeaway(lunch,0);
    lunch.visitShop(false);lunch.advance(130);
    Verification::stockTakeaway(lunch,0);
    const int stored=lunch.storedCount(S::Cell,storageId(Item::Food,0)),carried=lunch.storedCount(S::Carry,storageId(Item::Food,0));
    lunch.storageAction(storageCommand(O::Purchase,storageId(Item::Food,0),int(S::Cell)));
    lunch.storageAction(storageCommand(O::Purchase,storageId(Item::Food,0),int(S::Carry)));
    expect(lunch.storedCount(S::Cell,storageId(Item::Food,0))==stored+1 &&
        lunch.storedCount(S::Carry,storageId(Item::Food,0))==carried+1,"Canteen delivery and carry choices did not separate takeaway.");

    auto rota=g;
    expect(rota.dailyPlan(1).work[ledgerReconciliationJob].start<0 && rota.assignmentRate(ledgerReconciliationJob)>rota.assignmentRate(shopCleaningJob),
        "High-paying work opened too early or had no pay premium.");
    Verification::stageApplicants(rota,ledgerReconciliationJob,false);
    expect(!rota.workCrew(ledgerReconciliationJob,true).eli,"An unqualified applicant received a specialist job.");
    Verification::stageApplicants(rota,ledgerReconciliationJob,true);
    expect(rota.workCrew(ledgerReconciliationJob,true).eli,"The desk rejected a qualified sole applicant.");
    const int fund=Verification::treasury(rota);
    Verification::emptyShift(rota,ledgerReconciliationJob);
    expect(Verification::treasury(rota)==fund,"A vacant specialist shift used officer funds.");
    Verification::emptyShift(rota,shopCleaningJob);
    expect(Verification::treasury(rota)<fund-rota.assignmentRate(shopCleaningJob)*3,
        "An unstaffed essential shift did not use the higher officer cost.");
    std::cout<<"PASS  Weighted storage, two checkout destinations, shared transfers, deferred installations, gated assignments, officer coverage and replay.\n";
}

void occasionalBids(const std::shared_ptr<Writing>& writing,const std::filesystem::path& save) {
    const auto start=[&](unsigned seed) {
        Game g(writing,seed,8,false,true,true,true,0,true,true,true,true,true,true,true);
        g.begin();g.encounter(encounterCode(EncounterAction::Enable));g.planAction(planCode(PlanAction::Enable));
        g.fieldAction(fieldCode(FieldAction::Enable));g.exchangeDeal(-1);g.socialAction(-2);
        return g;
    };
    auto probe=start(12);
    Verification::prepareBidNeeds(probe,0,8000,false);
    expect(!Verification::draftBid(probe,0),"A comfortable resident with no shortages started a trade.");
    Verification::prepareBidNeeds(probe,0,1800,true);
    expect(!Verification::draftBid(probe,0),"A hungry resident with spare food still asked Eli for food.");
    Verification::prepareBidNeeds(probe,0,1800,false);
    expect(Verification::draftBid(probe,0),"A hungry resident without food could not start a trade.");
    const auto requested=probe.socialLife().requested;
    expect(requested==int(Goods::Apple) || requested==int(Goods::Bread) || requested==int(Goods::Yogurt) ||
        requested==int(Goods::Oats),"A resident with a food shortage asked for an unrelated item.");
    int active=0,quiet=0;
    for(unsigned seed=1;seed<=48;++seed) {
        auto g=start(seed);
        auto hours=g.dailyPlan(0).common;
        g.advance((hours.open-480)*g.minuteSteps());
        g.homeAction(HomeAction::Transfer,int(PublicPlace::Common));g.advance(200);
        bool sawOffer=false;
        while(g.publicPlace()==PublicPlace::Common) {
            if(g.offerNearby()) {
                expect(!sawOffer,"A declined offer triggered another trade on the same day.");
                sawOffer=true;
                const auto actor=g.socialLife().caller;
                g.socialAction(Game::socialCode(actor,Game::SocialMove::PassOffer));
                expect(g.socialLife().nextOffer==(1440-480)*g.minuteSteps(),"Declining an approach removed the day's cooldown.");
                g.save(save);expect(Game::load(writing,save).digest()==g.digest(),"An occasional offer could not be replayed.");
            }
            g.advance(g.minuteSteps());
        }
        if(sawOffer) ++active;else ++quiet;
    }
    expect(active>0 && quiet>active,"A normal visit never received an offer or too many visits did.");
    std::cout<<"PASS  Need-based offers appeared in "<<active<<" of "<<active+quiet<<" public visits, with at most one approach per day.\n";
}

void socialVisits(const std::shared_ptr<Writing>& writing,const std::filesystem::path& save) {
    using Move=Game::SocialMove;using Stage=Game::ChatStage;
    bool offer=false,accepted=false,countered=false,kind=false,privateLife=false,fight=false,quiet=false;
    auto replay=[&](Game& game){game.save(save);expect(Game::load(writing,save).digest()==game.digest(),"Social visit replay diverged.");};
    for(unsigned seed=1;seed<=100 && !(offer && accepted && countered && kind && privateLife && fight && quiet);++seed) {
        Game g(writing,seed,8,false,true,true,true,0,true,true,true,true,true,true,true);
        g.begin();g.encounter(encounterCode(EncounterAction::Enable));g.planAction(planCode(PlanAction::Enable));
        g.fieldAction(fieldCode(FieldAction::Enable));g.exchangeDeal(-1);g.socialAction(-1);
        auto hours=g.dailyPlan(0).common;if(!hours || hours.open<480) continue;
        g.advance((hours.open-480)*g.minuteSteps());g.homeAction(HomeAction::Transfer,int(PublicPlace::Common));g.advance(200);
        if(g.publicPlace()!=PublicPlace::Common) continue;
        for(int id:g.scenePeople()) {
            auto act=[&](Game& game,Move move,int topic=0){game.socialAction(Game::socialCode(id,move,topic));};
            auto friendly=g;act(friendly,Move::Open);
            if(friendly.socialLife().stage!=Stage::Choosing) continue;
            int before=Verification::regard(friendly,id);
            act(friendly,Move::Topic,1);expect(friendly.socialLife().stage==Stage::Talking,"Music never opened a topic.");
            act(friendly,Move::Ask);int gained=Verification::regard(friendly,id);
            expect(gained>before && gained<=before+2,"A considerate reply did not earn a small personal benefit.");
            act(friendly,Move::Topic,1);act(friendly,Move::Listen);
            expect(Verification::regard(friendly,id)==gained,"Repeated replies farmed regard without any elapsed time.");
            act(friendly,Move::Topic,2);act(friendly,Move::Dismiss);
            expect(Verification::regard(friendly,id)<gained && friendly.socialLife().stage==Stage::Refused,"A rude reply failed to affect the contact.");
            act(friendly,Move::Leave);act(friendly,Move::Open);
            expect(friendly.socialLife().stage==Stage::Refused,"Reopening bypassed the refusal.");
            replay(friendly);kind=true;
            auto guarded=g;Verification::personality(guarded,id,5);act(guarded,Move::Open);
            if(guarded.socialLife().stage==Stage::Choosing) {
                act(guarded,Move::Topic,5);expect(guarded.socialLife().stage==Stage::Refused && Verification::regard(guarded,id)<1,"A reserved contact ignored the private topic.");
                privateLife=true;
            }
            for(int i=0;i<6;++i) act(guarded,Move::Insist);
            expect(guarded.encounters().duel<0 && guarded.socialLife().memory[id].pressure==6,"A reserved contact failed to maintain a verbal boundary.");quiet=true;
            auto angry=friendly;Verification::personality(angry,id,3);
            int old=Verification::regard(angry,id);act(angry,Move::Insist);
            expect(angry.encounters().duel<0 && Verification::regard(angry,id)<old,"A first push skipped the warning.");
            for(int i=0;i<8 && angry.encounters().duel<0;++i) act(angry,Move::Insist);
            if(angry.encounters().duel==id) fight=true;
            break;
        }
        for(int i=0;i<(hours.close-hours.open) && g.publicPlace()==PublicPlace::Common;++i) {
            if(!g.offerNearby()) {g.advance(g.minuteSteps());continue;}
            const auto bid=g.socialLife().bid;const int actor=g.socialLife().caller;offer=true;replay(g);
            auto pass=g;int funds=pass.credits(),regard=Verification::regard(pass,actor);
            pass.socialAction(Game::socialCode(actor,Move::PassOffer));expect(pass.socialLife().caller<0 && pass.credits()==funds && Verification::regard(pass,actor)==regard,"Passing a trade changed money or trust.");replay(pass);
            auto take=g;Verification::supplyBid(take);
            if(take.proposeTrade(actor,bid).accepted) {
                expect(take.socialLife().caller<0 && take.credits()==funds+bid.charge-bid.pay,"The caller didn't finish their quoted deal.");accepted=true;
            }
            auto revise=g;revise.developer(DevAction::Credits,0,100);
            auto owned=revise.exchangeOptions(actor,true);
            for(auto id:owned) if(id<Game::exchangeClothes) {
                Game::TradeBasket revised;revised.give[id]=1;revised.charge=1;
                auto result=revise.proposeTrade(actor,revised);
                if(result.counter) result=revise.proposeTrade(actor,*result.counter);
                if(result.accepted) {expect(revise.socialLife().caller<0,"Negotiated deal left a stale invitation.");replay(revise);countered=true;break;}
            }
            break;
        }
    }
    expect(offer && accepted && countered && kind && privateLife && fight && quiet,"Missing a social visit or conversation branch.");
    std::cout<<"PASS  Resident approaches, asking without inventory knowledge, trade replies, per-person boundaries, varied topics, escalation and save replay.\n";
}
void tradeTableCoverage(const std::shared_ptr<Writing>& writing,const std::filesystem::path& save) {
    constexpr auto apple=storageId(StorageKind::Property,10);
    for(unsigned seed=1;seed<40;++seed) {
        Game g(writing,seed,8,false,true,true,true,0,true,true,true,true,true,true,true);
        g.setProperty(1<<10);g.begin();
        g.encounter(encounterCode(EncounterAction::Enable));g.planAction(planCode(PlanAction::Enable));
        g.fieldAction(fieldCode(FieldAction::Enable));g.exchangeDeal(-1);g.exchangeDeal(-2);
        g.storageAction(storageCommand(StorageAction::Enable));
        g.storageAction(storageCommand(StorageAction::MoveStack,apple,1));
        expect(g.storedCount(StorageSite::Carry,apple)==2,"The trade test couldn't prepare carried food.");
        const auto hours=g.dailyPlan(0).common;
        if(!hours || hours.open<480) continue;
        g.advance((hours.open-480)*g.minuteSteps());g.homeAction(HomeAction::Transfer,int(PublicPlace::Common));g.advance(260);
        if(g.publicPlace()!=PublicPlace::Common) continue;
        for(int actor:g.scenePeople()) {
            if(g.isWarden(actor) || g.tradeMoney(actor,false)<1) continue;
            g.developer(DevAction::Trust,actor,-100);
            expect(!g.tradeWilling(actor),"An unwilling resident still offered to trade.");
            Game::TradeBasket terms;terms.give[int(Goods::Apple)]=1;terms.charge=1;
            const auto refused=g.digest();
            expect(!g.proposeTrade(actor,terms).accepted && g.digest()==refused,"An unwilling resident settled an exchange.");
            g.developer(DevAction::Trust,actor,100);
            if(!g.tradeWilling(actor)) continue;
            const int credits=g.credits(),stock=g.exchangeStock(actor,int(Goods::Apple),false),purse=g.tradeMoney(actor,false);
            expect(g.exchangeStock(actor,int(Goods::Apple),true)==2,"Trade inventory omitted carried food.");
            expect(g.proposeTrade(actor,terms).accepted,"A payable food-for-credit trade failed.");
            expect(g.storedCount(StorageSite::Carry,apple)==1 && g.credits()==credits+1 &&
                g.exchangeStock(actor,int(Goods::Apple),false)==stock+1 && g.tradeMoney(actor,false)==purse-1,
                "Agreement did not settle the actual inventories and purses.");
            g.save(save);auto loaded=Game::load(writing,save);
            expect(loaded.tradeTable() && loaded.digest()==g.digest() &&
                loaded.storedCount(StorageSite::Carry,apple)==1,"Saving a carried-item trade lost stock or availability.");
            std::cout<<"PASS  Trade availability, refusal, carried stock, credits, atomic settlement and version 29 replay.\n";
            return;
        }
    }
    expect(false,"No reachable trade table fixture.");
}

void marketAndFoley(const std::shared_ptr<Writing>& writing,const std::filesystem::path& save) {
    std::set<unsigned long long> sounds;
    for(int i=1;i<int(Sound::Count);++i) {
        Foley synth;synth.trigger(Sound(i));
        unsigned long long hash=1469598103934665603ull;
        float peak=0;
        for(int n=0;n<44100;++n) {
            const float sample=synth.sample();
            expect(std::isfinite(sample),"An effect generated an invalid audio sample.");
            peak=std::max(peak,std::abs(sample));
            hash=(hash^static_cast<unsigned>(int(sample*32767)))*1099511628211ull;
        }
        expect(peak>.001f && synth.sample()==0 && sounds.insert(hash).second,"A sound was silent, duplicated or failed to decay.");
    }
    const int none=Game::exchangeEmpty,find=Game::exchangeFinds,cardigan=Game::exchangeClothes+5;
    for(unsigned seed=1;seed<50;++seed) {
        Game g(writing,seed,8,false,true,true,true,0,true,true,true,true,true,true,true);
        g.begin();g.encounter(encounterCode(EncounterAction::Enable));g.planAction(planCode(PlanAction::Enable));
        g.fieldAction(fieldCode(FieldAction::Enable));g.exchangeDeal(-1);
        auto hours=g.dailyPlan(0).common;if(!hours || hours.open<480) continue;
        g.advance((hours.open-480)*g.minuteSteps());g.homeAction(HomeAction::Transfer,int(PublicPlace::Common));g.advance(260);
        if(g.publicPlace()!=PublicPlace::Common) continue;
        for(int actor:g.scenePeople()) {
            if(g.isWarden(actor)) continue;
            auto opt=g.exchangeOptions(actor,false);
            auto candidate=std::ranges::find_if(opt,[&](int id) {
                return id>=Game::exchangeClothes && id<find && g.garment(id-Game::exchangeClothes).state==GarmentState::Missing;
            });
            if(candidate==opt.end()) continue;
            int cloth=*candidate,slot=cloth-Game::exchangeClothes;
            auto deal=[&](Game& party,int give,int get,int cash) {party.exchangeDeal(Game::exchangeCode(actor,give,get,cash));};
            int soil=g.personalGifts(actor)->clothes[slot].soil;
            g.developer(DevAction::Credits,0,100);int start=g.credits();
            deal(g,none,cloth,60);
            expect(g.credits()==start-60 && g.garment(slot).state==GarmentState::InLocker && g.garment(slot).soil==soil,"Clothing purchase lost funds or condition.");
            deal(g,none,cloth,60);
            expect(g.credits()==start-60,"An unavailable garment was sold twice.");
            deal(g,cloth,none,-1);
            expect(g.credits()==start-59 && g.garment(slot).state==GarmentState::Missing && g.personalGifts(actor)->clothes[slot].soil==soil,"The seller did not receive the garment or pay Eli.");
            g.save(save);expect(Game::load(writing,save).digest()==g.digest(),"A completed exchange diverged on replay.");
            {
                Game market=g;
                Game::TradeBasket basket;basket.want[cloth]=1;basket.pay=1;
                const auto beforeTrade=market.digest();
                auto reply=market.proposeTrade(actor,basket);
                if(!reply.accepted) {
                    expect(reply.counter && market.digest()==beforeTrade,"Negotiating moved property or failed to give payable terms.");
                    expect(market.proposeTrade(actor,*reply.counter).accepted,"The NPC refused their own counteroffer.");
                    market.save(save);expect(Game::load(writing,save).digest()==market.digest(),"Bundle replay changed after accepting a counteroffer.");
                }
            }
            {
                Game market=g;market.developer(DevAction::Credits,0,100);Game::TradeBasket terms;
                terms.want[cloth]=1;terms.pay=75;terms.charge=1;
                int extra=-1,offered=0;
                for(int id:market.exchangeOptions(actor,false)) if(id<Game::exchangeClothes && market.personalStock(Goods(id))<1) {extra=id;break;}
                if(extra>=0) terms.want[extra]=1;
                for(int id:market.exchangeOptions(actor,true)) if(id!=extra && id<Game::exchangeClothes && offered<2) {terms.give[id]=1;++offered;}
                auto reply=market.proposeTrade(actor,terms);
                if(reply.counter) reply=market.proposeTrade(actor,*reply.counter);
                if(!reply.accepted) throw std::runtime_error("A payable live-stock bundle failed: "+reply.words);
                expect(extra>=0 || offered>0,"Missing the second item in the replay fixture.");
                market.save(save);expect(Game::load(writing,save).digest()==market.digest(),"A multi-item transaction changed on save/load.");
            }
            Verification::prepareTrade(g,actor,9500);int before=g.credits();
            deal(g,cardigan,none,-12);
            expect(g.garment(5).soil==9500 && g.credits()==before,"An overpriced dirty garment sold.");
            deal(g,none,int(Goods::Apple),30);
            expect(g.credits()==before && g.contactLine().find("last food")!=std::string::npos,"A hungry resident gave up their last food.");
            Verification::prepareTrade(g,actor,50);int held=g.field().collectibles[0];
            deal(g,cardigan,find,-5);
            expect(g.garment(5).state==GarmentState::Missing && g.personalGifts(actor)->clothes[5].soil==50 &&
                g.credits()==before+5 && g.field().collectibles[0]==held+1 && g.personalGifts(actor)->objects[0]==0,
                "An item-plus-credit exchange failed to settle both inventories.");
            expect(g.exchangeCondition(actor,find,true)=="Well kept","A collectible lost its condition on purchase.");
            deal(g,find,none,-1);
            expect(g.field().collectibles[0]==held && g.credits()==before+6 && g.personalGifts(actor)->objects[0]==1 && g.exchangeCondition(actor,find,false)=="Well kept","A field find could not be sold back.");
            Verification::prepareTrade(g,actor,80);
            deal(g,cardigan,none,-1);
            // Give Eli another copy through the shop fixture and trade the two copies of one style.
            Verification::prepareTradeSameStyle(g);
            deal(g,cardigan,cardigan,25);
            expect(g.garment(5).soil==80 && g.personalGifts(actor)->clothes[5].soil==3400,"A same-style swap lost a garment or its wear.");
            {
                Game market=g;Verification::bundleStock(market,actor);
                Game::TradeBasket basket;
                basket.give[cardigan]=1;basket.want[Game::exchangeClothes+4]=1;
                basket.give[find]=2;basket.want[find]=2;basket.want[int(Goods::Paper)]=2;
                basket.pay=35;basket.charge=4;
                const auto before=market.credits();
                auto invalid=basket;invalid.give[find]=3;
                const auto clean=market.digest();
                expect(!market.proposeTrade(actor,invalid).accepted && market.digest()==clean,"An invalid bundle partially settled.");
                expect(market.proposeTrade(actor,basket).accepted && market.credits()==before-31 &&
                    market.garment(4).soil==220 && market.personalGifts(actor)->clothes[5].soil==410 &&
                    market.field().carriedCondition.pieces[0]==std::vector<unsigned char>({2,2}) &&
                    market.personalGifts(actor)->condition.pieces[0]==std::vector<unsigned char>({0,1}),
                    "A mixed multi-item settlement lost a garment, credits or a collectible's condition.");
                expect(!market.proposeTrade(actor,basket).accepted,"An already transferred basket was sold twice.");
                auto encoded=basket.encode();
                expect(Game::TradeBasket::decode(encoded).encode()==encoded,"A multi-line trade did not round-trip.");
                auto dry=g;Verification::bundleStock(dry,actor);
                Game::TradeBasket poor;poor.give[find]=1;poor.want[Game::exchangeClothes+4]=1;poor.pay=1;
                auto counter=dry.proposeTrade(actor,poor);
                expect(counter.counter && !counter.accepted && dry.garment(4).state==GarmentState::Missing,
                    "A resident failed to negotiate an underpriced jacket.");
                auto proposal=*counter.counter;
                expect(proposal.pay>poor.pay && dry.proposeTrade(actor,proposal).accepted,"The revised mixed offer failed revalidation.");
            }
            std::cout<<"PASS  Multi-item and cash bundles, item condition, counteroffers, atomic settlement, replay and sound.\n";
            std::cout<<"PASS  Two-sided exchanges, clothing condition, NPC needs, cash, collectibles, replay and distinct finite sound effects.\n";return;
        }
    }
    expect(false,"A reachable trade partner was missing.");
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

void prisonMapCoverage(const std::shared_ptr<Writing>& writing,const std::filesystem::path& save) {
    const auto start=[&](unsigned seed,bool revised=false) {
        Game g(writing,seed,12,false,true,true,true,0,true,true,true,true,true,true,true);
        g.begin();g.encounter(encounterCode(EncounterAction::Enable));g.planAction(planCode(PlanAction::Enable));
        g.fieldAction(fieldCode(FieldAction::Enable));g.fieldAction(fieldCode(FieldAction::LiveClock));
        g.fieldAction(fieldCode(FieldAction::FreeMotion));g.storageAction(storageCommand(StorageAction::Enable));
        g.mapAction(mapCode(revised ? MapMove::EnableRevised : MapMove::Enable));return g;
    };
    auto game=start(12);
    const auto& map=game.prisonMap();
    expect(map.enabled && std::ranges::count(map.rooms,MapRoom::Cell,&PrisonRoom::kind)==inmateCount+1,
        "The prison map did not reserve a real cell for every resident slot.");
    expect(map.floors[0].width>map.floors[1].width && map.floors[0].width!=start(45).prisonMap().floors[0].width,
        "Prison floors should vary by floor and sentence.");
    expect(!game.mapEntryBarrier().empty(),"A cell door was accessible before the first movement.");
    game.advance((game.dailyPlan(0).meals[0].open-480)*game.minuteSteps());
    game.mapAction(mapCode(MapMove::Sneak));
    expect(map.outside && map.floor==map.rooms[0].floor && game.mapRoomAtDoor()==0,"The map did not start beside Eli's door.");
    const auto startAt=map.position;
    game.mapAction(mapCode(MapMove::Steer,galleryRight));game.advance(9);
    expect(map.position.x>startAt.x && map.position.x-startAt.x<galleryUnit,"Map movement jumped an entire tile.");
    game.save(save);
    auto restored=Game::load(writing,save);
    expect(restored.digest()==game.digest(),"Position or roster was lost on mid-walk save and load.");
    restored.advance(12);game.advance(12);
    expect(restored.digest()==game.digest(),"The restored patrol and movement timeline diverged.");
    const auto stair=std::ranges::find_if(map.rooms,[&](const auto& room){return room.kind==MapRoom::Stair && room.floor==map.floor;});
    expect(stair!=map.rooms.end(),"The upper wing was missing a link to ground.");
    const int door=int(stair-map.rooms.begin());
    Verification::mapAt(game,door);game.mapAction(mapCode(MapMove::Enter,door));
    expect(map.eliFeed.action==FeedAction::Stairs && map.pendingRoom==door,"Stairs skipped their camera cue.");
    game.advance(32);
    expect(map.floor==0 && map.outside && game.mapRoomAtDoor()==stair->link,"Taking a stair did not move to the matching landing.");
    Verification::mapAt(game,0);game.mapAction(mapCode(MapMove::Enter,0));game.advance(24);
    expect(!map.outside && map.room<0,"Eli could not return through the open cell door.");
    const auto roomCount=map.rooms.size();
    Verification::mapBuilding(game);
    expect(map.revision==1 && map.rooms.size()==roomCount+1,"A completed construction shift did not open an annex.");
    auto feeds=start(15);
    auto& film=feeds.prisonMap();
    feeds.advance((feeds.dailyPlan(0).meals[0].open-480)*feeds.minuteSteps());
    feeds.mapAction(mapCode(MapMove::Sneak));
    expect(film.eliFeed.action==FeedAction::SlipOut,"Sneaking did not cue the camera.");
    feeds.mapAction(mapCode(MapMove::Enter,0));
    expect(film.outside && film.pendingRoom==0 && film.eliFeed.action==FeedAction::OpenDoor,"The door did not wait for its cue.");
    feeds.advance(7);feeds.save(save);
    auto atDoor=Game::load(writing,save);
    expect(atDoor.digest()==feeds.digest(),"An animated door transition was lost on reload.");
    feeds.advance(17);atDoor.advance(17);
    expect(!film.outside && feeds.digest()==atDoor.digest(),"A pending door transition diverged after reload.");
    feeds.mapAction(mapCode(MapMove::Sneak));
    const auto vault=std::ranges::find(film.rooms,MapRoom::Vault,&PrisonRoom::kind);
    expect(vault!=film.rooms.end(),"Missing vault for key and entry camera checks.");
    const int vaultId=int(vault-film.rooms.begin());
    Verification::mapAt(feeds,vaultId);
    const int find=Verification::mapFindAt(feeds);
    feeds.mapAction(mapCode(MapMove::Collect,find));
    expect(film.eliFeed.action==FeedAction::PickUp,"Collecting a find did not cue the camera.");
    Verification::fillCarry(feeds,storageId(StorageKind::Trade,8),1);
    feeds.mapAction(mapCode(MapMove::Key,vaultId));
    expect(film.eliFeed.action==FeedAction::Unlock && film.pendingRoom==vaultId,"Unlocking did not cue the key animation.");
    feeds.advance(36);
    expect(!film.outside && film.room==vaultId,"The vault was not entered after the key animation.");
    feeds.mapAction(mapCode(MapMove::Sneak));
    expect(film.outside,"Eli could not slip back into the corridor.");
    Verification::mapAt(feeds,vaultId);
    Verification::fillCarry(feeds,storageId(StorageKind::Trade,7),1);
    feeds.mapAction(mapCode(MapMove::Force,vaultId));
    expect(film.eliFeed.action==FeedAction::ForceDoor && film.alarm,"Forced entry did not cue the camera and alert patrol.");
    feeds.mapAction(mapCode(MapMove::Surrender));
    expect(film.eliFeed.action==FeedAction::Surrender && film.outside,"Surrender skipped raising hands.");
    feeds.advance(30);
    expect(!film.outside && film.eliFeed.action==FeedAction::Caught && film.eliFeed.lost(),"Capture left the camera running.");
    auto terminal=start(15);
    terminal.advance((terminal.dailyPlan(0).meals[0].open-480)*terminal.minuteSteps());
    terminal.mapAction(mapCode(MapMove::Sneak));
    Verification::mapDeath(terminal);
    expect(terminal.prisonMap().eliFeed.action==FeedAction::Dead && terminal.prisonMap().eliFeed.lost(),"Death left the camera running.");
    auto recovery=start(15);
    const auto& teamwork=recovery.prisonMap();
    recovery.advance((recovery.dailyPlan(0).meals[0].open-480)*recovery.minuteSteps());
    recovery.mapAction(mapCode(MapMove::Sneak));
    const int porter=2;
    Verification::mapRecoveryCrew(recovery,porter,vaultId);
    Verification::mapAt(recovery,vaultId);
    recovery.advance(5);
    expect(teamwork.actors[porter].feed.action==FeedAction::Unlock && teamwork.actors[porter].entering==vaultId,
        "The teammate with the assigned seal did not play a key animation.");
    const int stock=teamwork.rooms[vaultId].stock;
    recovery.advance(45);
    expect(teamwork.actors[porter].feed.action==FeedAction::PickUp && teamwork.rooms[vaultId].stock==stock-1 &&
        teamwork.actors[porter].cargo==cashFind && !teamwork.objective,
        "The teammate did not collect and hold real stock.");
    recovery.advance(55);
    expect(teamwork.actors[porter].cargo<0 && teamwork.objective && teamwork.haulCredits>0,
        "The teammate did not return the collected stock to the group.");
    std::set<int> heights;
    for(unsigned seed=0;seed<96;++seed) {
        auto layout=start(seed,true);
        const auto& prison=layout.prisonMap();
        heights.insert(int(prison.floors.size()));
        expect(prison.floors[0].width>=170000 &&
            std::ranges::count(prison.rooms,MapRoom::Cell,&PrisonRoom::kind)==inmateCount+1,
            "The expanded prison did not make space for all residents.");
        for(const auto& floor:prison.floors) {
            expect(std::ranges::none_of(floor.chart,[](unsigned char tile){return tile!=0;}),
                "The generator revealed an area before Eli explored.");
            std::set<int> reached;
            std::queue<int> todo;
            todo.push(0);reached.insert(0);
            while(!todo.empty()) {
                const int node=todo.front();todo.pop();
                for(int next:floor.nodes[node].links) if(reached.insert(next).second) todo.push(next);
            }
            expect(reached.size()==floor.nodes.size(),"A prison wing contained an isolated corridor.");
        }
        for(const auto& room:prison.rooms) {
            expect(std::ranges::any_of(prison.floors[room.floor].halls,[&](auto area){return area.contains(room.door);}),
                "A room door had no walkable approach.");
            if(room.kind==MapRoom::Stair)
                expect(prison.rooms[room.link].floor!=room.floor && prison.rooms[room.link].kind==MapRoom::Stair,
                    "A generated stair did not reach another floor.");
        }
        const auto rooms=prison.rooms.size();
        Verification::mapBuilding(layout,false);
        expect(prison.rooms.size()==rooms+1,"An expanded prison ran out of annex sites on the first expansion.");
        for(const auto& floor:prison.floors)
            expect(std::ranges::none_of(floor.chart,[](unsigned char tile){return tile!=0;}),
                "Background construction revealed an unexplored corridor.");
        for(int week=0;week<3;++week) {
            int visits=0;
            for(int day=0;day<7;++day) if(layout.infirmaryHours(week*7+day)) ++visits;
            expect(visits>=2 && visits<=3,"The weekly clinic rota was outside two or three visits.");
        }
    }
    expect(heights==std::set<int>{2,3,4,5},"Every sentence had the same number of levels.");
    auto updated=start(15,true);
    const auto& wings=updated.prisonMap();
    expect(!updated.facilityOpen(PublicPlace::Infirmary),"The new clinic was open during intake hours.");
    const auto consultation=updated.infirmaryHours(0);
    updated.advance((consultation.open-480)*updated.minuteSteps());
    expect(updated.facilityOpen(PublicPlace::Infirmary),"The nurse missed the scheduled clinic.");
    updated.mapAction(mapCode(MapMove::Sneak));
    const auto first=wings.position;
    const auto node=wings.floors[wings.floor].nodes[wings.rooms[0].node].position;
    const bool horizontal=std::abs(node.x-first.x)>std::abs(node.y-first.y);
    updated.mapAction(mapCode(MapMove::Steer,horizontal ? (node.x>first.x ? galleryRight : galleryLeft) :
        (node.y>first.y ? galleryDown : galleryUp)));
    updated.advance(8);
    const int distance=std::abs(wings.position.x-first.x)+std::abs(wings.position.y-first.y);
    expect(distance>625 && distance<1600,"Walking was too slow or jumped a tile on the new map.");
    expect(wings.floors[wings.floor].chartDoors.size()>0 &&
        std::ranges::any_of(wings.floors[wings.floor].chart,[](unsigned char v){return v>0;}),
        "Walking did not update the board.");
    updated.save(save);
    auto newMapReplay=Game::load(writing,save);
    expect(newMapReplay.digest()==updated.digest(),"A new layout or its explored patches changed on reload.");
    Verification::mapTripAlarm(updated);updated.advance(5);
    expect(wings.alarm && wings.line.find("alarm plate")!=std::string::npos,"The new alarm plate did not raise an alarm.");
    auto building=start(15,true);
    const auto oldRooms=building.prisonMap().rooms.size();
    Verification::mapBuilding(building);
    expect(building.prisonMap().revision==1 && building.prisonMap().rooms.size()==oldRooms+1,
        "A construction shift could not open an annex on a generated wing.");
    std::cout<<"PASS  96 seeded prison layouts, connected floors, hidden construction, clinic rota, map replay, traps and camera cues.\n";
}

void operationBoardCoverage(const std::shared_ptr<Writing>& writing,const std::filesystem::path& save) {
    using Move=OperationMove;
    const auto run=[&](Game& game,Move move,int n=0){return game.operationAction(operationCode(move,n));};
    Game round(writing,15,14,false,true,true,true,0,true,true,true,true,true,true,true);
    round.begin();
    round.encounter(encounterCode(EncounterAction::Enable));round.planAction(planCode(PlanAction::Enable));
    round.fieldAction(fieldCode(FieldAction::Enable));round.storageAction(storageCommand(StorageAction::Enable));
    round.mapAction(mapCode(MapMove::EnableRevised));run(round,Move::Enable);
    const auto& map=round.prisonMap();const auto& board=map.board;
    {
        Game booth=round;
        Verification::holdInBooth(booth,45);
        const auto locked=booth.digest();
        const auto reason=booth.operationBoardAccessReason();
        expect(reason.find("holding booth")!=std::string::npos && reason.find(timestamp(booth.confinementEnd(),booth.minuteSteps()))!=std::string::npos,
            "The board omitted the confinement explanation or remaining duration.");
        expect(run(booth,Move::Choose,0)==reason && booth.digest()==locked &&
            booth.prisonMap().board.stage==OperationStage::Empty,"A confined player could mutate the operation board.");
        booth.advance(booth.confinementEnd()-booth.tick());
        expect(!booth.confined() && booth.operationBoardAccessReason().empty(),
            "Planning remained locked after the confinement expired.");
        std::cout<<"PASS  Operation board confinement lock, matching explanation and release.\n";
    }
    round.advance((round.dailyPlan(0).meals[0].open-480)*round.minuteSteps());
    round.mapAction(mapCode(MapMove::Sneak));
    expect(!map.outside,"Eli slipped out without an operation.");
    run(round,Move::Choose,1);
    const int target=int(std::ranges::find(map.rooms,MapRoom::Dining,&PrisonRoom::kind)-map.rooms.begin());
    run(round,Move::Target,target);
    expect(board.target==-1,"An unknown room could be picked as a target.");
    round.mapAction(mapCode(MapMove::Sneak));
    expect(map.outside && board.eliSneakDay==round.calendarDay(),"The first outing didn't spend the daily allowance.");
    round.mapAction(mapCode(MapMove::Leave));round.mapAction(mapCode(MapMove::Sneak));
    expect(!map.outside,"Eli used two outings in one day.");
    round.save(save);
    expect(Game::load(writing,save).digest()==round.digest(),"Version 28 did not replay the first outing.");
    Verification::boardSurvey(round,target);run(round,Move::Target,target);run(round,Move::Advance);
    expect(board.stage==OperationStage::Prepare,"A known target did not unlock preparation.");
    const int actor=2,mask=Game::operationItem(int(OperationTask::FindMask));
    Verification::boardResident(round,actor);
    run(round,Move::Order,actor*16+int(OperationTask::ScoutRoute));
    expect(board.members[actor].order.status==OrderState::Sent,"Order did not wait for its delivery.");
    Verification::boardStore(round,mask);
    run(round,Move::Ship,mask*32+actor);
    expect(!round.storedCount(StorageSite::Team,mask) && !round.operationHas(actor,mask) && board.shipments.size()==1,
        "A queued shipment duplicated or delivered the item immediately.");
    const auto waiting=std::max(board.members[actor].order.contactAt,board.shipments.front().due)-round.tick();
    round.advance(waiting+round.minuteSteps());
    expect(round.operationHas(actor,mask) && board.shipments.empty() &&
        board.members[actor].order.status!=OrderState::Sent,"Delayed delivery or order acknowledgement never completed.");
    round.advance(240*round.minuteSteps());
    expect(board.members[actor].order.status==OrderState::Done || board.members[actor].order.status==OrderState::Failed ||
        board.members[actor].order.status==OrderState::Declined,"The teammate never sent a result.");
    run(round,Move::Advance);
    run(round,Move::Share,actor*128+25);run(round,Move::Share,teamSlot*128+25);
    expect(board.shares[actor]==25 && board.shares[teamSlot]==25 && board.shares[eliSlot]==50,"Changing cuts did not keep their sum at 100.");
    expect(!round.operationBarrier().empty(),"Scouting and final action used the same daily allowance.");
    Verification::boardAvailableTomorrow(round);
    Verification::boardRemovePatrol(round);
    Verification::fillCarry(round,Game::storageKitId(4),1);
    round.mapAction(mapCode(MapMove::Launch));
    expect(map.outside && board.stage==OperationStage::Active,"The prepared raid did not launch.");
    Verification::mapAt(round,target);round.mapAction(mapCode(MapMove::Key,target));round.advance(36);
    expect(map.room==target,"Eli could not enter the selected target.");
    round.mapAction(mapCode(MapMove::Collect,65535));
    expect(map.objective,"Loot from the chosen canteen did not satisfy the objective.");
    round.mapAction(mapCode(MapMove::Sneak));
    Verification::mapAt(round,0);round.mapAction(mapCode(MapMove::Enter,0));round.advance(24);
    expect(board.stage==OperationStage::Result && board.summary.find("Haul divided")!=std::string::npos,
        "The crew didn't receive a loot settlement.");
    run(round,Move::Choose,0);
    const int gate=int(std::ranges::find(map.rooms,MapRoom::Gate,&PrisonRoom::kind)-map.rooms.begin());
    const int service=int(std::ranges::find(map.rooms,MapRoom::ServiceExit,&PrisonRoom::kind)-map.rooms.begin());
    Verification::boardSurvey(round,gate);run(round,Move::Target,gate);
    run(round,Move::Advance);run(round,Move::Advance);
    Verification::boardAvailableTomorrow(round);
    Verification::fillCarry(round,Game::storageKitId(4),1);
    Verification::boardSkipSweep(round);
    round.mapAction(mapCode(MapMove::Launch));
    expect(map.outside && !board.loot && map.operation==0,"The jailbreak did not launch from the same board.");
    Verification::mapAt(round,service);round.mapAction(mapCode(MapMove::Key,service));
    expect(map.pendingRoom<0,"An unselected boundary let Eli escape.");
    Verification::mapAt(round,gate);round.mapAction(mapCode(MapMove::Enter,gate));round.advance(24);
    expect(round.phase()==Phase::Escaped && board.stage==OperationStage::Result,
        "The selected exit didn't end the sentence in victory.");
    std::cout<<"PASS  Operation stages, daily allowance, save replay, delayed orders and shipments, percentage splits, loot return and jailbreak victory.\n";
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
    modern(writing,saves); dailyVariety(writing,saves); workEmergencies(writing,saves); stagedCare(writing,saves); progressionAndEnvironment(writing,saves); renovations(writing,saves); medicalReports(writing,saves); balancedWorkAndCare(writing,saves); expandedEconomy(writing,saves); communalPrison(writing,saves); communityPrison(writing,saves); prisonServices(writing,saves); clinicAndTravel(writing,saves); dailyApplications(writing,saves); optionalShowerSupplies(writing,saves); queuedActivities(writing,saves); refinedServices(writing,saves); morningRegistration(writing,saves); tougherSurvival(writing); newRoutines(writing,saves); wingEncounters(writing,saves); plannedOperations(writing,saves); fieldSessions(writing,saves); marketAndFoley(writing,saves); liveGalleries(writing,saves); freeGalleryMovement(writing,saves); sharedStorageAndOrders(writing,saves); occasionalBids(writing,saves); socialVisits(writing,saves); escapeScenarios(writing,saves); deathSentences(writing,saves);
    tradeTableCoverage(writing,saves);
    prisonMapCoverage(writing,saves);
    operationBoardCoverage(writing,saves);
    return 0;
} catch(const std::exception& e) {
    std::cerr<<"FAIL  "<<e.what()<<'\n';
    return 1;
}
