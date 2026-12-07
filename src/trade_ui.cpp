#include "ui.hpp"
#include <algorithm>
#include <cmath>

namespace wd {
namespace {
Ink tint(unsigned rgb,float a=1.f) {
    return {float(rgb>>16&255)/255,float(rgb>>8&255)/255,float(rgb&255)/255,a};
}
const Ink ink=tint(0x263933),muted=tint(0x586b62),accent=tint(0x457668),rust=tint(0x984f39);
const Ink linen=tint(0xfff1d2),sand=tint(0xe9d9b6),mint=tint(0xd0dfc8);
constexpr int currency=Game::exchangeEmpty;
constexpr int stride=Game::exchangeEmpty+1;
}

int Interface::tradeLaneAt(float x,float y) const {
    for(int lane=0;lane<int(tradeBounds_.size());++lane)
        if(tradeBounds_[lane].contains(x/scale_,y/scale_)) return lane;
    return -1;
}

void Interface::tradeTable(const Game& g,const Screen& ui,Rect b) {
    tradeBounds_={};tradeMaxOffset_={};
    const int actor=ui.inmate;
    const float x=b.x+20,w=b.w-40,y=b.y;
    button({x+w-192,y+21,90,30},"< Topics",Command::PeopleTab,4,false,true);
    if(actor<0 || actor>=actorCount || !g.tradeWilling(actor)) {
        const auto text=ui.dealReply.empty() ? "Trading is unavailable right now." : ui.dealReply;
        label(x,y+95,text,16,muted);
        return;
    }
    const bool pending=ui.dealCounter.has_value();
    const auto& terms=pending ? *ui.dealCounter : ui.dealDraft;
    const auto available=[&](int lane,int item) {
        return item==currency ? g.tradeMoney(actor,(lane%2)==0) : g.exchangeStock(actor,item,(lane%2)==0);
    };
    const auto amount=[&](int lane,int item) {
        const bool mine=(lane%2)==0;
        return item==currency ? (mine ? terms.pay : terms.charge) : (mine ? terms.give[item] : terms.want[item]);
    };
    const auto name=[&](int item){return item==currency ? std::string("Credits") : g.exchangeLabel(item);};
    bool valid=true,gives=terms.pay>0,wants=terms.charge>0,hasItems=false;
    for(int i=0;i<currency;++i) {
        gives|=terms.give[i]>0;wants|=terms.want[i]>0;hasItems|=terms.give[i]>0 || terms.want[i]>0;
        valid&=terms.give[i]<=g.exchangeStock(actor,i,true) && terms.want[i]<=g.exchangeStock(actor,i,false);
    }
    valid&=terms.pay<=g.credits() && terms.charge<=g.tradeMoney(actor,false);
    label(x,y+79,pending ? "Review the proposed exchange. Accept it or revise the contents." :
        "Click or drag items onto the table or back to the inventories. Shift moves the whole stack.",12,muted);
    const float paneTop=y+94,foot=y+b.h-112,height=foot-paneTop-10;
    const float side=std::min(258.f,w*.27f),gap=10,centre=w-side*2-gap*2;
    const Rect left{x,paneTop,side,height},right{x+w-side,paneTop,side,height};
    const Rect table{x+side+gap,paneTop,centre,height};
    illustratedCard(table,tint(0xd7c4a0),10);
    label(table.x+12,table.y+23,"TRADE TABLE",13,ink,1);
    const float offerWidth=(table.w-24)/2;
    const Rect give{table.x+8,table.y+33,offerWidth,table.h-41};
    const Rect want{table.x+16+offerWidth,table.y+33,offerWidth,table.h-41};
    int inspected=-1,inspectedLane=-1,inspectedStart=0,inspectedCount=1;
    const auto pane=[&](Rect p,int lane,std::string title) {
        const bool mine=lane%2==0,offer=lane>=2;
        const int draggedFrom=ui.draggedDeal<0 ? -1 : ui.draggedDeal/stride;
        const bool drop=draggedFrom>=0 && (draggedFrom^2)==lane && p.contains(mouseX_,mouseY_) && !pending;
        tradeBounds_[lane]=p;
        illustratedCard(p,drop ? tint(0xecc18b) : (mine ? sand : mint),8);
        label(p.x+10,p.y+21,title,offer ? 14 : 17,ink,offer ? 1 : 2);
        const int cash=offer ? amount(lane,currency) : std::max(0,available(lane,currency)-amount(lane,currency));
        const Rect coins{p.x+7,p.y+29,p.w-14,27};
        const bool cashAction=!pending && cash>0;
        const bool cashHover=cashAction && bind(coins,Command::DealRow,lane*stride+currency);
        round(coins,5,cashHover ? tint(0xf4c793) : linen);
        point(coins.x+13,coins.y+13,7,tint(0xc59650));point(coins.x+13,coins.y+13,4,tint(0xf5d494));
        label(coins.x+25,coins.y+18,std::to_string(cash)+" cr",13,ink,1);
        if(cashAction) {
            const float bx=coins.x+coins.w-51;
            // Two distinct hit areas: the row moves a single credit; the small button moves five.
            button({bx,coins.y+2,47,23},offer ? "-5" : "+5",Command::DealCash,lane,false,true);
        }
        if(coins.contains(mouseX_,mouseY_)) {inspected=currency;inspectedLane=lane;}
        std::vector<int> items;
        if(offer) for(int item=0;item<currency;++item) {if(amount(lane,item)>0) items.push_back(item);}
        else for(int item:g.exchangeOptions(actor,mine))
            if(item!=currency && available(lane,item)>amount(lane,item)) items.push_back(item);
        const float rowHeight=offer ? 29.f : 36.f;
        const int rows=std::max(1,int((p.h-87)/rowHeight));
        const int maxFirst=std::max(0,int(items.size())-rows);
        const int first=std::clamp(ui.tradeScroll[lane],0,maxFirst);
        tradeMaxOffset_[lane]=maxFirst;
        for(int n=0;n<rows && first+n<int(items.size());++n) {
            const int item=items[first+n];
            const int quantity=offer ? amount(lane,item) : available(lane,item)-amount(lane,item);
            const bool missing=offer && amount(lane,item)>available(lane,item);
            const auto condition=g.exchangeCondition(actor,item,mine,offer ? 0 : amount(lane,item),quantity);
            const Rect row{p.x+7,p.y+62+n*rowHeight,p.w-14,rowHeight-3};
            const bool hovering=row.contains(mouseX_,mouseY_);
            if(!pending) bind(row,Command::DealRow,lane*stride+item);
            round(row,4,hovering ? tint(0xf2c997) : linen);
            const float size=offer ? 19.f : 26.f;
            storageIcon({row.x+4,row.y+(row.h-size)*.5f,size,size},Game::exchangeStorageId(item));
            const float tx=row.x+size+10;
            const auto count=std::to_string(quantity);
            const float maxName=row.x+row.w-tx-(missing ? 79.f : 30.f);
            const auto words=wrap(name(item),12,maxName,1);
            if(!words.empty()) label(tx,row.y+(offer ? 15 : 14),words.front(),12,ink,1);
            if(!offer && !condition.empty()) label(tx,row.y+26,condition,10,muted);
            const auto right=missing ? count+" missing" : count;
            label(row.x+row.w-7-measure(right,11,1),row.y+row.h*.5f+4,right,11,missing ? rust : ink,1);
            if(hovering) {inspected=item;inspectedLane=lane;inspectedStart=offer ? 0 : amount(lane,item);inspectedCount=quantity;}
        }
        if(items.empty()) label(p.x+12,p.y+78,offer ? "Add items here" : "No available items",12,muted);
        const float nav=p.y+p.h-22;
        if(first>0) button({p.x+8,nav,44,18},"Earlier",Command::DealScroll,lane*4096+std::max(0,first-rows),false,true);
        if(first<maxFirst) button({p.x+p.w-52,nav,44,18},"More",Command::DealScroll,lane*4096+std::min(maxFirst,first+rows),false,true);
        if(maxFirst) {
            const auto range=std::to_string(first+1)+"–"+std::to_string(std::min(int(items.size()),first+rows))+" of "+std::to_string(items.size());
            label(p.x+(p.w-measure(range,10))/2,nav+13,range,10,muted);
        }
    };
    pane(left,0,"Your belongings");
    pane(right,1,g.personName(actor)+"'s inventory");
    pane(give,2,"YOU GIVE");
    pane(want,3,"YOU RECEIVE");
    const Rect status{x,foot,w,42};
    illustratedCard(status,tint(0xe9dfc4),6);
    std::string message;
    if(inspected>=0 && ui.draggedDeal<0) {
        if(inspected==currency) message="Credits · Click to move one, +5 or −5 for five, or Shift for all.";
        else {
            const auto condition=g.exchangeCondition(actor,inspected,inspectedLane%2==0,inspectedStart,inspectedCount);
            message=name(inspected)+(condition.empty() ? "" : " · "+condition);
            const int storage=Game::exchangeStorageId(inspected);
            if(storage>=0) {const auto hint=g.storageHint(storage);if(!hint.empty()) message+=" — "+std::string(hint);}
        }
    }
    if(!ui.dealReply.empty() && (pending || message.empty())) message=ui.dealReply;
    if(!valid) message="Some proposed items or credits are unavailable. Edit the offer to continue.";
    if(message.empty()) message=pending ? "Check what each person gets before choosing Accept." : "Received items are added to your belongings after both sides agree.";
    float lineY=status.y+14;
    for(const auto& line:wrap(message,12,w-20,2)) {
        label(status.x+10,lineY,line,12,!valid ? rust : ink);
        lineY+=14;if(lineY>status.y+38) break;
    }
    const float action=foot+51,buttonW=(w-16)/3;
    if(pending) {
        if(valid) button({x,action,buttonW,32},"Accept offer",Command::DealSubmit,0,false,true,true);
        else {round({x,action,buttonW,32},6,tint(0xccc5ad));label(x+10,action+21,"Offer unavailable",13,muted,1);}
        button({x+buttonW+8,action,buttonW,32},"Edit offer",Command::BidReply,1,false,true);
        button({x+2*(buttonW+8),action,buttonW,32},ui.incomingBid ? "Decline" : "Keep my original offer",
            ui.incomingBid ? Command::BidReply : Command::DealDecline,0,false,true);
    } else {
        if(gives && wants && hasItems && valid)
            button({x,action,buttonW,32},ui.incomingBid ? "Send revised offer" : "Propose trade",Command::DealSubmit,0,false,true,true);
        else {
            round({x,action,buttonW,32},6,tint(0xccc5ad));
            label(x+10,action+21,"Add something on both sides",12,muted,1);
        }
        if(gives || wants) button({x+buttonW+8,action,buttonW,32},"Clear table",Command::DealClear,0,false,true);
        if(ui.incomingBid) button({x+2*(buttonW+8),action,buttonW,32},"Decline",Command::BidReply,0,false,true);
    }
    if(ui.draggedDeal>=0 && std::hypot(mouseX_*scale_-ui.grabbedX,mouseY_*scale_-ui.grabbedY)>4) {
        const int item=ui.draggedDeal%stride;
        const Rect ghost{std::clamp(mouseX_+8,b.x,b.x+b.w-196),std::clamp(mouseY_+9,b.y,b.y+b.h-30),196,27};
        illustratedCard(ghost,linen,5);label(ghost.x+8,ghost.y+18,name(item),12,ink,1);
    }
}
} // namespace wd
