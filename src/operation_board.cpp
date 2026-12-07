#include "sim.hpp"

#include <algorithm>
#include <numeric>

namespace wd {
namespace {
using Move=OperationMove;
using OpStage=OperationStage;
using Store=StorageSite;
using OrderTask=OperationTask;
using Gear=OperationGear;
using Status=OrderState;
using Room=MapRoom;

unsigned roll(unsigned n) {
    n=(n^(n>>16))*0x7feb352du;n=(n^(n>>15))*0x846ca68bu;return n^(n>>16);
}
int kit(Gear gear) {return storageId(StorageKind::Operation,int(gear));}
bool busy(Status state) {return state==Status::Sent || state==Status::Accepted;}
bool escapeDoor(Room kind) {return kind==Room::Gate || kind==Room::ServiceExit;}
}

int Game::operationItem(int task) {
    const std::array items{-1,storageKitId(4),kit(Gear::Disguise),kit(Gear::Mask),kit(Gear::CameraLoop),
        kit(Gear::PatrolFeed),storageKitId(6)};
    return task>=0 && task<int(items.size()) ? items[task] : -1;
}
int Game::operationStock(int task) const {
    const int item=operationItem(task);
    if(item<0) return 0;
    const auto& op=atlas_.board;
    int available=storedCount(Store::Team,item)+storedCount(Store::Carry,item);
    for(int actor:teamRoster()) if(actor!=eliSlot && op.members[actor].attending &&
       op.members[actor].generation==communityState_.contacts[actor].generation)
        available+=int(std::ranges::count(op.members[actor].locker,item,&StoredItem::id));
    return available;
}
bool Game::operationHas(int actor,int item) const {
    if(actor==eliSlot) return storedCount(Store::Carry,item)>0;
    if(actor<0 || actor>=inmateCount) return false;
    const auto& member=atlas_.board.members[actor];
    return member.generation==communityState_.contacts[actor].generation &&
        std::ranges::any_of(member.locker,[&](StoredItem unit){return unit.id==item;});
}
bool Game::operationKnows(int room) const {
    if(room<0 || room>=int(atlas_.rooms.size())) return false;
    const auto& entry=atlas_.rooms[room];
    const auto& floor=atlas_.floors[entry.floor];
    return std::ranges::find(floor.chartDoors,room,&MapSketchDoor::room)!=floor.chartDoors.end() ||
        (!atlas_.revised && mapCharted(entry.floor,entry.door));
}
bool Game::operationFollows(int actor) const {
    const auto& op=atlas_.board;
    const auto& member=op.members[actor];
    const auto& c=communityState_.contacts[actor];
    return !busy(member.order.status) && !prison_.people[actor].penalty &&
        actorMovement(actor).activity!=ActorRoutine::Working && c.regard>=-10 &&
        (op.stage!=OpStage::Active || member.attending);
}
std::string Game::operationBarrier() const {
    const auto& op=atlas_.board;
    if(op.stage!=OpStage::Ready) return "Finish the scouting and preparation stages first.";
    if(!operationKnows(op.target) || atlas_.rooms[op.target].underConstruction) return "Scout the target again after the works.";
    if(op.eliSneakDay==calendarDay() && !atWork()) return "Eli has used today's outing. Launch on another day.";
    if(op.loot && !atlas_.rooms[op.target].stock) return "The target is empty. Pick another room or wait for stock.";
    for(int task=1;task<int(OrderTask::Count);++task)
        if(operationStock(task)<op.required[task]) return "Still needed: "+storageName(operationItem(task))+".";
    const auto target=atlas_.rooms[op.target].kind;
    if(target==Room::Vault && !operationHas(eliSlot,storageKitId(op.loud ? 5 : 4))) {
        const auto crew=teamRoster();
        if(std::ranges::none_of(crew,[&](int actor){
            return actor!=eliSlot && op.members[actor].attending && operationHas(actor,storageKitId(op.loud ? 5 : 4));
        })) return op.loud ? "Issue a breach charge or take one in Eli's inventory." : "Issue a seal or take one in Eli's inventory.";
    }
    if(!op.loot && target==Room::ServiceExit && !operationHas(eliSlot,storageKitId(6)))
        return "Carry a heavy tool to prepare the service route.";
    const auto crew=teamRoster();
    for(int actor:crew) {
        if(actor!=eliSlot && op.loot && op.members[actor].bonus>=0) {
            const int item=op.members[actor].bonus;
            const auto promised=std::ranges::count_if(crew,[&](int id){return id!=eliSlot && op.members[id].bonus==item;});
            if(storedCount(Store::Team,item)<promised) return "A promised item bonus is short in the locker.";
        }
        if(actor!=eliSlot && !op.members[actor].attending) continue;
        const auto& member=actor==eliSlot ? op.members[0] : op.members[actor];
        if(actor!=eliSlot && (!operationFollows(actor) || busy(member.order.status) ||
            actorMovement(actor).activity==ActorRoutine::Working || member.sneakDay==calendarDay()))
            return personName(actor)+" is unavailable today. Change attendance or wait.";
        if(op.loud && !operationHas(actor,kit(Gear::Mask))) return "Give every participant a face covering.";
        if(op.loud) {
            bool armed=false;
            for(int i=0;i<5;++i) armed|=operationHas(actor,storageId(StorageKind::Gear,i));
            if(!armed && !(actor==eliSlot && operationHas(eliSlot,storageKitId(5))))
                return "Equip everyone joining the loud entry.";
        }
    }
    return {};
}
void Game::normalizeOperationShares(int excluded) {
    auto& op=atlas_.board;
    const auto crew=teamRoster();
    for(int i=0;i<inmateCount;++i) if(std::ranges::find(crew,i)==crew.end()) {
        op.shares[eliSlot]+=op.shares[i];op.shares[i]=0;
    }
    if(excluded>=0) {op.shares[eliSlot]+=op.shares[excluded];op.shares[excluded]=0;}
}
void Game::giveOperationSupply(int actor,StoredItem item) {
    if(actor==teamSlot) {
        if(canStow(Store::Team,item.id)>0) stowItem(Store::Team,item);
        else if(canStow(Store::Cell,item.id)>0) stowItem(Store::Cell,item);
        else atlas_.board.heldGoods.push_back(item);
    } else if(actor==eliSlot) {
        if(canStow(Store::Cell,item.id)>0) stowItem(Store::Cell,item);
        else if(canStow(Store::Team,item.id)>0) stowItem(Store::Team,item);
        else atlas_.board.heldGoods.push_back(item);
    } else {
        auto& member=atlas_.board.members[actor];
        if(item.id>=0 && itemWeight(item.id)>0) member.locker.push_back(item);
    }
}
void Game::rememberOperationRoute(int actor,int room) {
    if(room<0 || room>=int(atlas_.rooms.size())) return;
    auto& member=atlas_.board.members[actor];
    if(std::ranges::find(member.routes,room)==member.routes.end()) member.routes.push_back(room);
    const auto& r=atlas_.rooms[room];
    if(r.underConstruction) return;
    if(atlas_.revised) surveyPrisonFloor(r.floor,r.door,5800);
    else {
        auto& floor=atlas_.floors[r.floor];
        const int columns=(floor.width+mapChartScale-1)/mapChartScale;
        floor.chart[(r.door.y/mapChartScale)*columns+r.door.x/mapChartScale]=1;
    }
}
std::string Game::operationBoardAccessReason() const {
    if(phase_!=Phase::Playing || !atlas_.board.enabled) return "The operation board is unavailable.";
    if(confined()) return "Eli is in the holding booth until "+timestamp(confinementEnd(),minuteSteps())+
        ". Planning is locked during disciplinary confinement.";
    if(atWork()) return "The operation board is unavailable during work.";
    if(atlas_.outside || atlas_.room>=0 || plan_.live || encounters_.duel>=0 ||
       atlas_.board.stage==OpStage::Active || (publicPlace()!=PublicPlace::Cell && publicPlace()!=PublicPlace::Common))
        return "Use the operation board in the cell or common room.";
    return {};
}

std::string Game::operationAction(int code) {
    auto& op=atlas_.board;
    if(code<0 || code/operationStride>=int(Move::Count) || phase_!=Phase::Playing) return {};
    const auto action=Move(code/operationStride);
    const int arg=code%operationStride;
    const auto record=[&]{input_.push_back({tick_,Action::Count,40,code});};
    const auto say=[&](std::string text) {op.message=std::move(text);return op.message;};
    if(action==Move::Enable) {
        if(!op.enabled && atlas_.enabled && !atlas_.outside && atlas_.room<0 && !plan_.live && !encounters_.maze) {
            record();op.enabled=true;op.shares[eliSlot]=100;
            for(int id=1;id<int(atlas_.rooms.size());++id)
                if(atlas_.rooms[id].kind==Room::Cell) atlas_.rooms[id].stock=1+int(roll(seed_+id*103u)%2);
        }
        return {};
    }
    if(const auto reason=operationBoardAccessReason();!reason.empty()) return reason;
    if(plan_.leader>=0) return "The crew leader controls these orders.";
    const auto crew=teamRoster();
    const auto resident=[&](int id){return id>=0 && id<inmateCount && std::ranges::find(crew,id)!=crew.end();};
    const auto reset=[&] {
        op.target=-1;op.loud=op.workCover=op.leftWorkCover=false;op.summary.clear();op.required={};op.shares={};op.shares[eliSlot]=100;
        for(auto& member:op.members) {member.attending=false;member.bonus=-1;member.order={};}
    };
    switch(action) {
        case Move::Choose:
            if(arg>1 || (op.stage!=OpStage::Empty && op.stage!=OpStage::Result)) return {};
            record();reset();op.loot=arg!=0;op.stage=OpStage::Scout;
            return say(op.loot ? "Scout the prison and select a known room to loot." : "Find a route to the boundary before preparing equipment.");
        case Move::Target:
            if(op.stage!=OpStage::Scout || !operationKnows(arg) || arg==0) return "Scout the room before selecting it.";
            if(op.loot ? escapeDoor(atlas_.rooms[arg].kind) || atlas_.rooms[arg].kind==Room::Stair :
                        !escapeDoor(atlas_.rooms[arg].kind)) return "Choose a target that matches this operation.";
            record();op.target=arg;return say("Target marked: "+atlas_.rooms[arg].name+".");
        case Move::Advance:
            if(op.stage==OpStage::Scout && operationKnows(op.target)) {
                record();op.stage=OpStage::Prepare;
                if(atlas_.rooms[op.target].kind==Room::Vault) op.required[int(OrderTask::FindSeal)]=1;
                if(!op.loot && atlas_.rooms[op.target].kind==Room::ServiceExit) op.required[int(OrderTask::FindTool)]=1;
                return say("Set the supplies you want and assign orders. Replies arrive while time runs.");
            }
            if(op.stage==OpStage::Prepare) {
                for(int i=1;i<int(OrderTask::Count);++i) if(operationStock(i)<op.required[i])
                    return "Still needed: "+storageName(operationItem(i))+".";
                record();op.stage=OpStage::Ready;return say("Choose who joins the final trip, then launch.");
            }
            return "Choose a known target first.";
        case Move::Back:
            if(op.stage!=OpStage::Prepare && op.stage!=OpStage::Ready) return {};
            record();op.stage=op.stage==OpStage::Ready ? OpStage::Prepare : OpStage::Scout;
            return say("The plan is open for changes.");
        case Move::Cancel:
            if(op.stage==OpStage::Empty || op.stage==OpStage::Active) return {};
            record();reset();op.stage=OpStage::Empty;return say("Plan filed. The explored map stays on the board.");
        case Move::Order: {
            const int actor=arg/16,task=arg%16;
            if(!resident(actor) || task>=int(OrderTask::Count) ||
               (op.stage!=OpStage::Scout && op.stage!=OpStage::Prepare) || (op.stage==OpStage::Scout && task!=0)) return {};
            auto& member=op.members[actor];
            const int generation=communityState_.contacts[actor].generation;
            if(member.generation!=generation) {member={};member.generation=generation;}
            auto& order=member.order;
            if(busy(order.status)) return "This teammate already has an order.";
            const int serial=order.serial+1;
            record();order={};order.serial=serial;order.task=task;
            order.status=Status::Sent;order.target=op.target;
            order.contactAt=tick_+(45+roll(seed_+actor*619u+serial*3571u)%101)*minuteSteps();
            order.report="Order sent. A reply will arrive within a few hours.";
            return say(personName(actor)+" will receive the order on the wing.");
        }
        case Move::Require: {
            const int item=arg/16,qty=arg%16;
            if(op.stage!=OpStage::Prepare || item<=0 || item>=int(OrderTask::Count) || qty>8) return {};
            record();op.required[item]=qty;return say("Supply list updated.");
        }
        case Move::Approach:
            if(op.stage!=OpStage::Ready || arg>2) return {};
            record();op.loud=arg==1;op.workCover=arg==2;
            return say(arg==1 ? "Loud entry. Everyone needs equipment and a face covering." :
                arg==2 ? "Work cover. Launch from a scheduled shift at the target." : "Quiet entry selected.");
        case Move::Attend:
            if(op.stage!=OpStage::Ready || !resident(arg)) return {};
            record();op.members[arg].attending=!op.members[arg].attending;return {};
        case Move::Share: {
            const int actor=arg/128,percent=arg%128;
            if(!op.loot || op.stage!=OpStage::Ready || percent>100 || (actor!=eliSlot && actor!=teamSlot && !resident(actor))) return {};
            record();normalizeOperationShares();
            const int old=op.shares[actor];
            if(percent<old) op.shares[actor==eliSlot ? teamSlot : eliSlot]+=old-percent;
            else {
                int needed=percent-old;
                const auto take=[&](int from) {
                    if(from==actor) return;
                    const int units=std::min(needed,op.shares[from]);op.shares[from]-=units;needed-=units;
                };
                take(eliSlot);take(teamSlot);for(int id:crew) take(id);
            }
            op.shares[actor]=percent;
            return {};
        }
        case Move::Ship: case Move::Reward: {
            const int actor=arg%32,item=arg/32;
            if(!resident(actor) || itemWeight(item)<=0 || storedCount(Store::Team,item)<1) return "That item is unavailable.";
            if(action==Move::Reward) {
                if(!op.loot || op.stage!=OpStage::Ready) return {};
                record();op.members[actor].bonus=op.members[actor].bonus==item ? -1 : item;
                return say("Item bonus updated.");
            }
            record();
            op.shipments.push_back({actor,communityState_.contacts[actor].generation,takeStored(Store::Team,item),
                tick_+(65+roll(seed_+unsigned(tick_)+actor)%101)*minuteSteps()});
            return say(storageName(item)+" is on its way to "+personName(actor)+"'s cell locker.");
        }
        case Move::GiftCredits:
            if(!resident(arg) || field_.fund<5) return "The team fund needs five credits.";
            record();field_.fund-=5;prison_.people[arg].earnings+=5;setContactRegard(arg,7);
            op.members[arg].frustration=std::max(0,op.members[arg].frustration-1);
            return say(personName(arg)+" received five credits from the team fund.");
        default: return {};
    }
}

void Game::tickOperationBoard() {
    auto& op=atlas_.board;
    if(!op.enabled || tick_%minuteSteps()!=0) return;
    const auto crew=teamRoster();
    for(auto it=op.heldGoods.begin();it!=op.heldGoods.end();) {
        if(canStow(Store::Team,it->id)>0) {stowItem(Store::Team,*it);it=op.heldGoods.erase(it);}
        else ++it;
    }
    for(auto it=op.shipments.begin();it!=op.shipments.end();) {
        if(it->due>tick_) {++it;continue;}
        const int id=it->recipient;
        auto& c=communityState_.contacts[id];
        const bool delivered=std::ranges::find(crew,id)!=crew.end() && c.generation==it->generation;
        if(delivered) {
            auto& member=op.members[id];
            if(member.generation!=c.generation) {member={};member.generation=c.generation;}
            giveOperationSupply(id,it->item);setContactRegard(id,2);
            op.message=personName(id)+" confirmed delivery of "+storageName(it->item.id)+".";
        } else {
            giveOperationSupply(teamSlot,it->item);
            op.message="A shipment came back to the team locker. The recipient left the crew.";
        }
        it=op.shipments.erase(it);
    }
    normalizeOperationShares();
    for(int id=0;id<inmateCount;++id)
        if(std::ranges::find(crew,id)==crew.end()) op.members[id].sharesKnowledge=false;
    for(int id:crew) {
        if(id==eliSlot) continue;
        auto& m=op.members[id];
        auto& c=communityState_.contacts[id];
        if(m.generation!=c.generation) {m={};m.generation=c.generation;}
        if(!m.sharesKnowledge) {
            m.sharesKnowledge=true;
            for(int room:m.routes) rememberOperationRoute(id,room);
        }
        auto& order=m.order;
        if(!busy(order.status)) continue;
        const auto random=roll(seed_+unsigned(id)*1999u+unsigned(order.serial)*15791u+unsigned(order.contactAt));
        const auto task=OrderTask(order.task);
        const bool scout=task==OrderTask::ScoutRoute;
        if(order.status==Status::Sent && tick_>=order.contactAt) {
            const int appetite=std::clamp(78+c.regard/3+c.courage/7-m.frustration*8,17,96);
            if(int(random%100)>=appetite) {
                order.status=Status::Declined;
                order.report=std::array{"I read the slip. I'm sitting this one out.",
                    "I can do the next job, maybe. I need some time to myself first.",
                    "I got the note. Find somebody who is willing to take the risk."}[(random>>9)%3];
                continue;
            }
            order.status=Status::Accepted;
            order.finishAt=tick_+(55+(random>>12)%145)*minuteSteps();
            order.report=scout ? "I got the order. I'll sketch the route when my schedule clears." :
                "I got the order. I'll look for the supply and report what I find.";
        }
        if(order.status!=Status::Accepted || tick_<order.finishAt) continue;
        if((actorMovement(id).activity==ActorRoutine::Working || m.sneakDay==calendarDay()) &&
           !prison_.people[id].penalty && !prison_.lockdown) {
            order.finishAt=tick_+35*minuteSteps();
            order.report=m.sneakDay==calendarDay() ? "I've used my outing today. I'll try on the next good window." :
                "Still on shift. I'll try when I get off.";
            continue;
        }
        const int targetRisk=order.target>=0 && atlas_.rooms[order.target].kind==Room::Vault ? 14 : 0;
        const bool closed=prison_.lockdown || prison_.people[id].penalty;
        int source=-1;
        if(!scout) {
            const auto type=task==OrderTask::FindSeal ? Room::Office :
                task==OrderTask::FindMask || task==OrderTask::FindDisguise ? Room::Laundry :
                task==OrderTask::FindLoop || task==OrderTask::FindFeed ? Room::Security : Room::Workshop;
            for(int i=0;i<int(atlas_.rooms.size());++i) {
                const auto& room=atlas_.rooms[i];
                if(room.kind==type && room.stock && !room.underConstruction) {source=i;break;}
            }
        }
        const bool fail=closed || (!scout && source<0) ||
            int((random>>7)%100)>=std::clamp(70+c.courage/5+c.regard/5-targetRisk-std::min(23,atlas_.security),18,93);
        if(!closed) m.sneakDay=int(calendarDay());
        if(fail) {
            ++m.frustration;
            order.status=Status::Failed;
            const bool stopped=!closed && (random>>18)%4==0;
            if(stopped) prison_.people[id].penalty=std::max(prison_.people[id].penalty,220+int(random%161));
            order.report=closed ? "The wing was on lockdown or I was confined. I couldn't reach the job." :
                !scout && source<0 ? "The room was out of stock or closed for work. I came back empty-handed." :
                stopped ? "A patrol stopped me before I could finish. The duty desk put me on a restriction." :
                std::array{"Someone was there before me. I came back without it.","Too much traffic around the door. I turned back.",
                    "The window closed early. I left before the officers noticed."}[(random>>22)%3];
            if(m.frustration>=2 && c.regard<22 && int((random>>17)%100)<27+m.frustration*9) {
                encounters_.crew[id]=0;normalizeOperationShares();
                if(plan_.leader==id) plan_.leader=-1;
                order.report+=" I'm leaving the crew.";op.message=personName(id)+": "+order.report;
            }
            continue;
        }
        order.status=Status::Done;
        m.frustration=std::max(0,m.frustration-1);
        if(scout) {
            int known=order.target;
            if(known<0) {
                std::vector<int> choices;
                for(int i=1;i<int(atlas_.rooms.size());++i) {
                    const auto& r=atlas_.rooms[i];
                    if(r.underConstruction || operationKnows(i)) continue;
                    if(op.loot ? r.kind!=Room::Stair && !escapeDoor(r.kind) : escapeDoor(r.kind)) choices.push_back(i);
                }
                if(!choices.empty()) known=choices[random%choices.size()];
            }
            if(known>=0) {
                rememberOperationRoute(id,known);order.target=known;
                order.report=std::array{"I marked the approach to ","I drew the landing and turns near ",
                    "Check the map. I found a way up to "}[(random>>14)%3]+atlas_.rooms[known].name+".";
                if(op.target<0) order.report+=" You can select it now.";
            } else order.report="I covered the route again. The board already shows everything I could see.";
        } else {
            --atlas_.rooms[source].stock;
            const int item=operationItem(order.task);
            const bool kept=(c.personality==1 || c.personality==3) && c.regard<40 && (random>>21)%5==0;
            if(kept) {
                giveOperationSupply(id,{item});order.report="I came back without anything to put in the team locker.";
            } else if(canStow(Store::Team,item)>0) {
                stowItem(Store::Team,{item});
                order.report=std::array{"I brought back ","I got hold of ","It's in the locker now: "}[(random>>13)%3]+
                    storageName(item)+".";
            } else {
                giveOperationSupply(id,{item});
                order.report="I found "+storageName(item)+", but the team locker is full. It is in my cell locker.";
            }
        }
    }
    // A resident-led crew files the same stages on its own timetable.
    const int boss=plan_.leader;
    if(boss<0 || std::ranges::find(crew,boss)==crew.end() || atlas_.outside || atlas_.room>=0 ||
       op.stage==OpStage::Active || tick_<op.leaderRevisits) return;
    auto& leader=op.members[boss];
    if(op.stage==OpStage::Empty || op.stage==OpStage::Result) {
        op.loot=!capitalResident(boss) && (roll(seed_+unsigned(tick_)+boss)%3!=0);
        op.target=-1;op.loud=op.workCover=op.leftWorkCover=false;op.required={};
        op.stage=OpStage::Scout;op.summary.clear();
        op.shares={};op.shares[eliSlot]=op.loot ? 55 : 100;if(op.loot) op.shares[boss]=45;
        for(auto& member:op.members) {member.attending=false;member.bonus=-1;member.order={};}
        op.message=personName(boss)+(op.loot ? " filed a looting plan." : " filed a jailbreak plan.");
    }
    if(op.stage==OpStage::Scout) {
        if(leader.order.status==Status::Done && operationKnows(leader.order.target)) {
            op.target=leader.order.target;op.stage=OpStage::Prepare;
            op.leaderRevisits=tick_+75*minuteSteps();
            op.message=personName(boss)+" marked "+atlas_.rooms[op.target].name+" on the plan.";
        } else if(!busy(leader.order.status)) {
            const int serial=leader.order.serial+1;
            leader.order={};leader.order.serial=serial;leader.order.task=int(OrderTask::ScoutRoute);
            leader.order.status=Status::Sent;leader.order.contactAt=tick_+35*minuteSteps();
            leader.order.report="I'll check a route myself and bring it back to the board.";
        }
    } else if(op.stage==OpStage::Prepare) {
        const auto kind=atlas_.rooms[op.target].kind;
        const int item=kind==Room::ServiceExit ? storageKitId(6) : storageKitId(4);
        if(!storedCount(Store::Cell,item) && !storedCount(Store::Carry,item)) {
            giveOperationSupply(eliSlot,{item});
            op.message=personName(boss)+" left "+storageName(item)+" in Eli's locker for the trip.";
        }
        leader.attending=leader.sneakDay!=calendarDay() && operationFollows(boss);
        op.stage=OpStage::Ready;op.leaderRevisits=tick_+180*minuteSteps();
    }
}
void Game::settleOperationBoard(bool success,bool caught) {
    auto& op=atlas_.board;
    if(!op.enabled || op.stage!=OpStage::Active) return;
    op.stage=OpStage::Result;
    if(!success) {
        op.summary=caught ? "The duty desk intervened. The final operation failed." : "The crew left without completing the objective.";
        return;
    }
    if(!op.loot) {op.summary="The selected boundary was crossed. The jailbreak is complete.";return;}
    normalizeOperationShares();
    const auto crew=teamRoster();
    if(!op.shares[eliSlot] && std::accumulate(op.shares.begin(),op.shares.end(),0)==0) op.shares[eliSlot]=100;
    // Largest remainders give exact credit totals. Indivisible objects follow the same proportions across the batch.
    std::array<int,teamSlot+1> paid{},deficit{};
    const int cash=atlas_.haulCredits+atlas_.haul[cashFind];
    for(int i=0;i<=teamSlot;++i) {paid[i]=cash*op.shares[i]/100;deficit[i]=cash*op.shares[i]%100;}
    for(int rest=cash-std::accumulate(paid.begin(),paid.end(),0);rest>0;--rest) {
        auto best=std::ranges::max_element(deficit);++paid[best-deficit.begin()];*best=-1;
    }
    field_.fund+=paid[teamSlot];credits_+=paid[eliSlot];
    for(int actor:crew) if(actor!=eliSlot) {
        prison_.people[actor].earnings+=paid[actor];
        if(paid[actor]>0) setContactRegard(actor,4);
        else if(op.members[actor].attending && op.shares[actor]<5) {
            setContactRegard(actor,-8);++op.members[actor].frustration;
        }
        const int bonus=op.members[actor].bonus;
        if(bonus>=0 && storedCount(Store::Team,bonus)>0) {
            giveOperationSupply(actor,takeStored(Store::Team,bonus));setContactRegard(actor,7);
        }
    }
    deficit={};
    const auto stockId=[&](int i) {
        return i<4 ? storageKitId(i) : storageId(StorageKind::Find,i-4);
    };
    for(int i=0;i<cashFind;++i) for(int n=0;n<atlas_.haul[i];++n) {
        for(int j=0;j<=teamSlot;++j) deficit[j]+=op.shares[j];
        auto highest=std::ranges::max_element(deficit);*highest-=100;
        const int who=int(highest-deficit.begin());giveOperationSupply(who,{stockId(i),1});
        if(who<inmateCount) setContactRegard(who,2);
    }
    op.summary="Haul divided: "+std::to_string(cash)+" credits and "+
        std::to_string(std::accumulate(atlas_.haul.begin(),atlas_.haul.begin()+cashFind,0))+
        " items. Eli received "+std::to_string(paid[eliSlot])+" credits and the locker received "+std::to_string(paid[teamSlot])+".";
    if(!op.heldGoods.empty()) op.summary+=" Items that would not fit are held pending space in the team locker.";
}
} // namespace wd
