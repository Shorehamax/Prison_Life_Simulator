#include "ui.hpp"
#include <cmath>
#include <bit>
#include <numeric>

namespace wd {
namespace {
Ink paint(unsigned hex,float opacity=1) {
    return {float(hex>>16)/255.f,float((hex>>8)&255)/255.f,float(hex&255)/255.f,opacity};
}
const auto shell=paint(0x1a2529), ivory=paint(0xf4e8ce), parchment=paint(0xe3bd83);
const auto darkInk=paint(0x252c30), soft=paint(0xaab9af), clay=paint(0xe38d74);
}

void Interface::galleryPanel(const Game& game,const Screen& ui,Rect area) {
    const auto& map=game.plan();
    const auto& encounter=game.encounters();
    const auto& field=game.field();
    const auto& motion=field.clock.motion;
    const int leftOpen=game.galleryMinutesLeft();
    const bool admitted=game.lawfulSurvey(),closing=leftOpen>0 && leftOpen<=12;
    const auto sign=leftOpen>0 ? (closing ? paint(0xecc478) : paint(0x8fd0af)) : paint(0xee9a80);
    rect(area,shell);
    const float panelWidth=std::clamp(area.w*.29f,282.f,336.f);
    const Rect board{area.x+20,area.y+66,area.w-panelWidth-58,area.h-84};
    const Rect rail{board.x+board.w+18,board.y,panelWidth,area.h-84};
    const float padding=11;
    const Rect viewport{board.x+padding,board.y+padding,board.w-2*padding,board.h-2*padding};
    const auto name=field.survey ? std::array{"Grounds gallery","Shop gallery","Vault gallery"}[map.kind] : planTargets[map.kind];
    label(board.x,area.y+35,name,27,ivory,2);
    label(board.x,area.y+55,field.survey ? "SURVEY" : "OPERATION",10,soft,1);
    if(field.noticed) {
        const float pulse=ui.reduced ? .5f : .5f+.5f*std::sin(uiSeconds_*4);
        point(board.x+96,area.y+50,4+2*pulse,paint(0xdd735a,.5f+pulse*.5f));
        label(board.x+106,area.y+54,"ALARM ACTIVE",11,clay,1);
    }
    button({area.x+area.w-168,area.y+20,148,28},"Help",Command::GalleryHelp,0);
    illustratedCard(board,paint(0x3d4846),10);
    rect(viewport,paint(0x182126));

    const int mw=map.width,mh=map.height;
    const float alpha=ui.reduced ? 1.f : ui.galleryAlpha;
    const auto position=[&](const GalleryBody& body) {
        return std::array{mix(body.previousX,body.x,alpha)/galleryUnit,mix(body.previousY,body.y,alpha)/galleryUnit};
    };
    const auto player=position(motion.eli);
    const float square=ui.mapWide ? std::min(viewport.w/mw,viewport.h/mh) :
        std::min(viewport.w/16.f,viewport.h/13.f);
    const float visibleWidth=std::min(float(mw),viewport.w/square),visibleHeight=std::min(float(mh),viewport.h/square);
    const float left=std::clamp(player[0]-visibleWidth/2,0.f,mw-visibleWidth);
    const float top=std::clamp(player[1]-visibleHeight/2,0.f,mh-visibleHeight);
    const float startX=viewport.x+(viewport.w-visibleWidth*square)/2;
    const float startY=viewport.y+(viewport.h-visibleHeight*square)/2;
    const auto xy=[&](float x,float y) {return std::array{startX+(x-left)*square,startY+(y-top)*square};};
    const auto clipped=[&](Rect b) {
        float right=std::min(b.x+b.w,viewport.x+viewport.w),bottom=std::min(b.y+b.h,viewport.y+viewport.h);
        b.x=std::max(b.x,viewport.x);b.y=std::max(b.y,viewport.y);
        b.w=std::max(0.f,right-b.x);b.h=std::max(0.f,bottom-b.y);
        return b;
    };
    const auto inside=[&](float x,float y,float radius) {
        return x-radius>=viewport.x && x+radius<=viewport.x+viewport.w && y-radius>=viewport.y && y+radius<=viewport.y+viewport.h;
    };
    for(int y=int(top);y<std::min(mh,int(std::ceil(top+visibleHeight)));++y)
        for(int x=int(left);x<std::min(mw,int(std::ceil(left+visibleWidth)));++x) {
            const int cell=y*mw+x;
            if(!map.seen[cell]) continue;
            const bool visible=map.visible[cell];
            const auto [topX,topY]=xy(x,y);
            const Rect tile=clipped({topX,topY,square,square});
            const char mark=visible ? game.mazeTile(cell) : field.maps[map.kind].floor[cell];
            if(mark=='#') {
                rect(tile,visible ? paint(0x66746d) : paint(0x424b46));
                if(square>=12) {
                    const bool knownFloor=y+1<mh && map.seen[cell+mw] && game.mazeTile(cell+mw)!='#';
                    if(knownFloor) {
                        rect(clipped({topX,topY+square*.77f,square,square*.23f}),visible ? paint(0x232f2d) : paint(0x27302d));
                        rect(clipped({topX,topY+square*.74f,square,2}),visible ? paint(0x9aa291) : paint(0x5e6a60));
                    }
                    if((x+y*13)%7==0) rect(clipped({topX+square*.24f,topY+square*.28f,square*.51f,1}),paint(0xb5beb0,.26f));
                }
                continue;
            }
            rect(tile,visible ? paint(0x40524e) : paint(0x2c3a38));
            if(square>=12 && y%3==0) rect(clipped({topX,topY+square-1,square,1}),paint(0x8e9f8a,.19f));
            if(square>=18 && (x+y*7)%11==0)
                rect(clipped({topX+square*.21f,topY+square*.57f,square*.17f,1}),paint(0x9ca996,.30f));
            const float cx=topX+square/2,cy=topY+square/2;
            const float d=std::max(1.1f,square*.22f);
            if(!inside(cx,cy,d+1)) continue;
            if(cell==mw+1 || mark=='X') {
                auto colour=cell==mw+1 || encounter.seals==7 ? paint(0xa8d2a7) : paint(0x8d9990);
                round({cx-d,cy-d*1.25f,2*d,d*2.5f},d*.46f,colour);
                rect({cx-d*.49f,cy-d*.56f,d*.98f,d*1.78f},shell);
            } else if(mark>='a' && mark<='a'+cashFind && !field.maps[map.kind].spent[cell]) {
                polygon({{cx,cy-d},{cx+d,cy},{cx,cy+d},{cx-d,cy}},parchment);
                point(cx,cy,d*.28f,ivory);
            } else if(mark>='1' && mark<='3' && !(encounter.seals&(1<<(mark-'1')))) {
                point(cx,cy,d+1,darkInk);point(cx,cy,d,parchment);point(cx,cy,d*.41f,darkInk);
            } else if(mark=='C' || mark=='~' || mark=='!' || mark=='%' || mark=='$' || mark=='@') {
                const auto signal=leftOpen ? paint(0x84948c) : clay;
                if(mark=='C') {
                    round({cx-d,cy-d*.57f,d*1.25f,d*1.15f},2,signal);
                    polygon({{cx+d*.15f,cy},{cx+d,cy-d*.70f},{cx+d,cy+d*.70f}},signal);
                } else {
                    polygon({{cx,cy-d},{cx+d,cy+d*.80f},{cx-d,cy+d*.80f}},signal);
                    if(d>=3) {rect({cx-.7f,cy-d*.34f,1.4f,d*.65f},darkInk);point(cx,cy+d*.54f,1,darkInk);}
                }
            } else if(square>14 && (mark=='B' || mark=='P' || mark=='L')) {
                round({cx-d,cy-d*.65f,d*2,d*1.3f},3,paint(0x87afa3));
                point(cx,cy,d*.36f,shell);
            }
            if(field.maps[map.kind].pins[cell]) point(cx+d,cy-d,std::max(1.f,d*.45f),clay);
        }

    std::array<int,guardCount+1> positions{};
    for(int i=0;i<guardCount;++i) positions[i+1]=encounter.guards[i].cell;
    if(boardTurn_!=encounter.turn || boardRoute_!=game.escapeRoute() || newPawns_!=positions) {
        oldPawns_=boardRoute_==game.escapeRoute() && encounter.turn-boardTurn_<=1 ? newPawns_ : positions;
        newPawns_=positions;boardTurn_=encounter.turn;boardRoute_=game.escapeRoute();boardTime_=uiSeconds_;
    }
    const float blend=ui.reduced ? 1.f : smooth((uiSeconds_-boardTime_)/.22f);
    const auto drawPawn=[&](float x,float y,Ink coat,bool running,bool guard) {
        const auto [cx,cy]=xy(x,y);
        const float d=std::max(ui.mapWide ? 2.f : 4.f,square*.24f);
        if(!inside(cx,cy,d*1.5f)) return;
        if(running && square>14) {
            const float beat=ui.reduced ? 1.f : .5f+.5f*std::sin(uiSeconds_*22);
            point(cx,cy,d*(1.23f+.18f*beat),paint(0xeaba79,.25f));
        }
        point(cx,cy+1,d+1,darkInk);point(cx,cy,d,coat);
        if(guard && square>12) round({cx-d,cy-d*.83f,2*d,d*.51f},2,shell);
        if(!guard && square>14) point(cx,cy-d*.17f,d*.33f,ivory);
    };
    for(int i=0;i<guardCount;++i) {
        const auto& guard=encounter.guards[i];
        if(guard.actor<0 || guard.waiting || !map.visible[guard.cell]) continue;
        const int from=oldPawns_[i+1],to=guard.cell;
        drawPawn(mix(from%mw,to%mw,blend)+.5f,mix(from/mw,to/mw,blend)+.5f,guard.alert ? clay : paint(0x9cbbcf),false,true);
    }
    for(int id=0;id<inmateCount;++id) {
        const auto& m=map.members[id];
        if(m.cell<0 || m.state || !map.visible[m.cell]) continue;
        const auto [x,y]=position(motion.crew[id]);
        drawPawn(x,y,paint(0x8fc7ae),motion.crew[id].running,false);
    }
    drawPawn(player[0],player[1],parchment,motion.eli.running,false);

    const float x=rail.x,pw=rail.w;
    illustratedCard({x,rail.y,pw,54},sign,8);
    const float cx=x+25,cy=rail.y+27;
    round({cx-13,cy-13,26,26},6,darkInk);
    if(leftOpen && !closing) {
        polygon({{cx-8,cy},{cx-6,cy-2},{cx-1,cy+3},{cx+6,cy-6},{cx+8,cy-4},{cx-1,cy+7}},sign);
    } else {
        polygon({{cx,cy-9},{cx+9,cy+8},{cx-9,cy+8}},sign);
        rect({cx-1,cy-4,2,7},darkInk);point(cx,cy+5,1,darkInk);
    }
    const std::string_view signTitle=closing ? "Closing soon" : leftOpen ? "Open to visitors" : field.survey ? "Area closed" : "Restricted operation";
    label(x+46,rail.y+23,signTitle,17,darkInk,1);
    const std::string details=leftOpen ? (admitted ? "Closes in "+std::to_string(leftOpen)+" min" :
        field.survey ? "Eli's pass has been revoked" : "This operation is restricted") :
        field.survey ? "Staying here is illegal" : "Entry prohibited";
    label(x+46,rail.y+43,details,12,darkInk);
    galleryTelevision(game,ui,{x,rail.y+65,pw,124});

    std::vector<int> actors;
    if(map.leader>=0 && map.members[map.leader].cell>=0) actors.push_back(map.leader);
    for(int id=0;id<inmateCount;++id)
        if(id!=map.leader && map.members[id].cell>=0) actors.push_back(id);
    const bool hasCrew=!actors.empty();
    if(hasCrew) {
        constexpr int capacity=3;
        const Rect roster{x,rail.y+196,pw,95};
        galleryCrewBounds_=roster;
        galleryCrewMaxOffset_=std::max(0,int(actors.size())-capacity);
        const int first=std::clamp(ui.galleryCrewOffset,0,galleryCrewMaxOffset_);
        const int count=std::min(capacity,int(actors.size())-first);
        illustratedCard(roster,paint(0x30423e),8);
        label(x+9,roster.y+17,"Crew",12,ivory,1);
        if(galleryCrewMaxOffset_>0) {
            const auto range=std::to_string(first+1)+"-"+std::to_string(first+count)+" of "+std::to_string(actors.size());
            label(x+pw-120,roster.y+17,range,11,soft);
            if(first>0) button({x+pw-52,roster.y+4,20,17},"<",Command::GalleryCrewOffset,first-1);
            if(first<galleryCrewMaxOffset_) button({x+pw-28,roster.y+4,20,17},">",Command::GalleryCrewOffset,first+1);
        }
        const float cardWidth=std::min(126.f,(pw-18-6*(count-1))/count);
        for(int slot=0;slot<count;++slot) {
            const int actor=actors[first+slot];
            const Rect card{x+9+slot*(cardWidth+6),roster.y+25,cardWidth,62};
            galleryTelevision(game,ui,card,actor);
            const bool hover=bind(card,Command::GalleryInventory,actor);
            if(hover) border(card,parchment);
            const float tag=card.x+card.w-9;
            point(tag,card.y+9,5.3f,parchment);
            round({tag-2,card.y+7,4,4},.7f,darkInk);
        }
    }

    float at=rail.y+(hasCrew ? 300 : 209);
    const std::string breath=motion.eli.winded ? "Catching breath" : motion.eli.running ? "Running" :
        motion.eli.breath*3<game.galleryBreathLimit() ? "Breathing hard" : "Steady";
    label(x+1,at+15,"STAMINA",11,soft,1);
    label(x+92,at+15,breath,13,ivory,1);
    round({x,at+25,pw,7},3,paint(0x52645c));
    const float supply=pw*motion.eli.breath/game.galleryBreathLimit();
    if(supply>1) round({x,at+25,supply,7},3,motion.eli.winded ? clay : parchment);
    at+=49;
    const auto description=wrap(game.galleryDescription(),14,pw);
    for(std::size_t line=0;line<std::min(description.size(),std::size_t(3));++line) {
        label(x+1,at,description[line],14,ivory);
        at+=hasCrew ? 16 : 18;
    }
    at=rail.y+(hasCrew ? 398 : 314);
    const int satchel=std::accumulate(field.haul.begin(),field.haul.end(),0);
    label(x+1,at,field.survey ? "Satchel  "+std::to_string(satchel) : "Seals  "+std::to_string(std::popcount(unsigned(encounter.seals)))+" / 3",13,parchment,1);
    if(encounter.shields) label(x+pw*.56f,at,"Protection  "+std::to_string(encounter.shields),13,soft);
    at+=13;
    const float third=(pw-12)/3;
    button({x,at,third,29},"Pack",Command::GalleryInventory,eliSlot,false,true);
    button({x+third+6,at,third,29},"Mark chart",Command::FieldDo,fieldCode(FieldAction::Mark),false,true);
    button({x+2*(third+6),at,third,29},ui.mapWide ? "Local view" : "Full chart",Command::FieldZoom,0,false,true);
    at+=35;
    const char tile=game.mazeTile(encounter.cell);
    struct GalleryAction {std::string_view name;Command command;int argument;bool light=false;};
    std::vector<GalleryAction> actions;
    if(tile>='a' && tile<='a'+cashFind)
        actions.push_back({"Take marked stock",Command::FieldDo,fieldCode(FieldAction::Gather)});
    const bool patrolClose=std::ranges::any_of(encounter.guards,[&](const auto& guard){
        return guard.actor>=0 && !guard.waiting &&
            std::abs(guard.cell%mw-encounter.cell%mw)+std::abs(guard.cell/mw-encounter.cell/mw)<=1;
    });
    if(field.survey && patrolClose)
        actions.push_back({"Confront patrol",Command::FieldDo,fieldCode(FieldAction::Challenge)});
    if(field.survey && encounter.cell==mw+1)
        actions.push_back({"Return through the arch",Command::FieldDo,fieldCode(FieldAction::ComeHome),true});
    if(!field.survey && encounter.seals==7 && encounter.cell==map.exit)
        actions.push_back({"Leave with those at the exit",Command::PlanOrder,planCode(PlanAction::Extract),true});
    actions.push_back({admitted ? "Sign out" : "Surrender",Command::Encounter,encounterCode(EncounterAction::Withdraw)});
    const bool columns=hasCrew && actions.size()>1;
    const float width=columns ? (pw-6)*.5f : pw;
    for(int i=0;i<int(actions.size());++i) {
        const auto& action=actions[i];
        const float bx=x+(columns ? i%2*(width+6) : 0.f);
        const float by=at+34*(columns ? i/2 : i);
        const auto name=columns && action.light ?
            (action.command==Command::PlanOrder ? "Leave with crew" : "Return to wing") : action.name;
        button({bx,by,width,28},name,action.command,action.argument,false,action.light);
    }
    at+=34*(columns ? (int(actions.size())+1)/2 : int(actions.size()));
    if(at+35<rail.y+rail.h && !encounter.line.empty()) {
        float last=at+10;
        for(const auto& line:wrap(encounter.line,12,pw,2)) {label(x+1,last,line,12,soft);last+=16;}
    }
}

std::optional<int> Interface::scrollGalleryCrew(float x,float y,int offset,int delta) const {
    if(!galleryCrewMaxOffset_ || !galleryCrewBounds_.contains(x/scale_,y/scale_)) return std::nullopt;
    return std::clamp(offset+delta,0,galleryCrewMaxOffset_);
}

void Interface::galleryInventory(const Game& game,const Screen& ui,Rect room) {
    const int who=ui.packActor;
    const bool active=game.plan().live,own=who==eliSlot;
    const auto& motion=game.field().clock.motion;
    const auto& pack=game.galleryPack(who);
    const auto& issued=game.plan().members[who].kit;
    controls_.clear();
    rect(room,paint(0x111b21,.75f));
    bind(room,Command::None);
    const Rect b{room.x+(room.w-580)*.5f,room.y+36,580,467};
    illustratedCard(b,ivory,13);
    const float x=b.x+23,w=b.w-46;
    const auto kg=[](int grams){
        return std::to_string(grams/1000)+"."+std::to_string((grams%1000)/100)+" kg";
    };
    const auto title=wrap((own ? std::string("Eli") : game.personName(who))+"'s expedition inventory",24,w-87,2);
    if(!title.empty()) label(x,b.y+44,title.front(),24,darkInk,2);
    button({b.x+b.w-91,b.y+19,68,29},"Close",Command::ClosePanel,0,false,true);
    rule(x,b.y+59,w,paint(0xa59d86));
    if(own && active && game.storageEnabled())
        button({x+w-148,b.y+67,148,23},"Carried inventory",Command::Inventory,int(StorageSite::Carry),false,true);
    const int mass=game.packWeight(who),limit=game.packCapacity(who);
    label(x,b.y+84,kg(mass)+" carried / "+kg(limit)+" limit",15,darkInk,1);
    round({x,b.y+94,w,8},4,paint(0xb6b6a0));
    if(mass>0) round({x,b.y+94,w*std::clamp(float(mass)/limit,0.f,1.f),8},4,
        mass*100>=limit*85 ? paint(0xa85942) : paint(0x57756e));
    const float tab=(w-12)/3;
    constexpr std::array tabs{"Provisions","Tools","Finds"};
    for(int i=0;i<int(tabs.size());++i) button({x+i*(tab+6),b.y+113,tab,29},tabs[i],Command::PackTab,i,ui.packTab==i,true);
    struct Row {std::string label;int amount,weight,available;FieldAction action;int item,id;};
    std::vector<Row> rows;
    if(ui.packTab==0) for(int i=0;i<int(expeditionFood.size());++i) {
        const int stock=own && !active ? game.personalStock(expeditionFood[i]) : 0;
        const int food=std::array{26,27,31}[i];
        int carried=active && own && game.storageEnabled() ? game.storedCount(StorageSite::Carry,storageId(StorageKind::Food,food)) : 0;
        if(active && own && game.storageEnabled() && i==0)
            carried+=game.storedCount(StorageSite::Carry,storageId(StorageKind::Property,10));
        if(active || own) rows.push_back({goodsNames[int(expeditionFood[i])],
            active ? pack.rations[i]+carried : std::min(stock,motion.plannedFood[i]),rationWeight[i],stock,
            active ? FieldAction::EatRation : FieldAction::Provision,i,storageId(StorageKind::Food,food)});
    }
    if(ui.packTab==1) {
        if(own) for(int i=0;i<int(arenaGear.size());++i) {
            const int stock=game.encounters().gear[i];
            const int carried=active && game.storageEnabled() ? game.storedCount(StorageSite::Carry,storageId(StorageKind::Gear,i)) : 0;
            const int count=active ? pack.tools[i]+carried : std::min(stock,motion.plannedTools[i]);
            if(count || (!active && stock)) rows.push_back({arenaGear[i].name,count,gearWeight[i+6],stock,FieldAction::PackTool,i,storageId(StorageKind::Gear,i)});
        }
        for(int i=0;i<kitCount;++i) if(issued[i])
            rows.push_back({std::string(kitNames[i])+" / Issued",issued[i],gearWeight[i],0,FieldAction::Count,i,Game::storageKitId(i)});
    }
    if(ui.packTab==2 && active) for(int i=0;i<int(findNames.size());++i) if(pack.finds[i])
        rows.push_back({findNames[i],pack.finds[i],findWeight[i],0,FieldAction::DiscardFind,i,
            i<4 ? Game::storageKitId(i) : i==cashFind ? -1 : storageId(StorageKind::Find,i-4)});
    if(rows.empty()) label(x,b.y+175,ui.packTab==0 ? "They pack from their own supplies when the outing starts." :
        ui.packTab==1 ? "No tools are packed. The plan board can issue crew equipment." :
        "No finds in this pack.",14,darkInk);
    constexpr int pageSize=5;
    const int last=rows.empty() ? 0 : (int(rows.size())-1)/pageSize,page=std::clamp(ui.packPage,0,last);
    const Row* hovered=nullptr;
    for(int i=0;i<pageSize && i+page*pageSize<int(rows.size());++i) {
        const auto& row=rows[i+page*pageSize];
        const float y=b.y+153+i*45.f;
        const Rect cell{x,y,w,40};
        const bool hot=cell.contains(mouseX_,mouseY_);
        if(hot) hovered=&row;
        illustratedCard(cell,paint(hot ? 0xffedc9 : 0xe6d4ad),6);
        storageIcon({x+7,y+6,28,28},row.id);
        const auto name=wrap(row.label,14,w-(own && !active ? 236 : 150),1);
        if(!name.empty()) label(x+42,y+17,name.front(),14,darkInk,1);
        const auto quantity=std::to_string(row.amount)+" packed  /  "+std::to_string(row.weight)+" g each";
        label(x+42,y+33,quantity,11,darkInk);
        if(!own) continue;
        if(active && row.amount && (row.action==FieldAction::EatRation || row.action==FieldAction::DiscardFind))
            button({x+w-99,y+7,90,26},row.action==FieldAction::EatRation ? "Eat" : "Discard one",Command::FieldDo,fieldCode(row.action,who,row.item),false,true);
        if(!active && row.action!=FieldAction::Count) {
            label(x+w-207,y+24,std::to_string(row.available)+" on hand",12,darkInk);
            if(row.amount>0 || (row.action==FieldAction::Provision && motion.plannedFood[row.item]>0) ||
                (row.action==FieldAction::PackTool && motion.plannedTools[row.item]>0))
                button({x+w-105,y+7,46,26},"Remove",Command::FieldDo,fieldCode(row.action,who,row.item*2),false,true);
            if(row.amount<row.available && mass+row.weight<=limit)
                button({x+w-54,y+7,45,26},"Pack",Command::FieldDo,fieldCode(row.action,who,row.item*2+1),false,true);
        }
    }
    if(page>0) button({x,b.y+392,76,27},"Previous",Command::PackPage,page-1,false,true);
    if(page<last) button({x+w-76,b.y+392,76,27},"Next",Command::PackPage,page+1,false,true);
    if(hovered) {
        const auto hint=hovered->id<0 ? std::string_view("Credits collected on the outing. They add no weight to the pack.") : game.storageHint(hovered->id);
        const auto lines=wrap(hint,12,w);
        for(int i=0;i<std::min(2,int(lines.size()));++i) label(x,b.y+438+i*15,lines[i],12,darkInk);
    } else label(x,b.y+444,"Hover over an item to see its description.",12,darkInk);
}

void Interface::galleryHelp(const Game& game,Rect room) {
    controls_.clear();
    rect(room,paint(0x111b21,.75f));
    const Rect b{room.x+(room.w-562)*.5f,room.y+31,562,game.field().survey ? 425.f : 494.f};
    illustratedCard(b,ivory,13);
    const float x=b.x+25,w=b.w-50;
    label(x,b.y+45,"Gallery guide",29,darkInk,2);
    button({b.x+b.w-100,b.y+19,75,30},"Close",Command::ClosePanel,0,false,true);
    rule(x,b.y+62,w,paint(0xa59d86));
    float y=b.y+91;
    const auto row=[&](std::string_view title,std::string_view words) {
        label(x,y,title,15,darkInk,1);y+=21;
        for(const auto& part:wrap(words,14,w,3)) {label(x,y,part,14,darkInk);y+=19;}
        y+=13;
    };
    row("Walk and run","Hold WASD or the arrow keys to move. Hold Shift while moving to run. Release Shift and slow down to recover stamina. Gym sets build endurance and recovery.");
    row("Read the posted hours","Green admits visitors. Amber means closing soon. Red means restricted or closed. Visitor hours disable gallery hazards. Taking stock or confronting a patrol can bring a disciplinary ruling.");
    row("Keep the chart","Mark chart saves the ground you have seen. Full chart shows the whole district through the fog. Return through the arch to bring survey finds home.");
    row("Watch the load","Open Pack to eat a ration or discard a find. Select a crew portrait to see that person's load. Heavy packs slow a run. Gym practice raises the carrying limit.");
    if(!game.field().survey) row("Leave together","Collect the brass seals and reach the marked exit. Crew members follow their assignments and run when you signal with Shift.");
}
}
