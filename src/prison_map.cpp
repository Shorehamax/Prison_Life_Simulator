#include "sim.hpp"
#include <algorithm>
#include <cmath>
#include <numeric>
#include <queue>
#include <ranges>

namespace wd {
namespace {
using R=MapRoom;
using M=MapMove;
constexpr int interactDistance=2000;
using OpStage=OperationStage;
using Gear=OperationGear;
int opGear(Gear gear) {return storageId(StorageKind::Operation,int(gear));}
unsigned hash(unsigned n) {
    n=(n^(n>>16))*0x7feb352du;n=(n^(n>>15))*0x846ca68bu;return n^(n>>16);
}
long long distance2(MapPoint a,MapPoint b) {
    const auto dx=static_cast<long long>(a.x)-b.x,dy=static_cast<long long>(a.y)-b.y;
    return dx*dx+dy*dy;
}
bool near(MapPoint a,MapPoint b,int radius) {return distance2(a,b)<1LL*radius*radius;}
bool walkable(const PrisonFloor& floor,MapPoint p,int margin=0) {
    const auto includes=[&](const MapRect& r){return r.contains(p,margin);};
    return std::ranges::any_of(floor.halls,includes) || std::ranges::any_of(floor.open,includes) ||
        std::ranges::any_of(floor.shortcuts,[&](const auto& link){return link.open && includes(link.area);});
}
bool visible(const PrisonFloor& floor,MapPoint from,MapPoint to) {
    for(int i=1;i<8;++i) if(!walkable(floor,{from.x+(to.x-from.x)*i/8,from.y+(to.y-from.y)*i/8})) return false;
    return true;
}
int closestNode(const PrisonFloor& floor,MapPoint at) {
    return int(std::ranges::min_element(floor.nodes,{},[&](const MapNode& node){return distance2(at,node.position);})-floor.nodes.begin());
}
int nextNode(const PrisonFloor& f,int from,int target) {
    if(from==target) return from;
    std::vector<int> first(f.nodes.size(),-1);
    std::queue<int> todo;
    todo.push(from);first[from]=from;
    while(!todo.empty()) {
        const int node=todo.front();todo.pop();
        for(int next:f.nodes[node].links) if(first[next]<0) {
            first[next]=node==from ? next : first[node];
            if(next==target) return first[next];
            todo.push(next);
        }
    }
    return from;
}
MapPoint toward(MapPoint at,MapPoint end,int speed) {
    const auto gap=std::sqrt(double(distance2(at,end)));
    if(gap<=speed) return end;
    return {at.x+int((end.x-at.x)*speed/gap),at.y+int((end.y-at.y)*speed/gap)};
}
R roomKind(PublicPlace place) {
    switch(place) {
        case PublicPlace::Dining: return R::Dining;
        case PublicPlace::Gym: return R::Gym;
        case PublicPlace::Common: return R::Common;
        case PublicPlace::Shop: return R::Shop;
        case PublicPlace::Infirmary: return R::Clinic;
        case PublicPlace::Showers: return R::Showers;
        default: return R::Cell;
    }
}
std::optional<PublicPlace> venue(R room) {
    switch(room) {
        case R::Dining: return PublicPlace::Dining;
        case R::Gym: return PublicPlace::Gym;
        case R::Common: return PublicPlace::Common;
        case R::Shop: return PublicPlace::Shop;
        case R::Clinic: return PublicPlace::Infirmary;
        case R::Showers: return PublicPlace::Showers;
        default: return std::nullopt;
    }
}
std::string roomName(R kind,int number) {
    constexpr std::array names{"Cell","Canteen","Gym","Common room","Shop","Infirmary","Shower block","Laundry","Library",
        "Offices","Security","Armoury","Loading hall","Kitchen","Workshop","Records","Stores","Yard","Utility room",
        "Treasury","Stairwell","Outer gate","Service boundary"};
    const auto name=std::string(names[int(kind)]);
    return (kind==R::Cell || kind==R::Dining || kind==R::Gym || kind==R::Common || kind==R::Shop || kind==R::Stair)
        ? name+" "+std::to_string(number) : name;
}
}

void Game::buildPrisonMap() {
    auto& map=atlas_;
    if(map.revised) {buildPrisonWings();return;}
    map.floors.resize(3);
    const auto link=[](PrisonFloor& f,int a,int b) {
        f.nodes[a].links.push_back(b);f.nodes[b].links.push_back(a);
    };
    std::array<std::array<int,4>,3> bands{};
    for(int floor=0;floor<3;++floor) {
        auto& f=map.floors[floor];
        f.name=std::array{"Ground & yard","Upper wing","Service floor"}[floor];
        f.width=std::array{123000,97000,89000}[floor]+int(hash(seed_+19u*floor)%11000);
        f.height=71000;
        const int middle=f.width/2+int(hash(seed_+floor)%4200)-2100;
        const std::array xs{5700,middle,f.width-5700};
        for(int row=0;row<4;++row) {
            const auto key=hash(seed_+313u*floor+43u*row);
            const int y=6900+row*17900+int(key%2200);
            const int wide=2800+int((key>>9)%3000);
            bands[floor][row]=y;
            f.halls.push_back({3200,y-wide/2,f.width-6400,wide});
            for(int col=0;col<3;++col) {
                f.nodes.push_back({{xs[col],y},{}});
                if(col) link(f,row*3+col-1,row*3+col);
                if(row) {
                    const int old=bands[floor][row-1],vertical=2900+int((key>>(3+col))%2100);
                    f.halls.push_back({xs[col]-vertical/2,old,vertical,y-old});
                    link(f,(row-1)*3+col,row*3+col);
                }
            }
        }
        f.chart.resize(((f.width+mapChartScale-1)/mapChartScale)*((f.height+mapChartScale-1)/mapChartScale));
        for(int n:{1,7,10}) map.cameras.push_back({f.nodes[n].position,floor,int(hash(seed_+n*101u+floor*19u)%4)});
    }
    auto place=[&](R kind,int floor,int row,int column,int slots,int number,bool south) {
        const auto& f=map.floors[floor];
        const int half=f.width/2, space=(half-9850)/slots;
        const int x=(column<slots ? 7900 : half+3850)+(column%slots)*space;
        const int w=space-480-int(hash(seed_+unsigned(map.rooms.size())*29)%330);
        const int y=bands[floor][row], depth=(kind==R::Cell ? 4300 : 6600)+int(hash(seed_+column*93u+floor)%1800);
        PrisonRoom room;
        room.kind=kind;room.floor=floor;room.number=number;
        room.bounds={x,south ? y+3060 : y-3060-depth,w,depth};
        room.door={x+w/2,y};room.node=closestNode(f,room.door);
        room.fittings=int(hash(seed_+floor*41u+number*79u)%5);
        room.stock=kind==R::Cell || kind==R::Stair ? 0 : 1+int(hash(seed_+unsigned(map.rooms.size())*73)%3);
        room.name=roomName(kind,number);
        map.rooms.push_back(std::move(room));
    };
    place(R::Cell,1,1,0,7,0,false);
    map.rooms[0].name="Eli's cell";
    for(int id=0;id<inmateCount;++id) {
        const int f=id<13 ? 1 : 2;
        place(R::Cell,f,1,f==1 ? id+1 : id-13,7,id+1,false);
    }
    constexpr std::array ground{R::Dining,R::Dining,R::Dining,R::Kitchen,R::Shop,R::Shop,R::Clinic,R::Common,
        R::Gym,R::Gym,R::Gym,R::Showers,R::Loading,R::Yard};
    std::array<int,24> counts{};
    for(int i=0;i<int(ground.size());++i)
        place(ground[i],0,i<8 ? 1 : 2,i<8 ? i : i-8,i<8 ? 4 : 3,++counts[int(ground[i])],i>=8);
    constexpr std::array rest{R::Library,R::Records,R::Office,R::Security,R::Armoury,R::Stores,R::Workshop,R::Common,
        R::Laundry,R::Utility,R::Workshop,R::Vault,R::Stores,R::Office,R::Showers,R::ServiceExit};
    for(int i=0;i<int(rest.size());++i) place(rest[i],i<8 ? 1 : 2,2,i%8,4,++counts[int(rest[i])],false);
    place(R::Gate,0,3,0,4,1,true);
    auto& groundFloor=map.floors[0];
    groundFloor.open.push_back({groundFloor.width-36500,bands[0][1]+1000,31000,bands[0][2]-bands[0][1]});
    groundFloor.open.push_back({6200,bands[0][1]+1100,21500,bands[0][2]-bands[0][1]});
    for(int to:{1,2}) for(int side:{0,2}) {
        const int a=int(map.rooms.size());
        for(int f:{0,to}) {
            const int node=side+(to==2 ? 9 : 0);
            const auto at=map.floors[f].nodes[node].position;
            map.rooms.push_back({R::Stair,f,to*2+side,a+(f==0),0,0,0,node,{at.x-1000,at.y-1000,2000,2000},at,true,false,
                f==0 ? (to==1 ? "Stairs to upper wing" : "Stairs to service floor") : "Stairs to ground"});
        }
    }
}

int Game::mapAssignmentRoom(PublicPlace place,Tick day,int actor,int sitting) const {
    const auto kind=roomKind(place);
    if(kind==R::Cell) return actor==eliSlot ? 0 : actor>=0 && actor<inmateCount ? actor+1 : -1;
    std::vector<int> rooms;
    for(int i=0;i<int(atlas_.rooms.size());++i) if(atlas_.rooms[i].kind==kind && !atlas_.rooms[i].underConstruction)
        rooms.push_back(i);
    if(rooms.empty()) return -1;
    return rooms[hash(seed_+unsigned(day)*1709u+unsigned(actor)*23u+unsigned(sitting)*157u+int(place)*67u)%rooms.size()];
}
int Game::mapWorkRoom(int job,Tick day) const {
    if(!atlas_.enabled || job<0 || job>=workListingCount()) return -1;
    const auto action=jobAt(job);
    const auto kind=job==installationJob ? R::Cell : job==shopCleaningJob || job==inventoryAuditJob || action==Action::Stockroom ? R::Shop :
        action==Action::Kitchen || action==Action::Canteen ? R::Kitchen : action==Action::Sort ? R::Laundry :
        action==Action::Bind ? R::Library : action==Action::Archive ? R::Records : action==Action::Dispatch ? R::Office :
        action==Action::WasteCollection ? R::Loading : action==Action::Repair ? R::Utility : R::Workshop;
    std::vector<int> options;
    for(int i=0;i<int(atlas_.rooms.size());++i) if(atlas_.rooms[i].kind==kind)
        options.push_back(i);
    return options.empty() ? -1 : options[hash(seed_+unsigned(day)*19u+unsigned(job)*733u)%options.size()];
}
int Game::mapSceneRoom() const {
    if(!atlas_.enabled) return -1;
    if(inCorner()) return -1;
    if(atlas_.room>=0) return atlas_.room;
    if(atWork()) return mapWorkRoom(activeWorkAssignment(),calendarDay());
    return mapAssignmentRoom(shopping() ? PublicPlace::Shop : publicPlace(),calendarDay(),eliSlot,std::max(0,prison_.mealService));
}

std::string Game::mapEntryBarrier() const {
    if(!atlas_.enabled || phase_!=Phase::Playing || confined() || atWork() || inCorner() || plan_.live || encounters_.maze ||
        encounters_.duel>=0 || theft_.item>=0 || exitSceneProgress()<1 || visit_.stage!=Stage::Idle) return "Eli cannot slip out from here.";
    if(task_.request.id || pending_ || prison_.plate>=0 || prison_.queued || awaitingDiningTray() || needsDiningTable() ||
        encounters_.trainingEnd || workCall().job>=0) return "Finish the current activity first.";
    if(atlas_.room>=0) return {};
    if(atlas_.board.enabled) {
        const auto& b=atlas_.board;
        if(b.stage!=OpStage::Scout && b.stage!=OpStage::Ready) return "Start an operation on the board before leaving.";
        if(b.eliSneakDay==calendarDay()) return "Eli has used today's outing.";
    }
    if(shopping() || (publicPlace()!=PublicPlace::Cell && facilityOpen(publicPlace()))) return {};
    for(auto place:{PublicPlace::Dining,PublicPlace::Common,PublicPlace::Showers,PublicPlace::Shop})
        if(facilityOpen(place)) return {};
    if(atlas_.scheduledClinic && facilityOpen(PublicPlace::Infirmary)) return {};
    if(!prison_.lockdown && storedCount(StorageSite::Carry,storageId(StorageKind::Trade,8))) return {};
    return "The cell door is locked between scheduled movements.";
}
bool Game::mapRoomUnlocked(int id) const {
    const auto& room=atlas_.rooms[id];
    if(room.underConstruction || (atlas_.scheduledClinic && room.kind==R::Clinic && !facilityOpen(PublicPlace::Infirmary))) return false;
    if(room.unlocked || room.kind==R::Stair || room.kind==R::Yard) return true;
    if(atlas_.board.enabled && atlas_.board.stage==OpStage::Active && !atlas_.board.loud &&
       room.kind!=R::Vault && room.kind!=R::Armoury && room.kind!=R::Security && room.kind!=R::Cell &&
       room.kind!=R::Gate && room.kind!=R::ServiceExit && operationHas(eliSlot,opGear(Gear::Disguise))) return true;
    if(room.kind==R::Cell && !prison_.lockdown)
        return facilityOpen(PublicPlace::Dining) || facilityOpen(PublicPlace::Common) || facilityOpen(PublicPlace::Showers) ||
            facilityOpen(PublicPlace::Shop) || (atlas_.scheduledClinic && facilityOpen(PublicPlace::Infirmary));
    if(const auto place=venue(room.kind)) {
        if(!facilityOpen(*place)) return false;
        const int slot=*place==PublicPlace::Dining ? std::max(0,prison_.mealService) : 0;
        return mapAssignmentRoom(*place,calendarDay(),eliSlot,slot)==id;
    }
    return false;
}
int Game::mapRoomAtDoor() const {
    if(!atlas_.outside) return -1;
    int best=-1;long long closest=1LL*interactDistance*interactDistance;
    for(int i=0;i<int(atlas_.rooms.size());++i) {
        const auto& r=atlas_.rooms[i];
        if(r.floor!=atlas_.floor) continue;
        const auto distance=distance2(r.door,atlas_.position);
        if(distance<closest) {best=i;closest=distance;}
    }
    return best;
}
int Game::mapFindNearby() const {
    for(int i=0;i<int(atlas_.finds.size());++i) {
        const auto& f=atlas_.finds[i];
        if(!f.gone && f.floor==atlas_.floor && near(f.position,atlas_.position,1200)) return i;
    }
    return -1;
}
bool Game::mapVisible(int floor,MapPoint at) const {
    const bool blackout=atlas_.incidentFloor==floor && atlas_.incidentKind==0 && tick_<atlas_.incidentUntil;
    const int radius=atlas_.revised ? blackout ? 5500 : 8900 : mapSight;
    return atlas_.outside && floor==atlas_.floor && near(at,atlas_.position,radius) &&
        visible(atlas_.floors[floor],atlas_.position,at);
}
bool Game::mapCameraSees(const PrisonCamera& camera,MapPoint point) const {
    if(!near(camera.position,point,2700+std::min(1850,atlas_.security*120))) return false;
    const int phase=(camera.phase+int(tick_/80))%4;
    const int dx=point.x-camera.position.x,dy=point.y-camera.position.y;
    const int forward=std::array{-dy,dx,dy,-dx}[phase],across=phase%2==0 ? dx : dy;
    return forward>0 && std::abs(across)<forward && visible(atlas_.floors[camera.floor],camera.position,point);
}
bool Game::mapCharted(int floor,MapPoint at) const {
    const auto& f=atlas_.floors[floor];
    if(at.x<0 || at.y<0 || at.x>=f.width || at.y>=f.height) return false;
    const int w=(f.width+mapChartScale-1)/mapChartScale;
    return f.chart[(at.y/mapChartScale)*w+at.x/mapChartScale]!=0;
}
void Game::surveyPrisonFloor(int level,MapPoint at,int radius,int entered) {
    auto& floor=atlas_.floors[level];
    const int columns=(floor.width+mapChartScale-1)/mapChartScale;
    const int rows=(floor.height+mapChartScale-1)/mapChartScale;
    const auto read=[&](MapPoint p)->unsigned char {
        if(std::ranges::any_of(floor.open,[&](MapRect area){return area.contains(p);})) return 2;
        return walkable(floor,p) ? 1 : 0;
    };
    for(int y=std::max(0,(at.y-radius)/mapChartScale);y<std::min(rows,(at.y+radius)/mapChartScale+1);++y)
        for(int x=std::max(0,(at.x-radius)/mapChartScale);x<std::min(columns,(at.x+radius)/mapChartScale+1);++x) {
            const MapPoint p{x*mapChartScale+mapChartScale/2,y*mapChartScale+mapChartScale/2};
            auto& tile=floor.chart[y*columns+x];
            if(tile<3 && near(at,p,radius) && visible(floor,at,p)) tile=read(p);
        }
    for(int id=0;id<int(atlas_.rooms.size());++id) {
        const auto& room=atlas_.rooms[id];
        if(room.floor!=level || !near(at,room.door,radius) || !visible(floor,at,room.door)) continue;
        const auto found=std::ranges::find(floor.chartDoors,id,&MapSketchDoor::room);
        if(found==floor.chartDoors.end()) floor.chartDoors.push_back({id,room.door});
        else found->position=room.door;
        if(id!=entered || room.kind==R::Stair) continue;
        for(int y=std::max(0,room.bounds.y/mapChartScale);y<std::min(rows,(room.bounds.y+room.bounds.h)/mapChartScale+1);++y)
            for(int x=std::max(0,room.bounds.x/mapChartScale);x<std::min(columns,(room.bounds.x+room.bounds.w)/mapChartScale+1);++x)
                if(room.bounds.contains({x*mapChartScale+mapChartScale/2,y*mapChartScale+mapChartScale/2}))
                    floor.chart[y*columns+x]=3+int(room.kind);
    }
}
void Game::mapRemember() {
    if(atlas_.revised) {
        const bool dark=atlas_.incidentFloor==atlas_.floor && atlas_.incidentKind==0 && tick_<atlas_.incidentUntil;
        surveyPrisonFloor(atlas_.floor,atlas_.position,dark ? 5500 : 8900);
        return;
    }
    auto& f=atlas_.floors[atlas_.floor];
    const int w=(f.width+mapChartScale-1)/mapChartScale;
    const int h=(f.height+mapChartScale-1)/mapChartScale;
    const int x=atlas_.position.x/mapChartScale,y=atlas_.position.y/mapChartScale;
    for(int row=std::max(0,y-6);row<std::min(h,y+7);++row)
        for(int col=std::max(0,x-6);col<std::min(w,x+7);++col)
            if(mapVisible(atlas_.floor,{col*mapChartScale+mapChartScale/2,row*mapChartScale+mapChartScale/2}))
                f.chart[row*w+col]=1;
}
std::vector<int> Game::mapPeopleNearby() const {
    std::vector<int> people;
    if(!atlas_.enabled) return people;
    for(int i=0;i<actorCount;++i) {
        const auto& a=atlas_.actors[i];
        if(!communityState_.contacts[i].onRoster) continue;
        if(atlas_.outside ? a.outside && a.floor==atlas_.floor && near(a.position,atlas_.position,2600) &&
            mapVisible(a.floor,a.position) : atlas_.room>=0 && a.room==atlas_.room) people.push_back(i);
    }
    return people;
}
int Game::mapDanger() const {
    if(atlas_.alarm || atlas_.watcher>=0) return 2;
    const auto crew=teamRoster();
    for(int i=0;i<actorCount;++i) {
        const auto& a=atlas_.actors[i];
        if(!a.outside || a.floor!=atlas_.floor || !near(a.position,atlas_.position,mapRadioHearing) ||
            std::ranges::find(crew,i)!=crew.end()) continue;
        if(isWarden(i) || a.reactsAt<=tick_) return 1;
    }
    return 0;
}
std::string Game::mapDoorStatus(int id) const {
    if(id<0 || id>=int(atlas_.rooms.size())) return {};
    const auto& room=atlas_.rooms[id];
    if(room.underConstruction) return "Construction has closed this room.";
    if(atlas_.scheduledClinic && room.kind==R::Clinic && !facilityOpen(PublicPlace::Infirmary))
        return "Consultations are closed. Check the wall timetable.";
    if(room.kind==R::Gate || room.kind==R::ServiceExit) return "A route to the outer boundary. An escape plan must be active.";
    const bool voices=std::ranges::any_of(atlas_.actors,[&](const MapActor& a){return a.room==id;});
    const bool working=std::ranges::any_of(std::views::iota(0,workListingCount()),[&](int j) {
        const auto slot=service_.today.plan.work[j];
        const int minute=int((tick_/minuteSteps()+480)%1440);
        return slot.start>=0 && minute>=slot.start && minute<slot.end && mapWorkRoom(j,calendarDay())==id && activeWorkAssignment()!=j;
    });
    std::string text=mapRoomUnlocked(id) ? "Door can be opened." : "Locked or outside Eli's assignment.";
    if(working) text+=" A shift is underway inside.";
    else if(voices) text+=" Eli hears someone inside.";
    return text;
}

void Game::mapSetPosition(int id) {
    const auto& room=atlas_.rooms[id];
    atlas_.position=atlas_.previous=room.door;atlas_.floor=room.floor;atlas_.keys=atlas_.vx=atlas_.vy=0;
}
void Game::mapFeed(FeedAction action,int actor,int subject) {
    if(!atlas_.enabled || actor>=actorCount) return;
    auto& feed=actor<0 ? atlas_.eliFeed : atlas_.actors[actor].feed;
    if(feed.action==FeedAction::Dead || (feed.lost() && action!=FeedAction::Dead)) return;
    constexpr std::array length{0,37,36,24,36,40,32,73,65,39,54,90,1900,30,0,0,0};
    feed.action=action;feed.start=tick_;feed.until=tick_+length[int(action)];feed.subject=subject;++feed.serial;
    if(actor>=0 && feed.name.empty()) {
        feed.name=personName(actor);feed.generation=communityState_.contacts[actor].generation;
    }
}
void Game::mapRaiseAlarm(std::string reason,bool violent) {
    if(!atlas_.alarm) {atlas_.pursuitAt=tick_;++atlas_.security;++field_.heat;}
    atlas_.alarm=true;atlas_.violent|=violent;atlas_.line=std::move(reason);
}
void Game::mapEnterRoom(int id) {
    auto& map=atlas_;
    auto& room=map.rooms[id];
    if(room.kind==R::Stair) {mapSetPosition(room.link);if(map.revised) mapRemember();map.line="Eli takes the stairs.";return;}
    if(map.revised) surveyPrisonFloor(room.floor,room.door,2500,id);
    if(id==0) {mapClose(false);return;}
    map.outside=false;map.room=id;map.keys=map.vx=map.vy=0;map.line=room.name;
    marketStage_=room.kind==R::Shop ? MarketStage::Inside : MarketStage::Away;marketSince_=tick_;
    prison_.place=venue(room.kind).value_or(PublicPlace::Cell);
    prison_.entranceTick=tick_;++prison_.placeVisit;prison_.theftUsed=false;
}
void Game::mapClose(bool caught) {
    auto& map=atlas_;
    const bool operation=map.operation>=0;
    if(map.operation>=0 || caught) ++map.security;
    if(caught) {
        mapFeed(FeedAction::Caught);
        const bool severe=map.board.enabled && map.board.stage==OpStage::Active;
        const int severity=severe ? map.violent ? 6 : map.operation==0 ? 5 : 4 : map.violent ? 4 : 2;
        markCaught(-1);applySanction(severity);
        if(map.operation>=0 || map.violent) {
            const int extra=severe ? map.violent ? 7 : map.operation==0 ? 5 : 3 : 1;
            days_=std::min(9999,days_+extra);log(Kind::DisciplinaryExtension,{},extra);
        }
    } else if(map.board.enabled && map.board.stage==OpStage::Active) {
        settleOperationBoard(map.objective,false);
    } else if(map.haulValue>0 || map.haulCredits>0 || std::ranges::any_of(map.haul,[](int n){return n>0;})) {
        if(map.operation>0 && map.objective && map.deployed.any()) {
            field_.haul=map.haul;field_.haul[cashFind]+=map.haulCredits;
            field_.totalValue=std::inner_product(field_.haul.begin(),field_.haul.end(),findValues.begin(),0);
            field_.payout=field_.totalValue>0;
            if(field_.payout && plan_.leader>=0) honorShares();
        } else {
            credits_+=map.haulCredits;
            for(int i=0;i<cashFind;++i) for(int n=0;n<map.haul[i];++n) {
                if(i<4) changePersonalGood(findGoods[i],1);
                else {++field_.collectibles[i-4];field_.carriedCondition.pieces[i-4].push_back(1);}
            }
        }
    }
    if(caught) settleOperationBoard(false,true);
    mapSettleCrew(caught);
    if(operation) nextEscape_=tick_+180*minuteSteps();
    map.line=caught ? "The duty desk recorded the incident." : operation && map.objective ? "Eli brought the haul back to the wing." :
        operation ? "Eli abandoned the operation and returned to his cell." : "Eli is back in his cell.";
    subtitle_={"","Eli",map.line,tick_+210};
    map.outside=map.alarm=map.violent=map.objective=false;map.room=map.operation=map.watcher=-1;
    map.tunnelAt=0;
    map.pendingRoom=-1;map.entryAt=map.surrenderAt=0;
    map.keys=map.vx=map.vy=map.haulCredits=map.haulValue=0;map.haul={};
    marketStage_=MarketStage::Away;prison_.place=PublicPlace::Cell;prison_.entranceTick=tick_;
}
void Game::mapSettleCrew(bool caught,bool escaped) {
    auto& map=atlas_;
    for(int actor=0;actor<inmateCount;++actor) if(map.deployed[actor] && prison_.people[actor].alive()) {
        const auto& npc=map.actors[actor];
        const bool atExit=npc.floor==map.floor && near(npc.position,map.position,4400);
        const bool back=npc.room==actor+1 || (!caught && atExit);
        auto& member=plan_.members[actor];
        auto& load=map.actors[actor];
        load.cargo=-1;load.cargoCredits=0;
        const bool held=member.state==Caught || (escaped ? !atExit : caught ? !back : map.alarm && !back);
        member.update=held ? "Stopped by the patrol." : escaped ? "Reached the boundary." : "Back on the wing.";
        member.state=held ? Caught : Clear;
        if(!held) continue;
        mapFeed(FeedAction::Caught,actor);
        const int penalty=map.board.enabled && map.operation>=0 ? (map.violent ? 1440 : map.operation==0 ? 1080 : 740) : 360;
        prison_.people[actor].penalty=std::max(prison_.people[actor].penalty,penalty);
        if(map.board.enabled) {
            auto& resident=map.board.members[actor];++resident.frustration;
            setContactRegard(actor,map.violent ? -16 : -8);
            resident.order.report="I was held by the patrol during the operation. The duty desk has restricted me.";
            resident.order.status=OrderState::Failed;
        }
        if(hash(seed_+unsigned(tick_)+actor)%100u>unsigned(std::clamp(55+communityState_.contacts[actor].regard/3,20,90))) {
            encounters_.crew[actor]=0;if(plan_.leader==actor) plan_.leader=-1;
        }
    }
    map.deployed.reset();
}
std::string Game::mapAction(int code) {
    auto& map=atlas_;
    if(code<0 || code/65536>=int(M::Count) || phase_!=Phase::Playing || !operations_) return {};
    const auto move=M(code/65536);
    int arg=code%65536;
    const auto record=[&]{input_.push_back({tick_,Action::Count,39,code});};
    const auto say=[&](std::string words) {map.line=std::move(words);return map.line;};
    if(move==M::Enable || move==M::EnableRevised) {
        if(plan_.live || encounters_.maze) return {};
        if(!map.enabled) {
            record();map.enabled=true;
            map.revised=map.scheduledClinic=move==M::EnableRevised;
            buildPrisonMap();
        } else if(move==M::EnableRevised && !map.scheduledClinic) {
            record();map.scheduledClinic=true;
        }
        return {};
    }
    if(!map.enabled) return {};
    if(move==M::RecordPerson) {
        if(arg<actorCount && contactPresent(arg) &&
           (map.outside || map.room>=0 || map.notes[arg].generation!=communityState_.contacts[arg].generation)) {
            record();mapContact(arg);
            if(map.outside || map.room>=0) {mapFeed(FeedAction::Speak,-1,arg);mapFeed(FeedAction::Listen,arg);}
        }
        return {};
    }
    if(move==M::SellNote) {
        const int buyer=arg/64,subject=arg%64;
        if(buyer>=actorCount || subject>=actorCount || subject==buyer || !contactPresent(buyer) ||
            map.notes[subject].topic<0) return "There is no useful note to sell.";
        auto& recipient=communityState_.contacts[buyer];
        auto& purse=isWarden(buyer) ? recipient.credits : prison_.people[buyer].earnings;
        record();
        if(purse<2 || recipient.regard<-10 || refusesPayment(buyer)) {
            tellContact(buyer,"Keep it. I don't pay for other people's gossip.");return contactLine_;
        }
        const auto& note=map.notes[subject];
        const bool outdated=note.generation!=communityState_.contacts[subject].generation || calendarDay()-note.day>=3;
        const bool wrong=outdated || hash(seed_+subject*219u+unsigned(note.day)*97u+unsigned(note.topic))%7==0;
        if(wrong && hash(seed_+unsigned(tick_)+buyer)%100<unsigned(std::clamp(recipient.focus+recipient.honesty/4,20,98))) {
            setContactRegard(buyer,-9-(recipient.personality==3 ? 8 : 0));
            tellContact(buyer,"I checked that story. It doesn't match what I heard.");
            if(recipient.personality==3 && recipient.regard<-24 && !isWarden(buyer)) startSocialDuel(buyer);
            return contactLine_;
        }
        purse-=2;credits_+=2;tellContact(buyer,"Two credits. I'll check what you heard.");return contactLine_;
    }
    if(move==M::AskRoute) {
        const int actor=arg/32,price=arg%32;
        if(actor>=actorCount || !contactPresent(actor)) return "Talk to someone nearby to ask about the corridors.";
        if(credits_<price) return "Eli does not have enough credits for the offer.";
        const auto& c=communityState_.contacts[actor];
        const auto& walker=map.actors[actor];
        const auto draw=hash(seed_+unsigned(tick_)*13u+actor*931u);
        record();
        if(price && refusesPayment(actor)) {
            setContactRegard(actor,-3);tellContact(actor,"Keep the credits. I don't sell the duty rota.");return contactLine_;
        }
        if(!price && int(draw%100)>std::clamp(47+c.regard/2+c.honesty/7,10,91)) {
            tellContact(actor,"I can't tell you which way they'll be walking. Ask somebody who was there.");return contactLine_;
        }
        credits_-=price;
        if(isWarden(actor)) communityState_.contacts[actor].credits+=price;
        else prison_.people[actor].earnings+=price;
        const int level=std::clamp(walker.floor,0,int(map.floors.size())-1);
        const auto check=555+int(hash(seed_+unsigned(calendarDay())*1027u)%620);
        const bool reliable=int((draw>>11)%100)<std::clamp(c.honesty+c.regard/6+price*6+(isWarden(actor) ? 14 : 0),17,98);
        if(!reliable) {
            const std::array rumours{"I heard they switched the rounds to before lunch. I only heard it from the next bunk.",
                "Someone said the stair landing would be clear for a while. Ask me again after the next bell.",
                "People keep mentioning a count in the afternoon. Nobody seems to agree on when."};
            tellContact(actor,rumours[(draw>>19)%rumours.size()]);return contactLine_;
        }
        auto& floor=map.floors[level];
        const auto here=walker.node>=0 ? walker.position : floor.nodes[0].position;
        const int radius=isWarden(actor) ? 6500 : 4300;
        const int columns=(floor.width+mapChartScale-1)/mapChartScale;
        const int rows=(floor.height+mapChartScale-1)/mapChartScale;
        if(map.revised) surveyPrisonFloor(level,here,radius);
        else for(int row=std::max(0,(here.y-radius)/mapChartScale);row<std::min(rows,(here.y+radius)/mapChartScale+1);++row)
            for(int col=std::max(0,(here.x-radius)/mapChartScale);col<std::min(columns,(here.x+radius)/mapChartScale+1);++col) {
                const MapPoint mark{col*mapChartScale+mapChartScale/2,row*mapChartScale+mapChartScale/2};
                if(walkable(floor,mark) && near(here,mark,radius) && visible(floor,here,mark)) floor.chart[row*columns+col]=1;
            }
        std::string clue=std::string("I'll sketch the approaches I know on the ")+(map.revised ? floor.name :
            std::array{"ground floor","upper wing","service level"}[level])+".";
        if(isWarden(actor) && (price>=3 || c.regard>55) && hash(seed_+unsigned(calendarDay())*31u)%5!=0) {
            const int hour=check/60;
            clue+=" The spot check should start around "+std::to_string(hour)+":00.";
        }
        tellContact(actor,std::move(clue));return contactLine_;
    }
    if(move==M::Sneak || move==M::Launch) {
        auto& board=map.board;
        const bool modern=board.enabled,final=move==M::Launch;
        const bool cover=modern && final && board.workCover && atWork() &&
            board.target==mapWorkRoom(activeWorkAssignment(),calendarDay());
        if(map.outside) return {};
        if(modern && map.room<0) {
            if(final) {
                if(const auto why=operationBarrier();!why.empty()) return why;
                if(board.workCover && !cover) return "Launch while working a scheduled shift in the target room.";
            } else if(board.stage!=OpStage::Scout) return "Start a scouting trip from the operation board.";
        }
        if(!(cover || (modern && map.room>=0))) if(const auto why=mapEntryBarrier();!why.empty()) return why;
        if(final && map.operation<0) {
            if(arg>2 || map.room>=0) return "Start an operation from a regular room.";
            if(tick_<nextEscape_) return "Wait for the duty desk to finish its sweep.";
            if(!modern) if(const auto why=planBarrier();!why.empty()) return why;
        }
        if(modern && map.room>=0 && (encounters_.duel>=0 || visit_.stage!=Stage::Idle))
            return "Finish the current activity before leaving.";
        const bool leaveCover=modern && map.room>=0 && board.workCover && !board.leftWorkCover;
        if(leaveCover && board.eliSneakDay==calendarDay()) return "Eli has already used today's unescorted outing.";
        record();
        if(modern && ((map.room<0 && !cover) || leaveCover)) board.eliSneakDay=int(calendarDay());
        if(leaveCover) board.leftWorkCover=true;
        if(modern) board.peek=-1;
        int start=mapSceneRoom();
        if(start<0) start=0;
        if(move==M::Launch) {
            if(modern) {
                board.stage=OpStage::Active;
                const auto kind=map.rooms[board.target].kind;
                arg=board.loot ? (kind==R::Vault ? 2 : 1) : 0;
                if(board.loud) {
                    board.lockdownUntil=tick_+180*minuteSteps();map.security=std::max(25,map.security);
                    mapRaiseAlarm("Loud entry reported. Every available patrol is searching the wing.",true);
                } else if(!board.loot && kind==R::Gate && operationHas(eliSlot,storageKitId(4))) map.rooms[board.target].unlocked=true;
                normalizeOperationShares();
            }
            map.operation=arg;map.objective=false;++plan_.runs;++map.security;map.lastCheck=-1;
            map.nextTurn=tick_+170;
            for(auto& member:field_.members) {member.tripGeneration=0;member.earned=0;}
            field_.members[eliSlot].tripGeneration=1;
        }
        if(move==M::Launch || (!modern && field_.surveyDraft && map.room<0 && map.operation<0)) {
            for(int actor:teamRoster()) if(actor!=eliSlot && (modern ? board.members[actor].attending :
                (plan_.method==1 || field_.surveyDraft) && deployable(actor))) {
                if(modern) {
                    board.members[actor].sneakDay=int(calendarDay());
                    plan_.members[actor].role=board.loot ? int(Duty::Recover) : int(Duty::Follow);
                }
                map.deployed.set(actor);plan_.members[actor].state=Inside;
                if(move==M::Launch) field_.members[actor].tripGeneration=communityState_.contacts[actor].generation+1;
                auto& npc=map.actors[actor];const auto& door=map.rooms[start];
                npc.generation=communityState_.contacts[actor].generation;
                npc.position=npc.previous=door.door;npc.floor=door.floor;npc.outside=true;npc.room=-1;
                npc.node=door.node;npc.toward=-1;npc.destination=npc.entering=npc.cargo=-1;npc.cargoCredits=0;npc.pursuitUntil=0;npc.turnAt=tick_+90;
            }
        }
        if(map.room<0) {
            map.origin=start;map.monitored.reset();map.eliFeed={};
            for(int actor:teamRoster()) if(actor!=eliSlot) {
                auto& feed=map.actors[actor].feed;
                feed={};feed.name=personName(actor);feed.generation=communityState_.contacts[actor].generation;
                map.monitored.set(actor);
            }
        }
        map.outside=true;map.room=-1;mapSetPosition(start);
        mapFeed(FeedAction::SlipOut);
        map.safeUntil=tick_+(modern && !board.loud && operationHas(eliSlot,opGear(Gear::Disguise)) ? 100 : 55);map.watcher=-1;
        if(cover) {
            map.outside=false;map.room=start;map.origin=start;
            return say("The shift brought Eli to the target legally. The operation is underway.");
        }
        marketStage_=MarketStage::Away;prison_.place=PublicPlace::Cell;
        if(map.revised) surveyPrisonFloor(map.floor,map.position,8900,start);
        else mapRemember();
        return say(move==M::Launch ? "Operation started. The crew is using the same prison map." : "Eli slips into the restricted corridors.");
    }
    if(move==M::Leave && map.board.enabled && map.board.stage==OpStage::Active && map.board.workCover &&
       !map.outside && map.room==map.origin && map.objective) {
        record();mapClose(false);return {};
    }
    if(move==M::Collect && arg==65535 && map.room>=0 && !map.outside) {
        auto& room=map.rooms[map.room];
        if(map.board.enabled && (map.board.stage!=OpStage::Active || !map.board.loot || map.board.target!=map.room))
            return "Select this room as the target of a loot operation first.";
        if(!room.stock || (room.kind==R::Cell && (!map.board.enabled || map.room==0))) return "There is nothing loose to take.";
        if(map.board.enabled && map.board.loud) {
            if(encounters_.duel>=0) return "Finish the confrontation first.";
            const auto crew=teamRoster();
            const auto people=mapPeopleNearby();
            const auto watch=std::ranges::find_if(people,[&](int id){
                return std::ranges::find(crew,id)==crew.end() && (isWarden(id) || prison_.people[id].alive());
            });
            if(watch!=people.end()) {
                record();startSocialDuel(*watch);
                return say(personName(*watch)+" blocks access to the stock.");
            }
        }
        const int item=room.kind==R::Shop || room.kind==R::Kitchen || room.kind==R::Dining ? 0 :
            room.kind==R::Laundry || room.kind==R::Stores ? 1 : room.kind==R::Library ? 11 :
            room.kind==R::Security || room.kind==R::Armoury ? 3 : 4+room.fittings;
        const int load=packWeight(eliSlot)+std::inner_product(map.haul.begin(),map.haul.end(),findWeight.begin(),0);
        if(room.kind!=R::Vault && load+findWeight[item]>packCapacity(eliSlot))
            return "Eli cannot carry any more.";
        record();
        --room.stock;++room.takeCount;
        mapFeed(FeedAction::PickUp,-1,item);
        const bool sensitive=room.kind==R::Vault || room.kind==R::Armoury || room.kind==R::Security;
        if(room.kind==R::Vault) {
            const int money=std::min(prison_.wallet,25+int(hash(seed_+unsigned(tick_))%31));
            prison_.wallet-=money;map.haulCredits+=money;map.objective=map.operation==2;
        } else {
            ++map.haul[item];map.haulValue+=findValues[item];
            if(map.operation==1 && (room.kind==R::Shop || map.board.enabled)) map.objective=true;
        }
        if(sensitive || room.takeCount>=3) {
            mapRaiseAlarm("The missing stock brought the duty officers to the corridor.");
            return map.line;
        }
        return say("Eli packs a small piece of stock. It will have to make it back to his cell.");
    }
    if(move==M::Diversion && arg==1 && !map.outside && map.room>=0 && map.rooms[map.room].kind==R::Utility) {
        if(map.operation!=0) return "An escape plan needs to be underway.";
        if(!storedCount(StorageSite::Carry,storageId(StorageKind::Gear,0)) && !plan_.members[eliSlot].kit[6])
            return "Bring a heavy tool in Eli's pack for the underground route.";
        if(map.tunnelAt>0 || map.objective) return "The route is already being prepared.";
        record();map.tunnelAt=tick_+1900;mapFeed(FeedAction::Dig);
        relief(Need::Stamina,-2100);relief(Need::Hydration,-425);
        return say("Eli works on an underground exit. Stay here until the passage is ready.");
    }
    if(!map.outside) return {};
    switch(move) {
        case M::Steer:
            if(arg<32 && arg!=map.keys && map.pendingRoom<0 && !map.surrenderAt) {record();map.keys=arg;}
            return {};
        case M::Peek: {
            const int id=mapRoomAtDoor();
            if(!map.board.enabled || id<0 || id!=arg) return {};
            record();map.board.peek=id;
            const auto& room=map.rooms[id];
            const bool occupied=std::ranges::any_of(map.actors,[&](const auto& actor){return actor.room==id;});
            const std::string glimpse=room.kind==R::Stair ? "A landing leads to the next level." :
                occupied ? "Someone is moving inside." : "No movement is visible from the doorway.";
            const auto stock=room.stock>=3 ? " Several supplies are visible." : room.stock ? " There are a few loose supplies." : "";
            return say(room.name+" · "+glimpse+stock);
        }
        case M::Leave:
            if(!map.board.enabled || mapRoomAtDoor()!=map.origin || map.alarm) return "Return to your starting door once the corridor is clear.";
            record();mapClose(false);return {};
        case M::CameraControl: {
            if(!map.board.enabled || map.board.stage!=OpStage::Active || arg>1 || map.board.cctvUntil>tick_) return {};
            const int item=opGear(arg==0 ? Gear::CameraLoop : Gear::PatrolFeed);
            int operatorId=eliSlot;
            if(!operationHas(eliSlot,item)) {
                const auto crew=teamRoster();
                const auto user=std::ranges::find_if(crew,[&](int actor){return actor!=eliSlot && map.deployed[actor] && operationHas(actor,item);});
                if(user==crew.end()) return "Bring that camera item or issue it to a participant.";
                operatorId=*user;
            }
            record();
            if(operatorId==eliSlot) takeStored(StorageSite::Carry,item);
            else {
                auto& items=map.board.members[operatorId].locker;
                const auto unit=std::ranges::find(items,item,&StoredItem::id);
                items.erase(unit);
            }
            map.board.cameraOverride=arg==1;map.board.cctvUntil=tick_+360;
            return say(arg==0 ? "The corridor camera feed is briefly on a loop." : "The crew display briefly marks patrols on this floor.");
        }
        case M::Enter: case M::Key: case M::Force: {
            const int id=mapRoomAtDoor();
            if(id<0 || id!=arg) return "Stand beside the door first.";
            if(map.pendingRoom>=0 || map.surrenderAt) return "Eli is already at the door.";
            auto& room=map.rooms[id];
            if(room.underConstruction) return "Barriers close this worksite.";
            if(map.scheduledClinic && room.kind==R::Clinic && !facilityOpen(PublicPlace::Infirmary))
                return "The infirmary opens for scheduled consultations.";
            const bool open=mapRoomUnlocked(id);
            const int seal=storageId(StorageKind::Trade,8),tile=storageId(StorageKind::Trade,7);
            const auto toolCount=[&](int item,int carried) {
                return storedCount(StorageSite::Carry,carried)+plan_.members[eliSlot].kit[item];
            };
            const auto consume=[&](int item,int carried) {
                if(storedCount(StorageSite::Carry,carried)) takeStored(StorageSite::Carry,carried);
                else --plan_.members[eliSlot].kit[item];
            };
            const bool exit=room.kind==R::Gate || room.kind==R::ServiceExit;
            if(exit && (map.operation!=0 || (map.board.enabled && id!=map.board.target)))
                return "Use the boundary selected for the jailbreak.";
            if(room.kind==R::Vault && move==M::Enter && !room.unlocked) return "The vault requires a blue seal or a one-use breach charge.";
            if(id==0 && map.alarm) return "Returning to the cell won't stop the search while the alarm is active.";
            if(move==M::Enter && !open && !(exit && map.objective)) return "The door is locked.";
            if(move==M::Key && (!toolCount(4,seal) || (exit && room.kind==R::ServiceExit)))
                return "Eli needs the right key or blue seal.";
            if(move==M::Force && !toolCount(5,tile) && (room.kind==R::Vault || !toolCount(6,storageId(StorageKind::Gear,0))))
                return "Eli needs a breach charge or suitable heavy equipment.";
            record();
            if(move==M::Force) {
                if(toolCount(5,tile)) consume(5,tile);
                mapRaiseAlarm("The forced entry has drawn a patrol.",map.board.enabled && map.board.loud);
            }
            if(move!=M::Enter && room.kind!=R::Cell) room.unlocked=true;
            mapFeed(move==M::Force ? FeedAction::ForceDoor : move==M::Key ? FeedAction::Unlock :
                room.kind==R::Stair ? FeedAction::Stairs : FeedAction::OpenDoor,-1,id);
            map.pendingRoom=id;map.entryAt=map.eliFeed.until;map.previous=map.position;map.keys=map.vx=map.vy=0;
            return move==M::Force ? map.line : say("Eli is using the door at "+room.name+".");
        }
        case M::Collect: {
            const int next=mapFindNearby();
            if(next<0 || next!=arg) return "Move closer to the item.";
            auto& f=map.finds[next];
            if(packWeight(eliSlot)+findWeight[f.item]+std::inner_product(map.haul.begin(),map.haul.end(),findWeight.begin(),0)>packCapacity(eliSlot))
                return "Eli's pack is too heavy.";
            record();f.gone=true;mapFeed(FeedAction::PickUp,-1,f.item);
            if(f.item==cashFind) map.haulCredits+=3;
            else ++map.haul[f.item];
            return say(std::string("Packed ")+findNames[f.item]+".");
        }
        case M::Whistle: {
            const auto crew=teamRoster();
            if(crew.size()<2) return "No crew is close enough to call.";
            record();map.summonAt=tick_+210;mapFeed(FeedAction::Whistle);
            if(map.board.enabled) map.board.whistleUntil=tick_+120*minuteSteps();
            for(int id:crew) if(id!=eliSlot && map.actors[id].floor==map.floor && map.actors[id].outside)
                map.actors[id].turnAt=tick_;
            return say("Eli whistles for crew on this floor.");
        }
        case M::Report: {
            const auto people=mapPeopleNearby();
            if(arg>=inmateCount || std::ranges::find(people,arg)==people.end() ||
                std::ranges::none_of(people,[](int id){return isWarden(id);})) return "An officer and the resident must be close enough to see.";
            record();prison_.people[arg].penalty=std::max(prison_.people[arg].penalty,170);
            setContactRegard(arg,-14);mapFeed(FeedAction::Caught,arg);map.actors[arg].outside=false;map.actors[arg].room=arg+1;
            return say("The officer took their name. Eli is still outside his assignment.");
        }
        case M::SurveyMark: record();mapRemember();return say("Eli updated his floor chart.");
        case M::Diversion: {
            if(map.operation!=0 || tick_<map.useAt) return "No distraction is available.";
            if(arg!=0) return "The service passage is prepared from inside the utility room.";
            if(teamRoster().size()<2) return "A coordinated diversion needs a teammate.";
            record();map.useAt=tick_+340;map.objective=true;
            mapRaiseAlarm("The disturbance pulled the officers across the yard.");
            map.safeUntil=tick_+185;
            return say("The disturbance leaves a short opening at the boundary.");
        }
        case M::Surrender:
            if(map.surrenderAt) return {};
            record();mapFeed(FeedAction::Surrender);map.surrenderAt=map.eliFeed.until;map.previous=map.position;map.keys=map.vx=map.vy=0;
            return say("Eli raises his hands.");
        default: return {};
    }
}

void Game::mapContact(int actor) {
    if(!atlas_.enabled || actor<0 || actor>=actorCount) return;
    auto& p=atlas_.notes[actor];
    const auto& contact=communityState_.contacts[actor];
    if(p.generation==contact.generation) return;
    p={contact.generation,-1,int(calendarDay()),personName(actor),isWarden(actor) ? "Seen on duty." : "Met on the wing."};
}

void Game::tickPrisonMap() {
    auto& map=atlas_;
    if(!map.enabled || (!map.outside && map.room<0 && !map.excursion.ends && tick_%minuteSteps()!=0)) return;
    const int minute=int((tick_/minuteSteps()+480)%1440);
    const auto day=calendarDay();
    if(map.board.enabled && map.board.stage==OpStage::Active && map.board.workCover &&
       !map.outside && map.room==map.origin && !atWork()) {
        mapClose(false);return;
    }
    if(map.board.enabled && map.board.lockdownUntil && tick_>=map.board.lockdownUntil) {
        map.board.lockdownUntil=0;map.security=std::min(12,map.security);
    }
    if(map.outside && map.surrenderAt>0 && tick_>=map.surrenderAt) {mapClose(true);return;}
    if(map.scheduledClinic && map.room>=0 && map.rooms[map.room].kind==R::Clinic && !facilityOpen(PublicPlace::Infirmary)) {
        mapSetPosition(map.room);map.outside=true;map.room=-1;prison_.place=PublicPlace::Cell;
        map.line="The duty nurse closed the clinic. Eli steps back into the corridor.";
        mapFeed(FeedAction::SlipOut);
    }
    if(map.outside && map.pendingRoom>=0 && tick_>=map.entryAt && encounters_.duel<0) {
        const auto id=map.pendingRoom;
        const auto kind=map.rooms[id].kind;
        map.pendingRoom=-1;map.entryAt=0;
        if(map.scheduledClinic && kind==R::Clinic && !facilityOpen(PublicPlace::Infirmary)) {
            map.line="The duty nurse has finished consultations.";return;
        }
        if(kind==R::Gate || kind==R::ServiceExit) {
            escapeRoute_=map.violent ? 1 : 0;
            settleOperationBoard(true,false);
            mapSettleCrew(false,true);map.outside=false;map.room=-1;
            map.line="Eli crossed the outer boundary.";
            finish(Phase::Escaped);
        } else mapEnterRoom(id);
        return;
    }
    if(map.outside && !confined() && encounters_.duel<0 && map.pendingRoom<0 && !map.surrenderAt) {
        auto& at=map.position;map.previous=at;
        const bool sprint=(map.keys&gallerySprint) && map.breath>1100;
        const int burden=packWeight(eliSlot)+std::inner_product(map.haul.begin(),map.haul.end(),findWeight.begin(),0);
        const bool slowed=map.revised && tick_<map.slowedUntil;
        const int base=map.revised ? (sprint ? 203 : 136) : (sprint ? 115 : 67);
        const int speed=(base-std::min(24,burden/180))*(slowed ? 55 : 100)/100;
        const int dx=bool(map.keys&galleryRight)-bool(map.keys&galleryLeft),dy=bool(map.keys&galleryDown)-bool(map.keys&galleryUp);
        const int diagonal=dx && dy ? speed*7/10 : speed;
        const int acceleration=map.revised ? 24 : 13;
        auto ease=[&](int current,int goal) {
            const int gap=goal-current;
            return current+std::clamp(gap,-acceleration,acceleration);
        };
        map.vx=ease(map.vx,dx*diagonal);map.vy=ease(map.vy,dy*diagonal);
        const auto& floor=map.floors[map.floor];
        const MapPoint next{at.x+map.vx,at.y+map.vy};
        if(walkable(floor,next,140)) at=next;
        else {
            if(walkable(floor,{next.x,at.y},140)) at.x=next.x;
            if(walkable(floor,{at.x,next.y},140)) at.y=next.y;
        }
        if((dx || dy) && sprint) map.breath=std::max(0,map.breath-41);
        else map.breath=std::min(galleryBreathLimit(),map.breath+10+field_.clock.motion.recovery);
        if(tick_%6==0) mapRemember();
    }
    if(map.outside && confined()) {mapClose(false);return;}
    if(tick_%5!=0) return;
    if(tick_%minuteSteps()==0) {
        if(map.board.enabled && minute==0) {
            for(int id=1;id<int(map.rooms.size());++id) {
                auto& room=map.rooms[id];
                if(room.kind==R::Stair || room.kind==R::Gate || room.kind==R::ServiceExit) continue;
                const auto supply=hash(seed_+unsigned(day)*7559u+id*193u);
                if(room.stock<3 && supply%4==0) {
                    ++room.stock;
                    room.takeCount=std::max(0,room.takeCount-1);
                }
                if(room.kind!=R::Yard) room.unlocked=false;
            }
        }
        const auto slot=service_.today.plan.work[constructionJob];
        const int site=slot.start>=0 && minute>=slot.start && minute<slot.end ? mapWorkRoom(constructionJob,day) : -1;
        for(int i=0;i<int(map.rooms.size());++i) map.rooms[i].underConstruction=i==site;
        if(map.revised && map.incidentUntil<=tick_ && minute>=520 && minute<1280 && minute%47==0) {
            const auto draw=hash(seed_+unsigned(day)*1133u+unsigned(minute)*4049u);
            if(draw%13<unsigned(std::min<Tick>(4,1+day/6))) {
                map.incidentFloor=(draw>>8)%map.floors.size();
                map.incidentKind=(draw>>16)%2;map.incidentUntil=tick_+(13+((draw>>21)%19))*minuteSteps();
                if(map.outside && map.floor==map.incidentFloor)
                    map.line=map.incidentKind==0 ? "The lights flicker out. CCTV loses the feed on this level." :
                        "A burst pipe has left standing water. Fast steps echo down this wing.";
            }
        }
    }
    if(map.tunnelAt>0 && (map.outside || map.room<0 || map.rooms[map.room].kind!=R::Utility)) map.tunnelAt=0;
    if(map.tunnelAt>0 && tick_>=map.tunnelAt) {
        map.tunnelAt=0;map.objective=true;
        map.line="The passage now leads past the service boundary.";
        subtitle_={"","Eli",map.line,tick_+230};
    }
    if(map.outside && prison_.lockdown && !map.alarm) mapRaiseAlarm("A lockdown has started. Officers are checking the corridors.");
    const auto crew=teamRoster();
    auto& excursion=map.excursion;
    const auto freeToExplore=[&](int id) {
        const auto& resident=prison_.people[id];
        const auto& c=communityState_.contacts[id];
        return c.onRoster && resident.alive() && !resident.penalty && c.energy>21 &&
            !map.deployed[id] && std::ranges::find(crew,id)==crew.end() &&
            actorMovement(id).activity==ActorRoutine::Away;
    };
    if(excursion.ends && (tick_>=excursion.ends || prison_.lockdown)) excursion={};
    if(!map.board.enabled && !excursion.ends && day>0 && minute>=650 && minute<1270 && tick_%(35*minuteSteps())==0 &&
       !prison_.lockdown && hash(seed_+unsigned(day)*801u+minute)%9==0) {
        std::vector<int> candidates,rooms;
        for(int id=0;id<inmateCount;++id)
            if(freeToExplore(id) && communityState_.contacts[id].courage>54) candidates.push_back(id);
        for(int id=1;id<int(map.rooms.size());++id) {
            const auto& room=map.rooms[id];
            if(room.stock>0 && !room.underConstruction &&
               (room.kind==R::Shop || room.kind==R::Library || room.kind==R::Workshop || room.kind==R::Stores)) rooms.push_back(id);
        }
        if(candidates.size()>=2 && !rooms.empty()) {
            const auto pick=hash(seed_+unsigned(tick_));
            const int leader=candidates[pick%candidates.size()];
            const int partner=candidates[(pick%candidates.size()+1+pick%(candidates.size()-1))%candidates.size()];
            excursion.room=rooms[(pick>>12)%rooms.size()];excursion.ends=tick_+28*minuteSteps();
            for(int id:{leader,partner}) {
                excursion.participants[id]=communityState_.contacts[id].generation+1;
                map.actors[id].turnAt=tick_;map.actors[id].toward=-1;
            }
        }
    }
    const auto onExcursion=[&](int id) {
        return id<inmateCount && excursion.ends && excursion.participants[id]==communityState_.contacts[id].generation+1;
    };
    for(int id=0;id<actorCount;++id) {
        auto& a=map.actors[id];const auto& contact=communityState_.contacts[id];
        const bool officer=isWarden(id);
        if(!officer && map.monitored[id] && !a.feed.lost()) {
            if(a.feed.generation>=0 && a.feed.generation!=contact.generation) mapFeed(FeedAction::Left,id);
            else if(!prison_.people[id].alive()) mapFeed(FeedAction::Dead,id);
            else if(prison_.people[id].penalty && (a.outside || map.deployed[id])) mapFeed(FeedAction::Caught,id);
            else if(!contact.onRoster) mapFeed(FeedAction::Left,id);
        }
        if(!contact.onRoster || (!officer && (!prison_.people[id].alive() || prison_.people[id].penalty))) {
            a.outside=false;a.room=-1;a.cargo=-1;a.cargoCredits=0;continue;
        }
        const bool teammate=std::ranges::find(crew,id)!=crew.end();
        if(!officer && teammate && map.outside && !map.monitored[id]) {
            map.monitored.set(id);mapFeed(FeedAction::Idle,id);
        }
        const auto slot=hash(seed_+unsigned(day)*197u+id*499u);
        if(a.generation!=contact.generation) {
            auto feed=std::move(a.feed);a={};a.generation=contact.generation;
            if(!officer && map.monitored[id] && feed.lost()) a.feed=std::move(feed);
            a.floor=officer ? id%int(map.floors.size()) : map.rooms[id+1].floor;
            auto& f=map.floors[a.floor];
            a.node=slot%f.nodes.size();
            a.position=a.previous=f.nodes[a.node].position;
            a.turnAt=tick_+id*8u;
        }
        const bool rival=onExcursion(id) && freeToExplore(id);
        auto* order=!officer && map.deployed[id] ? &plan_.members[id] : nullptr;
        if(order && a.cargo>=0 && map.outside && a.floor==map.floor && a.outside &&
           near(a.position,map.position,1280) && visible(map.floors[a.floor],a.position,map.position)) {
            if(a.cargo==cashFind) map.haulCredits+=a.cargoCredits;
            else {++map.haul[a.cargo];map.haulValue+=findValues[a.cargo];}
            map.objective=true;
            map.line=personName(id)+" delivered the haul to the group.";
            a.cargo=-1;a.cargoCredits=0;
        }
        const bool runner=order && map.outside && map.operation>0 && order->role==int(Duty::Recover) && order->state==Inside;
        const bool boardCrew=map.board.enabled && order;
        int objective=-1;
        if(runner) for(int i=0;i<int(map.rooms.size());++i) {
            const auto& room=map.rooms[i];
            const bool isTarget=boardCrew ? i==map.board.target : map.operation==2 ? room.kind==R::Vault :
                room.kind==R::Shop && i==mapAssignmentRoom(PublicPlace::Shop,day,eliSlot);
            const bool key=boardCrew ? operationHas(id,storageKitId(map.board.loud ? 5 : 4)) : order->kit[4] || (plan_.loud && order->kit[5]);
            if(isTarget && room.stock>0 && !room.underConstruction &&
               (room.unlocked || (boardCrew && mapRoomUnlocked(i)) || key)) {objective=i;break;}
        }
        if(!officer && a.room>=0 && ((rival && a.room==excursion.room) || (runner && a.room==objective))) {
            auto& room=map.rooms[a.room];
            const bool cash=room.kind==R::Vault;
            const int item=room.kind==R::Shop ? 0 : room.kind==R::Stores ? 1 : 2;
            const bool canPack=packWeight(id)+findWeight[item]<=packCapacity(id);
            if(room.stock>0 && (cash || canPack)) {
                --room.stock;++room.takeCount;
                mapFeed(FeedAction::PickUp,id,cash ? cashFind : item);
                if(runner) {
                    a.cargo=cash ? cashFind : item;
                    if(cash) {
                        a.cargoCredits=std::min(prison_.wallet,29);
                        prison_.wallet-=a.cargoCredits;
                    }
                    order->update="Picked up the stock. Returning to the crew.";order->state=Clear;
                    if(cash || room.takeCount>=3) mapRaiseAlarm("The missing stock brought the duty officers to the corridor.");
                } else {
                    ++communityState_.contacts[id].possessions[int(findGoods[item])];
                    if(room.takeCount>=3) ++map.security;
                }
            }
            if(rival) excursion.participants[id]=0;
            a.turnAt=tick_+75;a.destination=-1;
            continue;
        }
        if(a.entering>=0) {
            if(tick_<a.entryAt) continue;
            const auto id=a.entering;
            a.entering=-1;a.entryAt=0;
            const auto& door=map.rooms[id];
            if(door.underConstruction) continue;
            if(door.kind==R::Stair) {
                const auto& other=map.rooms[door.link];
                a.floor=other.floor;a.position=a.previous=other.door;a.node=other.node;a.toward=-1;
            } else {
                a.room=id;a.outside=false;a.node=door.node;
            }
            continue;
        }
        if(tick_>=a.turnAt) {
            a.turnAt=tick_+42+slot%80;
            a.destination=-1;a.searching=officer && (map.outside || map.room>=0) && map.alarm;
            if(!officer && !(teammate && map.outside && (map.deployed[id] || tick_<map.summonAt))) {
                const auto body=actorMovement(id);
                int desired=id+1;
                if(body.activity==ActorRoutine::Waiting || body.activity==ActorRoutine::ToTable || body.activity==ActorRoutine::AtTable)
                    desired=mapAssignmentRoom(PublicPlace::Dining,day,id,std::max(0,prison_.mealService));
                else if(body.activity==ActorRoutine::Leisure)
                    desired=mapAssignmentRoom(id%3==0 ? PublicPlace::Gym : PublicPlace::Common,day,id);
                else if(body.activity==ActorRoutine::AtCounter)
                    desired=mapAssignmentRoom(PublicPlace::Shop,day,id);
                else if(body.activity==ActorRoutine::Shower)
                    desired=mapAssignmentRoom(PublicPlace::Showers,day,id);
                else if(body.activity==ActorRoutine::Working) {
                    for(int j=0;j<workListingCount();++j) {
                        const auto work=service_.today.plan.work[j];
                        if(work.start>=0 && minute>=work.start && minute<work.end && workCrew(j,false).residents[id]) {
                            desired=mapWorkRoom(j,day);break;
                        }
                    }
                } else if(contact.courage>54 && (slot+minute/25)%17==0) desired=-1;
                a.destination=desired;
            }
        }
        if(rival) objective=excursion.room;
        int quarry=-1;
        if(officer && !a.searching) for(int other=0;other<inmateCount;++other) {
            auto& walker=map.actors[other];
            if((!onExcursion(other) && !map.deployed[other] && walker.pursuitUntil<=tick_) ||
               !walker.outside || walker.floor!=a.floor ||
               !near(a.position,walker.position,2300+std::min(map.security*30,700)) ||
               !visible(map.floors[a.floor],a.position,walker.position)) continue;
            quarry=other;walker.pursuitUntil=tick_+120;
            if(map.outside && mapVisible(a.floor,a.position) && a.feed.until<=tick_) {
                mapFeed(FeedAction::Search,id,other);map.line=personName(id)+" is pursuing "+personName(other)+".";
            }
            if(near(a.position,walker.position,800)) {
                mapFeed(FeedAction::Caught,other);excursion.participants[other]=0;
                walker.outside=false;walker.room=other+1;walker.entering=-1;walker.pursuitUntil=0;
                if(walker.cargo==cashFind) prison_.wallet+=walker.cargoCredits;
                walker.cargo=-1;walker.cargoCredits=0;
                prison_.people[other].penalty=std::max(prison_.people[other].penalty,260);
                if(map.deployed[other]) plan_.members[other].state=Caught;
                ++map.security;quarry=-1;
            }
            break;
        }
        const bool fleeing=!officer && a.pursuitUntil>tick_;
        if(fleeing) objective=id+1;
        const bool whistle=map.board.enabled ? tick_<map.board.whistleUntil && !officer && operationFollows(id) &&
            (map.deployed[id] || map.board.members[id].sneakDay!=day || map.board.members[id].heardCall==map.board.whistleUntil) : tick_<map.summonAt;
        const bool follow=!fleeing && objective<0 && teammate && map.outside && (map.deployed[id] || whistle);
        if(map.board.enabled && follow && whistle && !map.deployed[id] && a.floor==map.floor && a.outside && a.room<0 &&
           visible(map.floors[a.floor],a.position,map.position) && near(a.position,map.position,mapRadioHearing))
            {map.board.members[id].sneakDay=int(day);map.board.members[id].heardCall=map.board.whistleUntil;}
        const int destination=objective>=0 ? objective : a.destination;
        const int targetFloor=a.searching || follow ? map.floor : destination>=0 ? map.rooms[destination].floor : a.floor;
        if(a.room>=0 && (follow || destination!=a.room) && tick_>=a.feed.until) {
            const auto& door=map.rooms[a.room];
            a.floor=door.floor;a.position=door.door;a.node=door.node;a.toward=-1;a.justLeft=a.room;a.room=-1;
            mapFeed(FeedAction::OpenDoor,id,a.justLeft);
        }
        if(a.room>=0) continue;
        a.outside=true;a.previous=a.position;
        auto& f=map.floors[a.floor];
        a.running=(fleeing || (follow && (map.keys&gallerySprint))) && a.breath>1350;
        if(a.running) a.breath-=160;
        else a.breath=std::min(10000,a.breath+85);
        const int pursuitSpeed=map.revised ? 760+std::min(140,map.security*12) : 535+std::min(105,map.security*10);
        const int speed=a.searching || quarry>=0 ? pursuitSpeed :
            a.running ? (map.revised ? 850 : 560) : follow ? (map.revised ? 625 : 355) : officer ? 330 : 270;
        if(quarry>=0) {
            a.position=toward(a.position,map.actors[quarry].position,speed);a.node=closestNode(f,a.position);a.toward=-1;
            continue;
        }
        if(fleeing || objective>=0) a.toward=-1;
        if(a.toward<0) {
            int goal=-1,stair=-1;
            if(targetFloor!=a.floor) for(int n=0;n<int(map.rooms.size());++n) {
                const auto& room=map.rooms[n];
                if(room.kind!=R::Stair || room.floor!=a.floor) continue;
                if(a.floor!=0 || map.rooms[room.link].floor==targetFloor) {
                    if(stair>=0 && distance2(a.position,room.door)>=distance2(a.position,map.rooms[stair].door)) continue;
                    stair=n;goal=room.node;
                    if(!map.revised) break;
                }
            }
            if(stair>=0 && near(a.position,map.rooms[stair].door,450)) {
                mapFeed(FeedAction::Stairs,id,map.rooms[stair].link);
                a.entering=stair;a.entryAt=a.feed.until;continue;
            }
            if(a.floor==targetFloor && (a.searching || follow)) {
                if(visible(f,a.position,map.position)) {
                    if(a.searching || !near(a.position,map.position,1000)) {
                        const auto next=toward(a.position,map.position,speed);
                        if(walkable(f,next)) {a.position=next;a.node=closestNode(f,next);}
                    }
                    continue;
                }
                goal=closestNode(f,map.position);
            } else if(a.floor==targetFloor && destination>=0) {
                auto& dest=map.rooms[destination];
                goal=dest.node;
                if(visible(f,a.position,dest.door)) {
                    a.position=toward(a.position,dest.door,speed);
                    if(near(a.position,dest.door,450)) {
                        auto opening=FeedAction::OpenDoor;
                        if(runner && destination==objective && !fleeing && !dest.unlocked) {
                            if(boardCrew && mapRoomUnlocked(destination)) opening=FeedAction::OpenDoor;
                            else if(boardCrew ? !map.board.loud : order->kit[4]>0) opening=FeedAction::Unlock;
                            else {
                                opening=FeedAction::ForceDoor;
                                if(boardCrew) {
                                    auto& items=map.board.members[id].locker;
                                    const auto unit=std::ranges::find(items,storageKitId(5),&StoredItem::id);
                                    if(unit!=items.end()) items.erase(unit);
                                } else --order->kit[5];
                                mapRaiseAlarm("A crew member forced a door. The patrol is responding.");
                            }
                            dest.unlocked=true;
                        } else if(rival && destination==excursion.room && !dest.unlocked &&
                                  (!venue(dest.kind) || !facilityOpen(*venue(dest.kind)))) {
                            opening=FeedAction::Unlock;
                        }
                        mapFeed(opening,id,destination);
                        a.entering=destination;a.entryAt=a.feed.until;
                    }
                    continue;
                }
            }
            if(goal>=0 && a.node!=goal) a.toward=nextNode(f,a.node,goal);
            else if(near(a.position,f.nodes[a.node].position,330)) {
                const auto& links=f.nodes[a.node].links;
                a.toward=links[hash(slot+unsigned(tick_/25)+a.node)%links.size()];
            } else a.toward=a.node;
        }
        const auto end=f.nodes[a.toward].position;
        a.position=toward(a.position,end,speed);
        if(near(a.position,end,60)) {a.node=a.toward;a.toward=-1;}
    }
    if(tick_%minuteSteps()==0 && (map.finds.empty() || minute%41==0)) {
        std::erase_if(map.finds,[&](const auto& find){return find.gone || find.day+1<day;});
        if(map.finds.size()<22) for(int floor=0;floor<int(map.floors.size());++floor) {
            auto key=hash(seed_+unsigned(day)*223u+minute*17u+floor*119u+map.revision*640u);
            const auto& f=map.floors[floor];
            const auto& h=f.halls[key%f.halls.size()];
            const MapPoint at{h.x+500+int(key%(h.w-1000)),h.y+500+int((key>>9)%(h.h-1000))};
            map.finds.push_back({at,floor,int((key>>17)%findNames.size()),int(day),false});
        }
    }
    for(auto& f:map.finds) if(!f.gone) {
        const auto taker=std::ranges::find_if(map.actors,[&](const auto& a){return a.outside && a.floor==f.floor && near(a.position,f.position,500);});
        if(taker!=map.actors.end()) {
            f.gone=true;
            const int actor=int(taker-map.actors.begin());
            if(actor<inmateCount && packWeight(actor)+findWeight[f.item]>packCapacity(actor)) {f.gone=false;continue;}
            mapFeed(FeedAction::PickUp,actor,f.item);
            if(actor<inmateCount && f.item<4) ++communityState_.contacts[actor].possessions[int(findGoods[f.item])];
        }
    }
    if(plan_.leader>=0 && map.outside && map.operation>=0 && tick_>=map.nextTurn) {
        const auto& leader=map.actors[plan_.leader];
        if(leader.outside && leader.floor==map.floor && near(leader.position,map.position,mapRadioHearing)) {
            map.summonAt=tick_+160;map.line=personName(plan_.leader)+" whistles to collect the crew.";
            mapFeed(FeedAction::Whistle,plan_.leader);
        }
        map.nextTurn=tick_+580;
    }
    if(map.room>=0 && map.alarm && tick_>=map.pursuitAt+600 && !map.outside) {
        const bool searched=std::ranges::any_of(std::views::iota(inmateCount,actorCount),[&](int id) {
            const auto& officer=map.actors[id];
            return officer.outside && officer.searching && officer.floor==map.floor && near(officer.position,map.position,950);
        });
        if(searched) {mapClose(true);return;}
        if(tick_>=map.pursuitAt+1400) {map.alarm=false;map.line="The search is moving away from this room.";}
    }
    if(!map.outside || encounters_.duel>=0 || tick_<map.safeUntil) return;
    const int check=555+int(hash(seed_+unsigned(day)*1027u)%620);
    if(map.lastCheck!=day && minute>=check && minute<check+3 && hash(seed_+unsigned(day)*31u)%5!=0) {
        map.lastCheck=int(day);
        mapRaiseAlarm("A cell check found Eli missing. Search patrols are moving in.");
    }
    const bool incident=map.revised && map.incidentFloor==map.floor && tick_<map.incidentUntil;
    if(map.revised && (map.vx || map.vy)) {
        for(auto& trap:map.traps) if(trap.floor==map.floor && trap.readyAt<=tick_ &&
            near(trap.position,map.position,trap.kind==MapTrap::SteamVent ? 940 : 620)) {
            const bool running=(map.keys&gallerySprint) && map.breath>1100;
            if(trap.kind==MapTrap::LooseGrate && !running) continue;
            trap.readyAt=tick_+220;
            if(trap.kind==MapTrap::SteamVent) {
                health_=std::max(0,health_-480);map.slowedUntil=tick_+95;
                map.line="Steam bursts from the service grille. Eli pulls away, winded.";
            } else mapRaiseAlarm(trap.kind==MapTrap::AlarmPlate ?
                "An alarm plate clicked underfoot. The duty desk is checking the corridor." :
                "A loose grate clattered under Eli's sprint. A patrol heard it.");
            break;
        }
        if(incident && map.incidentKind==1 && (map.keys&gallerySprint) && tick_>=map.slowedUntil) {
            map.slowedUntil=tick_+75;map.breath=std::max(0,map.breath-390);
            map.line="Eli loses his footing on the wet floor. Walking is steadier.";
        }
    }
    if(!map.alarm && !(incident && map.incidentKind==0) &&
       !(map.board.enabled && !map.board.cameraOverride && map.board.cctvUntil>tick_)) for(const auto& camera:map.cameras) {
        if(camera.floor==map.floor && mapCameraSees(camera,map.position)) {
            mapRaiseAlarm("A camera caught movement. The officers have Eli's last position.");break;
        }
    }
    int witness=-1;
    for(int id=0;id<actorCount;++id) {
        auto& a=map.actors[id];
        if(!a.outside || a.floor!=map.floor || !mapVisible(a.floor,a.position) || a.reactsAt>tick_) continue;
        if(isWarden(id)) {
            if(near(a.position,map.position,3200+std::min(1900,map.security*110))) {
                witness=id;
                const bool disguise=map.board.enabled && map.board.stage==OpStage::Active && !map.board.loud &&
                    !(map.keys&gallerySprint) && operationHas(eliSlot,opGear(Gear::Disguise));
                if(disguise && !map.alarm && !near(a.position,map.position,1250)) continue;
                if(!map.alarm) mapRaiseAlarm(personName(id)+" saw Eli and called for a capture patrol.");
                if(a.feed.until<=tick_) mapFeed(FeedAction::Search,id);
                if(near(a.position,map.position,1150) && tick_>map.pursuitAt+40) {mapClose(true);return;}
                if(map.violent && tick_>map.pursuitAt+65 && near(a.position,map.position,3500)) {
                    a.reactsAt=tick_+44;health_=std::max(0,health_-1250);
                    map.line="The officer fired after the confrontation.";
                }
            }
        } else if(std::ranges::find(crew,id)==crew.end() && near(a.position,map.position,1500)) {
            a.reactsAt=tick_+115;
            const auto& c=communityState_.contacts[id];
            if(c.personality==3 && c.regard<-20) {
                map.line=personName(id)+" blocks the corridor.";
                startSocialDuel(id);return;
            }
            if(c.regard<-24 && hash(seed_+unsigned(tick_)+id)%3==0)
                mapRaiseAlarm(personName(id)+" reported the sighting.");
            else if(c.regard>7) {
                mapFeed(FeedAction::Speak,id);
                if(map.eliFeed.until<=tick_) mapFeed(FeedAction::Listen,-1,id);
                map.line=personName(id)+" asks whether the officer is still making rounds.";
            } else map.line=personName(id)+" looks away and keeps walking.";
        }
    }
    map.watcher=witness;
    if(map.alarm && !map.violent && witness<0 && tick_>=map.pursuitAt+1400) {
        map.alarm=false;map.line="The patrol lost the trail for now.";
    }
}

void Game::mapConstruction(bool playerWorked,bool annex) {
    auto& map=atlas_;
    if(!map.enabled) return;
    if(map.lastWork==calendarDay()) return;
    map.lastWork=int(calendarDay());++map.revision;
    if(map.revised) {renovatePrisonWings(playerWorked,annex);return;}
    const int which=1+hash(seed_+unsigned(map.revision)*81u)%2;
    auto& floor=map.floors[which];
    const auto a=floor.nodes[6].position,b=floor.nodes[9].position;
    const int xs=a.x+4600+int(hash(seed_+map.revision*73u)%9700);
    floor.halls.push_back({xs-470,a.y-120,2100,b.y-a.y+240});
    const int built=std::ranges::count_if(map.rooms,[](const PrisonRoom& room){return room.name.starts_with("Annex");});
    if(annex && built<7) {
        const int row=built+1, x=floor.width/2+6700+built*4400;
        const MapPoint door{x,b.y};
        map.rooms.push_back({R::Workshop,which,row+3,-1,row%5,2,0,closestNode(floor,door),
            {x-2000,b.y+3200,4000,4100},door,false,false,"Annex workshop "+std::to_string(row)});
    }
    if(playerWorked) {
        const int width=(floor.width+mapChartScale-1)/mapChartScale;
        for(int y=a.y/mapChartScale;y<=b.y/mapChartScale;++y)
            for(int x=std::max(0,xs/mapChartScale-2);x<=xs/mapChartScale+3;++x)
                floor.chart[y*width+x]=1;
    }
    map.line="The construction crew amended the floor plan.";
}
}
