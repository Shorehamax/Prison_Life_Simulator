#include "ui.hpp"

#include <algorithm>
#include <cmath>

namespace wd {
namespace {
using Move=OperationMove;
using OpStage=OperationStage;
Ink shade(unsigned rgb,float a=1) {
    return {float((rgb>>16)&255)/255,float((rgb>>8)&255)/255,float(rgb&255)/255,a};
}
const auto ink=shade(0x283833), jade=shade(0x436d63), muted=shade(0x626d59), paper=shade(0xf5e7c8);
}

void Interface::operationBoard(const Game& g,const Screen& ui,Rect b) {
    const auto& map=g.prisonMap();
    const auto& op=map.board;
    const bool supplies=ui.panel==Panel::TeamLocker;
    const bool lead=g.plan().leader<0;
    const int tab=supplies ? 2 : ui.planTab;
    const float x=b.x+23,w=b.w-46,top=b.y+76,gap=8,half=(w-gap)/2;
    const auto blocked=g.operationBoardAccessReason();
    // A locked board is explanatory only: no actionable hitboxes or keyboard focus.
    if(!blocked.empty()) {
        const Ink disabledText=shade(0x74796e),disabledFill=shade(0xd2d2c5);
        const auto disabled=[&](Rect area,std::string_view text) {
            round(area,6,shade(0xb5b7aa));
            round({area.x+1,area.y+1,area.w-2,area.h-2},5,disabledFill);
            const float size=std::min(13.f,13.f*(area.w-10)/std::max(1.f,measure(text,13,1)));
            label(area.x+(area.w-measure(text,size,1))*.5f,area.y+area.h*.5f+size*.34f,text,size,disabledText,1);
        };
        if(!supplies) {
            constexpr std::array tabs{"Plan","Crew","Supplies","Explored map","People notes"};
            const float cell=(w-20)/tabs.size();
            for(int i=0;i<int(tabs.size());++i)
                disabled({x+i*(cell+5),top,cell,29},tabs[i]);
        }
        const float row=top+(supplies ? 0 : 46);
        const Rect banner{x,row,w,112};
        illustratedCard(banner,shade(0xe7dac0),9);
        // Restrained lock icon, matching the existing paper and ink styling.
        const float ix=x+16,iy=row+15;
        round({ix+2,iy,22,22},9,shade(0x626854));
        round({ix+6,iy+5,14,16},6,shade(0xe7dac0));
        round({ix,iy+13,26,22},4,shade(0x626854));
        point(ix+13,iy+23,2.5f,shade(0xf4ecd5));rect({ix+12,iy+24,2,5},shade(0xf4ecd5));
        label(x+54,row+28,"Planning unavailable",21,ink,2);
        const auto reason=wrap(blocked,13,w-69);
        float textY=row+48;
        for(int n=0;n<std::min<int>(3,reason.size());++n) {label(x+54,textY,reason[n],13,ink);textY+=16;}
        if(g.confined()) label(x+54,row+98,"Close this panel to let the clock continue.",12,muted,1);
        if(!supplies && op.stage==OpStage::Empty) {
            const float cardY=row+127;
            for(int i=0;i<2;++i) {
                const float left=x+i*(half+gap);
                illustratedCard({left,cardY,half,100},shade(0xe0dfd0),8);
                label(left+14,cardY+30,i ? "Looting" : "Jailbreak",20,disabledText,2);
                label(left+14,cardY+48,"Unavailable",12,disabledText);
                disabled({left+14,cardY+61,half-28,29},i ? "Plan looting" : "Plan a jailbreak");
            }
        }
        return;
    }
    const auto ctl=[&](Rect r,std::string_view name,Move cmd,int arg=0,bool strong=false) {
        if(lead) button(r,name,Command::OperationDo,operationCode(cmd,arg),false,true,strong);
    };
    const auto paragraph=[&](float px,float py,float width,std::string_view words,int count=3,Ink color=ink) {
        for(const auto& line:wrap(words,13,width,count)) {label(px,py,line,13,color);py+=17;}
    };
    auto name=[&](int id){return id==eliSlot ? std::string("Eli") : id==teamSlot ? std::string("Team locker") : g.personName(id);};
    if(!supplies) {
        constexpr std::array tabs{"Plan","Crew","Supplies","Explored map","People notes"};
        const float cell=(w-20)/tabs.size();
        for(int i=0;i<int(tabs.size());++i)
            button({x+i*(cell+5),top,cell,29},tabs[i],Command::PlanTab,i,tab==i,true);
    }
    if(tab==3) {prisonSketchBoard(g,ui,b);return;}
    if(tab==4) {profileBoard(g,ui,b);return;}
    const float y=top+(supplies ? 0 : 46);
    const auto crew=g.teamRoster();
    const auto choose=[&](std::vector<int> actors,float row,std::string_view title) {
        const auto match=std::ranges::find(actors,ui.operationMember);
        const int index=match==actors.end() ? 0 : int(match-actors.begin());
        illustratedCard({x,row,w,39},shade(0xd3dfc8),6);
        label(x+13,row+25,std::string(title)+name(actors[index]),16,ink,1);
        if(actors.size()>1) {
            button({x+w-79,row+6,33,27},"<",Command::OperationMember,actors[(index+actors.size()-1)%actors.size()],false,true);
            button({x+w-39,row+6,33,27},">",Command::OperationMember,actors[(index+1)%actors.size()],false,true);
        }
        return actors[index];
    };
    if(tab==2) {
        std::vector<int> teammates=crew;std::erase(teammates,eliSlot);
        const int to=teammates.empty() ? eliSlot : choose(teammates,y,"Send to ");
        const float topList=y+(teammates.empty() ? 5 : 71);
        label(x,topList-9,"TEAM LOCKER",12,jade,1);
        auto items=g.storedItems(StorageSite::Team);
        const int selected=items.empty() ? -1 : std::clamp(ui.operationSupply,0,int(items.size())-1);
        const int first=selected<0 ? 0 : selected/6*6;
        if(items.empty()) label(x,topList+28,"The team locker is empty.",15,muted);
        for(int i=first;i<std::min(int(items.size()),first+6);++i) {
            const float row=topList+(i-first)*30.f;
            button({x,row,w,26},g.storageName(items[i])+"  × "+std::to_string(g.storedCount(StorageSite::Team,items[i])),
                Command::OperationSupply,i,i==selected,true);
        }
        if(first>0) button({x,topList+182,68,24},"Earlier",Command::OperationSupply,first-1,false,true);
        if(first+6<int(items.size())) button({x+w-67,topList+182,67,24},"More",Command::OperationSupply,first+6,false,true);
        float actions=topList+218;
        if(g.canAccessStorage(StorageSite::Team))
            button({x,actions,half,29},"Move items between lockers",Command::Inventory,int(StorageSite::Team),false,true);
        if(to!=eliSlot && selected>=0) ctl({x+half+gap,actions,half,29},"Send to "+name(to),Move::Ship,items[selected]*32+to,true);
        actions+=36;
        if(to!=eliSlot && selected>=0 && op.loot && op.stage==OpStage::Ready)
            ctl({x,actions,half,27},op.members[to].bonus==items[selected] ? "Clear item bonus" : "Promise as extra reward",
                Move::Reward,items[selected]*32+to);
        if(to!=eliSlot && g.field().fund>=5) ctl({x+half+gap,actions,half,27},"Give "+name(to)+" 5 credits",Move::GiftCredits,to);
        actions+=37;
        if(to!=eliSlot && !op.members[to].locker.empty()) {
            const auto& held=op.members[to].locker;
            std::string goods;
            for(int i=0;i<std::min<int>(4,held.size());++i) {if(i) goods+=", ";goods+=g.storageName(held[i].id);}
            if(held.size()>4) goods+=" and "+std::to_string(held.size()-4)+" more";
            paragraph(x,actions,w,name(to)+"'s locker: "+goods,2);
        } else if(!op.shipments.empty()) label(x,actions,"Deliveries in transit: "+std::to_string(op.shipments.size()),13,jade,1);
        return;
    }
    if(tab==1) {
        std::vector<int> teammates=crew;std::erase(teammates,eliSlot);
        if(teammates.empty()) {
            illustratedCard({x,y,w,97},shade(0xe7d6ad));
            label(x+14,y+33,"Going solo",22,ink,2);
            paragraph(x+14,y+60,w-28,"Invite someone through conversation to send them a scouting or supply order.");
            return;
        }
        const int actor=choose(teammates,y,"Teammate  /  ");
        const auto& member=op.members[actor];
        const auto& order=member.order;
        const auto states=std::array{"Available","Awaiting reply","Accepted","Reported back","Could not finish","Declined"};
        const Rect report{x,y+51,w,100};
        illustratedCard(report,shade(0xe7d7af),8);
        label(x+12,report.y+24,states[int(order.status)],15,jade,1);
        paragraph(x+12,report.y+48,w-24,order.report.empty() ? "Send an order. They will answer here while the game clock runs." : order.report,3);
        if(op.stage!=OpStage::Scout && op.stage!=OpStage::Prepare) return;
        if(order.status==OrderState::Sent || order.status==OrderState::Accepted) {
            const auto deadline=order.status==OrderState::Sent ? order.contactAt : order.finishAt;
            const auto hours=std::max<Tick>(1,(deadline-g.tick()+60*g.minuteSteps()-1)/(60*g.minuteSteps()));
            label(x,y+178,"Next update in roughly "+std::to_string(hours)+(hours==1 ? " hour." : " hours."),13,muted);
            label(x,y+199,"Close the board to let time pass.",13,muted);
            return;
        }
        label(x,y+177,"SEND AN ORDER",12,jade,1);
        for(int i=0;i<int(operationTaskNames.size());++i) {
            if(op.stage==OpStage::Scout && i>0) break;
            ctl({x+i%2*(half+gap),y+189+i/2*36.f,half,30},operationTaskNames[i],Move::Order,actor*16+i);
        }
        return;
    }
    if(op.stage==OpStage::Empty || op.stage==OpStage::Result) {
        if(op.stage==OpStage::Result) paragraph(x,y+14,w,op.summary,3);
        const float cardY=y+(op.stage==OpStage::Result ? 66 : 0);
        for(int i=0;i<2;++i) {
            const float left=x+i*(half+gap),mid=left+half/2;
            illustratedCard({left,cardY,half,190},shade(i ? 0xe3cc9d : 0xc8d9c3),10);
            if(i) {
                round({mid-37,cardY+28,74,58},6,shade(0x273c41));
                round({mid-30,cardY+33,60,45},6,shade(0x6a8080));
                point(mid,cardY+55,13,shade(0xe6c98b));point(mid,cardY+55,8,shade(0x53696e));
                rule(mid-10,cardY+55,20,shade(0xe6c98b));
            } else {
                round({mid-38,cardY+27,76,60},5,shade(0x2e4945));
                round({mid-32,cardY+34,61,47},3,shade(0xf3ce80));
                for(int n=0;n<4;++n) rect({mid-25+n*15,cardY+34,3,45},shade(0x35544d));
                rect({mid-33,cardY+53,64,3},shade(0x35544d));
                polygon({{mid+25,cardY+72},{mid+46,cardY+61},{mid+25,cardY+49}},shade(0xab6e46));
            }
            label(left+16,cardY+116,i ? "Looting" : "Jailbreak",22,ink,2);
            paragraph(left+16,cardY+139,half-32,i ? "Bring items and credits back from a room." : "Find a way out and end the sentence.",2);
            ctl({left+14,cardY+151,half-28,29},i ? "Plan looting" : "Plan a jailbreak",Move::Choose,i,true);
        }
        return;
    }
    constexpr std::array steps{"Scout a route","Prepare the crew","Set up launch"};
    const int stage=std::min(2,int(op.stage)-1);
    const float third=(w-12)/3;
    for(int i=0;i<3;++i) {
        const float px=x+i*(third+6);
        illustratedCard({px,y,third,40},shade(i==stage ? 0x50786b : 0xe7d5ac),7);
        point(px+15,y+20,7,shade(i==stage ? 0xf6d28d : 0x6c7762));
        label(px+28,y+25,steps[i],13,i==stage ? paper : ink,1);
    }
    float yy=y+63;
    const std::string target=op.target<0 ? "Choose a marked location" : map.rooms[op.target].name;
    label(x,yy,op.loot ? "Looting" : "Jailbreak",22,ink,2);
    label(x+w-measure(target,13,1),yy,target,13,jade,1);
    yy+=16;
    if(op.stage==OpStage::Scout) {
        paragraph(x,yy+11,w,op.loot ? "Walk the corridors or send a scout. Choose the room you want to take stock from." :
            "Find an outer gate or service exit, then select the way out. Scouting uses today's outing.",2);
        yy+=37;
        std::vector<int> known;
        for(int r=1;r<int(map.rooms.size());++r) if(g.operationKnows(r)) {
            const auto kind=map.rooms[r].kind;
            const bool boundary=kind==MapRoom::Gate || kind==MapRoom::ServiceExit;
            if(op.loot ? !boundary && kind!=MapRoom::Stair : boundary) known.push_back(r);
        }
        const int page=std::clamp(ui.operationPage,0,std::max(0,(int(known.size())-1)/6));
        for(int i=page*6;i<std::min(int(known.size()),page*6+6);++i) {
            const auto& room=map.rooms[known[i]];
            const auto hint=room.kind==MapRoom::Vault ? "High risk" : room.kind==MapRoom::Armoury || room.kind==MapRoom::Security ? "Guarded" :
                room.kind==MapRoom::Cell || room.kind==MapRoom::Gym ? "Small haul" : "";
            button({x+(i%2)*(half+gap),yy+(i/2%3)*32.f,half,28},room.name+(hint[0] ? std::string("  ·  ")+hint : ""),
                Command::OperationDo,operationCode(Move::Target,known[i]),op.target==known[i],true);
        }
        if(known.empty()) label(x,yy+19,op.loot ? "No known rooms yet." : "No known exits yet.",13,muted);
        yy+=99;
        if(page>0) button({x,yy,63,24},"Earlier",Command::OperationPage,page-1,false,true);
        if((page+1)*6<int(known.size())) button({x+w-61,yy,61,24},"More",Command::OperationPage,page+1,false,true);
        yy+=33;
        if(lead && g.mapEntryBarrier().empty())
            button({x,yy,half,32},"Go scouting",Command::PrisonMap,mapCode(MapMove::Sneak),false,true);
        else paragraph(x,yy+12,half-8,g.mapEntryBarrier(),2,muted);
        if(lead && g.operationKnows(op.target)) ctl({x+half+gap,yy,half,32},"Continue to preparation",Move::Advance,0,true);
        yy+=43;
    } else if(op.stage==OpStage::Prepare) {
        paragraph(x,yy+11,w,"Set the minimum supplies. Send your crew to find them, or move your own stock to the team locker.",2);
        yy+=32;
        for(int task=1;task<int(OperationTask::Count);++task) {
            const float row=yy+(task-1)*30.f;
            const int have=g.operationStock(task),want=op.required[task];
            round({x,row,w,26},5,shade(task%2 ? 0xeadbb6 : 0xe6d4ab));
            label(x+9,row+18,g.storageName(Game::operationItem(task)),13,ink,1);
            label(x+w-175,row+18,std::to_string(have)+" ready / "+std::to_string(want)+" wanted",12,have<want ? shade(0x904633) : jade,1);
            if(want) ctl({x+w-62,row+3,25,20},"−",Move::Require,task*16+want-1);
            if(want<8) ctl({x+w-31,row+3,25,20},"+",Move::Require,task*16+want+1);
        }
        yy+=190;
        button({x,yy,half,32},"Send crew orders",Command::PlanTab,1,false,true);
        ctl({x+half+gap,yy,half,32},"Continue to launch",Move::Advance,0,true);
        yy+=43;
    } else if(op.stage==OpStage::Ready) {
        constexpr std::array approaches{"Quiet entry","Loud entry","Work cover"};
        const int chosen=op.loud ? 1 : op.workCover ? 2 : 0;
        for(int i=0;i<3;++i) if(lead && (i!=2 || op.loot)) button({x+i*(third+6),yy,third,26},approaches[i],Command::OperationDo,
            operationCode(Move::Approach,i),chosen==i,true);
        yy+=44;
        const std::string_view approach=op.loud ? "Masks and equipment for everyone. Expect the strongest patrol response." :
            op.workCover ? "Take a scheduled job at the target, then start from the workroom door." :
            "Use a maintenance outfit, a seal, or a door that is already open.";
        paragraph(x,yy,w,approach,2);yy+=13;
        auto members=crew;
        if(op.loot) members.push_back(teamSlot);
        const int actor=choose(members,yy,op.loot ? "Final crew and share  /  " : "Final crew  /  ");
        yy+=46;
        if(actor<inmateCount) {
            ctl({x,yy,half,25},op.members[actor].attending ? "Attending · remove from trip" : "Staying behind · add to trip",
                Move::Attend,actor);
            if(op.loot && op.members[actor].bonus>=0)
                label(x+half+gap,yy+18,"Bonus: "+g.storageName(op.members[actor].bonus),12,jade);
        } else label(x,yy+18,actor==eliSlot ? "Eli always joins the final trip." : "This share stays in the team locker.",13,muted);
        if(op.loot) {
            yy+=39;
            float left=x;
            for(int id:members) if(op.shares[id]) {
                const float segment=w*op.shares[id]/100.f;
                const auto fill=shade(id==eliSlot ? 0x507d6f : id==teamSlot ? 0xae794c :
                    std::array{0xb49862u,0x5f7b98u,0x976955u,0x807298u}[id%4]);
                rect({left,yy,segment,17},fill);
                if(segment>=44) label(left+5,yy+12,std::to_string(op.shares[id])+"%",10,paper,1);
                left+=segment;
            }
            yy+=35;
            label(x,yy,name(actor)+"'s cut",13,ink,1);
            label(x+w-37,yy,std::to_string(op.shares[actor])+"%",13,jade,1);
            opSlider_={x+6,yy+8,w-12,25};
            if(lead) bind(opSlider_,Command::OperationShare,actor);
            round({opSlider_.x,opSlider_.y+9,opSlider_.w,7},4,shade(0xc7b48b));
            const float knob=opSlider_.x+opSlider_.w*op.shares[actor]/100.f;
            round({opSlider_.x,opSlider_.y+9,std::max(1.f,knob-opSlider_.x),7},4,jade);
            point(knob,opSlider_.y+12.5f,8,jade);point(knob,opSlider_.y+12.5f,4,paper);
            yy+=43;
        } else yy+=33;
        const auto why=g.operationBarrier();
        if(why.empty() && !op.workCover)
            button({x,yy,w,33},op.loot ? "Launch looting operation" : "Launch jailbreak",Command::PlanLaunch,0,false,true,true);
        else paragraph(x,yy+11,w,why.empty() ? "Use the workroom door once you report to the target shift." : why,2,muted);
        yy+=39;
    }
    if(op.stage!=OpStage::Active) {
        if(op.stage!=OpStage::Scout) ctl({x,b.y+b.h-43,112,26},"Previous stage",Move::Back);
        ctl({x+w-106,b.y+b.h-43,106,26},"Set plan aside",Move::Cancel);
    }
}
} // namespace wd
