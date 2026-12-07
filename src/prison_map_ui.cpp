#include "ui.hpp"
#include <algorithm>
#include <cmath>

namespace wd {
namespace {
Ink paint(unsigned rgb,float alpha=1) {
    return {float((rgb>>16)&255)/255,float((rgb>>8)&255)/255,float(rgb&255)/255,alpha};
}
const Ink cream=paint(0xf7e8c7),ink=paint(0x263635),sand=paint(0xe3cd9e);
constexpr std::array roomColour{
    0x547187u,0x96703fu,0x8a5145u,0x68714eu,0x966748u,0x4d8179u,0x55868eu,0x607d81u,
    0x786288u,0x87714fu,0x874f56u,0x925b51u,0x936849u,0x9a714du,0x827041u,0x6f6688u,
    0x7c7451u,0x4b7656u,0x78644eu,0x985a6eu,0x527c79u,0x8e7361u,0x8f8568u
};
}

void Interface::prisonMapPanel(const Game& game,const Screen& ui,Rect room) {
    const auto& map=game.prisonMap();
    const int roomId=game.mapRoomAtDoor();
    const int level=map.floor;
    const auto& floor=map.floors[level];
    const bool activeIncident=map.incidentFloor==level && map.incidentUntil>game.tick();
    const bool lightsOut=activeIncident && map.incidentKind==0;
    const bool wet=activeIncident && map.incidentKind==1;
    const bool cameraLoop=map.board.enabled && !map.board.cameraOverride && map.board.cctvUntil>game.tick();
    const bool patrolFeed=map.board.enabled && map.board.cameraOverride && map.board.cctvUntil>game.tick();
    const float x=room.x+15,y=room.y+13,w=room.w-30;
    const float side=std::min(312.f,w*.31f);
    const Rect chart{x,y+64,w-side-13,room.h-161};
    const float rx=chart.x+chart.w+13, rr=rx+side;
    illustratedCard({room.x,room.y,room.w,room.h},paint(0x203036),10);
    label(x+3,y+30,map.operation<0 ? "Prison corridors" : planTargets[map.operation],25,cream,2);
    label(x+4,y+48,floor.name,12,paint(0xc0cebd));
    button({rr-73,y+11,73,29},"Help",Command::GalleryHelp,0,false,true);
    illustratedCard(chart,paint(0x101c22));
    const Rect show{chart.x+6,chart.y+6,chart.w-12,chart.h-12};
    const auto position=[&](MapPoint now,MapPoint previous,float alpha) {
        return MapPoint{int(mix(float(previous.x),float(now.x),alpha)),int(mix(float(previous.y),float(now.y),alpha))};
    };
    const auto eli=position(map.position,map.previous,ui.reduced ? 1.f : ui.galleryAlpha);
    const float k=std::min(show.w/27500,show.h/17300);
    const float ox=show.x+show.w/2-eli.x*k,oy=show.y+show.h/2-eli.y*k;
    auto draw=[&](MapRect area,Ink fill) {
        const float l=std::max(show.x,ox+area.x*k),t=std::max(show.y,oy+area.y*k);
        const float r=std::min(show.x+show.w,ox+(area.x+area.w)*k),b=std::min(show.y+show.h,oy+(area.y+area.h)*k);
        if(l<r && t<b) rect({l,t,r-l,b-t},fill);
    };
    auto marker=[&](MapPoint p,float r,Ink colour) {
        const float a=ox+p.x*k,b=oy+p.y*k;
        if(show.contains(a-r,b-r) && show.contains(a+r,b+r)) point(a,b,r,colour);
    };
    const auto paving=lightsOut ? 0x35454eu : std::array{0x65765cu,0x50747du,0x766849u,0x635877u,0x50698cu}[level%5];
    const auto corridor=[&](MapRect region) {
        if(ox+region.x*k>show.x+show.w || ox+(region.x+region.w)*k<show.x ||
           oy+region.y*k>show.y+show.h || oy+(region.y+region.h)*k<show.y) return;
        draw({region.x-140,region.y-140,region.w+280,region.h+280},paint(0x10242c));
        draw(region,paint(paving));
        draw({region.x+245,region.y+245,region.w-490,region.h-490},paint(0x162b2b,.28f));
        const bool horizontal=region.w>region.h;
        const int length=horizontal ? region.w : region.h;
        for(int i=1500;i<length-800;i+=1920) {
            draw(horizontal ? MapRect{region.x+i,region.y+250,70,region.h-500} :
                MapRect{region.x+220,region.y+i,region.w-440,70},paint(0xdac8a7,.22f));
            if(i%3==0) draw(horizontal ? MapRect{region.x+i+75,region.y+370,380,110} :
                MapRect{region.x+360,region.y+i+75,110,380},lightsOut ? paint(0xd08776,.48f) : paint(0xf4d997,.39f));
            if(wet && i%5==0) {
                const auto pool=horizontal ? MapRect{region.x+i-610,region.y+810,1200,420} :
                    MapRect{region.x+810,region.y+i-610,420,1200};
                draw(pool,paint(0x70a7ad,.60f));
                draw({pool.x+90,pool.y+120,pool.w-180,pool.h-240},paint(0xb3d9cc,.42f));
            }
        }
        // Painted wall guides and ceiling pools distinguish the wings.
        if(horizontal) draw({region.x+150,region.y+300,region.w-300,93},paint(0xb7c5a3,.5f));
        else draw({region.x+300,region.y+150,93,region.h-300},paint(0xb7c5a3,.5f));
    };
    for(auto region:floor.halls) corridor(region);
    for(const auto& route:floor.shortcuts) if(route.open) corridor(route.area);
    for(std::size_t i=0;i<floor.open.size();++i) {
        const auto r=floor.open[i];
        draw(r,paint(0x456748));
        for(int j=450;j<r.h-400;j+=1040) draw({r.x+260,r.y+j,r.w-520,435},paint(0x8da366,.17f));
        const MapRect court{r.x+r.w/6,r.y+r.h/5,r.w*2/3,r.h*3/5};
        draw(court,paint(i%2 ? 0x8d7556 : 0x6f794f));
        draw({court.x+155,court.y+155,court.w-310,court.h-310},paint(0xabb277,.55f));
        draw({court.x+240,court.y+240,court.w-480,court.h-480},paint(i%2 ? 0x75694f : 0x52785b));
        draw({court.x+court.w/2,court.y+150,96,court.h-300},paint(0xe3d6a0,.59f));
        for(int p=1;p<7;++p) {
            const MapPoint tree{r.x+p*r.w/7,r.y+920+(p%2)*530};
            marker({tree.x+160,tree.y+230},8.f,paint(0x263b32,.60f));
            marker(tree,8.f,paint(0x263c32));marker(tree,6.4f,paint(0x7f9d67));
            marker({tree.x-93,tree.y-120},3.6f,paint(0xafb973));
        }
        for(int p=1;p<4;++p) {
            const int tx=r.x+p*r.w/4;
            draw({tx,r.y+r.h-1400,1100,340},paint(0x392e2a));
            draw({tx+94,r.y+r.h-1400,910,186},paint(0xc39660));
        }
    }
    for(int n=0;n<int(map.rooms.size());++n) {
        const auto& r=map.rooms[n];
        if(r.floor!=level) continue;
        const bool known=std::ranges::find(floor.chartDoors,n,&MapSketchDoor::room)!=floor.chartDoors.end() ||
            game.mapCharted(level,r.door) || game.mapVisible(level,r.door);
        if(!known) continue;
        const auto tint=roomColour[int(r.kind)];
        draw({r.bounds.x+300,r.bounds.y+400,r.bounds.w,r.bounds.h},paint(0x111b20,.6f));
        draw(r.bounds,r.underConstruction ? paint(0xcf825a) : n==roomId ? cream : paint(tint));
        const MapRect inside{r.bounds.x+160,r.bounds.y+160,r.bounds.w-320,r.bounds.h-320};
        draw(inside,paint(0x172328,.35f));
        draw({inside.x+120,inside.y+120,inside.w-240,140},paint(tint,.78f));
        const auto prop=[&](int p,int q,int w,int h,Ink fill) {
            draw({inside.x+inside.w*p/100,inside.y+inside.h*q/100,inside.w*w/100,inside.h*h/100},fill);
        };
        {
            const auto wood=paint(0xcaa77d,.89f), metal=paint(0xb7bfbd,.63f);
            for(int i=15;i<90;i+=15) prop(4,i,92,1,paint(0x101d22,.18f));
            switch(r.kind) {
                case MapRoom::Cell:
                    prop(11,16,28,62,paint(0x302f30));prop(13,19,24,53,wood);prop(15,22,20,11,paint(0xf1e2c1,.87f));
                    prop(15,37,20,31,paint(0x77a9a2));prop(72,21,16,22,metal);prop(67,63,18,20,paint(0xb1bbaf));break;
                case MapRoom::Dining: case MapRoom::Common:
                    for(int i:{17,46,73}) {prop(i,29,13,48,wood);prop(i-6,37,3,33,metal);prop(i+16,37,3,33,metal);}
                    break;
                case MapRoom::Gym: case MapRoom::Yard:
                    prop(12,23,76,53,paint(0xb69364,.57f));prop(15,29,70,41,paint(0x597e5c));
                    prop(49,29,2,41,metal);prop(27,17,11,10,metal);prop(66,17,11,10,metal);break;
                case MapRoom::Shop: case MapRoom::Library: case MapRoom::Stores:
                    for(int i:{20,42,65}) {prop(i,18,8,48,wood);for(int n:{24,45}) prop(i+1,n,5,8,metal);}
                    prop(76,72,15,10,wood);break;
                case MapRoom::Armoury: case MapRoom::Security: case MapRoom::Vault:
                    prop(12,26,18,42,metal);prop(39,27,45,38,wood);prop(43,32,37,28,paint(0x465358));break;
                case MapRoom::Clinic:
                    prop(12,21,24,53,paint(0xd1c8b6));prop(17,25,14,12,paint(0xf5e8c7));prop(68,22,17,24,metal);
                    prop(72,24,7,19,paint(0xba6857));prop(68,29,15,8,paint(0xba6857));
                    prop(62,62,29,14,wood);break;
                case MapRoom::Kitchen: case MapRoom::Laundry:
                    for(int i:{15,40,65}) {prop(i,18,18,24,metal);prop(i+4,22,10,15,paint(0x4b6972));}
                    prop(23,65,56,17,wood);break;
                case MapRoom::Stair:
                    for(int step=12;step<88;step+=16) prop(23,step,54,6,metal);
                    break;
                default:
                    prop(16,25,48,13,wood);prop(58,51,28,18,metal);prop(22,60,13,16,wood);
                    break;
            }
            if(r.underConstruction) for(int lane:{11,24,37,50,63,76}) prop(lane,78,6,8,paint(0xf3bc70));
        }
        marker(r.door,n==roomId ? 4.5f : 3.f,n==roomId ? cream : paint(0xb09269));
    }
    // Paint over undiscovered terrain in runs so no wall, room or incident gives it away.
    const int columns=(floor.width+mapChartScale-1)/mapChartScale,rows=(floor.height+mapChartScale-1)/mapChartScale;
    const int x0=std::max(0,int(std::floor((show.x-ox)/k/mapChartScale)));
    const int y0=std::max(0,int(std::floor((show.y-oy)/k/mapChartScale)));
    const int x1=std::min(columns,int(std::ceil((show.x+show.w-ox)/k/mapChartScale)));
    const int y1=std::min(rows,int(std::ceil((show.y+show.h-oy)/k/mapChartScale)));
    const auto fog=paint(0x18242d);
    for(int row=y0;row<y1;++row) for(int col=x0;col<x1;) {
        const int start=col;
        const bool blank=!floor.chart[row*columns+col];
        while(col<x1 && (!floor.chart[row*columns+col])==blank) ++col;
        if(blank) {
            draw({start*mapChartScale,row*mapChartScale,(col-start)*mapChartScale,mapChartScale},fog);
            if(row%3==0) for(int i=start;i<col;++i) if((i+row/3)%5==0)
                draw({i*mapChartScale+200,row*mapChartScale+480,440,49},paint(0x4d6570,.19f));
        }
    }
    {
        const float sx=ox+eli.x*k,sy=oy+eli.y*k;
        constexpr int samples=64;
        std::array<std::array<float,2>,samples> vision{};
        for(int i=0;i<samples;++i) {
            const float a=i*2*pi/samples,dx=std::cos(a),dy=std::sin(a);
            int lo=0,hi=map.revised ? 8900 : mapSight;
            for(int pass=0;pass<6;++pass) {
                const int m=(lo+hi)/2;
                if(game.mapVisible(level,{eli.x+int(dx*m),eli.y+int(dy*m)})) lo=m;
                else hi=m;
            }
            vision[i]={std::clamp(sx+dx*lo*k,show.x,show.x+show.w),
                       std::clamp(sy+dy*lo*k,show.y,show.y+show.h)};
        }
        for(int ring=3;ring>=1;--ring) {
            const float q=ring/3.f;
            for(int i=0;i<samples;++i) {
                const auto a=vision[i],b=vision[(i+1)%samples];
                polygon({{sx,sy},{mix(sx,a[0],q),mix(sy,a[1],q)},{mix(sx,b[0],q),mix(sy,b[1],q)}},paint(0xffdd9d,.035f));
            }
        }
    }
    for(int n=0;n<int(map.rooms.size());++n) {
        const auto& r=map.rooms[n];
        if(r.floor!=level || (n!=roomId && !game.mapVisible(level,r.door))) continue;
        const float tx=ox+(r.bounds.x+290)*k,ty=oy+(r.bounds.y+r.bounds.h*.5f)*k+3;
        const float width=measure(r.name,11,1)+9;
        if(show.contains(tx,ty-13) && show.contains(tx+width,ty+4)) {
            round({tx,ty-12,width,16},4,paint(0x142629,.93f));
            label(tx+4,ty,r.name,11,cream,1);
        }
    }
    const auto people=game.mapPeopleNearby();
    for(const auto& camera:map.cameras) if(camera.floor==level && game.mapVisible(level,camera.position)) {
        const auto p=camera.position;
        const float px=ox+p.x*k,py=oy+p.y*k;
        if(!show.contains(px-21,py-21) || !show.contains(px+21,py+21)) continue;
        const int phase=(camera.phase+int(game.tick()/80))%4;
        const float dx=std::array{0.f,1.f,0.f,-1.f}[phase],dy=std::array{-1.f,0.f,1.f,0.f}[phase];
        if(!lightsOut && !cameraLoop) {
            std::array<std::array<float,2>,17> edge{};
            for(int i=0;i<int(edge.size());++i) {
                const float spread=(-.98f+1.96f*i/(edge.size()-1))*pi/4;
                const float rayX=dx*std::cos(spread)-dy*std::sin(spread),rayY=dy*std::cos(spread)+dx*std::sin(spread);
                int low=0,high=4550;
                while(high-low>48) {
                    const int test=(high+low)/2;
                    if(game.mapCameraSees(camera,{p.x+int(rayX*test),p.y+int(rayY*test)})) low=test;
                    else high=test;
                }
                edge[i]={std::clamp(px+rayX*low*k,show.x,show.x+show.w),std::clamp(py+rayY*low*k,show.y,show.y+show.h)};
            }
            for(int i=1;i<int(edge.size());++i)
                polygon({{px,py},edge[i-1],edge[i]},paint(0xf08d69,.27f));
        }
        round({px-8,py-6,16,12},3,paint(0x18262c));
        round({px-6,py-4,12,7},3,lightsOut ? paint(0x88978e) : paint(0xe4c9a5));
        point(px+dx*4,py+dy*3,2.6f,lightsOut ? paint(0x516861) : paint(0xdb765b));
    }
    for(const auto& trap:map.traps) if(trap.floor==level && game.mapVisible(level,trap.position)) {
        const float px=ox+trap.position.x*k,py=oy+trap.position.y*k;
        if(!show.contains(px-10,py-10) || !show.contains(px+10,py+10)) continue;
        const auto metal=trap.readyAt>game.tick() ? paint(0x819289) : paint(trap.kind==MapTrap::SteamVent ? 0x88c6c7 : 0xe3ae6a);
        round({px-9,py-6,18,12},3,paint(0x213031));
        for(int i=-1;i<=1;++i) round({px+i*4-1,py-3,2,6},1,metal);
        if(trap.kind==MapTrap::SteamVent) {
            const float drifting=ui.reduced ? 0 : std::sin(uiSeconds_*2.4f)*2.f;
            point(px+drifting-3,py-7,3.3f,paint(0xd8ebd9,.63f));point(px+drifting+4,py-10,2.9f,paint(0xd8ebd9,.52f));
        }
    }
    auto inCrew=game.teamRoster();
    std::vector<Rect> nameplates;
    const auto token=[&](MapPoint at,int actor,bool moving,bool nearby) {
        const bool player=actor<0,officer=!player && Game::isWarden(actor);
        const bool member=!player && std::ranges::find(inCrew,actor)!=inCrew.end();
        const float px=ox+at.x*k,py=oy+at.y*k;
        const float bob=!ui.reduced && moving ? 1.45f*std::sin(uiSeconds_*9+actor*.36f) : 0;
        const Rect card{px-19,py-20+bob,38,39};
        if(!show.contains(card.x,card.y) || !show.contains(card.x+card.w,card.y+card.h)) return;
        const bool hover=nearby && bind(card,Command::PersonMenu,actor);
        const auto shade=paint(player ? 0xf2ca82 : officer ? 0xd9937d : member ? 0xa8cbb5 : 0xc6bd9d);
        round({card.x+1,card.y+3,card.w,card.h},9,paint(0x132025,.8f));
        round(card,8,paint(hover ? 0xffeace : 0x182a30));
        round({card.x+2,card.y+2,card.w-4,card.h-4},7,shade);
        const auto first=vertices_->size();
        portrait(px,card.y+87,.47f,actor,false,ui.reduced,&game);
        for(auto i=first;i<vertices_->size();++i) {
            auto& v=(*vertices_)[i];
            v.x=std::clamp(v.x,(card.x+3)*scale_,(card.x+card.w-3)*scale_);
            v.y=std::clamp(v.y,(card.y+3)*scale_,(card.y+card.h-3)*scale_);
        }
        const std::string name=player ? "Eli" : game.personName(actor);
        const float width=measure(name,11,1)+10;
        const float left=std::clamp(px-width/2,show.x+3,show.x+show.w-width-3);
        Rect tag{left,card.y+41,width,15};
        if(tag.y+tag.h>show.y+show.h-3) tag.y=card.y-17;
        const auto collision=[&](Rect r) {
            return tag.x<r.x+r.w && r.x<tag.x+tag.w && tag.y<r.y+r.h && r.y<tag.y+tag.h;
        };
        if(hover || player || std::ranges::none_of(nameplates,collision)) {
            round(tag,4,paint(0x16262a,.95f));label(left+5,tag.y+11,name,11,shade,1);
            nameplates.push_back(tag);
        }
    };
    for(const auto& found:map.finds) if(!found.gone && found.floor==level && game.mapVisible(level,found.position)) {
        marker(found.position,5,paint(0x1a2b2d));marker(found.position,3.5f,paint(0xf6d198));
    }
    token(eli,-1,map.vx || map.vy,false);
    for(int id=0;id<int(map.actors.size());++id) {
        const auto& a=map.actors[id];
        if(!a.outside || a.floor!=level || (!game.mapVisible(level,a.position) && !(patrolFeed && Game::isWarden(id)))) continue;
        const float alpha=ui.reduced ? 1.f : (game.tick()%5+ui.galleryAlpha)/5;
        token(position(a.position,a.previous,alpha),id,a.position.x!=a.previous.x || a.position.y!=a.previous.y,
            std::ranges::find(people,id)!=people.end());
    }
    const int danger=game.mapDanger();
    const auto signal=std::array{paint(0xa8c7ac),paint(0xebcc85),paint(0xf2a68f)}[danger];
    illustratedCard({rx,y+64,side,46},signal);
    round({rx+9,y+74,25,25},6,ink);
    if(danger) {
        polygon({{rx+21.5f,y+78},{rx+30,y+95},{rx+13,y+95}},signal);
        rect({rx+21,y+83,1.2f,6},ink);point(rx+21.5f,y+92,1.1f,ink);
    } else {
        polygon({{rx+14,y+85},{rx+16,y+83},{rx+20,y+87},{rx+27,y+81},{rx+29,y+83},{rx+20,y+91}},signal);
    }
    label(rx+42,y+84,std::array{"No one in sight","Footsteps nearby","Eli has been spotted"}[danger],15,ink,1);
    label(rx+42,y+101,activeIncident ? (lightsOut ? "Power out on this level" : "Standing water in this wing") :
        "Unescorted access is restricted",11,ink);
    galleryTelevision(game,ui,{rx,y+116,side,112});

    auto crew=game.teamRoster();
    std::erase(crew,eliSlot);
    for(int id=0;id<inmateCount;++id) if(map.monitored[id] && map.actors[id].feed.lost() && std::ranges::find(crew,id)==crew.end())
        crew.push_back(id);
    if(const auto leader=std::ranges::find(crew,game.plan().leader);leader!=crew.end())
        std::rotate(crew.begin(),leader,leader+1);
    float cy=y+242;
    if(!crew.empty()) {
        constexpr int shown=3;
        const Rect feeds{rx,cy,side,100};
        galleryCrewBounds_=feeds;
        galleryCrewMaxOffset_=std::max(0,int(crew.size())-shown);
        const int first=std::clamp(ui.galleryCrewOffset,0,galleryCrewMaxOffset_);
        const int count=std::min(shown,int(crew.size())-first);
        illustratedCard(feeds,paint(0x2f4644),7);
        label(rx+9,cy+17,"Crew cameras",12,cream,1);
        if(crew.size()>shown) {
            const auto range=std::to_string(first+1)+"-"+std::to_string(first+count)+" / "+std::to_string(crew.size());
            label(rr-113,cy+17,range,10,cream);
            if(first>0) button({rr-55,cy+4,21,18},"<",Command::GalleryCrewOffset,first-1);
            if(first<galleryCrewMaxOffset_) button({rr-29,cy+4,21,18},">",Command::GalleryCrewOffset,first+1);
        }
        const float width=(side-16-(shown-1)*5)/shown;
        for(int i=0;i<count;++i) {
            const int actor=crew[first+i];
            const Rect screen{rx+8+i*(width+5),cy+25,width,67};
            galleryTelevision(game,ui,screen,actor);
            if(game.fieldPackingAvailable(actor) && bind(screen,Command::GalleryInventory,actor)) border(screen,sand);
        }
        cy+=110;
    }

    label(rx+6,cy+12,"STAMINA",10,cream,1);
    round({rx+6,cy+20,side-12,6},3,paint(0x495d58));
    round({rx+6,cy+20,std::max(2.f,(side-12)*std::clamp(float(map.breath)/game.galleryBreathLimit(),0.f,1.f)),6},3,sand);
    cy+=42;
    const auto text=[&](std::string_view words,int size=12,int max=3) {
        int count=0;
        for(const auto& line:wrap(words,size,side-12)) {
            if(++count>max || cy+size>=room.y+room.h-54) break;
            label(rx+6,cy+size,line,size,cream);cy+=size+5;
        }
    };
    if(roomId>=0) {
        text(map.rooms[roomId].name,16,1);
        text(game.mapDoorStatus(roomId),12,3);
    } else text("Approach a door to inspect the room.",12,2);
    const auto hazard=std::ranges::find_if(map.traps,[&](const auto& trap) {
        return trap.floor==level && std::abs(trap.position.x-eli.x)+std::abs(trap.position.y-eli.y)<3500 &&
            game.mapVisible(level,trap.position);
    });
    if(hazard!=map.traps.end()) {
        cy+=5;text(std::array{"Ahead: a pressure pad.","Ahead: a loose grate. Walk quietly.","Ahead: a hot steam vent."}[int(hazard->kind)],11,2);
    }
    if(!ui.notice.empty()) {cy+=6;text(ui.notice,12,2);}

    struct Action {std::string title;Command command;int argument;};
    std::vector<Action> actions;
    const auto act=[&](std::string title,MapMove kind,int argument=0) {
        actions.push_back({std::move(title),Command::PrisonMap,mapCode(kind,argument)});
    };
    if(roomId>=0) {
        const auto& r=map.rooms[roomId];
        if(map.board.enabled) act("Peek inside",MapMove::Peek,roomId);
        if(map.board.enabled && roomId==map.origin && !map.alarm) act("End outing here",MapMove::Leave);
        const bool boundary=r.kind==MapRoom::Gate || r.kind==MapRoom::ServiceExit;
        const bool eligible=(!boundary || map.operation==0) && !r.underConstruction && !(roomId==0 && map.alarm) &&
            !(map.scheduledClinic && r.kind==MapRoom::Clinic && !game.facilityOpen(PublicPlace::Infirmary));
        if(eligible && map.pendingRoom<0 && !map.surrenderAt) {
            const bool open=game.mapRoomUnlocked(roomId) || (boundary && map.objective);
            if(open) act(r.kind==MapRoom::Stair ? "Take stairs" : "Enter",MapMove::Enter,roomId);
            else {
                const auto tool=[&](int kit){return game.storedCount(StorageSite::Carry,game.storageKitId(kit)) ||
                    game.plan().members[eliSlot].kit[kit];};
                if(r.kind!=MapRoom::ServiceExit && tool(4)) act("Use key or seal",MapMove::Key,roomId);
                if(tool(5) || (r.kind!=MapRoom::Vault && tool(6))) act("Force entry",MapMove::Force,roomId);
            }
        }
    }
    if(map.board.enabled && map.board.stage==OperationStage::Active && map.board.cctvUntil<=game.tick()) {
        for(int i=0;i<2;++i) {
            const int device=storageId(StorageKind::Operation,int(OperationGear::CameraLoop)+i);
            if(game.operationHas(eliSlot,device) || std::ranges::any_of(crew,[&](int id){return map.deployed[id] && game.operationHas(id,device);}))
                act(i ? "Show patrols" : "Loop camera feed",MapMove::CameraControl,i);
        }
    }
    if(const int found=game.mapFindNearby();found>=0) act(std::string("Pick up ")+findNames[map.finds[found].item],MapMove::Collect,found);
    if(!people.empty()) {
        actions.push_back({std::string("Talk with ")+game.personName(people.front()),Command::PersonMenu,people.front()});
        if(std::ranges::any_of(people,[&](int id){return std::ranges::find(crew,id)!=crew.end();}))
            actions.push_back({"Talk to the crew",Command::FieldDo,fieldCode(FieldAction::Call)});
        if(const auto resident=std::ranges::find_if(people,[](int id){return !Game::isWarden(id);});
           resident!=people.end() && std::ranges::any_of(people,[](int id){return Game::isWarden(id);}))
            act("Tell an officer",MapMove::Report,*resident);
    }
    const auto dockY=chart.y+chart.h+9;
    illustratedCard({chart.x,dockY,chart.w,59},paint(0x293c3d),8);
    label(chart.x+12,dockY+17,roomId>=0 ? map.rooms[roomId].name : "Nearby",12,cream,1);
    if(actions.empty()) {
        const auto hint=map.surrenderAt ? "Waiting for the officer." : map.pendingRoom>=0 ? "Eli is going through the door." :
            roomId>=0 ? "Check the door status beside the chart." : "Keep moving to find a door, a person or a loose item.";
        label(chart.x+12,dockY+40,hint,12,paint(0xc0cebd));
    }
    else {
        const float width=std::min(142.f,(chart.w-16-5*(actions.size()-1))/actions.size());
        for(std::size_t i=0;i<actions.size();++i) {
            const auto& a=actions[i];
            button({chart.x+8+i*(width+5),dockY+25,width,26},a.title,a.command,a.argument,false,true);
        }
    }

    const float footer=room.y+room.h-69, half=(side-5)/2;
    button({rx,footer,half,25},"Inventory",Command::Inventory,int(StorageSite::Carry),false,true);
    button({rx+half+5,footer,half,25},"Whistle",Command::PrisonMap,mapCode(MapMove::Whistle),false,true);
    if(map.operation==0 && !crew.empty())
        button({rx,footer+32,half,25},"Crew diversion",Command::PrisonMap,mapCode(MapMove::Diversion,0),false,true);
    else label(rx+4,footer+48,"Route logged as you walk",10,paint(0xb4c9bd));
    button({rx+half+5,footer+32,half,25},"Surrender",Command::PrisonMap,mapCode(MapMove::Surrender),false,true);

}

void Interface::prisonMapHelp(Rect room) {
    controls_.clear();rect(room,paint(0x0a1719,.75f));bind(room,Command::None);
    const Rect b{room.x+(room.w-538)/2,room.y+37,538,348};
    illustratedCard(b,cream,13);
    const float x=b.x+22,w=b.w-44;
    label(x,b.y+41,"Walking the prison",27,ink,2);
    button({b.x+b.w-92,b.y+16,70,27},"Close",Command::ClosePanel,0,false,true);
    rule(x,b.y+57,w,paint(0xa8956d));
    float y=b.y+82;
    for(const auto& [heading,body]:std::array<std::pair<const char*,const char*>,4>{{
        {"Move and listen","Walk with WASD or the arrow keys. Hold Shift to run. Nearby footsteps warn you before someone sees you."},
        {"Rooms and floors","Stand beside a door and press E or choose Enter. Your walks fill the map on the locker board. Unexplored passages stay hidden."},
        {"Getting back","Corridor access here is unescorted. Your cell door normally follows the public timetable. A closed door may require a seal or a noisy breach."},
        {"Crew and patrols","Whistle with G to call nearby teammates. You can talk to a person when close. Watch for CCTV, alarm plates, loose grates and steam vents."}
    }}) {
        label(x,y,heading,14,ink,1);y+=19;
        for(const auto& line:wrap(body,12,w)) {label(x,y,line,12,ink);y+=15;}
        y+=13;
    }
}

void Interface::prisonSketchBoard(const Game& game,const Screen& ui,Rect b) {
    const auto& map=game.prisonMap();
    const float x=b.x+23,y=b.y+125,w=b.w-46;
    std::vector<int> floors;
    for(int i=0;i<int(map.floors.size());++i) {
        if(std::ranges::any_of(map.floors[i].chart,[](unsigned char n){return n!=0;})) floors.push_back(i);
    }
    if(floors.empty()) {
        illustratedCard({x,y,w,115},paint(0xe8d9b4));
        label(x+15,y+39,"Blank tracing paper",23,ink,2);
        label(x+15,y+70,"Explore a corridor and the route will appear here.",15,ink);
        return;
    }
    const int level=std::ranges::find(floors,ui.mapFloor)!=floors.end() ? ui.mapFloor : floors.front();
    const auto& floor=map.floors[level];
    auto tabWidth=(w-(floors.size()-1)*5)/float(floors.size());
    for(int n=0;n<int(floors.size());++n) button({x+n*(tabWidth+5),y,tabWidth,26},
        map.floors[floors[n]].name,Command::MapFloor,floors[n],floors[n]==level,true);
    const Rect outer{x,y+40,w,b.y+b.h-y-95};
    const Rect inset{outer.x+14,outer.y+12,outer.w-28,outer.h-24};
    illustratedCard(outer,paint(0xe1cfa5),7);
    round(inset,3,paint(0xf1e2bf));
    const int columns=(floor.width+mapChartScale-1)/mapChartScale,rows=(floor.height+mapChartScale-1)/mapChartScale;
    int left=columns,right=0,top=rows,bottom=0;
    for(int j=0;j<rows;++j) for(int i=0;i<columns;++i) if(floor.chart[j*columns+i]) {
        left=std::min(left,i);right=std::max(right,i);top=std::min(top,j);bottom=std::max(bottom,j);
    }
    const float k=std::min({(inset.w-36)/(right-left+1),(inset.h-35)/(bottom-top+1),15.f});
    const float ox=inset.x+(inset.w-(right+left+1)*k)*.5f;
    const float oy=inset.y+(inset.h-(bottom+top+1)*k)*.5f;
    for(float yy=inset.y+15;yy<inset.y+inset.h-4;yy+=19) rule(inset.x+4,yy,inset.w-8,paint(0xc9ad7d,.40f));
    for(int j=top;j<=bottom;++j) for(int i=left;i<=right;) {
        const int start=i;
        const auto tile=floor.chart[j*columns+i];
        while(i<=right && floor.chart[j*columns+i]==tile) ++i;
        if(tile==0) continue;
        const auto colour=tile==1 ? paint(0x527679) : tile==2 ? paint(0x8eaa73) : paint(roomColour[tile-3],.80f);
        rect({ox+start*k,oy+j*k,(i-start)*k,k+.06f},colour);
    }
    const MapSketchDoor* closest=nullptr;
    float closestDistance=110.f;
    for(const auto& entry:floor.chartDoors) {
        const float px=ox+entry.position.x/float(mapChartScale)*k,py=oy+entry.position.y/float(mapChartScale)*k;
        if(!inset.contains(px-3,py-3) || !inset.contains(px+3,py+3)) continue;
        const auto& room=map.rooms[entry.room];
        point(px,py,room.kind==MapRoom::Stair ? 4.4f : 3.2f,paint(0x24383b));
        if(room.kind==MapRoom::Stair || entry.room==0) point(px,py,2.f,paint(0xeac67b));
        const float dx=mouseX_-px,dy=mouseY_-py,dist=dx*dx+dy*dy;
        if(dist<closestDistance) {closest=&entry;closestDistance=dist;}
    }
    if(closest) {
        const auto& name=map.rooms[closest->room].name;
        const float wide=measure(name,12,1)+18;
        round({inset.x+7,inset.y+7,wide,23},5,paint(0xf3ecdb));
        label(inset.x+16,inset.y+23,name,12,ink,1);
    }
    const bool aged=map.revision>floor.chartRevision;
    label(x,b.y+b.h-31,aged ? "Works reported. Earlier sketches may be out of date." :
        "Survey notes from the routes Eli and his contacts have seen.",12,aged ? paint(0x8d483b) : ink,1);
    label(x,b.y+b.h-14,"Hover over a doorway mark to read its name.",11,ink);
}

void Interface::profileBoard(const Game& game,const Screen& ui,Rect b) {
    const auto& notes=game.prisonMap().notes;
    const auto selected=ui.profileActor;
    const float x=b.x+23,y=b.y+128,w=b.w-46;
    std::vector<int> seen;
    for(int i=0;i<actorCount;++i) if(notes[i].generation>=0) seen.push_back(i);
    if(seen.empty()) {label(x,y+23,"People Eli speaks with appear here.",15,ink);return;}
    const int size=7, last=(int(seen.size())-1)/size, page=std::clamp(ui.profilePage,0,last);
    const float col=std::min(185.f,w*.32f);
    for(int i=0;i<size && i+page*size<int(seen.size());++i) {
        const auto id=seen[i+page*size];
        button({x,y+i*35.f,col,29},notes[id].name,Command::ProfileActor,id,id==selected,true);
    }
    if(page>0) button({x,y+251,col/2-3,25},"Earlier",Command::ProfilePage,page-1,false,true);
    if(page<last) button({x+col/2+3,y+251,col/2-3,25},"More",Command::ProfilePage,page+1,false,true);
    const int id=selected>=0 && selected<actorCount && notes[selected].generation>=0 ? selected : seen[page*size];
    const auto& person=notes[id];
    const float dx=x+col+13, span=w-col-13;
    illustratedCard({dx,y,span,244},paint(0xe7d4ad),7);
    label(dx+13,y+33,person.name,21,ink,2);
    const auto first=vertices_->size();
    portrait(dx+span*.33f,y+217,1.23f,id,false,ui.reduced,&game);
    for(auto i=first;i<vertices_->size();++i) (*vertices_)[i].y=std::min((*vertices_)[i].y,(y+236)*scale_);
    float at=y+73;
    const float wordsX=dx+span*.55f;
    for(const auto& note:wrap(person.observation,13,span*.42f)) {label(wordsX,at,note,13,ink);at+=18;}
    label(wordsX,at+10,"Day "+std::to_string(person.day+1),11,ink,1);
    label(dx+12,y+267,"Eli's impressions can be incomplete or out of date.",11,ink);
}
}
