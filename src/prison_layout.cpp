#include "sim.hpp"

#include <algorithm>
#include <numeric>
#include <random>

namespace wd {
namespace {
using R=MapRoom;
struct Link {int a,b;};
struct Hall {MapPoint a,b;int width,nodeA,nodeB;};
struct BuildingLot {MapRect room;MapPoint door;int node;};

bool overlaps(MapRect a,MapRect b,int gap=0) {
    return a.x-gap<b.x+b.w && b.x<a.x+a.w+gap && a.y-gap<b.y+b.h && b.y<a.y+a.h+gap;
}

MapRect passage(MapPoint a,MapPoint b,int width) {
    const int half=width/2;
    return {std::min(a.x,b.x)-half,std::min(a.y,b.y)-half,
        std::abs(a.x-b.x)+width,std::abs(a.y-b.y)+width};
}

void connect(PrisonFloor& f,int a,int b) {
    f.nodes[a].links.push_back(b);f.nodes[b].links.push_back(a);
}

bool walkableLayout(const PrisonFloor& f,MapPoint point) {
    const auto covers=[&](MapRect r){return r.contains(point);};
    return std::ranges::any_of(f.halls,covers) || std::ranges::any_of(f.open,covers) ||
        std::ranges::any_of(f.shortcuts,[&](const auto& link){return link.open && covers(link.area);});
}

std::string roomTitle(R kind,int number) {
    constexpr std::array names{"Cell","Canteen","Gym","Common room","Shop","Infirmary","Showers","Laundry","Library",
        "Offices","Security","Armoury","Loading hall","Kitchen","Workshop","Records","Stores","Yard","Utility room",
        "Treasury","Stairs","Outer gate","Service boundary"};
    std::string name=names[int(kind)];
    if(kind==R::Cell || kind==R::Dining || kind==R::Gym || kind==R::Shop || kind==R::Common ||
       kind==R::Workshop || kind==R::Office || kind==R::Stores || kind==R::Showers || kind==R::Yard)
        name+=" "+std::to_string(number);
    return name;
}

std::vector<BuildingLot> sitesAlong(const std::vector<Hall>& halls,int span,int depth) {
    std::vector<BuildingLot> sites;
    for(const auto& hall:halls) {
        const bool horizontal=hall.a.y==hall.b.y;
        const auto a=horizontal ? std::min(hall.a.x,hall.b.x) : std::min(hall.a.y,hall.b.y);
        const auto b=horizontal ? std::max(hall.a.x,hall.b.x) : std::max(hall.a.y,hall.b.y);
        const int across=horizontal ? hall.a.y : hall.a.x;
        for(int at=a+span/2+2900;at+span/2<=b-2900;at+=span+1300) {
            const int node=std::abs(at-(horizontal ? hall.a.x : hall.a.y)) <
                std::abs(at-(horizontal ? hall.b.x : hall.b.y)) ? hall.nodeA : hall.nodeB;
            const int inset=hall.width/2+310;
            for(int side:{-1,1}) {
                const int start=across+(side==1 ? inset : -inset-depth);
                sites.push_back(horizontal ? BuildingLot{{at-span/2,start,span,depth},{at,across},node} :
                    BuildingLot{{start,at-span/2,depth,span},{across,at},node});
            }
        }
    }
    return sites;
}
}

void Game::buildPrisonWings() {
    auto& map=atlas_;
    std::mt19937 rng(seed_^0x32ae1cf7u);
    const auto pick=[&](int limit){return int(rng()%unsigned(limit));};
    const auto shuffle=[&](auto& list) {
        for(int i=int(list.size())-1;i>0;--i) std::swap(list[i],list[pick(i+1)]);
    };
    const int floorCount=2+pick(4);
    map.floors.resize(floorCount);
    std::vector<std::vector<BuildingLot>> rooms(floorCount),cells(floorCount);
    std::vector<std::vector<Link>> spare(floorCount);
    std::vector<std::vector<int>> landings(floorCount);
    constexpr std::array names{"Ground & yard","Intake wing","North wing","Service wing","Upper wing"};
    for(int level=0;level<floorCount;++level) {
        auto& floor=map.floors[level];
        floor.name=names[level];
        const int cols=level==0 ? 8+pick(2) : 6+pick(2);
        const int rows=level==0 ? 7+pick(2) : 5+pick(2);
        std::vector<int> xs(cols,17000),ys(rows,16500);
        for(int col=1;col<cols;++col) xs[col]=xs[col-1]+19500+pick(13000)+(level==0 ? 3700 : 0);
        for(int row=1;row<rows;++row) ys[row]=ys[row-1]+17400+pick(13000);
        floor.width=xs.back()+17000;floor.height=ys.back()+16500;
        std::vector<Link> edges;
        for(int row=0;row<rows;++row) for(int col=0;col<cols;++col) {
            const int id=row*cols+col;
            floor.nodes.push_back({{xs[col],ys[row]},{}});
            if(col>0) edges.push_back({id-1,id});
            if(row>0) edges.push_back({id-cols,id});
        }
        shuffle(edges);
        std::vector<int> groups(floor.nodes.size());
        std::iota(groups.begin(),groups.end(),0);
        const auto root=[&](int id) {
            while(groups[id]!=id) id=groups[id];
            return id;
        };
        std::vector<Hall> halls;
        const auto dig=[&](int a,int b,int width) {
            const auto begin=floor.nodes[a].position,end=floor.nodes[b].position;
            floor.halls.push_back(passage(begin,end,width));
            halls.push_back({begin,end,width,a,b});
            connect(floor,a,b);
        };
        for(const auto& [a,b]:edges) {
            const int ga=root(a),gb=root(b);
            if(ga==gb && pick(100)>=23) {spare[level].push_back({a,b});continue;}
            groups[ga]=gb;
            const auto u=floor.nodes[a].position,v=floor.nodes[b].position;
            const int wide=3200+pick(2500);
            if(pick(100)<28) {
                // Doglegs occupy part of the block. The main route still joins the same junctions.
                const int bend=4700+pick(2100),sign=(pick(2)==0 ? -1 : 1);
                const bool across=u.y==v.y;
                const int gap=across ? (v.x-u.x)/3 : (v.y-u.y)/3;
                const std::array corners=across ?
                    std::array{MapPoint{u.x+gap,u.y},MapPoint{u.x+gap,u.y+sign*bend},
                        MapPoint{v.x-gap,u.y+sign*bend},MapPoint{v.x-gap,v.y}} :
                    std::array{MapPoint{u.x,u.y+gap},MapPoint{u.x+sign*bend,u.y+gap},
                        MapPoint{u.x+sign*bend,v.y-gap},MapPoint{v.x,v.y-gap}};
                int previous=a;
                for(auto point:corners) {
                    const int next=int(floor.nodes.size());floor.nodes.push_back({point,{}});
                    dig(previous,next,wide);previous=next;
                }
                dig(previous,b,wide);
            } else dig(a,b,wide);
        }
        if(level==0) {
            // Courtyards join only at the existing perimeter corridors.
            const int row=1+pick(rows-3),col=1+pick(cols-3);
            for(int c:{col,cols-2}) {
                const int x=xs[c],y=ys[row];
                floor.open.push_back({x,y,xs[c+1]-x,ys[row+1]-y});
            }
        }
        const auto capacity=((floor.width+mapChartScale-1)/mapChartScale)*((floor.height+mapChartScale-1)/mapChartScale);
        floor.chart.resize(capacity);
        rooms[level]=sitesAlong(halls,6900,5900);
        cells[level]=sitesAlong(halls,4500,4250);
        shuffle(rooms[level]);
        shuffle(cells[level]);
        for(int i=0;i<cols*rows;++i) landings[level].push_back(i);
        shuffle(landings[level]);
        // The sparse guard network leaves some wings with a different balance of traps and cameras.
        for(int i=5;i<cols*rows;i+=5) {
            const auto p=floor.nodes[landings[level][i]].position;
            map.cameras.push_back({p,level,pick(4)});
        }
        for(const auto& h:halls) if(std::abs(h.a.x-h.b.x)+std::abs(h.a.y-h.b.y)>12500 && pick(100)<30) {
            const MapPoint p{(h.a.x+h.b.x)/2,(h.a.y+h.b.y)/2};
            map.traps.push_back({p,level,MapTrap(pick(3)),0});
        }
    }

    std::array<int,23> numbers{};
    const auto addRoom=[&](R kind,int preferred) {
        for(int offset=0;offset<floorCount;++offset) {
            const int level=(preferred+offset)%floorCount;
            auto& pool=kind==R::Cell ? cells[level] : rooms[level];
            const auto& floor=map.floors[level];
            while(!pool.empty()) {
                const auto site=pool.back();pool.pop_back();
                const auto obstructed=[&](MapRect r){return overlaps(r,site.room,130);};
                if(std::ranges::any_of(floor.halls,obstructed) || std::ranges::any_of(floor.open,obstructed) ||
                   std::ranges::any_of(map.rooms,[&](const auto& r){return r.floor==level && obstructed(r.bounds);})) continue;
                const int number=++numbers[int(kind)];
                map.rooms.push_back({kind,level,number,-1,pick(5),kind==R::Cell ? 0 : 1+pick(3),0,
                    site.node,site.room,site.door,false,false,roomTitle(kind,number)});
                return;
            }
        }
        throw std::runtime_error("The prison generator exhausted its building lots.");
    };
    addRoom(R::Cell,1);
    map.rooms.front().name="Eli's cell";
    for(int id=0;id<inmateCount;++id) addRoom(R::Cell,1+id%(floorCount-1));
    for(auto kind:{R::Dining,R::Dining,R::Dining,R::Common,R::Common,R::Gym,R::Gym,R::Gym,
        R::Shop,R::Shop,R::Clinic,R::Kitchen,R::Showers,R::Showers,R::Laundry,R::Library,R::Office,
        R::Office,R::Security,R::Armoury,R::Loading,R::Workshop,R::Workshop,R::Records,R::Stores,
        R::Stores,R::Yard,R::Yard,R::Utility,R::Vault,R::Gate,R::ServiceExit}) {
        const bool ground=kind==R::Yard || kind==R::Gate || kind==R::Loading || kind==R::Kitchen || kind==R::Clinic;
        addRoom(kind,ground ? 0 : pick(floorCount));
    }
    for(int floor=0;floor<floorCount;++floor) {
        for(const auto& [a,b]:spare[floor]) {
            auto& f=map.floors[floor];
            const auto area=passage(f.nodes[a].position,f.nodes[b].position,3050+pick(1050));
            if(std::ranges::any_of(map.rooms,[&](const auto& r){return r.floor==floor && overlaps(r.bounds,area,240);})) continue;
            f.shortcuts.push_back({area,a,b,false});
        }
    }
    for(int floor=1;floor<floorCount;++floor) for(int stair=0;stair<2;++stair) {
        const int first=int(map.rooms.size());
        for(int level:{0,floor}) {
            auto& chosen=landings[level];
            const int node=chosen.back();chosen.pop_back();
            const auto p=map.floors[level].nodes[node].position;
            const int other=level==0 ? floor : 0;
            map.rooms.push_back({R::Stair,level,stair+1,first+(level==0),0,0,0,node,
                {p.x-1150,p.y-1150,2300,2300},p,true,false,"Stairs to "+map.floors[other].name});
        }
    }
    std::erase_if(map.traps,[&](const auto& trap) {
        return std::ranges::any_of(map.rooms,[&](const auto& r) {
            return r.floor==trap.floor && std::abs(r.door.x-trap.position.x)+std::abs(r.door.y-trap.position.y)<2700;
        });
    });
}

void Game::renovatePrisonWings(bool playerWorked,bool annex) {
    auto& map=atlas_;
    const int count=int(map.floors.size());
    const auto occupied=[&](const MapShortcut& link,int level) {
        if(map.outside && map.floor==level && link.area.contains(map.position)) return true;
        return std::ranges::any_of(map.actors,[&](const auto& a) {
            return a.outside && a.floor==level && (link.area.contains(a.position) ||
                (a.node==link.a && a.toward==link.b) || (a.node==link.b && a.toward==link.a));
        });
    };
    const int start=(map.revision+seed_%count)%count;
    for(int attempt=0;attempt<count;++attempt) {
        const int level=(start+attempt)%count;
        auto& floor=map.floors[level];
        if(floor.shortcuts.empty()) continue;
        const int offset=(map.revision/2+seed_%floor.shortcuts.size())%floor.shortcuts.size();
        for(int step=0;step<int(floor.shortcuts.size());++step) {
            auto& route=floor.shortcuts[(offset+step)%floor.shortcuts.size()];
            if(route.open && (annex || occupied(route,level))) continue;
            const auto a=floor.nodes[route.a].position,b=floor.nodes[route.b].position;
            const bool across=a.y==b.y;
            const auto mid=MapPoint{(a.x+b.x)/2,(a.y+b.y)/2};
            if(annex) {
                MapRect lot=across ? MapRect{mid.x-2900,route.area.y+route.area.h+350,5800,4950} :
                    MapRect{route.area.x+route.area.w+350,mid.y-2900,4950,5800};
                const auto blocked=[&](MapRect area){return overlaps(area,lot,180);};
                if(std::ranges::any_of(floor.halls,blocked) || std::ranges::any_of(floor.open,blocked) ||
                   std::ranges::any_of(floor.shortcuts,[&](const auto& t){return blocked(t.area);}) ||
                   std::ranges::any_of(map.rooms,[&](const auto& r){return r.floor==level && blocked(r.bounds);})) continue;
                map.rooms.push_back({R::Workshop,level,map.revision,-1,map.revision%5,2,0,route.a,
                    lot,mid,false,false,"Annex workshop "+std::to_string(map.revision)});
            }
            route.open=!route.open;
            if(route.open) connect(floor,route.a,route.b);
            else {std::erase(floor.nodes[route.a].links,route.b);std::erase(floor.nodes[route.b].links,route.a);}
            if(playerWorked || map.board.enabled) {
                const int columns=(floor.width+mapChartScale-1)/mapChartScale;
                const int rows=(floor.height+mapChartScale-1)/mapChartScale;
                const auto& area=route.area;
                for(int row=std::max(0,area.y/mapChartScale);row<std::min(rows,(area.y+area.h)/mapChartScale+1);++row)
                    for(int col=std::max(0,area.x/mapChartScale);col<std::min(columns,(area.x+area.w)/mapChartScale+1);++col) {
                        const MapPoint p{col*mapChartScale+mapChartScale/2,row*mapChartScale+mapChartScale/2};
                        if(area.contains(p)) floor.chart[row*columns+col]=playerWorked && walkableLayout(floor,p) ? 1 : 0;
                    }
                if(map.board.enabled) {
                    const auto changed=[&](int room) {
                        return map.rooms[room].floor==level && area.contains(map.rooms[room].door,-1100);
                    };
                    for(auto& member:map.board.members) std::erase_if(member.routes,changed);
                    if(!playerWorked) std::erase_if(floor.chartDoors,[&](const MapSketchDoor& mark){return changed(mark.room);});
                }
                if(annex && playerWorked) floor.chartDoors.push_back({int(map.rooms.size())-1,mid});
                if(playerWorked) floor.chartRevision=map.revision;
            }
            map.line=route.open ? "The works crew opened a new passage." : "The works crew closed a shortcut.";
            return;
        }
    }
    map.line="The works crew repaired the existing corridor fittings.";
}
}
