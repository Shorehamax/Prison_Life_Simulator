#include "sim.hpp"
#include <algorithm>
#include <numeric>
#include <queue>
namespace wd {
namespace {
using P=PlanAction;
constexpr std::array carriedGoods{Goods::Apple,Goods::Thread,Goods::Puzzle,Goods::WorkshopToken};
constexpr int seal=4,alarmTile=5,firstWeapon=6,ammo=11;
int span(int a,int b,int w) {return std::abs(a%w-b%w)+std::abs(a/w-b/w);}
}
int Game::planRoll(int bound) {
    auto& r=plan_.random;r^=r<<13;r^=r>>17;r^=r<<5;
    return int(r%unsigned(bound));
}
std::vector<int> Game::teamRoster() const {
    std::vector<int> ids{eliSlot};
    for(int i=0;i<inmateCount;++i) if(communityState_.contacts[i].onRoster && prison_.people[i].alive() &&
        encounters_.crew[i]==communityState_.contacts[i].generation+1) ids.push_back(i);
    return ids;
}
int Game::sealOfficer() const {
    for(int k=inmateCount;k<actorCount;++k) if(communityState_.contacts[k].onRoster) return k;
    return -1;
}
int Game::carriedKit(int item) const {
    if(item<0 || item>=kitCount) return 0;
    if(item<seal) return personalStock(carriedGoods[item]);
    if(item==seal || item==alarmTile) return tradeStock(item==seal ? 8 : 7);
    return encounters_.gear[item-firstWeapon];
}
void Game::moveKit(int item,int amount) {
    if(item<seal) changePersonalGood(carriedGoods[item],amount);
    else if(item==seal || item==alarmTile) tradeStock_[item==seal ? 8 : 7]+=amount;
    else encounters_.gear[item-firstWeapon]+=amount;
}
std::string Game::planBarrier(int route) const {
    if(field_.payout) return "Settle the last haul first.";
    if(route<0) route=plan_.method;
    if(plan_.leader>=0 && route!=plan_.method) return "The team leader has already picked a route.";
    if(plan_.kind!=2) return {};
    int required=plan_.loud ? alarmTile : seal;
    if(atlas_.enabled) {
        if(storedCount(StorageSite::Carry,storageKitId(required)) || plan_.members[eliSlot].kit[required]) return {};
        if(route==1) for(int id:teamRoster())
            if(id!=eliSlot && deployable(id) && plan_.members[id].role==int(Duty::Recover) && plan_.members[id].kit[required]) return {};
        return plan_.loud ? "Bring a breach charge or assign one to the teammate recovering the haul." :
            "Bring a blue office seal or assign one to the teammate recovering the haul.";
    }
    if(carriedKit(required) || plan_.shared[required]) return {};
    for(int id:teamRoster()) if((id==eliSlot || (route==1 && deployable(id))) && plan_.members[id].kit[required]) return {};
    return plan_.loud ? "A red alarm tile (restricted board) is required." : "A blue office seal (master docket) is required.";
}
void Game::planAction(int code) {
    if(!operations_ || phase_!=Phase::Playing || code<0 || code>=int(P::Count)*2048) return;
    const auto act=P(code/2048);const int id=(code%2048)/32,item=code%32;
    auto& p=plan_;
    auto record=[&]{
        input_.push_back({tick_,Action::Count,33,code});
        if(field_.enabled && act!=P::Extract && act!=P::Badge) ++field_.revision;
    };
    if(act==P::Enable) {
        if(!p.enabled && code==planCode(P::Enable) && !encounters_.maze) {record();p.enabled=true;p.random=(seed_^0xb13f96adu)|1u;}
        return;
    }
    if(act==P::Extract) {
        if(code==planCode(P::Extract) && p.live && encounters_.duel<0 && encounters_.seals==7 && encounters_.cell==p.exit) {record();resolveOperation(true);}
        return;
    }
    if(!p.enabled || p.live || encounters_.duel>=0 || field_.payout) return;
    if(field_.enabled && (act==P::Deposit || act==P::Request || act==P::Take || act==P::Assign || act==P::Return) && !field_.ledgerOpen) return;
    if(act==P::Badge) {
        int officer=sealOfficer();
        const bool archive=item==1 && id==eliSlot && atWork() && shift_.job==Action::Archive;
        if(!archive && !(item==0 && id==officer && contactPresent(id))) return;
        if(tick_<p.nextPetition || tradeStock_[8]>=9 || prison_.goods[8]<=0) {
            record();p.notice=tick_<p.nextPetition ? "The desk is watching. Try another time." : "There is no seal available to take.";
            subtitle_={"","Eli",p.notice,tick_+180};return;
        }
        record();p.nextPetition=tick_+90*minuteSteps();
        if(planRoll(100)<(archive ? 48 : 35)-std::min(field_.enabled ? field_.heat : p.runs,15)) {
            --prison_.goods[8];++tradeStock_[8];p.notice="A blue office seal is now in Eli's locker.";
        } else {applySanction(2);if(!archive) setContactRegard(id,-18);p.notice="The missing seal was noticed. The duty desk filed a sanction.";}
        subtitle_={"","Eli",p.notice,tick_+210};return;
    }
    bool room=prison_.place==PublicPlace::Cell || prison_.place==PublicPlace::Common;
    if(!room || atWork() || shopping() || confined() || escapeRoute_>=0 || exitSceneProgress()<1.f) return;
    auto roster=teamRoster();
    if(std::ranges::find(roster,id)==roster.end()) return;
    auto& member=p.members[id];const int leader=p.leader;
    if(act==P::Target || act==P::Method || act==P::Entry) {
        if(id!=eliSlot || item>(act==P::Entry ? 1 : 2) || leader>=0) return;
        record();if(act==P::Target) p.kind=item;else if(act==P::Method) p.method=item;else p.loud=item;
        p.notice="The plan has been amended.";return;
    }
    if(act==P::Duty) {
        if(item>=int(roles.size()) || leader>=0 || id==eliSlot) return;
        record();member.pendingRole=item;member.review=tick_+(6+planRoll(12))*minuteSteps();
        member.update="Asked to "+std::string(roles[item])+". Awaiting a reply.";p.notice=member.update;return;
    }
    if(item>=kitCount) return;
    if(act==P::Commission) {
        if(id==eliSlot || leader>=0) return;
        record();member.request=item;member.pendingRole=int(item>=4 ? Duty::Procure : Duty::Gather);
        member.review=tick_+(5+planRoll(10))*minuteSteps();member.update="Asked for "+std::string(kitNames[item])+".";
        p.notice=member.update;return;
    }
    if(act==P::Deposit) {
        if(!carriedKit(item)) return;
        if(storageEnabled() && storageWeight(StorageSite::Team)+gearWeight[item]>storageCapacity(StorageSite::Team)) {
            record();p.notice="The team locker is full.";return;
        }
        record();moveKit(item,-1);++p.shared[item];p.notice="Stored one "+std::string(kitNames[item])+" in the team locker.";return;
    }
    if(act==P::Request || act==P::Take) {
        if((item<seal && carriedKit(item)>=personalLimit(carriedGoods[item])) || ((item==seal || item==alarmTile) && carriedKit(item)>=9)) return;
        if(!p.shared[item] || (leader>=0 && act==P::Request && tick_<p.nextPetition)) return;
        if(storageEnabled() && storageWeight(StorageSite::Cell)+gearWeight[item]>storageCapacity(StorageSite::Cell)) {
            record();p.notice="There is no room in Eli's locker.";return;
        }
        record();
        if(leader>=0) {
            auto& boss=communityState_.contacts[leader];
            if(act==P::Request) {
                p.nextPetition=tick_+12*minuteSteps();
                if(planRoll(100)>std::clamp(42+boss.regard/2+(boss.personality==0 ? 22 : 0)-(item>=seal ? 17 : 0),4,96)) {
                    p.notice=personName(leader)+" wants that to stay in reserve.";return;
                }
            } else {
                setContactRegard(leader,-22);
                if(planRoll(100)<72) {
                    p.notice=personName(leader)+" discovered the unauthorized withdrawal and dismissed Eli.";
                    for(int actor:roster) if(actor!=eliSlot) {encounters_.crew[actor]=0;p.members[actor]={};}
                    p.members[eliSlot]={};p.leader=-1;p.shared={};
                    if(contactPresent(leader) && boss.courage>54) startRound(leader,-1);
                    else applySanction(2);
                    return;
                }
            }
        }
        --p.shared[item];moveKit(item,1);p.notice="One "+std::string(kitNames[item])+" was transferred to Eli.";return;
    }
    if((act!=P::Assign && act!=P::Return) || leader>=0) return;
    if(act==P::Assign && p.shared[item]<1) return;
    if(act==P::Assign && field_.clock.motion.enabled && packWeight(id)+gearWeight[item]>packCapacity(id)) {
        record();p.notice=(id==eliSlot ? std::string("Eli") : personName(id))+"'s pack is too heavy for that.";
        return;
    }
    if(act==P::Return && member.kit[item]<1) return;
    if(act==P::Return && storageEnabled() && storageWeight(StorageSite::Team)+gearWeight[item]>storageCapacity(StorageSite::Team)) {
        record();p.notice="There is no room to return this to the team locker.";return;
    }
    record();int amount=act==P::Assign ? 1 : -1;
    p.shared[item]-=amount;member.kit[item]+=amount;
    p.notice=std::string(kitNames[item])+(amount>0 ? " assigned to " : " returned by ")+(id==eliSlot ? "Eli" : personName(id))+".";
}
void Game::updateCrew() {
    auto& p=plan_;
    auto roster=teamRoster();
    if(p.leader>=0 && std::ranges::find(roster,p.leader)==roster.end()) {p.leader=-1;p.notice="Leadership passed to Eli.";}
    for(int id:roster) {
        if(id==eliSlot) continue;
        auto& m=p.members[id];auto& c=communityState_.contacts[id];auto& body=prison_.people[id];
        if(m.review>tick_ || (field_.enabled && m.pendingRole>=0 && field_.members[id].briefed!=field_.revision)) continue;
        m.review=tick_+(14+planRoll(35))*minuteSteps();
        const auto routine=actorMovement(id).activity;
        if(body.penalty || body.health<2400 || body.rest<2000 || routine==ActorRoutine::Working || routine==ActorRoutine::AtTable) {
            m.update="Tied up with their shift, health or daily routine.";continue;
        }
        int goodwill=c.regard/3+c.courage/4+(c.personality==0 ? 23 : c.personality==1 ? -8 : 0);
        const int requested=m.pendingRole<0 ? m.role : m.pendingRole;
        if(planRoll(100)>std::clamp(65+goodwill-(requested==int(Duty::Procure) ? 27 : 0),8,96)) {
            m.update="Declined the assignment this time.";m.pendingRole=-1;continue;
        }
        if(m.pendingRole>=0) {
            m.role=m.pendingRole;m.pendingRole=-1;
            m.update="Accepted the assignment to "+std::string(roles[m.role])+".";
            if(m.role<int(Duty::Gather)) continue;
        }
        int item=m.request;
        if(m.role==int(Duty::Procure)) {
            if(routine!=ActorRoutine::Leisure && routine!=ActorRoutine::AtCounter) {m.update="Waiting for the right public session.";continue;}
            int training=service_.training[id][0].skill;
            if(planRoll(100)>std::clamp(22+c.courage/4+training/70+6*std::min(3,m.kit[2])-2*(field_.enabled ? field_.heat : p.runs),8,86)) {
                body.penalty=std::max(1,body.penalty);m.update="The attempt failed. The resident is on restriction.";continue;
            }
            if(item>=firstWeapon) {
                int supplier=-1;
                for(int other=0;other<actorCount;++other) if(other!=id && communityState_.contacts[other].onRoster && actorMovement(other).activity==routine && gearAvailable(other,item-firstWeapon)>0) {supplier=other;break;}
                if(supplier<0 && gearAvailable(id,item-firstWeapon)>0) supplier=id;
                if(supplier<0) {m.update="Nobody at this session has a spare.";continue;}
                if(encounters_.vendorGeneration[supplier]!=communityState_.contacts[supplier].generation+1) {
                    encounters_.vendorGeneration[supplier]=communityState_.contacts[supplier].generation+1;
                    encounters_.sold[supplier]={};
                }
                ++encounters_.sold[supplier][item-firstWeapon];++m.kit[item];
                m.update="Secured "+std::string(kitNames[item])+" for the operation.";continue;
            }
            int& source=item==0 ? prison_.foodStock[26] : item==1 ? prison_.materials[int(Supply::Thread)] :
                item==2 ? prison_.property[2] : prison_.goods[item==3 ? 9 : item==seal ? 8 : 7];
            if(source>0) {--source;++m.kit[item];m.update="Recovered "+std::string(kitNames[item])+" for the operation.";}
            else m.update="The stock they wanted was already gone.";
            continue;
        }
        if(!facilityOpen(PublicPlace::Common) || routine!=ActorRoutine::Leisure) {m.update="Waiting for access to the common locker.";continue;}
        if(field_.enabled && field_.members[id].lastLedgerDay==calendarDay()) continue;
        if(c.regard<10 && c.personality!=0 && planRoll(100)<4 && item<4 && p.shared[item]>0) {
            if(field_.enabled) field_.members[id].lastLedgerDay=int(calendarDay());
            --p.shared[item];++c.possessions[int(carriedGoods[item])];m.update="A unit went missing during their locker visit.";continue;
        }
        if(m.role!=int(Duty::Gather)) item=planRoll(4);
        if(item<4 && c.possessions[int(carriedGoods[item])]>0 && !(item==0 && body.hunger<6100)) {
            if(field_.enabled) field_.members[id].lastLedgerDay=int(calendarDay());
            --c.possessions[int(carriedGoods[item])];++p.shared[item];m.update="Contributed "+std::string(kitNames[item])+".";
        } else m.update="Held onto supplies they still need.";
        if(id==p.leader && !field_.enabled) {
            auto& eli=p.members[eliSlot];
            p.assignedTask=1+planRoll(3);eli.role=p.assignedTask;
            if(p.shared[item]>0) {--p.shared[item];++eli.kit[item];}
            p.notice=personName(id)+" assigned Eli to "+roles[eli.role]+".";
        }
    }
}
void Game::generateOperation() {
    auto& p=plan_;auto& e=encounters_;
    auto& f=field_;auto& map=f.maps[p.kind];
    const unsigned savedRandom=p.random;
    if(f.enabled) {
        f.deploymentHeat=f.heat;f.noticed=false;f.lastCheck=-1;f.haul={};f.haulCondition={};f.ledgerOpen=false;f.meeting=false;f.present.clear();
        p.random=(seed_ ^ (0x99768db1u+unsigned(p.kind)*0x517cc1b7u))|1u;
    }
    ++p.runs;p.live=true;if(!f.survey) p.method=escapeRoute_;
    const int w=f.clock.enabled ? map.width : (f.enabled ? 51 : 25)+2*p.kind+2*planRoll(5),h=f.clock.enabled ? map.height : (f.enabled ? 33 : 15)+2*p.kind+2*planRoll(4);
    p.width=w;p.height=h;p.tiles.assign(w*h,'#');p.seen.assign(w*h,0);p.visible=p.seen;
    e.cell=w+1;p.exit=(h-2)*w+w-2;
    if(!f.enabled || map.floor.empty()) {
        const std::array<int,4> step{-w,1,w,-1};
        e.cell=w+1;p.tiles[e.cell]='.';std::vector<int> stack{e.cell};
        while(!stack.empty()) {
            int at=stack.back(),count=0;std::array<int,4> options{};
            for(int d:step) {
                int n=at+2*d;
                if(n<=w || n>=w*(h-1) || span(at,n,w)!=2 || n%w==0 || n%w==w-1 || p.tiles[n]!='#') continue;
                options[count++]=d;
            }
            if(!count) {stack.pop_back();continue;}
            int d=options[planRoll(count)];p.tiles[at+d]=p.tiles[at+2*d]='.';stack.push_back(at+2*d);
        }
        // Loops give the patrol and the crew more than one way to reach each district.
        for(int n=0;n<w*h/4;++n) {
            int x=1+planRoll(w-2),y=1+planRoll(h-2),i=y*w+x;
            if((p.tiles[i-1]=='.' && p.tiles[i+1]=='.') || (p.tiles[i-w]=='.' && p.tiles[i+w]=='.')) p.tiles[i]='.';
        }
        p.exit=(h-2)*w+w-2;p.tiles[p.exit]='X';
    }
    auto vacant=[&] {
        std::vector<int> open;
        for(int i=0;i<w*h;++i) if(p.tiles[i]=='.' && span(i,e.cell,w)>5) open.push_back(i);
        for(size_t n=open.size();n>1;--n) std::swap(open[n-1],open[planRoll(int(n))]);
        return open;
    };
    std::vector<int> open;
    auto take=[&] {int cell=open.back();open.pop_back();return cell;};
    if(!f.enabled || map.floor.empty()) {
        open=vacant();
        for(char glyph:std::string("123")) p.tiles[take()]=glyph;
        if(f.enabled) {
            for(int n=0;n<45;++n) p.tiles[take()]=char('a'+planRoll(cashFind+1));
            for(char landmark:std::string("LLBBPP")) p.tiles[take()]=landmark;
            map.width=w;map.height=h;map.floor=p.tiles;map.chart=p.seen;map.pins=p.seen;map.spent=p.seen;
        }
    }
    if(f.enabled) {
        p.random=(seed_+0x7f4a7c15u*unsigned(f.deploymentHeat+1)+unsigned(p.kind)*991u+f.clock.edition[p.kind]*709u)|1u;
        p.tiles=map.floor;p.seen=map.chart;open=vacant();
    }
    const std::array<std::string_view,3> hazards{"C~!","C@%","C$!%"};
    for(int n=0;n<(f.enabled ? 28 : 8)+p.kind*3+std::min(f.enabled ? 24 : 18,fieldSecurity());++n) {
        auto tiles=hazards[p.kind];p.tiles[take()]=tiles[planRoll(int(tiles.size()))];
    }
    if(f.clock.enabled) {f.clock.direction=4;f.clock.previous=e.cell;f.clock.offence=false;f.clock.reported=false;}
    e.guards={};int g=0;
    for(int id=inmateCount;id<actorCount && g<std::min(guardCount,2+p.kind+fieldSecurity());++id) if(communityState_.contacts[id].onRoster) {
        e.guards[g++]={take(),planRoll(4),p.kind==2 && p.loud ? 12 : 0,e.cell,0,id};
    }
    if(f.enabled) {
        for(int patrol=0;patrol<guardCount;++patrol) for(int leg=0;leg<2;++leg) {
            int sector=patrolSector(patrol,leg);
            for(int cell:open) if((cell%w>=w/2)+2*(cell/w>=h/2)==sector) {f.stops[patrol][leg]=cell;break;}
        }
        for(int n=0;n<w*h;++n) if(map.spent[n]) p.tiles[n]='.';
        p.random=savedRandom;
        for(auto& member:f.members) {member.tripGeneration=0;member.earned=0;}
    }
    for(auto& m:p.members) {m.cell=-1;m.goal=-1;m.state=Inside;}
    for(int id:teamRoster()) if(id==eliSlot || (escapeRoute_==1 && deployable(id))) {
        p.members[id].cell=e.cell;
        if(f.enabled) f.members[id].tripGeneration=id==eliSlot ? 1 : communityState_.contacts[id].generation+1;
    }
    if(p.kind==2 && !f.survey) {
        int item=p.loud ? alarmTile : seal;
        if(p.shared[item]) --p.shared[item];
        else if(carriedKit(item)) moveKit(item,-1);
        else for(auto& m:p.members) if(m.cell>=0 && m.kit[item]) {--m.kit[item];break;}
    }
    auto& kit=p.members[eliSlot].kit;
    for(int item:{0,1,3}) if(kit[item]>0) {--kit[item];++e.shields;}
    if(f.enabled && p.kind==2 && p.loud) observeField();
    if(f.clock.motion.enabled) spawnGalleryBodies();
    e.trail.fill(e.cell);revealMap();
    e.line=p.kind==2 && p.loud ? "The alarm tile opened the vault circuit. Patrols are searching." : f.clock.motion.enabled ? "Three brass seals unlock the final exit." : "Three brass seals light the exit. Explore the dark tiles.";
}
int Game::nextMapStep(int from,int to,bool avoidPatrol) const {
    const auto& p=plan_;if(from==to || to<0 || from<0) return from;
    std::vector<int> first(p.tiles.size(),-1);std::queue<int> q;q.push(from);first[from]=from;
    while(!q.empty()) {
        int at=q.front();q.pop();
        for(int d:{1,p.width,-1,-p.width}) {
            int n=at+d;if(mazeTile(n)=='#' || first[n]>=0) continue;
            if(avoidPatrol && std::ranges::any_of(encounters_.guards,[&](auto guard){return guard.actor>=0 && !guard.waiting && guard.cell==n;})) continue;
            first[n]=at==from ? n : first[at];if(n==to) return first[n];q.push(n);
        }
    }
    return from;
}
void Game::revealMap() {
    auto& p=plan_;std::fill(p.visible.begin(),p.visible.end(),0);
    for(const auto& m:p.members) {
        if(m.cell<0 || m.state!=Inside) continue;
        int origin=&m==&p.members[eliSlot] ? encounters_.cell : m.cell;
        int range=(m.role==int(Duty::Scout) ? 7 : 5)+(m.kit[2]>0 ? 2 : 0);
        int ox=origin%p.width,oy=origin/p.width;
        for(int y=std::max(0,oy-range);y<=std::min(p.height-1,oy+range);++y)
            for(int x=std::max(0,ox-range);x<=std::min(p.width-1,ox+range);++x) {
                int dx=x-ox,dy=y-oy,n=std::max(std::abs(dx),std::abs(dy));
                if(dx*dx+dy*dy>range*range) continue;
                bool blocked=false;
                for(int j=1;j<n;++j) {
                    int cell=(oy+int(std::round(float(j*dy)/n)))*p.width+ox+int(std::round(float(j*dx)/n));
                    if(mazeTile(cell)=='#') {blocked=true;break;}
                }
                if(!blocked) p.seen[y*p.width+x]=p.visible[y*p.width+x]=1;
            }
    }
}
void Game::crewTurn() {
    auto& p=plan_;auto& e=encounters_;p.members[eliSlot].cell=e.cell;
    for(int id=0;id<inmateCount;++id) {
        auto& m=p.members[id];if(m.cell<0 || m.state!=Inside) continue;
        int goal=e.cell;
        if(field_.survey && (e.cell==p.width+1 || e.turn<4)) goal=e.cell;
        else if(e.seals==7 && !field_.survey) goal=p.exit;
        else if(m.role==int(Duty::Recover) || m.role==int(Duty::Scout) || id==p.leader) {
            if(m.goal<0 || m.cell==m.goal || (p.seen[m.goal] && mazeTile(m.goal)=='.')) m.goal=-1;
            int best=10000;
            for(int n=0;n<int(p.tiles.size());++n) {
                char tile=p.tiles[n];if(tile<'1' || tile>'3' || !p.seen[n] || (e.seals&(1<<(tile-'1')))) continue;
                int score=span(n,m.cell,p.width);
                if(score<best) {best=score;m.goal=n;}
            }
            if(m.goal>=0 && p.tiles[m.goal]>='1' && p.tiles[m.goal]<='3' && (e.seals&(1<<(p.tiles[m.goal]-'1')))) m.goal=-1;
            if(m.goal<0) {
                for(int tries=0;tries<32;++tries) {
                    int n=planRoll(int(p.tiles.size()));if(p.tiles[n]=='.' && !p.seen[n]) {m.goal=n;break;}
                }
            }
            if(m.goal>=0) goal=m.goal;
        }
        if(field_.clock.motion.enabled) {
            auto& body=field_.clock.motion.crew[id];
            if(body.waypoint<0)
                body.waypoint=nextMapStep(m.cell,goal,true);
        } else m.cell=nextMapStep(m.cell,goal,true);
        if(field_.enabled && !lawfulSurvey() && mazeTile(m.cell)>='a' && mazeTile(m.cell)<='a'+cashFind) mapDiscovery(m.cell,id);
        char tile=mazeTile(m.cell);if(tile>='1' && tile<='3') e.seals|=1<<(tile-'1');
        if(!field_.survey && e.seals==7 && m.cell==p.exit) {m.state=Clear;continue;}
        if(m.role==int(Duty::Carry) && span(m.cell,e.cell,p.width)<3 && !e.shields && m.kit[0]) {--m.kit[0];++e.shields;}
        for(auto& guard:e.guards) if(!lawfulSurvey() && guard.actor>=0 && !guard.waiting && span(guard.cell,m.cell,p.width)<=1) {
            if(field_.enabled) observeField();
            int power=0;
            for(int i=10;i>=6;--i) if(m.kit[i] && (i<9 || m.kit[ammo])) {power=arenaGear[i-firstWeapon].power;if(i>=9) --m.kit[ammo];break;}
            if(power || m.kit[1]) {
                if(!power) --m.kit[1];
                guard.waiting=2+power/3;
            } else if(planRoll(100)>communityState_.contacts[id].courage/2+28) {m.state=Caught;if(field_.enabled) observeField();m.update="Intercepted on the circuit.";}
            break;
        }
    }
}
void Game::settleCrew(bool eliClear) {
    auto& p=plan_;auto roster=teamRoster();int free=0,held=0;
    for(int id:roster) {
        auto& m=p.members[id];if(m.cell<0) continue;
        if(id==eliSlot) {m.state=eliClear ? Clear : Caught;continue;}
        if(m.state==Clear) {
            ++free;if(p.kind==0 && !field_.survey) {communityState_.contacts[id].onRoster=false;prison_.people[id].health=0;++communityState_.releases;encounters_.crew[id]=0;}
            m.update=p.kind==0 && !field_.survey ? "Reached freedom." : "Returned with the team.";
        } else {
            ++held;m.state=Caught;auto& c=communityState_.contacts[id];auto& body=prison_.people[id];
            body.penalty=std::max(body.penalty,2+p.kind+planRoll(3));body.health=std::max(1,body.health-240);
            setContactRegard(id,-6-p.kind);m.kit={};m.update="Detained and restricted after the operation.";
            if(planRoll(100)>std::clamp(36+c.regard/3+c.courage/4,10,90)) {
                encounters_.crew[id]=0;if(id==p.leader) p.leader=-1;m.update+=" Left the crew.";
            }
        }
    }
    if(!eliClear) p.members[eliSlot].kit={};
    if(field_.clock.motion.enabled) returnGalleryPacks();
    if(field_.enabled && held) observeField();
    p.notice=std::to_string(free)+" crew returned clear, "+std::to_string(held)+" detained."+(field_.enabled && !field_.noticed ? "" : " Security has been reinforced.");
    if(field_.clock.motion.enabled) {
        const char* context=held || !eliClear ? "gallery_debrief_held" : field_.noticed ? "gallery_debrief_alarm" : "gallery_debrief_clear";
        const auto pool=writing_->communityWords.find(context);
        if(pool!=writing_->communityWords.end()) {
            const auto& lines=pool->second;
            p.notice+=" "+lines[(seed_+p.runs*11u+unsigned(tick_/minuteSteps()))%lines.size()];
        }
    }
}
void Game::resolveOperation(bool success) {
    auto& p=plan_;
    if(!success) {endMaze(true);return;}
    if(field_.enabled && (field_.survey || p.kind!=0)) {concludeField(true);return;}
    if(p.kind==0) {encounters_.maze=false;finish(Phase::Escaped);return;}
    settleCrew(true);p.live=false;encounters_.maze=false;
    if(p.kind==2) {int cut=std::min(prison_.wallet,18+planRoll(24));prison_.wallet-=cut;credits_+=cut;p.notice+=" Recovered "+std::to_string(cut)+" credits.";}
    else {
        int taken=0;
        for(int i=0;i<6;++i) {int dish=26+planRoll(6);if(prison_.foodStock[dish]>0 && prison_.pantry[dish]<99) {--prison_.foodStock[dish];++prison_.pantry[dish];++taken;}}
        if(prison_.goods[6]>0 && tradeStock_[6]<9) {--prison_.goods[6];++tradeStock_[6];}
        p.notice+=" Recovered "+std::to_string(taken)+" pantry items.";
    }
    nextEscape_=tick_+1440*minuteSteps();escapeRoute_=-1;escapeDecision_=-1;
    subtitle_={"","Eli",p.notice,tick_+360};
}
void Game::startRound(int actor,int guard) {
    auto& e=encounters_;e.duel=actor;e.guardIndex=guard;e.rivalHP=9+communityState_.contacts[actor].courage/12+(isWarden(actor) ? 4 : 0);
    e.round=e.charges=e.damageDealt=0;e.line=personName(actor)+" is ready to confront Eli.";
}
}
