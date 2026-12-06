#include "sim.hpp"
#include <algorithm>
#include <bit>
#include <numeric>

namespace wd {
namespace {
int cellOf(const GalleryBody& body,int width) {
    return (body.y/galleryUnit)*width+body.x/galleryUnit;
}

void placeBody(GalleryBody& body,int cell,int width,int breath) {
    body={};
    body.x=body.previousX=(cell%width)*galleryUnit+galleryUnit/2;
    body.y=body.previousY=(cell/width)*galleryUnit+galleryUnit/2;
    body.breath=breath;
}

int easeVelocity(int from,int to,int rate) {
    return from+std::clamp(to-from,-rate,rate);
}

void walkBody(const Game& g,GalleryBody& body,int dx,int dy,int speed) {
    constexpr int radius=galleryUnit*21/100;
    const auto open=[&](int x,int y) {
        return g.mazeTile((y/galleryUnit)*g.mapWidth()+x/galleryUnit)!='#';
    };
    const auto clear=[&](int x,int y) {
        return open(x-radius,y-radius) && open(x+radius,y-radius) &&
            open(x-radius,y+radius) && open(x+radius,y+radius);
    };
    body.previousX=body.x;
    body.previousY=body.y;
    if(dx && dy) speed=speed*181/256;
    body.vx=easeVelocity(body.vx,dx*speed,dx ? 36 : 44);
    body.vy=easeVelocity(body.vy,dy*speed,dy ? 36 : 44);
    if(clear(body.x+body.vx,body.y)) body.x+=body.vx;
    else body.vx=0;
    if(clear(body.x,body.y+body.vy)) body.y+=body.vy;
    else body.vy=0;

    // A small correction helps a shoulder past a doorway while maintaining free movement across the floor.
    if(dx && !dy && !body.vx) {
        const int centre=(body.y/galleryUnit)*galleryUnit+galleryUnit/2;
        const int y=easeVelocity(body.y,centre,65);
        if(open(body.x+dx*(radius+speed),centre) && clear(body.x,y)) body.y=y;
    }
    if(dy && !dx && !body.vy) {
        const int centre=(body.x/galleryUnit)*galleryUnit+galleryUnit/2;
        const int x=easeVelocity(body.x,centre,65);
        if(open(centre,body.y+dy*(radius+speed)) && clear(x,body.y)) body.x=x;
    }
}
}

int Game::galleryMinutesLeft() const {
    if(!visitorHours(plan_.kind)) return 0;
    const auto& hours=plan_.kind==0 ? prison_.plan.common : prison_.plan.shop;
    return hours.close-int((480+tick_/minuteSteps())%1440);
}

int Game::galleryBreathLimit() const {
    return 10000+120*field_.clock.motion.endurance;
}

const GalleryPack& Game::galleryPack(int id) const {
    const auto& motion=field_.clock.motion;
    return id==eliSlot ? motion.eli.pack : motion.crew.at(id).pack;
}

int Game::packCapacity(int id) const {
    const auto& motion=field_.clock.motion;
    if(id==eliSlot) return 3400+std::min(42,encounters_.strength)*62+motion.endurance*37;
    return 3100+motion.conditioning.at(id)*65;
}

int Game::packWeight(int id) const {
    const auto& kit=plan_.members.at(id).kit;
    const auto& pack=galleryPack(id);
    int mass=std::inner_product(kit.begin(),kit.end(),gearWeight.begin(),0);
    if(id==eliSlot && storageEnabled()) mass+=storageWeight(StorageSite::Carry);
    if(plan_.live) {
        mass+=std::inner_product(pack.tools.begin(),pack.tools.end(),gearWeight.begin()+6,0);
        mass+=std::inner_product(pack.rations.begin(),pack.rations.end(),rationWeight.begin(),0);
        mass+=std::inner_product(pack.finds.begin(),pack.finds.end(),findWeight.begin(),0);
    } else if(id==eliSlot) {
        for(int i=0;i<int(expeditionFood.size());++i)
            mass+=rationWeight[i]*std::min(field_.clock.motion.plannedFood[i],personalStock(expeditionFood[i]));
        for(int i=0;i<int(arenaGear.size());++i)
            mass+=gearWeight[6+i]*std::min(field_.clock.motion.plannedTools[i],encounters_.gear[i]);
    }
    return mass;
}

bool Game::fieldPackingAvailable(int id) const {
    if(!field_.clock.motion.enabled || phase_!=Phase::Playing || id<0 || id>eliSlot || encounters_.duel>=0) return false;
    if(plan_.live) return id==eliSlot || plan_.members[id].cell>=0;
    if(id==eliSlot) return true;
    const auto crew=teamRoster();
    return std::ranges::find(crew,id)!=crew.end() && ((atlas_.outside && atlas_.deployed[id]) || briefable(id));
}

void Game::fieldSupplies(FieldAction action,int id,int item) {
    if(!fieldPackingAvailable(id) || id!=eliSlot) return;
    auto& motion=field_.clock.motion;
    auto& pack=motion.eli.pack;
    auto record=[&] {input_.push_back({tick_,Action::Count,34,fieldCode(action,id,item)});};
    if(action==FieldAction::Provision) {
        if(plan_.live || item>=2*int(expeditionFood.size())) return;
        const int food=item/2;
        auto& requested=motion.plannedFood[food];
        if(item%2) {
            if(requested>=std::min(9,personalStock(expeditionFood[food])) || packWeight(id)+rationWeight[food]>packCapacity(id)) return;
            record();++requested;
        } else if(requested) {record();--requested;}
    } else if(action==FieldAction::PackTool) {
        if(plan_.live || item>=2*int(arenaGear.size())) return;
        const int tool=item/2;
        auto& requested=motion.plannedTools[tool];
        if(item%2) {
            if(requested>=std::min(15,encounters_.gear[tool]) || packWeight(id)+gearWeight[6+tool]>packCapacity(id)) return;
            record();++requested;
        } else if(requested) {record();--requested;}
    } else if(action==FieldAction::EatRation && plan_.live) {
        if(item>=int(expeditionFood.size())) return;
        const int supply=item==0 ? 26 : item==1 ? 27 : 31;
        const int ration=storageId(StorageKind::Food,supply);
        const int propertyRation=storageId(StorageKind::Property,10);
        const bool bagStock=storageEnabled() && storedCount(StorageSite::Carry,ration)>0;
        const bool pocketApple=storageEnabled() && item==0 && storedCount(StorageSite::Carry,propertyRation)>0;
        if(!pack.rations[item] && !bagStock && !pocketApple) return;
        record();
        if(pack.rations[item]) --pack.rations[item];
        else takeStored(StorageSite::Carry,bagStock ? ration : propertyRation);
        relief(Need::Food,item==1 ? 790 : 490);
        if(item!=1) relief(Need::Hydration,130);
        motion.eli.breath=std::min(galleryBreathLimit(),motion.eli.breath+370);
        encounters_.line="Eli took a minute for a ration. There is a little more room in his pack.";
    } else if(action==FieldAction::DiscardFind && plan_.live && item<int(findNames.size()) && pack.finds[item]) {
        record();--pack.finds[item];
        if(item>=4 && item<cashFind) pack.condition.take(item-4);
        totalGalleryFinds(false);
        encounters_.line="Eli discarded one "+std::string(findNames[item])+" to make room.";
    }
}

void Game::totalGalleryFinds(bool returnedOnly) {
    auto& field=field_;
    field.haul={};field.haulCondition={};
    for(int id=0;id<=eliSlot;++id) {
        const auto& member=plan_.members[id];
        if(member.cell<0 || (returnedOnly && member.state!=Clear)) continue;
        const auto& pack=galleryPack(id);
        for(int i=0;i<int(findNames.size());++i) field.haul[i]+=pack.finds[i];
        for(int i=0;i<cashFind-4;++i) {
            auto& to=field.haulCondition.pieces[i];
            const auto& from=pack.condition.pieces[i];
            to.insert(to.end(),from.begin(),from.end());
        }
    }
}

bool Game::addGalleryReward(int item) {
    for(int n=0;n<=inmateCount;++n) {
        const int id=n==0 ? eliSlot : n-1;
        const auto& member=plan_.members[id];
        if(member.cell<0 || (id!=eliSlot && member.state!=Clear) || packWeight(id)+findWeight[item]>packCapacity(id)) continue;
        auto& body=id==eliSlot ? field_.clock.motion.eli : field_.clock.motion.crew[id];
        ++body.pack.finds[item];
        return true;
    }
    return false;
}

void Game::returnGalleryPacks() {
    totalGalleryFinds(true);
    auto& motion=field_.clock.motion;
    for(int id=0;id<=eliSlot;++id) {
        if(plan_.members[id].cell<0) continue;
        auto& pack=(id==eliSlot ? motion.eli : motion.crew[id]).pack;
        if(id==eliSlot && plan_.members[id].state==Clear)
            for(int n=0;n<int(arenaGear.size());++n) encounters_.gear[n]+=pack.tools[n];
        for(int n=0;n<int(expeditionFood.size());++n) {
            const auto good=expeditionFood[n];
            if(id==eliSlot)
                for(int i=0;i<pack.rations[n] && personalStock(good)<personalLimit(good);++i) changePersonalGood(good,1);
            else communityState_.contacts[id].possessions[int(good)]+=pack.rations[n];
        }
        pack={};
    }
}

void Game::spawnGalleryBodies() {
    auto& motion=field_.clock.motion;
    motion.keys=0;motion.nextHazard=motion.restUntil=tick_;
    const int reserve=std::clamp(need(Need::Stamina),2500,10000);
    placeBody(motion.eli,encounters_.cell,plan_.width,galleryBreathLimit()*reserve/10000);
    for(int id=0;id<inmateCount;++id) {
        auto& body=motion.crew[id];
        const auto& member=plan_.members[id];
        if(member.cell<0) {body={};continue;}
        placeBody(body,member.cell,plan_.width,std::max(2000,prison_.people[id].rest));
    }
    for(int id=0;id<=eliSlot;++id) {
        auto& member=plan_.members[id];
        if(member.cell<0) continue;
        // Older loadouts can exceed the new capacity. Leave the excess in shared storage.
        for(int i=kitCount-1;i>=0 && packWeight(id)>packCapacity(id);--i)
            while(member.kit[i]>0 && packWeight(id)>packCapacity(id)) {
                --member.kit[i];++plan_.shared[i];
            }
        auto& pack=(id==eliSlot ? motion.eli : motion.crew[id]).pack;
        for(int n=0;n<int(expeditionFood.size());++n) {
            const auto good=expeditionFood[n];
            auto room=std::max(0,(packCapacity(id)-packWeight(id))/rationWeight[n]);
            if(id==eliSlot) {
                const int count=std::min({room,motion.plannedFood[n],personalStock(good)});
                for(int i=0;i<count;++i) changePersonalGood(good,-1);
                pack.rations[n]=count;
            } else {
                auto& count=communityState_.contacts[id].possessions[int(good)];
                if(count>0 && room>0) {--count;++pack.rations[n];break;}
            }
        }
        if(id==eliSlot) for(int n=0;n<int(arenaGear.size());++n) {
            const int room=std::max(0,(packCapacity(id)-packWeight(id))/gearWeight[6+n]);
            const int count=std::min({room,motion.plannedTools[n],encounters_.gear[n]});
            pack.tools[n]=count;encounters_.gear[n]-=count;
        }
    }
}

void Game::stopGallery() {
    auto& motion=field_.clock.motion;
    motion.keys=0;
    motion.eli.vx=motion.eli.vy=0;
    motion.eli.running=false;
}

void Game::moveThroughGallery() {
    auto& motion=field_.clock.motion;
    auto& body=motion.eli;
    auto& encounter=encounters_;
    const int keys=motion.keys;
    const int dx=bool(keys&galleryRight)-bool(keys&galleryLeft);
    const int dy=bool(keys&galleryDown)-bool(keys&galleryUp);
    const bool trying=(dx || dy) && (keys&gallerySprint);
    if(body.winded && !trying && body.breath>=galleryBreathLimit()/4) body.winded=false;
    const bool run=trying && !body.winded && body.breath>0 && need(Need::Stamina)>850;
    const int burden=packWeight(eliSlot)*100/packCapacity(eliSlot);
    walkBody(*this,body,dx,dy,run ? 166-burden/8 : 103-burden/17);
    body.running=run && (body.x!=body.previousX || body.y!=body.previousY);
    if(body.running) {
        body.breath=std::max(0,body.breath-62-burden/7);
        motion.restUntil=tick_+27;
        body.winded=body.breath==0;
        if(tick_%10==0) relief(Need::Stamina,-21);
    } else if(tick_>=motion.restUntil) {
        const int rate=(dx || dy ? 36 : 55)+motion.recovery;
        const int capacity=galleryBreathLimit()*std::clamp(need(Need::Stamina)+2100,3500,10000)/10000;
        if(body.breath<capacity) body.breath=std::min(capacity,body.breath+rate);
    }
    const int next=cellOf(body,mapWidth());
    if(next==encounter.cell) return;
    encounter.trail[2]=encounter.trail[1];
    encounter.trail[1]=encounter.trail[0];
    encounter.trail[0]=encounter.cell;
    encounter.cell=next;
    const char tile=mazeTile(next);
    if(tile>='1' && tile<='3' && !(encounter.seals&(1<<(tile-'1')))) {
        encounter.seals|=1<<(tile-'1');
        encounter.line="A brass seal clicks into the satchel. "+std::to_string(std::popcount(unsigned(encounter.seals)))+" secured.";
    }
    if(!lawfulSurvey() || tile<'a' || tile>'a'+cashFind) mapDiscovery(next);
    revealMap();
    assessGalleryHazard();
    if(encounter.maze) finishGalleryExit();
}

void Game::assessGalleryHazard() {
    auto& e=encounters_;
    auto& motion=field_.clock.motion;
    if(visitorHours(plan_.kind)) return;
    const char tile=mazeTile(e.cell);
    if(tile=='C' || tile=='@' || (tile=='$' && e.turn%3==0)) {
        const bool newAlert=!field_.noticed;
        observeField();
        for(auto& guard:e.guards) if(guard.actor>=0) {guard.target=e.cell;guard.alert=6;}
        if(newAlert) e.line="A warning light flashed as Eli passed. The patrol has the location.";
    }
    const bool active=tile=='~' || (tile=='!' && e.turn%3!=0) || (tile=='%' && e.turn%2==0);
    if(!active || tick_<motion.nextHazard) return;
    motion.nextHazard=tick_+36;
    if(e.shields>0) {--e.shields;e.line="Eli's protection took the impact.";}
    else {health_=std::max(0,health_-420);e.line="The gallery hazard caught Eli before he cleared it.";}
    if(!health_) {log(Kind::EscapeDeath);finish(Phase::Dead);e.maze=false;}
}

bool Game::finishGalleryExit() {
    auto& p=plan_;
    auto& e=encounters_;
    if(field_.survey || e.cell!=p.exit || e.seals!=7) return false;
    if(std::ranges::any_of(p.members.begin(),p.members.begin()+inmateCount,[](const auto& m){return m.cell>=0 && !m.state;})) {
        e.line="The exit is open. Wait here for the crew or leave with those who made it.";
        return false;
    }
    resolveOperation(true);
    return true;
}

void Game::moveGalleryCrew() {
    auto& motion=field_.clock.motion;
    for(int id=0;id<inmateCount;++id) {
        auto& member=plan_.members[id];
        auto& body=motion.crew[id];
        body.previousX=body.x;body.previousY=body.y;
        body.running=false;
        if(member.cell<0 || member.state) continue;
        if(body.waypoint<0 || body.waypoint==member.cell) {
            body.waypoint=-1;
            body.breath=std::min(10500,body.breath+54);
            continue;
        }
        const int target=body.waypoint;
        const int closeX=(target%plan_.width)*galleryUnit+galleryUnit/2;
        const int closeY=(target/plan_.width)*galleryUnit+galleryUnit/2;
        const bool hurried=(motion.keys&gallerySprint) || (field_.noticed && encounters_.seals==7);
        if(!hurried && body.breath>=2200) body.winded=false;
        const bool run=hurried && !body.winded && body.breath>0;
        const int burden=packWeight(id)*100/packCapacity(id);
        const int speed=run ? 153-burden/8 : 102-burden/17;
        body.x=easeVelocity(body.x,closeX,speed);
        body.y=easeVelocity(body.y,closeY,speed);
        body.running=run;
        if(run) {
            body.breath=std::max(0,body.breath-60-burden/7);
            body.winded=body.breath==0;
            if(tick_%10==0) prison_.people[id].rest=std::max(0,prison_.people[id].rest-16);
        } else body.breath=std::min(10500,body.breath+32);
        if(body.x==closeX && body.y==closeY) {
            member.cell=target;
            body.waypoint=-1;
        }
    }
}

std::string Game::galleryDescription() const {
    const auto& e=encounters_;
    const auto& motion=field_.clock.motion;
    const auto pick=[&](std::string key,std::string fallback) {
        const auto it=writing_->communityWords.find(key);
        if(it==writing_->communityWords.end()) return fallback;
        const auto& lines=it->second;
        return lines[(seed_+unsigned(plan_.runs*3+e.turn/18))%lines.size()];
    };
    if(e.duel>=0) return pick("gallery_stopped","A patrol blocks the gallery. Eli can hear his own breathing.");
    if(motion.eli.winded) return pick("gallery_winded","Eli eases down to a walk. Give him a moment to catch his breath.");
    if(field_.noticed) return pick("gallery_alarm","The alarm has carried into the next gallery.");
    if(lawfulSurvey()) {
        const int left=galleryMinutesLeft();
        if(left<=12) return pick("gallery_lastcall","The porter is getting ready to close the gallery.")+" "+std::to_string(left)+(left==1 ? " minute left." : " minutes left.");
        return pick("gallery_public","The pass is valid. The gallery is quiet.");
    }
    if(field_.survey) return pick("gallery_closed","Visitor hours have ended. Staying here is against the rules.");
    return pick("gallery_operation","The gallery is restricted. Finish the operation and reach the exit.");
}
}
