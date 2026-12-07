#include "sim.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
#include <queue>
namespace wd {
namespace {
using E=EncounterAction;
constexpr std::array<std::string_view,mazeHeight> map{
    "###################",
    "#...#....1....#..X#",
    "#.#.#.###.###.#.#.#",
    "#.#...#...#...C.#.#",
    "#.###.#.#.#.###.#.#",
    "#2..C...#...~...3.#",
    "#.###.#####.###.#.#",
    "#...#...!...#...#.#",
    "#.#.#.###.#.#.###.#",
    "#...~.....#.......#",
    "###################"};
static_assert([]{for(auto row:map) if(row.size()!=mazeWidth) return false;return true;}());
constexpr std::array<int,4> delta{-mazeWidth,1,mazeWidth,-1};
unsigned signature(unsigned seed,int actor,int generation) {
    unsigned v=seed+unsigned(actor+1)*2654435761u+unsigned(generation)*668265263u;
    v^=v>>15;v*=2246822519u;return v^(v>>13);
}
int distance(int a,int b,int width){return std::abs(a%width-b%width)+std::abs(a/width-b/width);}
}
char Game::mazeTile(int cell) const {
    if(plan_.live) return cell>=0 && cell<int(plan_.tiles.size()) ? plan_.tiles[cell] : '#';
    if(cell<0 || cell>=mazeWidth*mazeHeight) return '#';
    const int x=cell%mazeWidth,y=cell/mazeWidth;
    return map[escapeRoute_==2 ? mazeHeight-1-y : y][escapeRoute_==1 ? mazeWidth-1-x : x];
}
int Game::crewCount() const {
    int count=0;
    for(int id=0;id<inmateCount;++id) {
        const auto& c=communityState_.contacts[id];
        if(c.onRoster && prison_.people[id].alive() && encounters_.crew[id]==c.generation+1) ++count;
    }
    return count;
}
int Game::escapeKit(int route) const {
    if(route==0) return int(stock(2)>0)+2*int(tradeStock(3)>0);
    if(route==1) {
        if(!field_.enabled) return int(stock(4)>0)+std::min(3,crewCount());
        auto members=teamRoster();int ready=0;
        for(int id:members) if(id!=eliSlot && deployable(id) && field_.survey==field_.surveyDraft) ++ready;
        return int(stock(4)>0)+std::min(3,ready);
    }
    return int(personalStock(Goods::Balm)>0)+2*int(tradeStock(7)>0)+int(std::any_of(encounters_.gear.begin(),encounters_.gear.begin()+5,[](int units){return units>0;}));
}
std::string Game::kitDescription(int route) const {
    constexpr std::array descriptions{"Puzzle book or test badge","Harmonica and recruited companions","Balm, restricted board or fighting gear"};
    return std::string(descriptions[std::clamp(route,0,2)])+"  /  "+std::to_string(escapeKit(route))+" extra shields";
}
bool Game::proposesEscape(int actor) const {
    if(actor<0 || actor>=inmateCount) return false;
    const auto& c=communityState_.contacts[actor];
    return c.onRoster && c.courage>=64 && c.regard>=0 && (unsigned(calendarDay())+signature(seed_,actor,c.generation))%5==0 &&
        encounters_.crew[actor]!=c.generation+1;
}
std::string Game::greeting(int actor) const {
    const auto& c=communityState_.contacts.at(actor);
    if(proposesEscape(actor)) return "There's a place on our team. Before you say yes, ask me what we're bringing.";
    constexpr std::array<std::array<const char*,3>,6> lines{{
        {"Sit down. Have you eaten yet?","Here, take the good end of the bench.","You look like you could use a friendly face."},
        {"Time I have. What are you offering?","Let's hear both sides of the deal.","I'll listen. I might even say yes."},
        {"Who's asking?","Say what you mean, then let me think.","Some things don't belong in the corridor."},
        {"Out with it. I've got a shift.","I heard you the first time.","This has been a long day. Go easy."},
        {"Did you hear what happened at breakfast?","I've been meaning to ask you something.","You always seem to turn up with news."},
        {"We can talk here, if it's quick.","Give me a minute. Crowds wear me out.","I'm listening. Keep your voice down."}
    }};
    if(isWarden(actor) && c.honesty>=77 && c.regard<45) return "I'll answer a fair question. Keep your credits in your pocket.";
    return lines[c.personality][(calendarDay()+c.requests+actor)%3];
}
int Game::gearAvailable(int actor,int item) const {
    if(actor<0 || actor>=actorCount || item<0 || item>=int(arenaGear.size())) return 0;
    const auto& c=communityState_.contacts[actor];
    unsigned value=signature(seed_+item*97,actor,c.generation);
    const int initial=(value%arenaGear[item].rarity==0) ? (item==5 ? 2+(value/17)%3 : 1) : 0;
    return initial-(encounters_.vendorGeneration[actor]==c.generation+1 ? encounters_.sold[actor][item] : 0);
}
int Game::combatGear(int item) const {
    const int personal=plan_.live && field_.clock.motion.enabled ? galleryPack(eliSlot).tools[item] : encounters_.gear[item];
    const int carried=storageEnabled() ? storedCount(StorageSite::Carry,storageId(StorageKind::Gear,item)) : 0;
    return personal+carried+(plan_.live ? plan_.members[eliSlot].kit[6+item] : 0);
}
int Game::rivalGear(int actor) const {
    for(int i=4;i>=0;--i) if(gearAvailable(actor,i)>0 && (i<3 || gearAvailable(actor,5)>0)) return i;
    return -1;
}
std::string Game::trainingBarrier(int station) const {
    bool gym=prison_.place==PublicPlace::Gym;
    if(station<0 || station>2 || (!gym && prison_.place!=PublicPlace::Cell) || shopping() || confined() || isJob(shift_.job))
        return "Visit the gym or the equipment in Eli's cell.";
    if(!gym && ((!installed(CellUpgrade::Training) && !encounters_.cellEquipment) ||
        (station>0 && !(encounters_.cellEquipment&(1<<(station-1)))))) return "This set needs its own equipment.";
    if(encounters_.trainingEnd || task_.request.id || pending_ || visit_.stage!=Stage::Idle || escapeRoute_>=0 || exitSceneProgress()<1)
        return "Finish the current activity first.";
    if(need(Need::Stamina)<1000) return "Eli needs a rest before another set.";
    return {};
}
void Game::updateTraining() {
    auto& e=encounters_;
    const bool available=prison_.place==PublicPlace::Gym || (prison_.place==PublicPlace::Cell && (installed(CellUpgrade::Training) || e.cellEquipment));
    if(int(prison_.place)!=e.trainingPlace || !available || confined() || shift_.job!=Action::Count || service_.destination>=0 || task_.request.id || visit_.stage!=Stage::Idle) {
        e.trainingEnd=0;e.trainingStation=-1;return;
    }
    if(tick_<e.trainingEnd) return;
    e.strength+=e.trainingStation+1;
    auto& motion=field_.clock.motion;
    if(motion.enabled) {
        motion.endurance=std::min(60,motion.endurance+1+(e.trainingStation==1));
        motion.recovery=std::min(60,motion.recovery+1+(e.trainingStation==0));
    }
    relief(Need::Stamina,-480-e.trainingStation*160);relief(Need::Hydration,-180);relief(Need::Novelty,540);
    subtitle_={"","Eli",e.strength>=6 ? "That combination feels steadier now." : "A little stronger than when I started.",tick_+190};
    if(motion.enabled) subtitle_={"","Eli",e.trainingStation==0 ?
        "My breathing settles sooner between sets." : "I can keep up the pace for longer now.",tick_+190};
    e.trainingEnd=0;e.trainingStation=-1;
}
void Game::endMaze(bool caught) {
    auto& e=encounters_;
    if(!caught && lawfulSurvey()) {concludeField(true);return;}
    if(field_.clock.enabled) patrolRuling();
    if(plan_.live) {if(field_.enabled) observeField();settleCrew(false);plan_.live=false;caught=true;}
    if(field_.survey) {plan_.kind=field_.kindBefore;field_.survey=false;}
    if(field_.enabled) {field_.haul={};field_.haulCondition={};}
    e.maze=false;e.duel=-1;e.guardIndex=-1;
    if(caught) {
        if(deathSentence_) {log(Kind::EscapeReturned,{},escapeRoute_);if(plan_.enabled) applySanction(2);}
        else {int extra=2+escapeRoute_*2+int(socialRandom(3));days_=std::min(9999,days_+extra);log(Kind::Extension,{},extra);}
        relief(Need::Stamina,-850);
    } else log(Kind::Withdrew);
    nextEscape_=tick_+1440*minuteSteps();escapeDecision_=-1;escapeRoute_=-1;
    subtitle_={"","Duty desk",caught && plan_.enabled ? "Eli is back in custody. "+plan_.notice : caught ? "The attempt ended in custody. The ruling is in the event log." : "The attempt was called off.",tick_+210};
}
void Game::mazeTurn(int direction) {
    auto& e=encounters_;
    const int width=mapWidth();const std::array steps{-width,1,width,-1};
    const int next=direction<4 ? e.cell+steps[direction] : e.cell;
    if(mazeTile(next)=='#') {if(field_.clock.enabled) {field_.clock.direction=4;mazeTurn(4);}return;}
    e.lastBeat=tick_;++e.turn;
    if(next!=e.cell) {e.trail[2]=e.trail[1];e.trail[1]=e.trail[0];e.trail[0]=e.cell;}
    e.cell=next;
    const char tile=mazeTile(next);
    if(!field_.clock.enabled) e.line="The officers are making their rounds.";
    else if(!field_.clock.motion.enabled && (e.turn==1 || e.turn%16==0)) {
        constexpr std::array openLines{"Day pass in effect. A porter nods at the register.","The gallery hums with conversation.","A visitor points out a painted landmark.","The indicator above the gate reads OPEN.","The duty clerk has put the hazard lamps to sleep.","A clean chart is worth taking home."};
        constexpr std::array closedLines{"The echo reaches the end of the gallery first.","Somewhere beyond the wall a clock strikes.","A patrol badge catches a little light.","The floor numbers change colour at the junction.","The sign on the wall is older than the paint.","The radio goes quiet for a moment."};
        e.line=(lawfulSurvey() ? openLines : closedLines)[(seed_+e.turn/16+plan_.kind)%6];
    }
    if(tile>='1' && tile<='3') e.seals|=1<<(tile-'1');
    const bool freeMovement=field_.clock.motion.enabled;
    if(field_.enabled && !freeMovement && (!lawfulSurvey() || tile<'a' || tile>'a'+cashFind)) mapDiscovery(next);
    if(plan_.live) {crewTurn();revealMap();}
    if(freeMovement && finishGalleryExit()) return;
    if(!freeMovement && !field_.survey && tile=='X' && e.seals==7) {
        const bool waiting=plan_.live && std::any_of(plan_.members.begin(),plan_.members.begin()+inmateCount,[](const CrewOrder& m){return m.cell>=0 && m.state==0;});
        if(!waiting) {
            if(plan_.live) resolveOperation(true);else {e.maze=false;finish(Phase::Escaped);}
            return;
        }
        e.line="The exit is open. Wait for the crew or leave now.";
    }
    if(tile=='X' && e.seals!=7) e.line="The exit still needs three different seals.";
    if(freeMovement) {
        assessGalleryHazard();
        if(!e.maze) return;
    }
    if(!freeMovement && !(field_.clock.enabled && visitorHours(plan_.kind)) &&
        (tile=='~' || (tile=='!' && e.turn%3!=0) || (tile=='%' && e.turn%2==0))) {
        if(e.shields>0) {--e.shields;e.line="A shield absorbed the hazard.";}
        else {health_=std::max(0,health_-420);e.line="The hazard took a little of Eli's health.";}
    }
    if(!health_) {log(Kind::EscapeDeath);finish(Phase::Dead);e.maze=false;return;}
    // The board is small enough to plot a shortest path to a search target each turn.
    const int hour=int((480+tick_/minuteSteps())%1440)/60;
    const int view=field_.enabled ? (hour>=6 && hour<19 ? 7 : 3)+std::min(3,activeCrewSize()-1) : 5;
    for(int i=0;i<int(e.guards.size());++i) {
        auto& g=e.guards[i];if(g.actor<0) continue;
        if(g.waiting>0) {--g.waiting;continue;}
        bool sight=distance(g.cell,next,width)<=1;
        for(int step:steps) for(int j=1;j<=view+std::min(4,fieldSecurity()/2) && mazeTile(g.cell+j*step)!='#';++j)
            if(g.cell+j*step==next) sight=true;
        if(!lawfulSurvey() && (sight || (!(field_.clock.enabled && visitorHours(plan_.kind)) && (tile=='C' || tile=='@' || (tile=='$' && e.turn%3==0))))) {if(field_.enabled) observeField();g.target=next;g.alert=6;e.line=sight ? "Spotted! An officer is chasing Eli." : "Camera flash! Patrols are searching the marked square.";}
        if(field_.clock.enabled && e.turn%2 && g.cell!=next && !(freeMovement && g.alert)) continue;
        if(g.cell!=next && (e.turn+i)%(3+std::min(5,fieldSecurity()/2))!=0) {
            int move=-1;
            if(field_.enabled && !g.alert) g.target=fieldPatrolGoal(i);
            if((g.alert || field_.enabled) && g.cell!=g.target) {
                std::vector<int> cost(width*mapHeight(),-1);
                std::queue<int> q;q.push(g.target);cost[g.target]=0;
                while(!q.empty()) {
                    int p=q.front();q.pop();
                    for(int d:steps) if(mazeTile(p+d)!='#' && cost[p+d]<0) {cost[p+d]=cost[p]+1;q.push(p+d);}
                }
                for(int d=0;d<4;++d) if(mazeTile(g.cell+steps[d])!='#' && cost[g.cell+steps[d]]==cost[g.cell]-1) {move=d;break;}
            } else {
                for(int offset:{0,1,3,2}) {
                    int d=(g.heading+offset)%4;
                    if(mazeTile(g.cell+steps[d])!='#') {move=d;break;}
                }
            }
            if(move>=0) {g.cell+=steps[move];g.heading=move;}
        }
        if(g.alert>0) --g.alert;
        if(lawfulSurvey() || g.cell!=next) continue;
        if(e.shields>0) {--e.shields;g.waiting=4;e.line=field_.clock.enabled ? "A shield stopped the patrol for a moment." : "A shield bought Eli a few turns.";continue;}
        if(field_.clock.enabled) {field_.clock.direction=4;field_.clock.opponentAt=tick_+48;field_.clock.strikeAt=tick_;}
        if(freeMovement) stopGallery();
        e.duel=g.actor;e.guardIndex=i;e.rivalHP=11+escapeRoute_*2;e.round=0;e.damageDealt=0;e.charges=0;e.line="An officer intercepted Eli. Choose a response.";return;
    }
}
void Game::startSocialDuel(int actor) {
    if(atlas_.outside || atlas_.room>=0) {mapFeed(FeedAction::Fight,actor);mapFeed(FeedAction::Fight,-1,actor);}
    auto& e=encounters_;const auto& c=communityState_.contacts[actor];
    e.duel=actor;e.rivalHP=9+c.courage/12+(isWarden(actor) ? 4 : 0);e.round=0;e.damageDealt=0;e.charges=0;e.guardIndex=-1;
        e.line=personName(actor)+" squares up. You can still step away.";
}

void Game::fightRound(int move) {
    auto& e=encounters_;
    const int actor=e.duel;
    if(move==3) {
        if(e.maze) {endMaze(true);return;}
        if(e.damageDealt) resolveConfrontation(actor,true,e.damageDealt*145);
        else setContactRegard(actor,-3);
        e.duel=-1;e.line="Both of you stepped back.";contactLabel_=personName(actor);contactLine_=e.line;return;
    }
    if(atlas_.outside && isWarden(actor) && (move==0 || move==2 || (move>=4 && move<=8)))
        mapRaiseAlarm("The officer called for armed support after being attacked.",true);
    ++e.round;
    if(e.maze && field_.clock.enabled) field_.clock.reported=true;
    int impact=2+std::min(4,e.strength/4);
    if(atlas_.outside || atlas_.room>=0) {mapFeed(FeedAction::Fight,actor);mapFeed(FeedAction::Fight,-1,actor);}
    if(move==1) impact=1;
    if(move==2) impact+=3;
    if(move==9) impact+=e.charges ? 8 : 2;
    if(move==10) impact+=5;
    if(move>=4 && move<=8) {int item=move-4;impact+=arenaGear[item].power;if(item>=3) {if(plan_.live && plan_.members[eliSlot].kit[11]) --plan_.members[eliSlot].kit[11];
        else if(plan_.live && field_.clock.motion.enabled && field_.clock.motion.eli.pack.tools[5]) --field_.clock.motion.eli.pack.tools[5];
        else if(storageEnabled() && storedCount(StorageSite::Carry,storageId(StorageKind::Gear,5)))
            takeStored(StorageSite::Carry,storageId(StorageKind::Gear,5));
        else --e.gear[5];}}
    if(e.charges && move!=1) impact+=2;
    e.charges=move==1;
    e.damageDealt+=impact;e.rivalHP-=impact;
    if(e.rivalHP<=0) {
        e.duel=-1;
        if(e.maze) {
            auto& guard=e.guards[e.guardIndex];
            if(move>=7 && move<=8 && e.rivalHP < -3 && socialRandom(100)<32) {
                communityState_.contacts[actor].onRoster=false;++communityState_.staffChanges;
                guard.actor=-1;log(Kind::OfficerDied);e.line="The officer is down. The rest of the patrol is on alert.";
                for(auto& other:e.guards) {other.alert=8;other.target=e.cell;}
            } else {guard.waiting=6;e.line=field_.clock.enabled ? "The officer is winded. The incident report stays open." : "The lane is clear for six turns.";}
            e.guardIndex=-1;
        }
        else {resolveConfrontation(actor,true,e.damageDealt*155);e.line=contactLine_;if(!health_) finish(Phase::Dead);}
        return;
    }
    if(e.maze && field_.clock.enabled) {e.line=move==1 ? "Brace held. Watch the patrol clock." : "Contact. The patrol report is open.";return;}
    const int rival=rivalGear(actor);
    const bool usesGear=rival>=0 && (e.round+actor)%3==0;
    if(usesGear && rival>=3) {
        if(e.vendorGeneration[actor]!=communityState_.contacts[actor].generation+1) {
            e.vendorGeneration[actor]=communityState_.contacts[actor].generation+1;e.sold[actor]={};
        }
        ++e.sold[actor][5];
    }
    const int hit=(move==1 || move==10 ? 105 : 360)+(usesGear ? arenaGear[rival].power*75 : 0)+(e.round%4)*65;
    health_=std::max(0,health_-hit);
    e.line=usesGear ? personName(actor)+" used "+arenaGear[rival].name+"." : move==1 ? "Eli braced and absorbed most of the reply." : "Eli took a hit. It is his turn again.";
    if(!health_) {decisiveDamage_=hit;if(e.maze) log(Kind::EscapeDeath);e.maze=false;e.duel=-1;finish(Phase::Dead);}
}
void Game::encounter(int code) {
    if(!operations_ || phase_!=Phase::Playing || code<0 || code>=encounterCode(E::Count)) return;
    auto& e=encounters_;const auto action=E(code/16384);const int value=code%16384;
    const int actor=action==E::BuyGear || action==E::Barter ? value/64 : value;
    const int item=value%64;
    auto record=[&]{e.used=true;input_.push_back({tick_,Action::Count,32,code});};
    if(action==E::Enable) {if(!e.used && !value) record();return;}
    if(action==E::StopTraining) {if(e.trainingEnd && !value) {record();e.trainingStation=-1;e.trainingEnd=0;}return;}
    if(action==E::FitGym) {
        if(!shopping() || value>1 || ((unsigned(e.cellEquipment)|storage_.gymOrders)&(1u<<value)) || credits_<(value ? 36 : 17)) return;
        record();int price=value ? 36 : 17;credits_-=price;prison_.wallet+=price;
        if(storageEnabled()) storage_.gymOrders|=1u<<value;
        else e.cellEquipment|=1<<value;
        subtitle_={"","Shopkeeper",storageEnabled() ? "The equipment is paid for. The installation crew will set it up." : "The equipment is yours. We'll put it beside your mat.",tick_+180};
        return;
    }
    if(action==E::Swap) {
        int seller=value/256,offer=(value/16)%16,wanted=value%16;
        if(!contactPresent(seller) || offer==wanted || e.maze || e.duel>=0) return;
        record();auto& buyer=communityState_.contacts[seller];
        if(!personalStock(Goods(offer))) {setContactRegard(seller,-5);contactSpeech(seller,"false_offer");return;}
        if(!buyer.possessions[wanted]) {contactSpeech(seller,"no_stock");return;}
        const bool needed=isWarden(seller) ? buyer.energy<45 : prison_.people[seller].hunger<5200;
        const bool rare=wanted==int(Goods::WorkshopToken) || wanted==int(Goods::ShiftVoucher);
        if(buyer.possessions[offer]>=2 || (needed && wanted<3 && offer>=3) ||
            (rare && offer<4 && buyer.regard<30) || personalStock(Goods(wanted))>=personalLimit(Goods(wanted))) {
            contactSpeech(seller,"unwanted");return;
        }
        transferGood(seller,Goods(offer),-1);transferGood(seller,Goods(wanted),1);
        log(Kind::PersonalExchange,{},seller);setContactRegard(seller,3);contactSpeech(seller,"trade_complete");return;
    }
    if(action==E::Round) {
        if(e.duel<0 || value>10 || (value==9 && e.strength<12) || (value==10 && e.strength<20) || (value==2 && e.strength<6) || (value>=4 && value<=8 && (combatGear(value-4)==0 || (value>=7 && !combatGear(5))))) return;
        if(e.maze && field_.clock.enabled && value!=3 && tick_<field_.clock.strikeAt) return;
        if(e.maze && field_.clock.enabled) field_.clock.strikeAt=tick_+15;
        record();fightRound(value);return;
    }
    if(e.duel>=0) return;
    if(action==E::StartMaze) {
        if(e.maze || escapeRoute_<0 || escapeDecision_>=0 || value!=0) return;
        record();e.maze=true;e.lastBeat=tick_;e.turn=0;e.seals=0;e.shields=1+escapeKit(escapeRoute_);e.guardIndex=-1;
        if(plan_.enabled) {generateOperation();return;}
        auto place=[&](int x,int y){return (escapeRoute_==2 ? mazeHeight-1-y : y)*mazeWidth+(escapeRoute_==1 ? mazeWidth-1-x : x);};
        e.cell=place(1,9);e.guards={ArcadeGuard{place(7,1),1},ArcadeGuard{place(11,5),2},ArcadeGuard{place(17,9),0}};
        e.trail.fill(e.cell);
        int assigned=0;
        for(int id=inmateCount;id<actorCount && assigned<3;++id) if(communityState_.contacts[id].onRoster) e.guards[assigned++].actor=id;
        e.line="Collect the three brass seals, then reach the green exit.";return;
    }
    if(action==E::Steer) {
        auto& motion=field_.clock.motion;
        if(!e.maze || !motion.enabled || value>31 || motion.keys==value) return;
        record();motion.keys=value;
        return;
    }
    if(action==E::Move || action==E::Withdraw) {
        const std::array moves{-mapWidth(),1,mapWidth(),-1};
        if(action==E::Move && field_.clock.motion.enabled) return;
        if(!e.maze || (action==E::Move ? value>4 || (value<4 && mazeTile(e.cell+moves[value])=='#') : value!=0)) return;
        if(action==E::Move && field_.clock.enabled && field_.clock.direction==value) return;
        record();if(action==E::Move && field_.clock.enabled) field_.clock.direction=value;
        else if(action==E::Move) mazeTurn(value);else endMaze(false);
        return;
    }
    if(e.maze) return;
    if(action==E::Train) {
        if(!trainingBarrier(value).empty()) return;
        const bool gym=prison_.place==PublicPlace::Gym;
        record();
        int ahead=0;
        if(gym) for(int id:scenePeople()) if(!isWarden(id) && gymStation(id)==value) ++ahead;
        e.trainingPlace=int(prison_.place);e.trainingStation=value;e.trainingStart=tick_+ahead*4*minuteSteps();
        e.trainingEnd=e.trainingStart+(8+4*value)*minuteSteps();
        subtitle_={"","Eli",e.trainingStart>tick_ ? "Someone's finishing a set. I'll wait my turn." : "I've got the station. Time to train.",tick_+160};return;
    }
    if(!contactPresent(actor)) return;
    auto& c=communityState_.contacts[actor];
    auto say=[&](std::string words){contactLabel_=personName(actor);contactLine_=std::move(words);subtitle_={"",contactLabel_,contactLine_,tick_+230};};
    if(action==E::Fight) {
        if(!communityBarrier(CommunityAction::Talk,actor,0).empty()) return;
        record();startSocialDuel(actor);return;
    }
    if(action==E::BuyGear || action==E::Barter) {
        if(item>=int(arenaGear.size())) return;
        record();
        if(gearAvailable(actor,item)<=0) {say("I don't have a spare one.");return;}
        const int price=gearPrice(actor,item);
        if(action==E::BuyGear && credits_<price) {say("Come back when you can cover "+std::to_string(price)+" credits.");return;}
        if(action==E::Barter && (item>=3 || !personalStock(Goods::ShiftVoucher))) {say("For that deal I'd need something else.");return;}
        if(action==E::BuyGear) {credits_-=price;(isWarden(actor) ? c.credits : prison_.people[actor].earnings)+=price;}
        else transferGood(actor,Goods::ShiftVoucher,-1);
        if(e.vendorGeneration[actor]!=c.generation+1) {e.sold[actor]={};e.vendorGeneration[actor]=c.generation+1;}
        ++e.sold[actor][item];++e.gear[item];log(Kind::PersonalExchange,{},actor);setContactRegard(actor,2);say("That's yours now. We square?");return;
    }
    if(action!=E::AskPlan && action!=E::Invite && action!=E::ShowKit) return;
    record();
    if(isWarden(actor)) {contactSpeech(actor,c.regard>55 ? "crew_friend" : "crew_staff");return;}
    const int evidence=escapeKit(0)+escapeKit(2)+int(stock(4)>0)+int(std::any_of(e.gear.begin(),e.gear.begin()+5,[](int n){return n>0;}));
    const bool capital=capitalResident(actor);
    if(action==E::ShowKit) {
        if(evidence) e.proven[actor]=c.generation+1;
        std::string proof;
        auto list=[&](const char* name){if(!proof.empty()) proof+=", ";proof+=name;};
        for(int i:{2,4,9}) if(stock(i)) list(properties[i].name);
        for(int i:{3,7}) if(tradeStock(i)) list(tradeItems[i].name);
        for(int i=0;i<5;++i) if(e.gear[i]) list(arenaGear[i].name);
        contactSpeech(actor,proof.empty() ? "crew_empty" : "crew_proof",proof.empty() ? "" : "I can see what you brought: "+proof+".");return;
    }
    if(action==E::AskPlan) {
        const int gear=rivalGear(actor);
        std::string opener=capital ? "I've got a date with the execution desk. I'll take the risk." : proposesEscape(actor) ? "Yes, I meant the invitation." : c.courage<52 ? "I haven't agreed to go anywhere." : "I'd consider going with a group.";
        say(opener+(gear>=0 ? std::string(" I have a ")+arenaGear[gear].name+"." : " I could lend the group a shield.")+" What are you bringing?");return;
    }
    if(e.crew[actor]==c.generation+1) {contactSpeech(actor,"crew_known");return;}
    if(c.courage+c.regard+(capital ? 42 : 0)+(e.proven[actor]==c.generation+1 && evidence ? 32 : 0)+(proposesEscape(actor) ? 35 : 0)<90) {
        contactSpeech(actor,c.regard<0 ? "crew_distrust" : "crew_no");return;}
    if(plan_.enabled) {
        if(!crewCount() && proposesEscape(actor) && (!atlas_.board.enabled ||
            atlas_.board.stage==OperationStage::Empty || atlas_.board.stage==OperationStage::Result))
            plan_.leader=actor;
        auto& m=plan_.members[actor];m={};m.generation=c.generation+1;m.role=c.courage>=66 ? int(Duty::Scout) : c.personality==0 ? int(Duty::Carry) : int(Duty::Recover);m.review=tick_+minuteSteps()*9;
        if(plan_.leader==actor) {
            plan_.method=1;plan_.assignedTask=2;plan_.members[eliSlot].role=2;
            if(c.possessions[int(Goods::Thread)]>0) {--c.possessions[int(Goods::Thread)];++plan_.members[eliSlot].kit[1];}
            plan_.notice=personName(actor)+" wants Eli to recover seals. Check the plan board.";
        }
    }
    if(field_.enabled) {
        if(!crewCount()) plan_.method=1;
        auto& member=field_.members[actor];member={};member.generation=c.generation+1;++field_.revision;member.briefed=field_.revision;
    }
    e.crew[actor]=c.generation+1;contactSpeech(actor,capital ? "crew_urgent" : "crew_ready");
}
bool Game::capitalResident(int actor) const {
    return actor>=0 && actor<inmateCount && signature(seed_,actor,communityState_.contacts[actor].generation)%13==0;
}
}
