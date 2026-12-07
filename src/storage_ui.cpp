#include "ui.hpp"
#include <algorithm>
#include <cmath>

namespace wd {
namespace {
using S=StorageSite;
using K=StorageKind;
using O=StorageAction;
Ink colour(unsigned rgb,float opacity=1) {
    return {float(rgb>>16)/255.f,float((rgb>>8)&255)/255.f,float(rgb&255)/255.f,opacity};
}
const auto ink=colour(0x293337),paper=colour(0xf3e4c9),light=colour(0xffedc9);
const auto moss=colour(0xc9d4c0),earth=colour(0xdccbac),red=colour(0x924a36);
std::string kg(int grams) {
    return std::to_string(grams/1000)+"."+std::to_string((grams%1000)/100)+" kg";
}
}

void Interface::storageIcon(Rect box,int id) {
    constexpr std::array groups{1,0,6,4,2,5,7,8,3,5};
    if(id<0) {inventoryIcon(box,8,8);return;}
    const auto kind=storageKind(id);
    const int item=storageItem(id);
    inventoryIcon(box,groups[int(kind)],kind==K::Wash ? item+1 : item);
}

void Interface::deliveryChoice(const Screen& ui,Rect b) {
    const float width=(b.w-6)/2;
    button({b.x,b.y,width,b.h},"Deliver to cell",Command::DeliveryChoice,int(S::Cell),ui.delivery==S::Cell,true);
    button({b.x+width+6,b.y,width,b.h},"Take in inventory",Command::DeliveryChoice,int(S::Carry),ui.delivery==S::Carry,true);
}

std::optional<S> Interface::storageDrop(float x,float y) const {
    for(int i=0;i<int(storageBounds_.size());++i)
        if(storageBounds_[i].contains(x/scale_,y/scale_)) return S(i);
    return std::nullopt;
}

void Interface::storagePanel(const Game& game,const Screen& ui,Rect room) {
    controls_.clear();
    rect(room,colour(0x172021,.70f));
    bind(room,Command::None);
    const bool paired=ui.storageSite!=S::Carry && game.canAccessStorage(ui.storageSite);
    const float w=std::min(paired ? 820.f : 600.f,room.w-46);
    const Rect b{room.x+(room.w-w)/2,room.y+20,w,room.h-40};
    illustratedCard(b,paper,13);
    const float x=b.x+19,y=b.y,wid=b.w-38;
    button({x+wid-77,y+14,77,29},"Close",Command::ClosePanel,0,false,true);
    label(x,y+39,paired ? "Move belongings" : "Eli's inventory",28,ink,2);
    const bool team=paired && ui.storageSite==S::Team;
    const float paneTop=y+81;
    if(paired) label(x,y+64,"Drag across to move one. Shift-drag to move the stack.",13,ink);
    else label(x,y+64,"Items Eli has with him.",13,ink);

    const float height=b.h-222;
    const int limit=std::clamp(int((height-86)/41),1,8);
    const int selectedId=ui.selectedStorage<0 ? -1 : ui.selectedStorage%1048576;
    const auto selectedSite=ui.selectedStorage<0 ? S::Carry : S(ui.selectedStorage/1048576);
    int inspected=-1;
    const auto pane=[&](S site,Rect p,int scrollIndex) {
        storageBounds_[int(site)]=p;
        const auto items=game.storedItems(site);
        const auto over=ui.draggedStorage>=0 && p.contains(mouseX_,mouseY_);
        const auto fill=site==S::Carry ? moss : earth;
        illustratedCard(p,over ? colour(0xeab879) : fill,9);
        const auto title=site==S::Carry ? "Eli's inventory" : site==S::Cell ? "Cell locker" : "Team locker";
        label(p.x+13,p.y+24,title,18,ink,2);
        const int used=game.storageWeight(site),cap=game.storageCapacity(site);
        const auto weight=kg(used)+" / "+kg(cap);
        label(p.x+p.w-measure(weight,11,1)-12,p.y+23,weight,11,used>=cap ? red : ink,1);
        round({p.x+12,p.y+34,p.w-24,6},3,colour(0xa3ab94));
        if(used>0) round({p.x+12,p.y+34,(p.w-24)*std::clamp(float(used)/std::max(1,cap),0.f,1.f),6},3,used>=cap ? red : colour(0x53756c));
        const int maxFirst=std::max(0,int(items.size())-limit);
        storageMaxOffset_[scrollIndex]=maxFirst;
        const int first=std::clamp(ui.storageScroll[scrollIndex],0,maxFirst);
        if(items.empty()) label(p.x+14,p.y+64,"Empty",14,ink);
        for(int i=0;i<limit && first+i<int(items.size());++i) {
            const int id=items[first+i],count=game.storedCount(site,id);
            const Rect row{p.x+7,p.y+48+i*41.f,p.w-14,36};
            const bool hot=bind(row,Command::StorageItem,int(site)*1048576+id);
            const bool selected=selectedId==id && selectedSite==site;
            illustratedCard(row,hot || selected ? light : colour(0xeae0c4),5);
            storageIcon({row.x+4,row.y+4,27,27},id);
            if(hot && ui.draggedStorage<0) inspected=id;
            const auto title=wrap(game.storageName(id),13,row.w-88,1);
            if(!title.empty()) label(row.x+38,row.y+17,title.front(),13,ink,1);
            label(row.x+38,row.y+29,std::to_string(game.itemWeight(id))+" g each",10,ink);
            label(row.x+row.w-32,row.y+22,std::to_string(count),13,ink,1);
        }
        const float nav=p.y+p.h-32;
        if(first>0) button({p.x+10,nav,54,24},"Earlier",Command::StorageScroll,scrollIndex*4096+std::max(0,first-limit),false,true);
        if(first<maxFirst) button({p.x+p.w-64,nav,54,24},"More",Command::StorageScroll,scrollIndex*4096+std::min(maxFirst,first+limit),false,true);
        if(maxFirst>0) {
            const auto range=std::to_string(first+1)+"-"+std::to_string(std::min(int(items.size()),first+limit))+" of "+std::to_string(items.size());
            label(p.x+p.w/2-measure(range,11)/2,nav+16,range,11,ink);
        }
    };
    const float paneWidth=paired ? (wid-12)/2 : wid;
    if(paired) pane(ui.storageSite,{x,paneTop,paneWidth,height},0);
    pane(S::Carry,{x+(paired ? paneWidth+12 : 0),paneTop,paneWidth,height},1);
    const float foot=y+b.h-69;
    const Rect detail{x,paneTop+height+8,wid,48};
    illustratedCard(detail,colour(0xeae0c4),6);
    if(inspected>=0) {
        storageIcon({x+8,detail.y+10,28,28},inspected);
        const auto name=wrap(game.storageName(inspected),13,wid-60,1);
        if(!name.empty()) label(x+47,detail.y+16,name.front(),13,ink,1);
        const auto hint=wrap(game.storageHint(inspected),11,wid-60);
        for(int i=0;i<std::min(2,int(hint.size()));++i) label(x+47,detail.y+31+i*12,hint[i],11,ink);
    } else label(x+12,detail.y+28,"Hover over an item to see its description.",12,ink);
    const bool outing=!game.prisonMap().board.enabled && game.fieldPackingAvailable(eliSlot) && !game.shopping() && !game.plan().live;
    if(team && !game.field().ledgerOpen && game.field().visitDay!=game.calendarDay())
        button({x,foot,160,27},"Open transfer ledger",Command::FieldDo,fieldCode(FieldAction::Ledger,eliSlot,1),false,true);
    if(selectedId>=0 && game.storedCount(selectedSite,selectedId)>0) {
        if(paired) {
            const auto to=selectedSite==S::Carry ? ui.storageSite : S::Carry;
            const int route=int(selectedSite)*3+int(to);
            button({x+165,foot,98,27},"Move one",Command::StorageAction,storageCommand(O::Move,selectedId,route),false,true);
            button({x+269,foot,98,27},"Move stack",Command::StorageAction,storageCommand(O::MoveStack,selectedId,route),false,true);
        }
        if(selectedSite==S::Carry && (storageKind(selectedId)==K::Food || selectedId==storageId(K::Property,10)))
            button({x+wid-(outing ? 254 : 88),foot,88,27},"Eat",Command::StorageAction,storageCommand(O::Eat,selectedId),false,true);
    }
    if(outing)
        button({x+wid-160,foot,160,27},"Outing pack",Command::GalleryInventory,eliSlot,false,true);
    if(!ui.notice.empty()) label(x,y+b.h-13,ui.notice,12,ink);
    if(ui.draggedStorage>=0 && std::hypot(mouseX_*scale_-ui.grabbedX,mouseY_*scale_-ui.grabbedY)>4) {
        const int id=ui.draggedStorage%1048576;
        const Rect ghost{std::clamp(mouseX_+10,b.x,b.x+b.w-183),std::clamp(mouseY_+8,b.y,b.y+b.h-32),183,31};
        illustratedCard(ghost,light,5);
        const auto words=wrap(game.storageName(id),12,169,1);
        if(!words.empty()) label(ghost.x+7,ghost.y+20,words.front(),12,ink,1);
    }
}
}
