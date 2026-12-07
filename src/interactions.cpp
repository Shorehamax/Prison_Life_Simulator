#include "ui.hpp"

namespace wd {
namespace {
constexpr Ink tint(unsigned value,float alpha=1) {
    return {float(value>>16&255)/255,float(value>>8&255)/255,float(value&255)/255,alpha};
}
struct Choice {
    std::string text, detail;
    Command command;
    int argument;
};
using H=Hotspot;
using A=Action;
constexpr float rowHeight=47.f, scrollStep=42.f;

H actionSpot(A action,const Game& g) {
    switch(action) {
        case A::Shoes: return H::Locker;
        case A::Chess: case A::Craft: case A::Records: case A::Tape: case A::Coffee:
        case A::Television: case A::Plant: case A::Magazines: return H::Fitting;
        case A::Exercise: return g.installed(CellUpgrade::Training) ? H::Fitting : H::Eli;
        case A::Water: case A::Tea: case A::SlowSip: return H::Table;
        case A::Shower: return H::Shower;
        case A::CallHome: return H::Phone;
        case A::Clock: case A::MakeCalendar: return H::Timetable;
        case A::Breathe: case A::Walk: case A::Stretch: case A::HandStretch: case A::Eyes: return H::Eli;
        case A::EarRest: return H::Bed;
        case A::Organize: case A::CountSupplies: return H::Locker;
        case A::Sweep: case A::ScrubFloor: return H::Waste;
        case A::ChatDoor: case A::Talk: return H::Door;
        default: break;
    }
    switch(stationFor(action).fixture) {
        case Fixture::Dining: return H::Table;
        case Fixture::Washbasin: return H::Sink;
        case Fixture::Toilet: return H::Toilet;
        case Fixture::Wardrobe: return H::Locker;
        default: break;
    }
    switch(routine(action).site) {
        case Site::Bed: return H::Bed;
        case Site::Desk: return H::Desk;
        case Site::Shelf: return H::Shelf;
        case Site::Basin: return H::Sink;
        case Site::Shower: return H::Shower;
        case Site::Heater: return H::Heater;
        case Site::Window: return H::Window;
        case Site::Clock: return H::Timetable;
        case Site::Door: return H::Door;
        default: return H::Eli;
    }
}
constexpr std::array destinations{
    std::pair{PublicPlace::Cell,"Cell"},
    std::pair{PublicPlace::Dining,"Dining hall"},
    std::pair{PublicPlace::Common,"Common area"},
    std::pair{PublicPlace::Shop,"Prison shop"},
    std::pair{PublicPlace::Showers,"Shower block"},
    std::pair{PublicPlace::Infirmary,"Infirmary"}, std::pair{PublicPlace::Gym,"Gym"}
};
std::vector<Choice> choices(const Game& g,const Screen& ui,const Frame::Interaction& pin) {
    std::vector<Choice> out;
    const auto add=[&](std::string_view title,Command c,int value=0,std::string detail={}) {
        out.push_back({std::string(title),std::move(detail),c,value});
    };
    const bool planning=g.operations() && !g.confined() && (ui.paused || g.activityMustWait());
    const auto plannedText=ui.paused ? "Queue while paused" : "Add to action queue";
    const auto home=[&](std::string_view title,HomeAction type,int value=0,bool explain=false) {
        const auto order=activityOrder(type,value);
        auto reason=g.homeBarrier(type,value,planning && order.has_value());
        const bool available=reason.empty();
        if(available && planning && order) reason=plannedText;
        if(available || explain)
            add(title,available ? Command::HomeAction : Command::None,int(type)*65536+value,std::move(reason));
    };
    const auto fixtureSwitch=[&](int id) {
        const bool open=g.switchOn(id);
        const auto name=id==0 ? (open ? "Close window" : "Open window") :
            id==3 ? (open ? "Fold blanket back" : "Pull blanket up") :
            id==4 ? (open ? "Draw curtain back" : "Close curtain") :
            open ? "Switch off" : "Switch on";
        const bool locked=roomSwitchLevel(id)>g.progressLevel();
        add(name,locked ? Command::None : Command::Switch,id,
            locked ? "Available after further progress" : "");
    };
    const auto kind=H(pin.kind);
    const auto place=g.publicPlace();
    const bool cell=place==PublicPlace::Cell && g.prisonMap().room<0 && !g.shopping() && g.shift().job==A::Count;
    switch(kind) {
        case H::Locker:
            if(pin.item==2) {
                add("Open wardrobe and laundry",Command::Locker,2);
                break;
            }
            add("Open locker",Command::Locker);
            if(g.field().payout) add("Divide the pending haul",Command::FieldOpen,3*64);
            if(g.community()) add("Offer property for sale",Command::SellProperty);
            break;
        case H::Timetable:
            add(g.registrationRounds() ? "Read the timetable" : "Read timetable and work forms",Command::Daily);
            if(g.registrationRounds() && g.applicationsPosted()) add("Tomorrow's work application",Command::WorkForm);
            if(g.progressive()) add("Review progress",Command::Progress);
            break;
        case H::Waste:
            if(pin.item==0) {
                home("Put rubbish in the bin",HomeAction::BinWaste);
                home("Put rubbish on the floor",HomeAction::DropWaste);
            }
            home("Clean the floor",HomeAction::CleanSpill);
            break;
        case H::Loot:
            if(g.mayTake(pin.item)) add("Risk taking it",Command::TheftStart,pin.item,"Prison property");
            break;
        case H::MapStock:
            if(!g.prisonMap().board.enabled || (g.prisonMap().board.stage==OperationStage::Active &&
               g.prisonMap().board.loot && g.prisonMap().room==g.prisonMap().board.target))
                add("Take stock for the operation",Command::PrisonMap,mapCode(MapMove::Collect,65535),"The missing goods may be noticed");
            if(g.prisonMap().room>=0 && g.prisonMap().rooms[g.prisonMap().room].kind==MapRoom::Utility && g.prisonMap().operation==0)
                add("Work on the underground route",Command::PrisonMap,mapCode(MapMove::Diversion,1),"Requires a heavy tool");
            break;
        case H::TeamStore:
            add("Open team locker",Command::TeamLocker);
            break;
        case H::Person:
            add("Start a conversation",Command::PersonMenu,pin.item);
            break;
        case H::Door:
            if(g.inCorner()) {
                add("Return to the group",Command::Contact,int(CommunityAction::Leave)*8);
                break;
            }
            if(place!=PublicPlace::Infirmary) home("Ask for an emergency doctor",HomeAction::FieldCall);
            if(g.prisonMap().enabled) {
                const auto& map=g.prisonMap();
                const auto& op=map.board;
                if(op.enabled && op.stage==OperationStage::Ready && op.workCover && g.atWork() &&
                    g.mapSceneRoom()==op.target)
                    add("Start operation under work cover",Command::PrisonMap,mapCode(MapMove::Launch));
                else if(op.enabled && map.room>=0 && op.stage==OperationStage::Active && op.workCover && map.objective)
                    add("Divide the haul and finish",Command::PrisonMap,mapCode(MapMove::Leave));
                else if(!op.enabled || map.room>=0 || op.stage==OperationStage::Scout) {
                    auto reason=g.mapEntryBarrier();
                    const bool ready=reason.empty() || (op.enabled && map.room>=0);
                    add(map.room>=0 ? "Back to the corridor" : op.enabled ? "Go scouting" : "Sneak into the corridors",
                        ready ? Command::PrisonMap : Command::None,mapCode(MapMove::Sneak),
                        ready ? "Unescorted / Against the rules" : std::move(reason));
                }
            }
            if(!g.atWork() && !g.confined()) for(const auto& [destination,name]:destinations) {
                if(destination==(g.shopping() ? PublicPlace::Shop : place)) continue;
                if(destination==PublicPlace::Cell || g.facilityOpen(destination))
                    home(destination==PublicPlace::Cell ? "Walk back to cell" : "Walk to "+std::string(name),
                        HomeAction::Transfer,int(destination),true);
            }
            if(!g.plan().enabled && cell && !g.confined() && g.escapeBarrier().empty()) add("Consider an escape",Command::Escape);
            break;
        case H::Bed: if(!g.confined()) fixtureSwitch(3); break;
        case H::Window: fixtureSwitch(0); break;
        case H::Radio:
            fixtureSwitch(1);
            if(g.refinedServices() && !out.empty()) out.back().detail=g.radioReaction();
            break;
        case H::Lamp: fixtureSwitch(2); break;
        case H::Curtain: fixtureSwitch(4); break;
        case H::Fan: fixtureSwitch(5); break;
        case H::Heater: fixtureSwitch(6); break;
        case H::Ceiling: fixtureSwitch(7); break;
        case H::Eli: {
            if(g.storageEnabled()) add("Inventory",Command::Inventory,int(StorageSite::Cell));
            else if(g.fieldPackingAvailable(eliSlot)) add("Expedition inventory",Command::GalleryInventory,eliSlot);
            if(g.field().enabled) {
                if(g.prisonMap().enabled && (!g.prisonMap().board.enabled || g.prisonMap().board.stage==OperationStage::Scout) && g.mapEntryBarrier().empty())
                    add("Explore the prison",Command::PrisonMap,mapCode(MapMove::Sneak));
                else if(!g.prisonMap().enabled && g.surveyBarrier().empty()) {
                    add("Explore the grounds",Command::FieldDo,fieldCode(FieldAction::Survey));
                    if(g.field().clock.enabled) for(int k=1;k<3;++k) add(k==1 ? "Explore the shop galleries" : "Explore the vault galleries",Command::FieldDo,fieldCode(FieldAction::Survey,eliSlot,k));
                }
                if(g.crewCount()) add("Whistle for the crew",Command::FieldDo,fieldCode(FieldAction::Call));
            }
            if(g.encounters().trainingEnd) add("Stop training",Command::Encounter,encounterCode(EncounterAction::StopTraining));
            if(!g.atWork() && g.canStopActivity()) add("Stop current activity",Command::Stop,0,
                g.actionQueue().empty() ? "" : "Keeps the rest of the queue");
            int position=0;
            for(const auto& entry:g.actionQueue()) {
                const bool away=entry.place==PublicPlace::Cell && (place!=PublicPlace::Cell || g.shopping() || g.atWork() || g.confined());
                add(std::to_string(++position)+". "+activityName(entry.order),Command::RemoveQueuedActivity,int(entry.id),
                    away ? "Remove / Waits for the cell" : "Remove from queue");
            }
            break;
        }
        case H::Shower:
            if(place==PublicPlace::Showers || (g.dailyFormLimits() && cell)) {
                constexpr std::array washing{"Water-only rinse","Use soap","Use body wash","Use shampoo"};
                for(int i=0;i<int(washing.size());++i) {
                    auto why=g.homeBarrier(HomeAction::TakeShower,i,planning);
                    const bool ready=why.empty();
                    if(ready) why=planning ? plannedText : i==0 ? "Uses no product" : "Uses one from the locker";
                    add(washing[i],ready ? Command::HomeAction : Command::None,
                        int(HomeAction::TakeShower)*65536+i,std::move(why));
                }
            }
            break;
        case H::Shop:
            add("Browse the shop",Command::ShopCounter);
            add("Browse the clothing rail",Command::Locker,4);
            for(int i=0;i<2;++i) if(!(g.encounters().cellEquipment&(1<<i))) {
                int cost=i ? 36 : 17;
                add(i ? "Buy a training pad" : "Buy hand weights",g.credits()>=cost ? Command::Encounter : Command::None,
                    encounterCode(EncounterAction::FitGym,i),std::to_string(cost)+" credits / cell training");
            }
            break;
        case H::DiningTable:
            add("Sit at Table "+std::to_string(pin.item+1),Command::SitAtTable,pin.item);
            break;
        case H::RegistrationOfficer:
            add("Read tomorrow's work application",Command::WorkForm);
            break;
        case H::WorkOfficer:
            add("Decline the shift",Command::RefuseWork,0,"Affects work standing and applications");
            break;
        case H::Meals: {
            if(g.refinedServices()) {
                if(g.mealQueued()) add("Waiting in the line",Command::None);
                else if(g.awaitingDiningTray()) add("Read the serving menu",Command::CanteenMenu,0);
                else if(g.needsDiningTable()) add("Choose a table in the hall",Command::None);
                else if(g.diningTray().finished) add("Buy food to take back",Command::CanteenMenu,1);
                else if(!g.diningTray().served && g.diningPlate()<0) add("Join the meal line",Command::Food,5*64);
                break;
            }
            if(!g.mealQueued() && !g.mealReady()) add("Join free meal line",Command::Food,5*64);
            if(g.mealQueued()) add("Waiting in line",Command::None);
            for(const auto id:g.visibleMenu()) if(id>=0) {
                const auto& dish=foods[id];
                if(g.mealReady() && g.foodBarrier(id,0,planning).empty())
                    add(std::string("Free serving / ")+dish.name,Command::Food,id,planning ? plannedText : "");
                const auto detail=std::to_string(dish.price)+" cr";
                if(g.foodBarrier(id,1,planning).empty())
                    add(std::string("Eat / ")+dish.name,Command::Food,id+64,planning ? detail+" / Queue" : detail);
                if(g.foodBarrier(id,2).empty()) add(std::string("Pack / ")+dish.name,Command::Food,id+128,detail);
            }
            break;
        }
        case H::Workbench:
            if(g.plan().enabled && g.shift().job==Action::Archive) add("Risk taking an office seal",Command::PlanOrder,planCode(PlanAction::Badge,eliSlot,1));
            if(g.shift().round<3 && !g.shift().waitingForDoctor) {
                const auto opts=workOptions(g.shift());
                for(int i=0;i<int(opts.size());++i) add(opts[i],Command::WorkInput,i);
            }
            if(!g.shift().waitingForDoctor) add("End this shift early",Command::Stop);
            break;
        case H::TrainingRack: case H::Fitting:
            if(kind==H::Fitting && pin.item!=int(A::Exercise)) break;
            if(g.encounters().trainingEnd) add("Leave the station",Command::Encounter,encounterCode(EncounterAction::StopTraining));
            else for(int i=0;i<3;++i) {
                constexpr std::array sets{"Balance drills","Strength circuit","Combination practice"};
                if(place!=PublicPlace::Gym && i>0 && !(g.encounters().cellEquipment&(1<<(i-1)))) continue;
                auto why=g.trainingBarrier(i);
                add(sets[i],why.empty() ? Command::Encounter : Command::None,encounterCode(EncounterAction::Train,i),why);
            }
            break;
        case H::Clinic:
            for(auto care:{ClinicCare::Exam,ClinicCare::Support,ClinicCare::Injection,ClinicCare::Surgery})
                home(clinicName(care),HomeAction::Clinic,int(care),true);
            break;
        default: break;
    }
    if(cell && !(kind==H::Locker && pin.item==2)) {
        for(int n=0;n<int(A::Count);++n) {
            const auto action=A(n);
            if(!g.catalogueShows(action) || action==A::Clothes || action==A::Socks ||
                action==A::Talk || action==A::ChatDoor ||
                (kind==H::Fitting && pin.item!=n) || (action==A::Shower && g.dailyFormLimits()) ||
                (action==A::ScrubFloor && (g.wetFloor() || g.wasteCount(2))) || actionSpot(action,g)!=kind) continue;
            const auto unavailable=g.unavailable(action);
            add(info(action).label,unavailable.empty() ? Command::Action : Command::None,n,
                unavailable.empty() && planning ? plannedText : unavailable);
        }
    }
    if(out.empty()) add("Nothing available right now",Command::None);
    if(ui.paused && !ui.noticePause) for(auto& row:out) {
        switch(row.command) {
            case Command::Action: case Command::Stop: case Command::HomeAction: case Command::Food:
                if(g.operations() && (row.command==Command::Stop ||
                    (planning && (row.command==Command::Action ||
                        (row.command==Command::HomeAction && activityOrder(HomeAction(row.argument/65536),row.argument%65536)) ||
                        (row.command==Command::Food && row.argument/64<2))))) break;
                [[fallthrough]];
            case Command::Switch: case Command::WorkInput: case Command::TheftStart: case Command::Contact: case Command::SitAtTable:
                row.command=Command::None;row.detail="Resume to use this action";break;
            default: break;
        }
    }
    return out;
}
}

void Interface::toggleWorldMenu(int key) {
    if(pinned_==key) {
        dismissWorldMenu();
        return;
    }
    if(hoverPin_!=key) menuOffset_=menuTarget_=0;
    pinned_=key;hoverPin_=key;suppressed_=-1;hoverFade_=1;
}
bool Interface::dismissWorldMenu(float seconds) {
    if(hoverPin_<0) return false;
    suppressed_=hoverPin_;
    pinned_=-1;hoverPin_=-1;hoverFade_=0;hoverAt_=seconds;
    menuBounds_=menuTrack_=menuThumb_={};menuOffset_=menuTarget_=menuLimit_=0;endWorldScroll();
    return true;
}
bool Interface::stepWorldMenu(float rows) {
    if(hoverPin_<0 || menuLimit_<=0) return false;
    menuTarget_=std::clamp(menuTarget_+rows*scrollStep,0.f,menuLimit_);
    return true;
}
bool Interface::scrollWorld(float x,float y,double amount) {
    if(hoverPin_<0 || !menuBounds_.contains(x/scale_,y/scale_)) return false;
    stepWorldMenu(-static_cast<float>(amount));
    return true;
}
bool Interface::beginWorldScroll(float x,float y) {
    if(!menuTrack_.contains(x/scale_,y/scale_)) return false;
    menuDragGrab_=menuThumb_.contains(x/scale_,y/scale_) ? y/scale_-menuThumb_.y : menuThumb_.h/2;
    menuDragging_=true;
    dragWorldScroll(y);
    return true;
}
void Interface::dragWorldScroll(float y) {
    if(!menuDragging_) return;
    const float travel=menuTrack_.h-menuThumb_.h;
    if(travel>0)
        menuOffset_=menuTarget_=menuLimit_*std::clamp((y/scale_-menuTrack_.y-menuDragGrab_)/travel,0.f,1.f);
}
void Interface::sceneMenus(Frame& frame,const Game& game,const Screen& ui,float time) {
    struct Mark { const Frame::Interaction* pin; float x,y; int key; };
    std::vector<Mark> marks;
    const Rect room{frame.viewport.x/scale_,frame.viewport.y/scale_,frame.viewport.w/scale_,frame.viewport.h/scale_};
    const auto& camera=frame.light.camera;
    for(const auto& pin:frame.interactions) {
        const auto row=[&](int i) {return camera.at(i,0)*pin.anchor.x+camera.at(i,1)*pin.anchor.y+camera.at(i,2)*pin.anchor.z+camera.at(i,3);};
        const float w=row(3);
        if(w<=0.f || row(2)<0.f || row(2)>w) continue;
        const float x=room.x+(.5f+.5f*row(0)/w)*room.w, y=room.y+(.5f+.5f*row(1)/w)*room.h;
        if(!Rect{room.x+12,room.y+10,room.w-24,room.h-21}.contains(x,y)) continue;
        marks.push_back({&pin,x,y,pin.kind*128+pin.item});
    }
    const Mark* hot=nullptr;
    const Mark* active=nullptr;
    float closest=17.f;
    for(const auto& mark:marks) {
        const auto d=std::hypot(mark.x-mouseX_,mark.y-mouseY_);
        if(d<closest) {closest=d;hot=&mark;}
        if(mark.key==hoverPin_) active=&mark;
    }
    if(!hot || hot->key!=suppressed_) suppressed_=-1;
    if(hot && hot->key==suppressed_) hot=nullptr;
    const auto inside=menuDragging_ || menuBounds_.contains(mouseX_,mouseY_);
    if(inside || (hot && active && hot->key==active->key)) lastMenuHit_=time;
    if(hot && hot->key!=hoverPin_ && !inside && (pinned_<0 || !active)) {
        active=hot;
        hoverAt_=lastMenuHit_=time;hoverPin_=hot->key;menuOffset_=menuTarget_=0;
    } else if(!active || (pinned_<0 && time-lastMenuHit_>.36f)) {
        hoverPin_=-1;pinned_=-1;active=nullptr;menuBounds_={};menuLimit_=0;endWorldScroll();
    }
    menuTrack_=menuThumb_={};

    for(const auto& mark:marks) {
        const bool chosen=active && active->key==mark.key;
        const auto focus=focus_==int(controls_.size());
        const bool near=hot && mark.key==hot->key;
        const float r=chosen || focus ? 8.f : near ? 7.1f : 6.f;
        point(mark.x,mark.y,r+2.f,tint(0x0c181c,.77f));
        point(mark.x,mark.y,r,tint(chosen || focus ? 0xc58757 : 0xf0f3e8,.91f));
        point(mark.x,mark.y,r-2.f,tint(0x2a4b49,chosen ? 1.f : .85f));
        point(mark.x,mark.y,chosen ? 3.f : 2.2f,tint(0xfff9e9));
        bind({mark.x-10,mark.y-10,20,20},Command::WorldObject,mark.key);
    }

    if(!active) return;
    const auto rows=choices(game,ui,*active->pin);
    constexpr float width=276, head=47;
    const float contentHeight=rowHeight*rows.size();
    const float visibleHeight=std::min(contentHeight,std::clamp(room.h-141,3*rowHeight,6*rowHeight));
    menuLimit_=contentHeight-visibleHeight;
    menuTarget_=std::clamp(menuTarget_,0.f,menuLimit_);
    menuOffset_=std::clamp(menuOffset_,0.f,menuLimit_);
    menuOffset_=ui.reduced || std::abs(menuTarget_-menuOffset_)<.1f ? menuTarget_ :
        mix(menuOffset_,menuTarget_,1-std::exp(-uiDelta_*21.f));
    const bool scroll=menuLimit_>0;
    const float height=head+visibleHeight+8.f;
    const bool right=active->x+width+23<room.x+room.w;
    const float x=std::clamp(active->x+(right ? 16.f : -width-16.f),room.x+11,room.x+room.w-width-11);
    const float y=std::clamp(active->y-25.f,room.y+45,room.y+room.h-height-17.f);
    hoverFade_=ui.reduced || pinned_>=0 ? 1.f : smooth((time-hoverAt_)/.16f);
    const float fade=hoverFade_;
    const float top=y+(1-fade)*7;
    menuBounds_={x-8,top-3,width+16,height+6};
    if(hoverFade_<=0.f) return;
    const auto shade=[&](unsigned color,float a=1.f){return tint(color,a*fade);};
    const float edge=right ? x : x+width;
    const float lineY=top+24;
    const auto end=lerp(Vec{active->x,active->y,0},Vec{edge,lineY,0},fade);
    const auto normal=unit(Vec{active->y-end.y,end.x-active->x,0})*.63f;
    polygon({{active->x+normal.x,active->y+normal.y},{end.x+normal.x,end.y+normal.y},
        {end.x-normal.x,end.y-normal.y},{active->x-normal.x,active->y-normal.y}},shade(0xf7efdc,.84f));
    round({x-2,top+5,width+4,height},12,shade(0x081018,.58f));
    round({x,top,width,height},11,shade(0x423d40,.99f));
    round({x+1,top+1,width-2,height-2},10,shade(0xf9e9c8));
    bind({x,top,width,height},Command::None);
    const auto title=wrap(active->pin->label,16,width-32,1);
    if(!title.empty()) label(x+15,top+29,title.front(),16,shade(0x364747),1);
    rule(x+11,top+41,width-22,shade(0xc3ac83));
    const Rect viewport{x+6,top+head,width-(scroll ? 30.f : 12.f),visibleHeight};
    const float bottom=viewport.y+viewport.h;
    textClip_=viewport;
    for(int i=int(menuOffset_/rowHeight);i<int(rows.size());++i) {
        const Rect item{viewport.x,viewport.y+i*rowHeight-menuOffset_,viewport.w,rowHeight-3};
        if(item.y>=bottom) break;
        const float shownTop=std::max(item.y,viewport.y),shownBottom=std::min(item.y+item.h,bottom);
        if(shownBottom<=shownTop) continue;
        const auto& choice=rows[i];
        const Rect visible{item.x,shownTop,item.w,shownBottom-shownTop};
        const bool available=choice.command!=Command::None;
        const bool hovered=available && bind(visible,choice.command,choice.argument);
        if(hovered && !menuDragging_) {
            if(visible.h>=item.h-.02f) round(item,7,shade(0xe5c99a));
            else rect(visible,shade(0xe5c99a));
        }
        const auto words=wrap(choice.text,13,item.w-34,1);
        const bool sub=!choice.detail.empty();
        if(!words.empty()) label(item.x+9,item.y+(sub || words.size()>1 ? 16 : 26),words.front(),13,
            shade(available ? 0x30393c : 0x635f55),1);
        if(sub || words.size()>1) {
            const auto detail=sub ? wrap(choice.detail,11,item.w-34) : std::vector<std::string>{words[1]};
            if(!detail.empty()) label(item.x+9,item.y+32,detail.front(),11,shade(0x59594d));
        }
        if(available) label(item.x+item.w-15,item.y+26,choice.command==Command::RemoveQueuedActivity ? "x" : ">",12,shade(0x924e37),1);
        const float divider=item.y+item.h;
        if(i+1<int(rows.size()) && divider>=viewport.y && divider+1<=bottom)
            rule(item.x+8,divider,item.w-16,shade(0xd7c4a1));
    }
    textClip_.reset();
    if(scroll) {
        menuTrack_={x+width-22,viewport.y,17,viewport.h};
        const float thumbHeight=std::max(24.f,menuTrack_.h*visibleHeight/contentHeight);
        const float thumbY=menuTrack_.y+(menuTrack_.h-thumbHeight)*menuOffset_/menuLimit_;
        menuThumb_={menuTrack_.x,thumbY,menuTrack_.w,thumbHeight};
        const bool scrollHot=bind(menuTrack_,Command::MenuScroll,1) || menuDragging_;
        round({menuTrack_.x+6,menuTrack_.y,5,menuTrack_.h},2.5f,shade(0xe1cfac));
        round({menuThumb_.x+5,thumbY,7,thumbHeight},3.5f,shade(scrollHot ? 0x4d6c66 : 0x89765e));
    } else {
        endWorldScroll();
    }
}
}
