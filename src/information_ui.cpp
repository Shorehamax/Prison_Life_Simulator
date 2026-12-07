#include "ui.hpp"
#include <algorithm>
#include <cmath>

namespace wd {
namespace {
Ink tint(unsigned rgb) {return {float(rgb>>16)/255.f,float((rgb>>8)&255)/255.f,float(rgb&255)/255.f,1};}
const Ink ink=tint(0x293337),muted=tint(0x5b6762),rust=tint(0x984f39);
const Ink linen=tint(0xfff1d2),sand=tint(0xe9d9b6),mint=tint(0xd0dfc8);
constexpr std::array hints{"How many people are here?","How many staff are on the roster?","Approximate portions available.","Who has arrived recently?","Who has left recently?"};
constexpr std::array questions{"Roughly how many residents are on this wing?","Roughly how many officers are on the rota?","About how many hundreds of portions are stored?","How many people arrived this week?","How many people left this week?"};
struct Card {int id;std::string name,hint;};
std::vector<Card> subjects(const Game& g,int actor,int mode) {
    std::vector<Card> cards;
    if(mode==2) {
        for(int id=0;id<actorCount;++id) {
            const auto& n=g.prisonMap().notes[id];
            if(id!=actor && n.topic>=0) cards.push_back({id,n.name,"Personal note / may be out of date"});
        }
        return cards;
    }
    for(int n=0;n<int(infoNames.size());++n) cards.push_back({n,infoNames[n],hints[n]});
    if(g.operations()) cards.push_back({infoClinic,"Clinic note","Request a copy, if they agree."});
    if(g.applicationsPosted()) {
        const auto roster=g.dailyPlan(g.calendarDay()+1);
        for(int job=0;job<g.workListingCount();++job) if(roster.work[job].start>=0)
            cards.push_back({infoWorkBase+job,std::string(info(g.jobAt(job)).label),"Tomorrow's work application"});
    }
    if(g.prisonMap().enabled) cards.push_back({infoSketch,"Area sketch","Ask whether they have a note."});
    else if(g.field().clock.enabled) for(int n=0;n<3;++n)
        cards.push_back({infoDistrict+n,std::string(planTargets[n])+" sketch","Ask about the notebook."});
    return cards;
}
}

int Interface::infoLaneAt(float x,float y) const {
    for(int lane=0;lane<int(infoBounds_.size());++lane)
        if(infoBounds_[lane].w>0 && infoBounds_[lane].contains(x/scale_,y/scale_)) return lane;
    return -1;
}

void Interface::informationTable(const Game& g,const Screen& ui,Rect b) {
    infoBounds_={};infoMaxOffset_={};
    const int actor=ui.inmate;
    const float x=b.x+20,w=b.w-40,y=b.y;
    button({x+w-192,y+21,90,30},"< Topics",Command::PeopleTab,4,false,true);
    const auto roster=g.scenePeople();
    if(actor<0 || actor>=actorCount || std::ranges::find(roster,actor)==roster.end()) {
        label(x,y+97,"This person is no longer nearby.",16,muted);
        return;
    }
    const bool answering=ui.infoMode==1,selling=ui.infoMode==2;
    const bool hasQuestion=g.question().actor==actor;
    const auto notes=subjects(g,actor,2);
    const auto available=subjects(g,actor,ui.infoMode);
    const auto selected=std::ranges::find(available,ui.infoSelection,&Card::id);
    const bool chooseItem=!selling && (answering || (ui.infoSelection>=0 && ui.infoSelection<int(infoNames.size())));
    const bool hasSubject=answering ? hasQuestion || ui.infoFinished : selected!=available.end();
    int maxCredits=15;
    if(!answering && ui.infoSelection>=infoDistrict && ui.infoSelection<infoDistrict+3) maxCredits=3;
    const int heldCredits=g.tradeMoney(actor,!answering && !selling);
    const int credits=ui.infoCredits;
    const bool canEdit=!ui.infoFinished && hasSubject && !selling;
    const auto stock=[&](int id){return answering ? g.exchangeStock(actor,id,false) : g.personalStock(Goods(id));};
    std::vector<std::pair<int,std::string>> tabs{{0,"Ask information"}};
    if(hasQuestion || answering) tabs.push_back({1,"Answer their question"});
    if(!notes.empty() || selling) tabs.push_back({2,"Share a profile note"});
    float tx=x;
    if(tabs.size()==1) label(x,y+94,"ASK A QUESTION",13,ink,1);
    else for(const auto& [id,title]:tabs) {
        const float width=id==0 ? 142 : 163;
        button({tx,y+72,width,28},title,Command::InfoMode,id,ui.infoMode==id,true);tx+=width+5;
    }
    label(x,y+117,answering ? "Enter your estimate, then choose your requested payment."
        : selling ? "Choose a note you have already recorded. They can accept or decline."
        : "Select a subject, then ask for free or add an optional payment.",12,muted);
    const float top=y+128,foot=b.y+b.h-120,height=foot-top-9;
    const float leftW=w*.30f,rightW=w*.27f,gap=10;
    Rect left{x,top,leftW,height},right{x+w-rightW,top,rightW,height};
    Rect table{x+leftW+gap,top,w-leftW-rightW-2*gap,height};
    infoBounds_[2]=left;
    illustratedCard(left,sand,9);
    label(left.x+11,left.y+24,answering ? "Their question" : selling ? "Your recorded notes" : "Information topics",17,ink,2);
    const auto lines=[&](Rect area,std::string_view value,float size,Ink color,int maxLines=3,int face=0) {
        float lineY=area.y+size+1;
        const auto wrapped=wrap(value,size,area.w,face);
        for(int n=0;n<std::min(maxLines,int(wrapped.size()));++n) {
            if(lineY>area.y+area.h) break;
            label(area.x,lineY,wrapped[n],size,color,face);lineY+=size+3;
        }
    };
    std::string inspected;
    if(answering) {
        const int topic=hasQuestion ? g.question().topic : std::clamp(ui.infoSelection,0,int(infoNames.size())-1);
        lines({left.x+12,left.y+39,left.w-24,63},questions[topic],17,ink,3,2);
        label(left.x+12,left.y+108,topic==2 ? "Your estimate (hundreds of portions)" : "Your estimate (approximate)",12,muted,1);
        if(!ui.infoFinished && hasQuestion) button({left.x+12,left.y+119,left.w-24,43},
            (ui.estimateText.empty() ? std::string("Type an estimate") : ui.estimateText)+(ui.editEstimate ? "|" : ""),
            Command::EditEstimate,0,ui.editEstimate,true);
        else label(left.x+12,left.y+146,ui.estimateText.empty() ? "No estimate" : ui.estimateText,19,ink,1);
        lines({left.x+12,left.y+176,left.w-24,left.h-184},
            "Give your best guess. It may be checked with others later.",13,muted,4);
    } else {
        const auto crew=g.teamRoster();
        const bool more=!selling && g.field().enabled && (g.isWarden(actor) || std::ranges::find(crew,actor)!=crew.end());
        const float rowH=37,nav=left.y+left.h-(more ? 51 : 23);
        const int rows=std::max(1,int((nav-left.y-35)/rowH));
        const int maximum=std::max(0,int(available.size())-rows);
        const int first=std::clamp(ui.infoScroll[2],0,maximum);infoMaxOffset_[2]=maximum;
        for(int n=0;n<rows && first+n<int(available.size());++n) {
            const auto& card=available[n+first];
            Rect row{left.x+8,left.y+34+n*rowH,left.w-16,rowH-4};
            bool hover=!ui.infoFinished && bind(row,Command::InfoPick,card.id);
            round(row,5,card.id==ui.infoSelection ? tint(0xe6b87a) : hover ? tint(0xf3d39e) : linen);
            storageIcon({row.x+4,row.y+4,24,24},storageId(StorageKind::Supply,int(Supply::Paper)));
            lines({row.x+35,row.y+1,row.w-43,17},card.name,12,ink,1,1);
            lines({row.x+35,row.y+16,row.w-43,15},card.hint,10,muted,1);
            if(row.contains(mouseX_,mouseY_)) inspected=selling ? g.prisonMap().notes[card.id].observation : card.hint;
        }
        if(available.empty()) label(left.x+12,left.y+65,"No recorded note to offer.",12,muted);
        if(first>0) button({left.x+8,nav,48,19},"Earlier",Command::InfoScroll,2*4096+std::max(0,first-rows),false,true);
        if(first<maximum) button({left.x+left.w-56,nav,48,19},"More",Command::InfoScroll,2*4096+std::min(maximum,first+rows),false,true);
        if(maximum) {
            const auto count=std::to_string(first+1)+"-"+std::to_string(std::min(first+rows,int(available.size())))+" / "+std::to_string(available.size());
            label(left.x+(left.w-measure(count,10))/2,nav+14,count,10,muted);
        }
        if(more) button({left.x+8,left.y+left.h-28,left.w-16,22},g.isWarden(actor) ? "Duty cards" : "Crew conversation",
            Command::FieldOpen,64+actor,false,true);
    }
    illustratedCard(table,tint(0xd7c4a0),9);
    label(table.x+11,table.y+22,ui.infoFinished ? "EXCHANGE TERMS" : "INFORMATION EXCHANGE",13,ink,1);
    const float cardH=(table.h-47)/2;
    Rect give{table.x+8,table.y+31,table.w-16,cardH},receive{table.x+8,table.y+39+cardH,table.w-16,cardH};
    Rect payment=answering ? receive : give;
    if(!selling) infoBounds_[1]=payment;
    const auto target=ui.draggedInfo<0 ? -1 : ui.draggedInfo/infoRowStride;
    const auto isDrop=[&](int lane,Rect r){return target>=0 && lane==(target^1) && r.contains(mouseX_,mouseY_);};
    illustratedCard(give,isDrop(1,give) && !answering && !selling ? tint(0xf0c18b) : sand,7);
    illustratedCard(receive,isDrop(1,receive) && answering ? tint(0xf0c18b) : mint,7);
    label(give.x+10,give.y+21,"YOU GIVE",13,ink,1);
    label(receive.x+10,receive.y+21,"YOU RECEIVE",13,ink,1);
    const Rect sheet=answering || selling ? give : receive;
    std::string subject=hasSubject ? (answering ? (ui.estimateText.empty() ? "Type your estimate" : ui.estimateText+(ui.infoSelection==2 ? " hundred portions" : " (estimate)")) : selected->name)
        : "Choose a subject on the left";
    const auto detail=answering ? "Information you provide." : selling ? "Your recorded observation, not verified." : "What you are asking them to tell you.";
    storageIcon({sheet.x+12,sheet.y+34,28,28},storageId(StorageKind::Supply,int(Supply::Paper)));
    lines({sheet.x+48,sheet.y+30,sheet.w-59,43},subject,15,ink,2,1);
    if(sheet.h>=88) lines({sheet.x+12,sheet.y+70,sheet.w-24,sheet.h-73},detail,11,muted,2);

    if(selling) {
        label(receive.x+12,receive.y+48,"2 cr",19,ink,1);
        lines({receive.x+12,receive.y+56,receive.w-24,receive.h-60},"Fixed price, if the other person agrees.",12,muted,2);
    } else if(ui.infoItem>=0 || credits>0) {
        const int item=ui.infoItem>=0 ? ui.infoItem : infoCurrency;
        Rect row{payment.x+9,payment.y+30,payment.w-18,34};
        bool hover=canEdit && bind(row,Command::InfoRow,infoRowStride+item);
        round(row,5,hover ? tint(0xf4c793) : linen);
        if(item==infoCurrency) {
            point(row.x+15,row.y+17,8,tint(0xc59650));point(row.x+15,row.y+17,4,tint(0xf5d494));
        } else storageIcon({row.x+5,row.y+4,26,26},Game::exchangeStorageId(item));
        label(row.x+38,row.y+22,item==infoCurrency ? std::to_string(credits)+" cr" : goodsNames[item],14,ink,1);
        if(canEdit && item==infoCurrency) button({row.x+row.w-51,row.y+4,47,26},"-5",Command::InfoCash,-5,false,true);
        if(payment.h>87) lines({payment.x+12,payment.y+70,payment.w-24,payment.h-76},"Click or drag back to remove.",11,muted,2);
    } else {
        label(payment.x+12,payment.y+50,"No payment",17,ink,2);
        if(payment.h>76) lines({payment.x+12,payment.y+60,payment.w-24,payment.h-63},answering ? "Answer as a favour." : "Ask as a favour.",12,muted,2);
    }

    infoBounds_[0]=right;
    illustratedCard(right,isDrop(0,right) && canEdit ? tint(0xf0c18b) : mint,9);
    label(right.x+11,right.y+24,selling ? "Payment" : answering ? g.personName(actor)+"'s inventory" : "Your belongings",17,ink,2);
    if(selling) {
        lines({right.x+12,right.y+37,right.w-24,right.h-46},
            "The other person decides whether the information is worth two credits. A recorded note can still turn out to be incorrect.",14,muted,7);
    } else {
        const int money=std::max(0,heldCredits-(ui.infoFinished ? 0 : credits));
        const Rect cash{right.x+8,right.y+34,right.w-16,28};
        const bool cashEnabled=canEdit && credits<std::min(maxCredits,heldCredits) && (maxCredits!=3 || heldCredits>=3);
        bool hover=cashEnabled && bind(cash,Command::InfoRow,infoCurrency);
        round(cash,5,hover ? tint(0xf4c793) : linen);
        point(cash.x+13,cash.y+14,7,tint(0xc59650));point(cash.x+13,cash.y+14,4,tint(0xf5d494));
        label(cash.x+24,cash.y+19,std::to_string(money)+" cr",13,ink,1);
        if(cashEnabled) button({cash.x+cash.w-51,cash.y+2,47,24},maxCredits==3 ? "+3" : "+5",Command::InfoCash,5,false,true);
        if(cash.contains(mouseX_,mouseY_)) inspected=maxCredits==3 ? "This request is either free or three credits." : "Choose credits instead of an item. Click for one credit, or use +5 (up to 15 per exchange).";
        std::vector<int> goods;
        if(chooseItem) for(int i=0;i<infoCurrency;++i) if(stock(i)>0) goods.push_back(i);
        const float rowH=33,nav=right.y+right.h-23;
        const int rows=std::max(1,int((nav-right.y-70)/rowH));
        const int maximum=std::max(0,int(goods.size())-rows);
        const int first=std::clamp(ui.infoScroll[0],0,maximum);infoMaxOffset_[0]=maximum;
        for(int n=0;n<rows && first+n<int(goods.size());++n) {
            const int item=goods[first+n],count=stock(item)-(!ui.infoFinished && ui.infoItem==item);
            const Rect row{right.x+8,right.y+69+n*rowH,right.w-16,rowH-3};
            const bool hot=canEdit && ui.infoItem!=item && bind(row,Command::InfoRow,item);
            round(row,5,ui.infoItem==item ? tint(0xc4c4a1) : hot ? tint(0xf4c793) : linen);
            storageIcon({row.x+3,row.y+3,24,24},Game::exchangeStorageId(item));
            lines({row.x+33,row.y+6,row.w-65,20},goodsNames[item],12,ink,1,1);
            const auto number=!ui.infoFinished && ui.infoItem==item ? "Set" : std::to_string(count);
            label(row.x+row.w-7-measure(number,11,1),row.y+19,number,11,muted,1);
            if(row.contains(mouseX_,mouseY_)) inspected=std::string(g.storageHint(Game::exchangeStorageId(item)));
        }
        if(!chooseItem) lines({right.x+12,right.y+75,right.w-24,right.h-82},
            !hasSubject ? "Choose a subject first." : "This subject accepts credits or a free request.",13,muted,5);
        else if(goods.empty()) lines({right.x+12,right.y+75,right.w-24,right.h-82},"No eligible items to offer.",13,muted,3);
        if(first>0) button({right.x+8,nav,48,19},"Earlier",Command::InfoScroll,std::max(0,first-rows),false,true);
        if(first<maximum) button({right.x+right.w-56,nav,48,19},"More",Command::InfoScroll,std::min(maximum,first+rows),false,true);
        if(maximum) {
            const auto count=std::to_string(first+1)+"-"+std::to_string(std::min(first+rows,int(goods.size())))+" / "+std::to_string(goods.size());
            label(right.x+(right.w-measure(count,10))/2,nav+14,count,10,muted);
        }
    }
    const Rect status{x,foot,w,48};
    illustratedCard(status,tint(0xe9dfc4),6);
    std::string message=ui.infoReply.empty() ? inspected : ui.infoReply;
    if(message.empty()) message=ui.infoFinished ? "Close this panel to continue." : answering ? "You can answer for free, one item, or credits. The other person can refuse."
        : selling ? "Notes are rumours or observations and may not be accurate." : "An information request can be free, one item, or credits. The other person may refuse.";
    lines({status.x+10,status.y+3,status.w-20,status.h-5},message,12,ink,3);
    const float action=foot+57,bw=(w-16)/3;
    const bool ready=hasSubject && (!answering || (hasQuestion && !ui.estimateText.empty())) &&
        (!selling || ui.infoSelection>=0);
    if(ui.infoFinished) button({x,action,bw,32},"Done",Command::ClosePanel,0,false,true,true);
    else if(ready) button({x,action,bw,32},selling ? "Offer note" : answering ? "Send answer" : ui.infoItem>=0 || credits>0 ? "Propose exchange" : "Ask for free",Command::InfoSend,0,false,true,true);
    else {round({x,action,bw,32},6,tint(0xccc5ad));label(x+10,action+21,answering ? "Enter your estimate" : "Choose a subject",12,muted,1);}
    if(!ui.infoFinished && (ui.infoItem>=0 || credits>0)) button({x+bw+8,action,bw,32},"Clear payment",Command::InfoClear,0,false,true);
    if(answering && hasQuestion && !ui.infoFinished) button({x+2*(bw+8),action,bw,32},"Decline question",Command::InfoPass,0,false,true);
    if(ui.draggedInfo>=0 && std::hypot(mouseX_*scale_-ui.grabbedX,mouseY_*scale_-ui.grabbedY)>4) {
        const int item=ui.draggedInfo%infoRowStride;
        const Rect ghost{std::clamp(mouseX_+8,b.x,b.x+b.w-176),std::clamp(mouseY_+8,b.y,b.y+b.h-28),176,26};
        illustratedCard(ghost,linen,5);label(ghost.x+8,ghost.y+18,item==infoCurrency ? "Credits" : goodsNames[item],12,ink,1);
    }
}
} // namespace wd
