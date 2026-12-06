#include "sim.hpp"
#include <algorithm>
#include <numeric>

namespace wd {
namespace {
using F=FieldAction;
constexpr int goodsCount=int(Goods::Count), clothingStart=goodsCount, objectStart=goodsCount+garmentCount;
constexpr std::array sectors{"Lantern","Mosaic","Bell","Orchard"};
unsigned draw(unsigned n) {
    n^=n>>16;n*=0x7feb352du;n^=n>>15;n*=0x846ca68bu;return n^(n>>16);
}
std::string timeLabel(int minute) {
    return std::to_string(minute/60)+":"+(minute%60<10 ? "0" : "")+std::to_string(minute%60);
}
}
std::string Game::fieldVoice(int id,int subject) {
    static constexpr const char* lines[6][8]{
        {"Let me say that back.","Hang on, I'm writing this down.","I had the old sheet. Start again?","I'll remember. Say the last part once more.",
         "That explains the names on the board.","Good thing you caught me before my shift.","Right. My name goes on that line.","I hear you. No more crossed wires."},
        {"For me? You remembered.","Give me a second. I want to put it somewhere safe.","That's the first decent surprise today.","Thanks. Someone once gave me one just like it.",
         "You could've kept it. I appreciate that.","That'll see some use, believe me.","Here, shake on it. Thank you.","You have a funny way of making a bad day better."},
        {"I can put that on after laundry.","Looks like my size. Did you guess?","Someone even looked after the seams.","One less morning waiting for the laundry cart.",
         "I'll fold it properly. I know what these cost.","That's a change from my usual outfit.","I could use a spare. Thank you.","Feels good to have a choice about what I wear."},
        {"Keep it for now.","I couldn't make use of another.","Someone further down the wing might need it.","My shelf's already full.",
         "I appreciate the offer. Try me another day.","I have enough of those, honestly.","Look after it yourself for a while.","I'd only end up giving it away."},
        {"I'll tell you what I heard.","That's how it was told to me.","The pencil marks were hard to read.","Somebody had already crossed out half the page.",
         "This was today's sheet, as far as I could tell.","I can't promise it hasn't changed.","You might want a second opinion.","Write this down before I forget."},
        {"I did the walk too.","I counted it twice.","You read a different deal out loud.","Don't put my name down for that again.",
         "Remember who carried the bag.","I thought we'd settled this at the table.","Look me in the eye and count it again.","You remembered your own share just fine."}
    };
    auto& used=field_.voiceUses[id][subject];
    const unsigned start=draw(seed_+unsigned(id)*37u+communityState_.contacts[id].generation*11u+subject*83u);
    return lines[subject][(start+3*used++)%8];
}
int Game::inspectionMinute(int id) const {
    const unsigned roll=draw(seed_^unsigned(calendarDay()+1)*73939u^unsigned(id+1)*23461u);
    if(sealOfficer()<0 || roll%100>=52) return -1;
    return roll%11 ? 390+int((roll/71)%740) : int((roll/79)%240);
}
int Game::patrolSector(int guard,int leg) const {
    const int version=plan_.live ? field_.deploymentHeat : field_.heat;
    int target=!plan_.live && field_.surveyDraft ? 0 : plan_.kind;
    unsigned key=draw(seed_+unsigned(version)*7177u+unsigned(guard+1)*1483u+target*463u);
    return int((key%4+leg*(1+(key/9)%3))%4);
}
int Game::fieldPatrolGoal(int guard) const {
    return field_.stops[guard][((encounters_.turn/30)+guard)%2];
}
int Game::activeCrewSize() const {
    return int(std::count_if(plan_.members.begin(),plan_.members.end(),[](const CrewOrder& m){return m.cell>=0 && !m.state;}));
}
bool Game::deployable(int id) const {
    if(!field_.enabled || id==eliSlot) return true;
    const auto& m=field_.members[id];
    return (!plan_.live || field_.survey==field_.surveyDraft) && m.invited && m.briefed==field_.revision && !prison_.people[id].penalty && actorMovement(id).activity!=ActorRoutine::Working;
}
bool Game::briefable(int id) const {
    return contactPresent(id) || (field_.meeting && std::ranges::find(field_.present,id)!=field_.present.end());
}
std::string Game::surveyBarrier() const {
    if(!field_.enabled || phase_!=Phase::Playing) return "A sentence must be in progress.";
    if(field_.payout) return "Divide the previous haul first.";
    if(plan_.live || encounters_.duel>=0 || escapeRoute_>=0 || atWork() || marketStage_==MarketStage::Entering || marketStage_==MarketStage::Leaving ||
        confined() || shift_.job!=Action::Count || pending_ || task_.request.id || visit_.stage!=Stage::Idle ||
        exitSceneProgress()<1 || encounters_.trainingEnd || theft_.item>=0) return "Finish the current activity first.";
    return {};
}
void Game::enterField() {
    auto& f=field_;auto& p=plan_;auto& e=encounters_;
    f.kindBefore=p.kind;f.survey=true;if(!f.clock.enabled) p.kind=0;
    escapeRoute_=0;
    if(f.surveyDraft) for(int id:teamRoster()) if(id!=eliSlot && deployable(id)) {escapeRoute_=1;break;}escapeDecision_=-1;escapeStarted_=tick_;
    e.maze=true;e.lastBeat=tick_;e.turn=e.seals=0;e.shields=1+escapeKit(escapeRoute_);e.guardIndex=-1;
    generateOperation();
    subtitle_={"","Eli","I ought to put this first turn on paper.",tick_+180};
    e.line=f.clock.motion.enabled ? "The entry arch stays marked on the chart." :
        "The chalk arch is home. Sketch what you see and bring any finds back through it.";
}
void Game::observeField() {
    if(!field_.enabled || field_.noticed) return;
    field_.noticed=true;++field_.heat;
}
void Game::mapDiscovery(int cell,int carrier) {
    auto& p=plan_;auto& f=field_;auto& e=encounters_;
    auto& map=f.maps[p.kind];char tile=p.tiles[cell];
    if(tile>='a' && tile<='a'+cashFind && !map.spent[cell]) {
        int item=tile-'a',amount=item==cashFind ? 3 : 1;
        const auto grade=draw(seed_^unsigned(cell)*97u^unsigned(p.kind)*719u)%3;
        if(f.clock.motion.enabled) {
            auto& body=carrier==eliSlot ? f.clock.motion.eli : f.clock.motion.crew[carrier];
            const std::string name=carrier==eliSlot ? "Eli" : personName(carrier);
            if(packWeight(carrier)+findWeight[item]*amount>packCapacity(carrier)) {
                e.line=name+" left "+findNames[item]+" behind. The pack is too heavy.";
                return;
            }
            body.pack.finds[item]+=amount;
            if(trading_ && item>=4 && item<cashFind) body.pack.condition.pieces[item-4].push_back(grade);
            e.line=name+" packed "+findNames[item]+".";
        } else e.line="Packed "+std::string(findNames[item])+". Bring the satchel back to keep it.";
        if(trading_ && item>=4 && item<cashFind) f.haulCondition.pieces[item-4].push_back(grade);
        map.spent[cell]=1;p.tiles[cell]='.';f.haul[item]+=amount;
    } else if(tile=='L') e.line="A lantern mural. This wing is easy to recognise on paper.";
    else if(tile=='P') e.line="A painted postbox. Eli sketches its crooked outline.";
    else if(tile=='B') e.line="The blue bench sits underneath the old wing clock.";
}
std::string Game::fieldReport(int id,int topic,bool paid) {
    const auto& c=communityState_.contacts[id];
    const bool accurate=planRoll(100)<std::clamp(43+c.honesty/5+c.regard/6+(paid ? 22 : 0),16,94);
    std::string hint;
    if(topic!=1) {
        const std::string who=topic==2 ? personName(id) : "Eli";
        int when=inspectionMinute(topic==2 ? id : eliSlot);
        if(!accurate) when=when<0 ? 480+planRoll(650) : planRoll(3) ? (when+45+planRoll(120))%1440 : -1;
        hint=when<0 ? "I didn't see "+who+" on today's round." : who+" was listed beside "+timeLabel((when/15)*15)+", give or take a quarter hour.";
    } else {
        int a=patrolSector(0,0),b=patrolSector(0,1);
        if(!accurate) {a=(a+1+planRoll(3))%4;b=(a+1+planRoll(3))%4;}
        hint="The first patrol card said "+std::string(sectors[a])+" to "+sectors[b]+".";
    }
    return "Day "+std::to_string(calendarDay()+1)+" / "+personName(id)+" / "+fieldVoice(id,4)+" "+hint;
}
void Game::fieldMinute() {
    auto& f=field_;
    if(f.clock.enabled) walkDistricts(int((480+tick_/minuteSteps())%1440));
    if(plan_.live) {
        if(lawfulSurvey()) return;
        const int minute=int((480+tick_/minuteSteps())%1440);
        for(int id:teamRoster()) if(plan_.members[id].cell>=0 && plan_.members[id].state==0 && inspectionMinute(id)==minute && f.lastCheck!=tick_) {
            f.lastCheck=tick_;observeField();
            for(auto& g:encounters_.guards) if(g.actor>=0) {g.alert=12;g.target=encounters_.cell;}
            encounters_.line="An empty place was reported at roll call. The alarm is ringing.";break;
        }
        return;
    }
    for(int id:teamRoster()) {
        if(id==eliSlot) continue;
        auto& m=f.members[id];if(m.errand<0 || !m.reportAt || tick_<m.reportAt) continue;
        const auto routine=actorMovement(id).activity;
        if(prison_.people[id].penalty || routine==ActorRoutine::Away || routine==ActorRoutine::Shower) continue;
        int officer=-1;
        for(int staff=inmateCount;staff<actorCount;++staff) if(actorMovement(staff).activity==ActorRoutine::Patrol) {officer=staff;break;}
        if(officer<0) continue;
        int topic=m.errand;m.errand=-1;m.reportAt=0;
        auto& c=communityState_.contacts[id];bool paid=false;
        auto& desk=communityState_.contacts[officer];
        if(f.fund>=3) {f.fund-=3;desk.credits+=3;paid=true;}
        else if(plan_.shared[1]>0) {--plan_.shared[1];++desk.possessions[int(Goods::Thread)];paid=true;}
        else if(c.credits>=3 && c.personality==0 && c.regard>30 && planRoll(100)<45) {c.credits-=3;desk.credits+=3;paid=true;}
        else if(c.possessions[int(Goods::Thread)]>1 && c.regard>40 && c.personality!=1 && planRoll(100)<35) {
            --c.possessions[int(Goods::Thread)];++desk.possessions[int(Goods::Thread)];paid=true;
        }
        m.pendingTip=fieldReport(id,topic,paid);
        plan_.members[id].update="Has news to give at the next conversation.";
    }
}
void Game::relayBrief(int id) {
    auto& f=field_;auto& m=f.members[id];m.briefed=f.revision;
    if(plan_.leader==id && plan_.members[eliSlot].role==0) plan_.members[eliSlot].role=int(Duty::Recover);
    f.said=personName(id)+" / "+(!m.invited ? "I'll sit this one out, then." : fieldVoice(id,0));
    int denominator=f.reserveWeight+f.members[eliSlot].weight;
    for(int member:teamRoster()) if(member!=eliSlot && f.members[member].invited) denominator+=f.members[member].weight;
    if(m.invited && (f.surveyDraft || plan_.method==1)) f.said+=" "+std::string(f.surveyDraft ? "Survey" : planTargets[plan_.kind])+", "+roles[plan_.members[id].pendingRole<0 ? plan_.members[id].role : plan_.members[id].pendingRole]+". My cut is "+std::to_string(m.weight)+" of "+std::to_string(std::max(1,denominator))+".";
    if(!m.pendingTip.empty()) {f.report=m.pendingTip;f.said+=" "+m.pendingTip;m.pendingTip.clear();}
    plan_.members[id].update=f.said;
}
int Game::shareWeight() const {
    int sum=field_.reserveWeight;
    for(const auto& m:field_.members) if(m.tripGeneration) sum+=m.weight;
    return std::max(1,sum);
}
void Game::giveShare(int id,int item,int count) {
    auto& f=field_;if(count<=0 || f.haul[item]<count) return;
    if(id==teamSlot) {
        if(storageEnabled() && item!=cashFind &&
            storageWeight(StorageSite::Team)+findWeight[item]*count>storageCapacity(StorageSite::Team)) {
            f.said="The team locker has no room. The item stays on the settlement slip.";
            return;
        }
        if(item==cashFind) f.fund+=count;else if(item<4) plan_.shared[item]+=count;else f.reserve[item-4]+=count;
    } else if(id==eliSlot) {
        if(item==cashFind) credits_+=count;
        else if(storageEnabled() && storageWeight(StorageSite::Cell)+findWeight[item]*count>storageCapacity(StorageSite::Cell)) {
            f.said="Eli's locker has no room. The item stays on the settlement slip.";
            return;
        }
        else if(item<4) {if(personalStock(findGoods[item])+count>personalLimit(findGoods[item])) {giveShare(teamSlot,item,count);return;}changePersonalGood(findGoods[item],count);}
        else f.collectibles[item-4]+=count;
    } else {
        auto& c=communityState_.contacts[id];
        if(!c.onRoster || c.generation+1!=f.members[id].tripGeneration) {giveShare(teamSlot,item,count);return;}
        if(item==cashFind) c.credits+=count;
        else if(item<4) c.possessions[int(findGoods[item])]+=count;
        else {
            auto& stock=f.gifts[id];if(stock.generation!=c.generation+1) {stock={};stock.generation=c.generation+1;}
            stock.objects[item-4]+=count;
        }
    }
    if(trading_ && item>=4 && item<cashFind) {
        auto& condition=id==teamSlot ? f.reserveCondition : id==eliSlot ? f.carriedCondition : f.gifts[id].condition;
        f.haulCondition.moveTo(condition,item-4,count);
    }
    if(id!=teamSlot) f.members[id].earned+=count*findValues[item];
    f.haul[item]-=count;
}
void Game::finishShares() {
    auto& f=field_;int total=shareWeight();f.payout=false;
    f.said="The satchel is empty. Everyone has seen the settlement.";
    for(int id=0;id<inmateCount;++id) {
        auto& m=f.members[id];auto& c=communityState_.contacts[id];
        if(!m.tripGeneration || !c.onRoster || m.tripGeneration!=c.generation+1) continue;
        int participants=int(std::count_if(f.members.begin(),f.members.end(),[](const auto& member){return member.tripGeneration!=0;}));
        int due=std::max(f.totalValue*m.weight/total, f.totalValue/std::max(1,(participants+1)*3));
        if(due<=m.earned+1 && (m.weight || !f.totalValue)) {setContactRegard(id,2);continue;}
        int loss=m.weight ? std::min(24,5+due-m.earned) : 17;
        setContactRegard(id,-loss);
        f.said=personName(id)+" / "+fieldVoice(id,5);
        if(plan_.leader>=0 || planRoll(100)>=std::clamp(28-c.regard/3+(c.personality==1 ? 18 : 0),6,84)) continue;
        encounters_.crew[id]=0;f.said=personName(id)+" walked away from the crew.";
        if(c.honesty>=62 && planRoll(100)<45) {applySanction(2);f.said+=" The desk heard about the haul.";}
        else if(c.courage>=62 && encounters_.duel<0 && (contactPresent(id) || plan_.members[id].state==1)) {startRound(id,-1);f.said+=" They challenged Eli over the split.";}
    }
    plan_.notice=f.said;subtitle_={"","Crew",f.said,tick_+240};
}
void Game::honorShares() {
    auto& f=field_;const int total=shareWeight();
    int reservePaid=f.totalValue;
    for(int n=0;n<=cashFind;++n) reservePaid-=f.haul[n]*findValues[n];
    for(const auto& m:f.members) reservePaid-=m.earned;
    std::array<int,findNames.size()> order;
    std::iota(order.begin(),order.end(),0);
    std::stable_sort(order.begin(),order.end(),[](int a,int b){return findValues[a]>findValues[b];});
    for(int n:order) while(f.haul[n]>0) {
        int best=teamSlot,margin=f.totalValue*f.reserveWeight-reservePaid*total;
        for(int id=0;id<=eliSlot;++id) {
            const auto& m=f.members[id];if(!m.tripGeneration || !m.weight) continue;
            int shortfall=f.totalValue*m.weight-m.earned*total;
            if(shortfall>margin) {best=id;margin=shortfall;}
        }
        int before=best==teamSlot ? 0 : f.members[best].earned;
        const int remaining=f.haul[n];
        giveShare(best,n,1);
        if(storageEnabled() && f.haul[n]==remaining) {
            if(best!=teamSlot) giveShare(teamSlot,n,1);
            if(f.haul[n]==remaining && best!=eliSlot) giveShare(eliSlot,n,1);
            if(f.haul[n]==remaining) break;
        }
        if(best==teamSlot || f.members[best].earned==before) reservePaid+=findValues[n];
    }
    if(!storageEnabled() || std::ranges::all_of(f.haul,[](int n){return n==0;})) finishShares();
}
void Game::concludeField(bool clear) {
    auto& f=field_;auto& p=plan_;auto& e=encounters_;
    if(!clear) {endMaze(true);return;}
    if(f.survey) {
        for(int id:teamRoster()) if(id!=eliSlot && p.members[id].state==0 && (lawfulSurvey() || p.members[id].cell==p.width+1)) p.members[id].state=1;
    }
    if(!f.survey) {
        if(p.kind==2) {
            const int offered=std::min(prison_.wallet,18+planRoll(24));
            int taken=offered;
            if(f.clock.motion.enabled) {
                taken=0;
                while(taken<offered && addGalleryReward(cashFind)) ++taken;
            } else f.haul[cashFind]+=taken;
            prison_.wallet-=taken;
        }
        if(p.kind==1) {
            for(int n=0;n<5 && prison_.foodStock[26]>0;++n) {
                if(f.clock.motion.enabled && !addGalleryReward(0)) break;
                --prison_.foodStock[26];
                if(!f.clock.motion.enabled) ++f.haul[0];
            }
            if(prison_.materials[int(Supply::Thread)]>0 && (!f.clock.motion.enabled || addGalleryReward(1))) {
                --prison_.materials[int(Supply::Thread)];
                if(!f.clock.motion.enabled) ++f.haul[1];
            }
        }
        nextEscape_=tick_+1440*minuteSteps();
    }
    if(f.clock.enabled) patrolRuling();
    settleCrew(true);
    p.live=false;e.maze=false;escapeRoute_=-1;escapeDecision_=-1;
    if(f.survey) p.kind=f.kindBefore;
    f.survey=false;f.totalValue=std::inner_product(f.haul.begin(),f.haul.end(),findValues.begin(),0);
    f.payout=f.totalValue>0;
    if(f.payout && p.leader>=0) honorShares();
    else subtitle_={"","Eli",p.notice,tick_+240};
}
std::vector<int> Game::giftOptions(int actor) const {
    std::vector<int> result;
    if(!contactPresent(actor)) return result;
    for(int n=0;n<goodsCount;++n) if(personalStock(Goods(n))>0) result.push_back(n);
    for(int n=0;n<garmentCount;++n) if(service_.wardrobe[n].state==GarmentState::InLocker && service_.pendingGarment!=n && wornGarment(int(garments[n].kind))!=n) result.push_back(clothingStart+n);
    for(int n=0;n<cashFind-4;++n) if(field_.collectibles[n]) result.push_back(objectStart+n);
    return result;
}
std::string Game::giftLabel(int item) const {
    if(item<goodsCount) return goodsNames[item];
    if(item<objectStart) return std::string(garments[item-clothingStart].name)+" / "+garmentCondition(item-clothingStart);
    return findNames[4+item-objectStart];
}
void Game::fieldAction(int code) {
    auto& f=field_;auto& p=plan_;auto& e=encounters_;
    if(phase_!=Phase::Playing || !p.enabled || code<0 || code>=int(F::Count)*4096) return;
    const auto action=F(code/4096);const int id=code%4096/64,item=code%64;
    if(id>=actorCount) return;
    auto record=[&]{input_.push_back({tick_,Action::Count,34,code});};
    auto say=[&](std::string words) {f.said=std::move(words);p.notice=f.said;subtitle_={"","Crew",f.said,tick_+220};};
    if(action==F::Enable) {
        if(f.enabled || p.live || code!=fieldCode(F::Enable)) return;
        record();f.enabled=true;
        for(int actor:teamRoster()) if(actor!=eliSlot) f.members[actor].generation=communityState_.contacts[actor].generation+1;
        return;
    }
    if(!f.enabled) return;
    if(action==F::LiveClock) {
        if(f.clock.enabled || p.live) return;
        record();f.clock.enabled=true;for(int k=0;k<3;++k) prepareDistrict(k);return;
    }
    if(action==F::FreeMotion) {
        if(code!=fieldCode(F::FreeMotion) || !f.clock.enabled || f.clock.motion.enabled || p.live) return;
        record();f.clock.motion.enabled=true;
        f.clock.motion.endurance=std::min(30,e.strength/2);
        f.clock.motion.recovery=std::min(30,e.strength/3);
        return;
    }
    if(action==F::Provision || action==F::EatRation || action==F::DiscardFind || action==F::PackTool) {
        fieldSupplies(action,id,item);
        return;
    }
    if(action==F::Sketch) {
        if(!f.clock.enabled || item>=6 || !briefable(id) || (item>=3 && credits_<3)) return;
        record();auto reply=shareSketch(id,item%3,item>=3);say(reply);tellContact(id,reply);return;
    }
    if(action==F::Gather || action==F::Challenge) {
        if(!f.clock.enabled || !p.live || e.duel>=0) return;
        const char tile=mazeTile(e.cell);
        if(action==F::Gather) {
            if(tile<'a' || tile>'a'+cashFind) return;
            if(f.clock.motion.enabled && packWeight(eliSlot)+findWeight[tile-'a']*(tile=='a'+cashFind ? 3 : 1)>packCapacity(eliSlot)) {
                e.line="There is no room for this find in Eli's pack.";
                return;
            }
            const bool publicPass=lawfulSurvey();
            record();
            if(!f.clock.motion.enabled || publicPass) {f.clock.offence=true;observeField();}
            mapDiscovery(e.cell);
            if(!f.clock.motion.enabled || publicPass) e.line+=" The gallery pass does not cover taking property.";
            return;
        }
        for(int i=0;i<int(e.guards.size());++i) {
            auto& guard=e.guards[i];if(guard.actor<0 || guard.waiting || std::abs(e.cell%p.width-guard.cell%p.width)+std::abs(e.cell/p.width-guard.cell/p.width)>1) continue;
            record();f.clock.offence=true;f.clock.reported=true;observeField();startSocialDuel(guard.actor);e.guardIndex=i;
            if(f.clock.motion.enabled) stopGallery();
            f.clock.opponentAt=tick_+48;f.clock.strikeAt=tick_;e.line="The patrol has filed an incident report.";return;
        }
        return;
    }
    const auto roster=teamRoster();
    const bool resident=id<inmateCount && std::ranges::find(roster,id)!=roster.end();
    const bool board=(publicPlace()==PublicPlace::Cell || publicPlace()==PublicPlace::Common) && !atWork() && !shopping() && !confined();
    if(action==F::Mark) {
        if(!p.live || e.duel>=0) return;
        record();auto& map=f.maps[p.kind];map.chart=p.seen;map.pins[e.cell]=1;
        e.line="Pinned this square. All ground seen so far is on the permanent chart.";return;
    }
    if(action==F::ComeHome) {
        if(!p.live || !f.survey || e.duel>=0 || e.cell!=p.width+1) return;
        record();concludeField(true);return;
    }
    if(p.live || e.duel>=0) return;
    if(action==F::Honor || action==F::Pay) {
        if(!f.payout) return;
        if(action==F::Honor) {record();honorShares();return;}
        if(item>cashFind || !f.haul[item] || (id!=teamSlot && (id>eliSlot || !f.members[id].tripGeneration))) return;
        record();giveShare(id,item,1);
        if(std::ranges::all_of(f.haul,[](int n){return !n;})) finishShares();
        return;
    }
    if(f.payout && !f.clock.enabled) return;
    if(action==F::Survey) {if(!surveyBarrier().empty()) return;if(item>2 || (!f.clock.enabled && item)) return;record();int previous=p.kind;if(f.clock.enabled) p.kind=item;enterField();f.kindBefore=previous;return;}
    if(action==F::Ledger) {
        if(!item && f.ledgerOpen) {record();f.ledgerOpen=false;return;}
        if(item!=1 || !board || f.visitDay==calendarDay()) return;
        record();f.visitDay=int(calendarDay());f.ledgerOpen=true;say("The ledger is open for today's changes.");return;
    }
    if(action==F::CloseMeeting) {if(f.meeting) {record();f.meeting=false;f.present.clear();}return;}
    if(action==F::Call) {
        if(f.meeting || crewCount()==0) return;
        record();f.meeting=true;f.present.clear();f.meetingSite=int(publicPlace());
        for(int actor:roster) {
            if(actor==eliSlot || prison_.people[actor].penalty || actorMovement(actor).activity==ActorRoutine::Working) continue;
            bool near=contactPresent(actor);
            if(!atlas_.outside && atlas_.room<0 && publicPlace()==PublicPlace::Cell && !confined() && !prison_.lockdown &&
               actorMovement(actor).activity==ActorRoutine::Away && prison_.people[actor].rest>3600)
                near=true;
            if((publicPlace()==PublicPlace::Gym || publicPlace()==PublicPlace::Common) && actorMovement(actor).activity==ActorRoutine::Leisure) near=true;
            if(near) f.present.push_back(actor);
        }
        say(f.present.empty() ? "The whistle echoes back. Nobody is within reach here." :
            f.present.size()==1 ? personName(f.present.front())+" pulls up a chair. “Just us, then?”" :
            "Chairs scrape together. Someone taps the table twice. The crew is listening.");
        return;
    }
    if(action==F::Brief) {
        if(id==eliSlot && !f.meeting) return;
        if(id!=eliSlot && (!resident || !briefable(id))) return;
        if(id==eliSlot && f.present.empty()) return;
        record();const auto listeners=id==eliSlot ? f.present : std::vector<int>{id};
        if(p.leader>=0 && std::ranges::find(listeners,p.leader)!=listeners.end()) {
            auto& boss=communityState_.contacts[p.leader];
            f.surveyDraft=f.maps[0].chart.empty();f.reserveWeight=boss.personality==1 ? 2 : 1;
            for(int member:roster) if(member!=eliSlot) f.members[member].invited=member==p.leader || !f.surveyDraft || boss.regard>55;
            p.members[eliSlot].role=f.surveyDraft ? int(Duty::Scout) : int(Duty::Recover);
            if(p.shared[1] && !p.members[eliSlot].kit[1]) {--p.shared[1];++p.members[eliSlot].kit[1];}
        }
        for(int actor:listeners) {
            relayBrief(actor);auto& m=f.members[actor];
            if(m.errand>=0 && !m.reportAt) {
                const auto& c=communityState_.contacts[actor];
                if(c.regard<25 && c.personality!=0 && planRoll(100)>std::clamp(44+c.regard/2+c.courage/4,10,90)) {
                    m.errand=-1;f.said=personName(actor)+" / I heard the plan. Find somebody else to ask around.";
                    p.members[actor].update=f.said;
                } else m.reportAt=tick_+(15+planRoll(40))*minuteSteps();
            }
        }
        p.notice=f.said;return;
    }
    if(action==F::Dismiss) {
        if(!resident || !briefable(id) || p.leader>=0) return;
        record();auto& m=p.members[id];for(int n=0;n<kitCount;++n) p.shared[n]+=m.kit[n];
        m={};e.crew[id]=0;f.members[id]={};std::erase(f.present,id);++f.revision;
        setContactRegard(id,-6);say(personName(id)+" leaves their issued kit on the table and walks away.");return;
    }
    if(action==F::Agenda) {
        if(p.leader>=0 || (!board && !f.meeting) || item>1 || f.surveyDraft==bool(item)) return;
        record();f.surveyDraft=item;++f.revision;say("The next outing has changed. Bring the new sheet to your crew.");return;
    }
    if(action==F::Attend || action==F::Cut || action==F::ReserveCut || action==F::Dispatch) {
        if(p.leader>=0 || (!board && !f.meeting) || (id!=eliSlot && !resident)) return;
        if(action==F::Attend && (!resident || item>1)) return;
        if((action==F::Cut || action==F::ReserveCut) && (item>9 || (action==F::ReserveCut && id!=eliSlot))) return;
        if(action==F::Dispatch && (!resident || item>1)) return;
        record();++f.revision;auto& m=f.members[id];
        if(action==F::Attend) {m.invited=item!=0;if(m.invited) p.method=1;}
        else if(action==F::Cut) m.weight=item;
        else if(action==F::ReserveCut) f.reserveWeight=item;
        else {m.errand=item;m.reportAt=0;}
        if(!f.reserveWeight && std::ranges::none_of(f.members,[](const FieldMember& k){return k.weight && k.invited;})) f.reserveWeight=1;
        say("Draft amended. Tell the crew in person.");return;
    }
    if(action==F::Ask) {
        bool officer=isWarden(id);bool paid=item==2 || item==3;
        if(item>4 || (item==4 && !resident) || !briefable(id) || (!resident && !officer) || (paid && credits_<3)) return;
        record();auto& c=communityState_.contacts[id];
        if(paid && refusesPayment(id)) {setContactRegard(id,-2);say(personName(id)+" / Keep your credits. That's no way to start a conversation.");return;}
        if(paid) {credits_-=3;c.credits+=3;}
        else if(planRoll(100)<std::clamp(18-c.regard/4,4,55)) {say(personName(id)+" / I didn't promise you the duty book.");return;}
        f.report=fieldReport(id,item==4 ? 2 : item%2,paid);say(f.report);return;
    }
    if(action==F::Gift) {
        auto options=giftOptions(id);if(std::ranges::find(options,item)==options.end()) return;
        record();auto& c=communityState_.contacts[id];auto& stock=f.gifts[id];
        if(stock.generation!=c.generation+1) {stock={};stock.generation=c.generation+1;}
        int appreciation=3;
        if(item<goodsCount) {
            if(c.possessions[item]>=3) {say(personName(id)+" / "+fieldVoice(id,3));return;}
            transferGood(id,Goods(item),-1);
        } else if(item<objectStart) {
            int n=item-clothingStart;const auto& garment=service_.wardrobe[n];
            if(stock.clothes[n].state!=GarmentState::Missing || (garment.soil>7200 && c.personality!=0)) {say(personName(id)+" / I'd rather wait for something clean that I'll actually wear.");return;}
            stock.clothes[n]=garment;service_.wardrobe[n]={};appreciation+=garments[n].style+(c.personality==1 ? 2 : 0);
        } else {
            if(trading_) f.carriedCondition.moveTo(stock.condition,item-objectStart);
            --f.collectibles[item-objectStart];++stock.objects[item-objectStart];appreciation+=1+(c.personality+item)%3;
        }
        setContactRegard(id,appreciation);
        say(personName(id)+" / "+fieldVoice(id,item>=clothingStart && item<objectStart ? 2 : 1));return;
    }
    if(action==F::Use) {
        if(item>=cashFind-4 || !f.collectibles[item] || !board) return;
        record();if(trading_) f.carriedCondition.take(item);
        --f.collectibles[item];relief(std::array{Need::Confidence,Need::Expression,Need::Family,Need::Learning,Need::Clothing,Need::Novelty,Need::Quiet,Need::Focus}[item],850);
        mood_=std::min(10000,mood_+150);say(std::array{"Eli sews the lucky button onto his cuff.","Eli fills a page with little chalk portraits.","Eli writes a note on the back of the picture.","Eli spends a quiet moment learning the constellations.","Eli stitches the patch onto his pocket.","Eli sets up a chess problem from memory.","Eli hangs the paper star by his window.","Eli works through a riddle before looking up the answer."}[item]);return;
    }
    if(!board || !f.ledgerOpen) return;
    if(action==F::CashIn || action==F::CashOut || action==F::CollectibleIn || action==F::CollectibleOut) {
        bool cash=action==F::CashIn || action==F::CashOut,withdraw=action==F::CashOut || action==F::CollectibleOut;
        if((cash && item!=1 && item!=5) || (!cash && item>=cashFind-4)) return;
        int n=cash ? item : 1;
        auto& purse=cash ? credits_ : f.collectibles[item];auto& shared=cash ? f.fund : f.reserve[item];
        if((withdraw ? shared : purse)<n) return;
        if(storageEnabled() && !cash && !canStow(withdraw ? StorageSite::Cell : StorageSite::Team,
                storageId(StorageKind::Find,item))) {
            record();say("The destination has no space for that keepsake.");return;
        }
        record();
        if(withdraw && p.leader>=0 && planRoll(100)>std::clamp(48+communityState_.contacts[p.leader].regard/2,10,95)) {say("The leader wants that kept in reserve.");return;}
        if(!cash && trading_) {
            if(withdraw) f.reserveCondition.moveTo(f.carriedCondition,item);
            else f.carriedCondition.moveTo(f.reserveCondition,item);
        }
        shared+=withdraw ? -n : n;purse+=withdraw ? n : -n;++f.revision;say("Transfer recorded in the shared ledger.");
    }
}
}
